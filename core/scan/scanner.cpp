#include "scanner.h"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <set>
#include <unordered_set>
#include "core/scan/open_folder.h"
#include "libs/chash/blake3.h"
#include "libs/utils/file_handle.h"
#include "libs/utils/utils.h"
#include "platform/util/paths.h"
#ifdef _WIN32
#include "win_mft.h"
#endif

namespace fs = std::filesystem;

namespace {

// The paths are UTF-8 in every system, and Windows does not expect it
#ifdef _WIN32
fs::path toPath(const std::string& text) { return StringUtils::to_wide_string(text); }
std::string toText(const fs::path& path) { return StringUtils::to_utf8_string(path.wstring()); }
#else
fs::path toPath(const std::string& text) { return text; }
std::string toText(const fs::path& path) { return path.string(); }
#endif

// Which files a scan wants, out of the ones that it finds
class Filter {
public:
    Filter(const std::string& root, const ScanOptions& options)
        : m_options(options)
        , m_included(extensions(options.includeExtensions))
        , m_excluded(extensions(options.excludeExtensions)) {
        const fs::path base = wholePath(root);
        for (const auto& path : options.excludePaths) {
            const fs::path inside = wholePath(path).lexically_relative(base);
            if (!inside.empty() && inside != "." && *inside.begin() != "..")
                m_paths.insert(key(FileUtils::join_paths(root, toText(inside))));
        }
    }

    // Compares the whole path, so without /data/old there is still /data/older. What is inside an excluded folder does
    // not have to be compared, because nobody enters there.
    bool excludes(const std::string& path) const { return !m_paths.empty() && m_paths.contains(key(path)); }

    bool accepts(const std::string& name, uint64_t size) const {
        if (size < m_options.minFileSize || (m_options.maxFileSize > 0 && size > m_options.maxFileSize))
            return false;
        if (m_included.empty() && m_excluded.empty())
            return true;
        const std::string extension = StringUtils::to_lower(FileUtils::get_file_extension(name));
        return (m_included.empty() || contains(m_included, extension)) && !contains(m_excluded, extension);
    }

private:
    using Texts = std::unordered_set<std::string>;

    static fs::path wholePath(const std::string& path) {
        std::error_code ignored; // an empty path has no whole one, and it is not inside of any folder
        const fs::path whole = fs::absolute(toPath(path), ignored).lexically_normal();
        return whole.has_filename() ? whole : whole.parent_path(); // without the separator of the end
    }

    // Two paths are the same if this is
    static std::string key(const std::string& path) {
#ifdef _WIN32
        return StringUtils::to_lower(FileUtils::to_platform_path(path));
#else
        return path;
#endif
    }

    // With a dot, and in small letters
    static Texts extensions(const std::vector<std::string>& list) {
        Texts result;
        for (const auto& extension : list) {
            const bool isWhole = extension.empty() || extension == "*" || extension.front() == '.';
            result.insert(StringUtils::to_lower(isWhole ? extension : '.' + extension));
        }
        return result;
    }

    static bool contains(const Texts& list, const std::string& extension) {
        return list.contains("*") || list.contains(extension);
    }

    const ScanOptions& m_options;
    Texts m_included;
    Texts m_excluded;
    Texts m_paths;
};

using Identity = std::pair<VolumeId, FileId>;

// The folder where the programs keep the index and the files in it, or nothing if there is no such folder.
//
// The scan counts these files but does not open them, not even by another name. SQLite locks the index while a program
// writes in it, and in Linux a program loses its locks on a file when any of its threads closes that file. Then another
// program could write at the same time:
// https://www.sqlite.org/howtocorrupt.html#_posix_advisory_locks_canceled_by_a_separate_thread_doing_close_
std::set<Identity> findIndex(const std::string& path) {
    std::set<Identity> found;
    OpenFolder folder(true);
    std::error_code error = folder.open(path, true);
    if (error)
        return found;
    found.insert(folder.identity());
    std::string name;
    while (folder.next(name, error)) {
        OpenFolder::Kind kind;
        FileEntry entry;
        if (!folder.describe(kind, entry) && kind == OpenFolder::Kind::File)
            found.insert({entry.volumeId, entry.fileId});
    }
    return found;
}

// One scan, from the beginning to the end
class Walk {
public:
    Walk(const std::string& root, const ScanOptions& options, const std::function<void(const ScanEvent&)>& callback,
         const std::atomic<bool>& cancelled)
        : m_root(root)
        , m_options(options)
        , m_filter(root, options)
        , m_callback(callback)
        , m_cancelled(cancelled) {}

    ScanReport run() {
#ifdef _WIN32
        // Without administrator rights it cannot, and then it goes folder by folder
        if (m_options.useMftReader && !isStopped() &&
            winfs::enumerate_mft(m_root, [this](const ScanEvent& event) { give(event); }))
            return std::move(m_report);
#endif
        m_pending.push_back(m_root);
        while (!m_pending.empty() && !isStopped()) {
            const std::string path = std::move(m_pending.back());
            m_pending.pop_back();
            readFolder(path);
        }
        return std::move(m_report);
    }

private:
    bool isStopped() {
        if (m_cancelled)
            m_report.state = ScanReport::State::Cancelled;
        return m_report.state == ScanReport::State::Cancelled;
    }

    void give(const ScanEvent& event) {
        if (isStopped())
            return;
        m_callback(event);
        ++m_report.files;
        m_report.bytes += event.fileEntry.sizeLogical;
    }

    void addUnread(const std::string& path, const std::error_code& reason) {
        // Somebody has deleted it since its folder was read, so nothing is missing
        if (reason == std::errc::no_such_file_or_directory && path != m_root)
            return;
        m_report.unread.push_back({path, reason});
        if (m_report.state == ScanReport::State::Completed)
            m_report.state = ScanReport::State::Incomplete;
        // The programs do not show the report yet
        std::cerr << "Warning: Could not read " << StringUtils::printable(path + ": " + reason.message()) << std::endl;
    }

    void readFolder(const std::string& path) {
        const bool isRoot = path == m_root;
        OpenFolder folder(m_options.followReparsePoints);
        std::error_code error = folder.open(path, isRoot);
        if (error)
            return addUnread(path, error);
        if (folder.isVirtual()) {
            if (isRoot)
                addUnread(path, std::make_error_code(std::errc::not_supported));
            else
                m_report.notEntered.push_back(path);
            return;
        }
        const Identity identity = folder.identity();
        if (isRoot)
            m_volume = identity.first;
        // Only a link can lead twice to the same folder
        if (m_options.followReparsePoints && !m_entered.insert(identity).second)
            return;
        if (m_index.empty()) // the first scan of all creates it while it goes on
            m_index = findIndex(m_indexFolder);
        m_isIndexFolder = m_index.contains(identity);

        std::string name;
        while (folder.next(name, error)) {
            if (isStopped())
                return;
            readItem(folder, name, FileUtils::join_paths(path, name));
        }
        if (error)
            addUnread(path, error);
    }

    void readItem(const OpenFolder& folder, const std::string& name, const std::string& path) {
        if (m_filter.excludes(path))
            return;
        OpenFolder::Kind kind;
        FileEntry entry;
        if (const std::error_code error = folder.describe(kind, entry))
            return addUnread(path, error);

        if (kind == OpenFolder::Kind::Folder) {
            const bool canEnter = m_options.crossFileSystems || entry.volumeId == m_volume;
            (canEnter ? m_pending : m_report.notEntered).push_back(path);
        } else if (kind == OpenFolder::Kind::File && m_filter.accepts(name, entry.sizeLogical)) {
            if (const std::error_code error = addHashes(folder, entry)) {
                if (!isStopped())
                    addUnread(path, error);
                return;
            }
            entry.fullPath = path;
            entry.pathId = std::hash<std::string>{}(path);
            give(ScanEvent(ScanEventType::FileAdded, std::move(entry)));
        }
    }

    bool isIndex(const FileEntry& file) const {
        return m_isIndexFolder || m_index.contains({file.volumeId, file.fileId});
    }

    std::error_code addHashes(const OpenFolder& folder, FileEntry& entry) {
        const uint64_t size = entry.sizeLogical;
        std::error_code error;
        if (size == 0 || (!m_options.computeHeadTail && !m_options.computeFullHash) || isIndex(entry))
            return error;
        const FileHandle file = folder.openFile(error);

        if (!error && m_options.computeHeadTail) {
            BLAKE3_HASH_STATE hash;
            blake3_hash_init(&hash);
            blake3_hash_update(&hash, &size, sizeof(size));
            // The tail begins after the head, so a small file goes whole and nothing is read twice
            const uint64_t head = std::min(size, HASHED_END);
            const uint64_t tail = std::min(size - head, HASHED_END);
            error = addToHash(hash, file, 0, head);
            if (!error)
                error = addToHash(hash, file, size - tail, tail);
            entry.headTail16 = finish(hash);
        }
        if (!error && m_options.computeFullHash) {
            BLAKE3_HASH_STATE hash;
            blake3_hash_init(&hash);
            error = addToHash(hash, file, 0, size);
            entry.contentHash = finish(hash);
        }
        return error;
    }

    std::error_code addToHash(BLAKE3_HASH_STATE& hash, const FileHandle& file, uint64_t offset, uint64_t size) {
        m_buffer.resize(128 * 1024);
        while (size > 0) {
            if (isStopped())
                return std::make_error_code(std::errc::operation_canceled);
            const size_t wanted = std::min<uint64_t>(size, m_buffer.size());
            std::error_code error;
            const size_t count = FileUtils::read_at(file.get(), m_buffer.data(), wanted, offset, error);
            if (error)
                return error;
            if (count < wanted) // it was longer a moment ago, so somebody is writing in it
                return std::make_error_code(std::errc::device_or_resource_busy);
            blake3_hash_update(&hash, m_buffer.data(), count);
            offset += count;
            size -= count;
        }
        return {};
    }

    static std::vector<uint8_t> finish(const BLAKE3_HASH_STATE& hash) {
        std::vector<uint8_t> result(BLAKE3_OUT_LEN);
        blake3_hash_finalize(&hash, result.data(), result.size());
        return result;
    }

    static constexpr uint64_t HASHED_END = 16 * 1024;

    const std::string& m_root;
    const ScanOptions& m_options;
    const Filter m_filter;
    const std::function<void(const ScanEvent&)>& m_callback;
    const std::atomic<bool>& m_cancelled;

    ScanReport m_report;
    std::vector<std::string> m_pending; // The folders that it has seen and has not read
    std::set<Identity> m_entered;
    VolumeId m_volume = 0;
    const std::string m_indexFolder = toText(platform::data_folder());
    std::set<Identity> m_index;
    bool m_isIndexFolder = false; // the one that it is reading
    std::vector<uint8_t> m_buffer;
};

} // namespace

Scanner::Scanner()
    : m_cancelled(false)
    , m_scanning(false) {}

Scanner::~Scanner() { cancel(); }

ScanReport Scanner::scanVolume(const std::string& volumePath, const ScanOptions& options,
                               std::function<void(const ScanEvent&)> callback) {
    if (m_scanning.exchange(true)) {
        ScanReport busy;
        busy.state = ScanReport::State::Incomplete;
        busy.unread.push_back({volumePath, std::make_error_code(std::errc::device_or_resource_busy)});
        return busy;
    }

    // Also when the callback throws
    struct End {
        Scanner& scanner;
        ~End() {
            scanner.m_cancelled = false;
            scanner.m_scanning = false;
        }
    } const end{*this};
    return Walk(volumePath, options, callback, m_cancelled).run();
}

void Scanner::cancel() { m_cancelled = true; }

bool Scanner::isScanning() const { return m_scanning; }
