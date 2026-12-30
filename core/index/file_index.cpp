#include "file_index.h"

#include <sqlite3.h>

#include <algorithm>
#include <limits>
#include <mutex>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>

#include "core/index/database.h"
#include "core/index/name_filter.h"

namespace fs = std::filesystem;

// Larger groups hardly save time, and what is waiting is lost if the program is killed
static constexpr size_t kChangesPerGroup = 5000;
// How many files find() reads before it lets other threads use the index
static constexpr size_t kFilesPerRead = 256;

static constexpr int64_t kVersion = 1;
static constexpr const char* kSchema = R"(
CREATE TABLE scans (
    id INTEGER PRIMARY KEY,
    folder BLOB NOT NULL,
    started INTEGER NOT NULL,         -- seconds since 1970
    state INTEGER NOT NULL,           -- 0 unfinished, 1 completed, 2 incomplete, 3 cancelled
    files INTEGER NOT NULL DEFAULT 0,
    bytes INTEGER NOT NULL DEFAULT 0
);
CREATE TABLE files (
    id INTEGER PRIMARY KEY,
    path BLOB NOT NULL UNIQUE,
    volume INTEGER NOT NULL,
    file INTEGER NOT NULL,
    size INTEGER NOT NULL,
    size_on_disk INTEGER NOT NULL,
    attributes INTEGER NOT NULL,      -- one bit each, in the order of FileAttributes
    created INTEGER NOT NULL,         -- the four dates, in units of 100 ns since 1601
    modified INTEGER NOT NULL,
    accessed INTEGER NOT NULL,
    changed INTEGER NOT NULL,
    signature BLOB,                   -- hash of the start and the end of the file
    hash BLOB,                        -- hash of the whole file
    algorithm INTEGER NOT NULL,       -- of the two hashes: 1 is BLAKE3
    scan INTEGER REFERENCES scans(id) -- the last one that had begun when this was saved
);
CREATE INDEX files_by_size ON files(size);
PRAGMA user_version = 1;
)";

static constexpr const char* kSaveFile = R"(
INSERT INTO files (path, volume, file, size, size_on_disk, attributes, created, modified, accessed, changed, signature,
                   hash, algorithm, scan)
VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14)
ON CONFLICT (path) DO UPDATE SET
    volume = ?2, file = ?3, size = ?4, size_on_disk = ?5, attributes = ?6, created = ?7, modified = ?8, accessed = ?9,
    changed = ?10, signature = ?11, hash = ?12, algorithm = ?13, scan = ?14
)";

static constexpr const char* kReadFile = R"(
SELECT path, volume, file, size, size_on_disk, attributes, created, modified, accessed, changed, signature, hash,
       algorithm
FROM files WHERE )";

static constexpr int64_t kBlake3 = 1;

// SQLite only has signed numbers. The conversion keeps the 64 bits, so the inodes come back as they were.
static int64_t toColumn(uint64_t value) { return static_cast<int64_t>(value); }

static int64_t toLimit(uint64_t value) {
    return static_cast<int64_t>(std::min<uint64_t>(value, std::numeric_limits<int64_t>::max()));
}

static int64_t packAttributes(const FileAttributes& attributes) {
    int64_t bits = 0;
    int position = 0;
    for (const bool isSet :
         {attributes.readOnly, attributes.hidden, attributes.system, attributes.directory, attributes.archive,
          attributes.temporary, attributes.sparse, attributes.reparsePoint, attributes.compressed, attributes.encrypted,
          attributes.offline, attributes.notContentIndexed, attributes.virtualFile})
        bits |= static_cast<int64_t>(isSet) << position++;
    return bits;
}

static FileAttributes unpackAttributes(int64_t bits) {
    int position = 0;
    const auto next = [&] { return (bits >> position++ & 1) != 0; };
    FileAttributes attributes;
    attributes.readOnly = next();
    attributes.hidden = next();
    attributes.system = next();
    attributes.directory = next();
    attributes.archive = next();
    attributes.temporary = next();
    attributes.sparse = next();
    attributes.reparsePoint = next();
    attributes.compressed = next();
    attributes.encrypted = next();
    attributes.offline = next();
    attributes.notContentIndexed = next();
    attributes.virtualFile = next();
    return attributes;
}

static void bindHash(Statement& statement, int parameter, const std::optional<std::vector<uint8_t>>& hash) {
    if (hash)
        statement.bind(parameter, std::string(hash->begin(), hash->end()));
    else
        statement.bindNull(parameter);
}

static void bindFile(Statement& statement, const FileEntry& entry) {
    statement.bind(1, entry.fullPath);
    statement.bind(2, toColumn(entry.volumeId));
    statement.bind(3, toColumn(entry.fileId));
    statement.bind(4, toColumn(entry.sizeLogical));
    statement.bind(5, toColumn(entry.sizeOnDisk));
    statement.bind(6, packAttributes(entry.attributes));
    statement.bind(7, toColumn(entry.timestamps.creationTime));
    statement.bind(8, toColumn(entry.timestamps.lastWriteTime));
    statement.bind(9, toColumn(entry.timestamps.lastAccessTime));
    statement.bind(10, toColumn(entry.timestamps.changeTime));
    bindHash(statement, 11, entry.headTail16);
    bindHash(statement, 12, entry.contentHash);
    statement.bind(13, kBlake3);
}

static std::optional<std::vector<uint8_t>> readHash(const Statement& row, int column) {
    if (row.isNull(column))
        return std::nullopt;
    const std::string bytes = row.bytes(column);
    return std::vector<uint8_t>(bytes.begin(), bytes.end());
}

static FileEntry readFile(const Statement& row) {
    FileEntry entry;
    entry.fullPath = row.bytes(0);
    entry.volumeId = row.number(1);
    entry.fileId = row.number(2);
    entry.sizeLogical = row.number(3);
    entry.sizeOnDisk = row.number(4);
    entry.attributes = unpackAttributes(row.number(5));
    entry.timestamps.creationTime = row.number(6);
    entry.timestamps.lastWriteTime = row.number(7);
    entry.timestamps.lastAccessTime = row.number(8);
    entry.timestamps.changeTime = row.number(9);
    // The hashes of two algorithms are never equal, even if the files are
    if (row.number(12) == kBlake3) {
        entry.headTail16 = readHash(row, 10);
        entry.contentHash = readHash(row, 11);
    }
    return entry;
}

// Takes out each "..". The folder before it can be a link, and then ".." is the one above where the link leads.
static fs::path withoutParents(const fs::path& path) {
#ifdef _WIN32
    return path.lexically_normal(); // Windows takes them out of the text, without looking at the links
#else
    fs::path result;
    for (const auto& part : path) {
        if (part != "..") {
            result /= part;
            continue;
        }
        std::error_code error;
        const fs::path folder = fs::weakly_canonical(result, error);
        result = (error ? result.lexically_normal() : folder).parent_path();
    }
    return result;
#endif
}

static std::string normalPath(const std::string& path) {
    fs::path full(path);
    if (!full.is_absolute()) {
        std::error_code noCurrentFolder;
        full = fs::current_path(noCurrentFolder) / full;
    }
    if (path.find("..") != path.npos)
        full = withoutParents(full);
    return full.lexically_normal().make_preferred().string();
}

// Without the separator at the end, unless it is the root
static std::string folderPath(const std::string& folder) {
    const fs::path path = normalPath(folder);
    return path.has_filename() ? path.string() : path.parent_path().string();
}

// What is inside a folder starts with its path and a separator: it goes from there to the same text with the next
// character in place of the separator.
struct PathRange {
    explicit PathRange(const std::string& folder)
        : first(folder) {
        constexpr char separator = static_cast<char>(fs::path::preferred_separator);
        if (first.empty() || first.back() != separator)
            first += separator;
        end = first;
        ++end.back();
    }

    std::string first;
    std::string end;
};

static constexpr const char* kNameFilterType = "NameFilter";

static void acceptsName(sqlite3_context* context, int /*count*/, sqlite3_value** arguments) {
    const auto* path = static_cast<const char*>(sqlite3_value_blob(arguments[0]));
    const std::string_view text(path, sqlite3_value_bytes(arguments[0]));
    const auto* filter = static_cast<const NameFilter*>(sqlite3_value_pointer(arguments[1], kNameFilterType));
    sqlite3_result_int(context, filter->accepts(text));
}

// A FileQuery in SQL. Nothing that the caller gave is part of its text: those are its parameters.
//
// SQLite does not know how many files meet a condition. With an index for each one, it can choose to jump all over the
// table for most of the files. A + in front of a column rules out its index: then it goes through the folder, or
// through the whole table, just once.
class FileSearch {
public:
    explicit FileSearch(const FileQuery& query)
        : m_filter(query.name, query.extensions) {
        std::string inFolder;
        if (!query.folder.empty()) {
            const PathRange inside(folderPath(query.folder));
            inFolder = " AND path >= " + parameter(inside.first) + " AND path < " + parameter(inside.end);
        }
        if (query.minSize && query.minSize == query.maxSize) {
            m_conditions += " AND size = " + parameter(toLimit(*query.minSize));
        } else {
            limit("+size >= ", query.minSize);
            limit("+size <= ", query.maxSize);
        }
        limit("modified >= ", query.modifiedFrom);
        limit("modified <= ", query.modifiedTo);
        if (!m_filter.isEmpty())
            m_conditions += " AND accepts_name(path, " + parameter(&m_filter) + ")";
        const bool isWholeFolder = m_conditions.empty() && !query.repeatedSize;
        m_conditions = inFolder + m_conditions;

        m_search = m_conditions;
        if (query.repeatedSize) {
            m_search +=
                " AND +size IN (SELECT size FROM files WHERE TRUE" + inFolder + " GROUP BY size HAVING count(*) > 1)";
        }
        m_search += isWholeFolder ? " ORDER BY " : " ORDER BY +";
        const char* direction = query.descending ? " DESC" : "";
        if (query.order == FileOrder::Size)
            m_search += std::string("size") + direction + ", path";
        else if (query.order == FileOrder::Modified)
            m_search += std::string("modified") + direction + ", path";
        else
            m_search += std::string("path") + direction;
        if (query.limit)
            m_search += " LIMIT " + std::to_string(toLimit(*query.limit));
    }
    FileSearch(const FileSearch&) = delete;
    FileSearch& operator=(const FileSearch&) = delete;

    std::vector<int64_t> findIds(const Database& database) const {
        Statement statement = database.prepare("SELECT id FROM files WHERE TRUE" + m_search);
        bind(statement);
        std::vector<int64_t> ids;
        while (statement.step())
            ids.push_back(statement.number(0));
        return ids;
    }

    // Checks the conditions again: since the ids were found, the files can have changed
    std::vector<FileEntry> readFiles(const Database& database, const int64_t* begin, const int64_t* end) const {
        const int idParameter = static_cast<int>(m_values.size()) + 1;
        Statement statement = database.prepare(kReadFile + ("id = ?" + std::to_string(idParameter)) + m_conditions);
        bind(statement);
        std::vector<FileEntry> files;
        for (const int64_t* id = begin; id != end; ++id) {
            statement.bind(idParameter, *id);
            if (statement.step()) {
                files.push_back(readFile(statement));
                statement.reset();
            }
        }
        return files;
    }

private:
    using Value = std::variant<int64_t, std::string, const NameFilter*>;

    std::string parameter(Value value) {
        m_values.push_back(std::move(value));
        return '?' + std::to_string(m_values.size());
    }

    void limit(const std::string& condition, const std::optional<uint64_t>& value) {
        if (value)
            m_conditions += " AND " + condition + parameter(toLimit(*value));
    }

    void bind(Statement& statement) const {
        int parameter = 0;
        for (const Value& value : m_values) {
            ++parameter;
            if (const auto* filter = std::get_if<const NameFilter*>(&value))
                statement.bindPointer(parameter, *filter, kNameFilterType);
            else if (const auto* number = std::get_if<int64_t>(&value))
                statement.bind(parameter, *number);
            else
                statement.bind(parameter, std::get<std::string>(value));
        }
    }

    const NameFilter m_filter;
    std::vector<Value> m_values;
    std::string m_conditions; // Those that each file can be checked against on its own
    std::string m_search;     // With the ones that need the others, the order and the limit
};

struct Change {
    enum class Kind { Put, RemovePath, RemoveTree };
    Kind kind;
    FileEntry entry; // Those that remove only use the path
};

// Its methods are called with the mutex taken
struct FileIndex::State {
    using Work = std::function<void(const Database&)>;

    explicit State(const fs::path& folder) {
        std::error_code noCurrentFolder;
        if (!folder.empty())
            m_file = fs::absolute(folder, noCurrentFolder) / "index.sqlite";
    }

    IndexError add(Change change) {
        m_changes.push_back(std::move(change));
        return m_changes.size() < kChangesPerGroup ? IndexError{m_notSaved} : write();
    }

    IndexError flush() { return m_changes.empty() ? IndexError{m_notSaved} : write(); }

    // Saves the changes that are waiting and does the work, all or nothing
    IndexError write(const Work& work = {}) {
        for (;;) {
            try {
                openToWrite();
                save(work);
                return {m_notSaved};
            } catch (const DatabaseError& error) {
                if (m_place == Place::EmptyMemory) {
                    m_changes.clear();
                    return {error.what()};
                }
                goOnInMemory(error.what());
            }
        }
    }

    // Does not do the work if there is no index yet
    IndexError read(const Work& work) {
        try {
            openToRead();
            if (m_database) {
                // Without it, SQLite would lock the file and look for changes of other programs for each file it reads
                const Transaction transaction(*m_database, Transaction::Use::Read);
                if (isReady(*m_database))
                    work(*m_database);
            }
            return {};
        } catch (const DatabaseError& error) {
            return {"The index cannot be read from " + m_file.string() + ": " + error.what()};
        }
    }

    // The scan in progress. The id is 0 if there is none.
    int64_t scan = 0;
    std::string scanFolder;
    bool scanHasLostFiles = false;

    void insertScan(std::optional<int64_t> id) const {
        const auto now = std::chrono::system_clock::now().time_since_epoch();
        Statement insert =
            m_database->prepare("INSERT INTO scans (id, folder, started, state) VALUES (?1, ?2, ?3, ?4)");
        if (id)
            insert.bind(1, *id);
        insert.bind(2, scanFolder);
        insert.bind(3, std::chrono::duration_cast<std::chrono::seconds>(now).count());
        insert.bind(4, static_cast<int64_t>(ScanState::Unfinished));
        insert.step();
    }

    std::mutex mutex;

private:
    enum class Place { File, CopyInMemory, EmptyMemory };

    void open(Database database) {
        database.defineFunction("accepts_name", 2, acceptsName);
        m_database = std::make_unique<Database>(std::move(database));
    }

    void openToRead() {
        if (m_database || m_file.empty())
            return;
        std::error_code error;
        if (fs::exists(m_file, error))
            open(Database(m_file, Database::Missing::Fail));
        else if (error)
            throw DatabaseError(error.message());
    }

    void openToWrite() {
        if (m_database)
            return;
        if (m_file.empty())
            throw DatabaseError("there is no folder for it");
        // The names of the files are private. 700 is also what the XDG specification asks for its folders. Some disks,
        // such as the FAT ones, do not have permissions: it can still be saved there.
        std::error_code error;
        std::error_code noPermissions;
        if (fs::create_directories(m_file.parent_path(), error))
            fs::permissions(m_file.parent_path(), fs::perms::owner_all, noPermissions);
        if (error)
            throw DatabaseError(error.message());
        const bool isNew = !fs::exists(m_file, error);
        open(Database(m_file, Database::Missing::Create));
        if (isNew)
            fs::permissions(m_file, fs::perms::owner_read | fs::perms::owner_write, noPermissions);
    }

    // False if it is still empty
    static bool isReady(const Database& database) {
        Statement statement = database.prepare("PRAGMA user_version");
        statement.step();
        const int64_t version = statement.number(0);
        if (version != 0 && version != kVersion)
            throw DatabaseError("another version of DiskSense64 wrote it");
        return version == kVersion;
    }

    void save(const Work& work) {
        Transaction transaction(*m_database, Transaction::Use::Write);
        if (!isReady(*m_database))
            m_database->execute(kSchema);
        saveChanges();
        if (work)
            work(*m_database);
        transaction.commit();
        m_changes.clear();
    }

    void saveChanges() const {
        if (m_changes.empty())
            return;
        Statement put = m_database->prepare(kSaveFile);
        Statement removeFile = m_database->prepare("DELETE FROM files WHERE path = ?1");
        Statement removeInside = m_database->prepare("DELETE FROM files WHERE path >= ?1 AND path < ?2");
        Statement lastScan = m_database->prepare("SELECT max(id) FROM scans");
        lastScan.step();
        if (!lastScan.isNull(0))
            put.bind(14, lastScan.number(0));

        for (const auto& [kind, entry] : m_changes) {
            if (kind == Change::Kind::Put) {
                bindFile(put, entry);
                put.step();
                continue;
            }
            removeFile.bind(1, entry.fullPath);
            removeFile.step();
            if (kind == Change::Kind::RemoveTree) {
                const PathRange inside(entry.fullPath);
                removeInside.bind(1, inside.first);
                removeInside.bind(2, inside.end);
                removeInside.step();
            }
        }
    }

    // A full disk is when people most need to see what takes up the space
    void goOnInMemory(const std::string& reason) {
        const bool wasInFile = m_place == Place::File;
        if (wasInFile) {
            m_notSaved = "The index cannot be saved";
            if (!m_file.empty())
                m_notSaved += " in " + m_file.string();
            m_notSaved += ": " + reason;
        }
        if (m_database) {
            if (wasInFile && copyToMemory())
                return;
            m_notSaved += ". What it had cannot be read either";
        }

        open(Database::inMemory());
        m_place = Place::EmptyMemory;
        m_database->execute(kSchema);
        if (scan) {
            insertScan(scan); // Without it, the end of the scan would take its own files for old ones
            scanHasLostFiles = true;
        }
    }

    bool copyToMemory() {
        try {
            Database copy = Database::inMemory();
            m_database->copyTo(copy);
            isReady(copy); // It fails if another version wrote it
            open(std::move(copy));
            m_place = Place::CopyInMemory;
            return true;
        } catch (const DatabaseError&) {
            return false;
        }
    }

    fs::path m_file;                      // Empty if there is no folder for it
    std::unique_ptr<Database> m_database; // None until there is something to read or to save
    Place m_place = Place::File;
    std::string m_notSaved;        // Why, once it is in memory
    std::vector<Change> m_changes; // Waiting to be saved, in order
};

FileIndex::FileIndex(const fs::path& folder)
    : m_state(std::make_unique<State>(folder)) {}

FileIndex::~FileIndex() { flush(); }

IndexError FileIndex::put(const FileEntry& entry) {
    Change change{Change::Kind::Put, entry};
    change.entry.fullPath = normalPath(entry.fullPath);
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->add(std::move(change));
}

IndexError FileIndex::removePath(const std::string& path) {
    Change change{Change::Kind::RemovePath, {}};
    change.entry.fullPath = normalPath(path);
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->add(std::move(change));
}

IndexError FileIndex::removeTree(const std::string& path) {
    Change change{Change::Kind::RemoveTree, {}};
    change.entry.fullPath = folderPath(path);
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->add(std::move(change));
}

IndexError FileIndex::flush() {
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->flush();
}

IndexError FileIndex::beginScan(const std::string& folder) {
    std::lock_guard<std::mutex> lock(m_state->mutex);
    m_state->scan = 0;
    m_state->scanFolder = folderPath(folder);
    int64_t id = 0;
    IndexError error = m_state->write([&](const Database& database) {
        m_state->insertScan(std::nullopt);
        id = database.lastInsertedId();
    });
    m_state->scan = id;
    m_state->scanHasLostFiles = false;
    return error;
}

IndexError FileIndex::finishScan(const ScanOutcome& outcome) {
    std::lock_guard<std::mutex> lock(m_state->mutex);
    const int64_t scan = m_state->scan;
    if (!scan)
        return {"No scan has begun"};
    IndexError error = m_state->write([&](const Database& database) {
        const PathRange folder(m_state->scanFolder);

        // In two halves, because sum() fails when the result does not fit in 63 bits: two sparse files are enough
        Statement totals = database.prepare("SELECT count(*), sum(size >> 32), sum(size & 0xFFFFFFFF) FROM files "
                                            "WHERE path >= ?1 AND path < ?2 AND scan >= ?3");
        totals.bind(1, folder.first);
        totals.bind(2, folder.end);
        totals.bind(3, scan);
        totals.step();

        if (!outcome.cancelled) {
            // What could not be checked counts as found
            Statement keep =
                database.prepare("UPDATE files SET scan = ?1 WHERE (path = ?2 OR (path >= ?3 AND path < ?4)) "
                                 "AND (scan IS NULL OR scan < ?1)");
            keep.bind(1, scan);
            for (const auto& path : outcome.unread) {
                const std::string unread = folderPath(path);
                const PathRange inside(unread);
                keep.bind(2, unread);
                keep.bind(3, inside.first);
                keep.bind(4, inside.end);
                keep.step();
            }

            Statement removeOld =
                database.prepare("DELETE FROM files WHERE path >= ?1 AND path < ?2 AND (scan IS NULL OR scan < ?3)");
            removeOld.bind(1, folder.first);
            removeOld.bind(2, folder.end);
            removeOld.bind(3, scan);
            removeOld.step();
        }

        const bool isWhole = outcome.unread.empty() && !m_state->scanHasLostFiles;
        const ScanState state = outcome.cancelled ? ScanState::Cancelled
                                : isWhole         ? ScanState::Completed
                                                  : ScanState::Incomplete;
        Statement end = database.prepare("UPDATE scans SET state = ?1, files = ?2, bytes = ?3 WHERE id = ?4");
        end.bind(1, static_cast<int64_t>(state));
        end.bind(2, totals.number(0));
        end.bind(3,
                 toColumn((static_cast<uint64_t>(totals.number(1)) << 32) + static_cast<uint64_t>(totals.number(2))));
        end.bind(4, scan);
        end.step();
    });
    m_state->scan = 0;
    return error;
}

IndexError FileIndex::find(const FileQuery& query, const FileVisitor& visit) const {
    const FileSearch search(query);
    std::vector<int64_t> ids;
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        // What is waiting has to be found too. If it cannot be saved it goes to memory, and the next change says why.
        m_state->flush();
        if (auto error = m_state->read([&](const Database& database) { ids = search.findIds(database); }))
            return error;
    }

    for (size_t first = 0; first < ids.size(); first += kFilesPerRead) {
        const size_t last = std::min(first + kFilesPerRead, ids.size());
        std::vector<FileEntry> files;
        {
            std::lock_guard<std::mutex> lock(m_state->mutex);
            const auto readGroup = [&](const Database& database) {
                files = search.readFiles(database, ids.data() + first, ids.data() + last);
            };
            if (auto error = m_state->read(readGroup))
                return error;
        }
        for (const FileEntry& file : files) {
            if (!visit(file))
                return {};
        }
    }
    return {};
}

IndexError FileIndex::scans(const std::string& folder, std::vector<ScanRecord>& records) const {
    records.clear();
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->read([&](const Database& database) {
        const std::string condition = folder.empty() ? "" : "WHERE folder = ?1 ";
        Statement row =
            database.prepare("SELECT folder, started, state, files, bytes FROM scans " + condition + "ORDER BY id");
        if (!folder.empty())
            row.bind(1, folderPath(folder));
        while (row.step()) {
            ScanRecord record;
            record.folder = row.bytes(0);
            record.started = std::chrono::system_clock::time_point(std::chrono::seconds(row.number(1)));
            record.state = static_cast<ScanState>(row.number(2));
            record.files = row.number(3);
            record.bytes = row.number(4);
            records.push_back(record);
        }
    });
}
