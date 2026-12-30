#include "core/actions/journal.h"

#include "platform/util/paths.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <ctime>
#include <fstream>
#include <string_view>
#include <utility>

namespace fs = std::filesystem;
using platform::FileKind;
using platform::path_from_utf8;
using platform::path_to_utf8;

namespace actions {

namespace {

// The words that the file uses for each value. They cannot change without another version of the format.
constexpr std::array kOperations{
    std::pair{Operation::trash, "trash"},    std::pair{Operation::quarantine, "quarantine"},
    std::pair{Operation::hard_link, "link"}, std::pair{Operation::restore, "restore"},
    std::pair{Operation::erase, "erase"},
};
constexpr std::array kWays{
    std::pair{Way::move, "move"},   std::pair{Way::copy, "copy"},       std::pair{Way::link, "link"},
    std::pair{Way::erase, "erase"}, std::pair{Way::recycle, "recycle"}, std::pair{Way::separate, "separate"},
};
constexpr std::array kKinds{
    std::pair{FileKind::file, "file"},
    std::pair{FileKind::folder, "folder"},
    std::pair{FileKind::link, "link"},
    std::pair{FileKind::other, "other"},
};
constexpr std::array kStates{
    std::pair{FileState::done, "done"},
    std::pair{FileState::left, "left"},
    std::pair{FileState::unclear, "unclear"},
};

template <typename Table, typename Value> std::string_view word_for(const Table& table, Value value) {
    const auto found = std::find_if(table.begin(), table.end(), [&](const auto& each) { return each.first == value; });
    return found == table.end() ? "" : found->second;
}

template <typename Table, typename Value> bool read_word(const Table& table, std::string_view word, Value& value) {
    const auto found = std::find_if(table.begin(), table.end(), [&](const auto& each) { return each.second == word; });
    if (found != table.end())
        value = found->first;
    return found != table.end();
}

constexpr std::string_view kEnd = "end ;\n";

// A name can have spaces, line breaks and bytes that are not text
void add_encoded(std::string& line, std::string_view value) {
    static const char digits[] = "0123456789ABCDEF";
    for (const char c : value) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte > ' ' && byte < 0x7F && c != '%') {
            line += c;
        } else {
            line += '%';
            line += digits[byte / 16];
            line += digits[byte % 16];
        }
    }
}

std::string decode(std::string_view value) {
    std::string plain;
    for (std::size_t i = 0; i < value.size(); ++i) {
        unsigned byte = 0;
        const char* const first = value.data() + i + 1;
        if (value[i] == '%' && i + 2 < value.size() && std::from_chars(first, first + 2, byte, 16).ptr == first + 2) {
            plain += static_cast<char>(byte);
            i += 2;
        } else {
            plain += value[i];
        }
    }
    return plain;
}

// Builds a line, or finds the values of one
class Line {
public:
    explicit Line(std::string word)
        : m_text(std::move(word)) {}

    Line& add(const char* name, std::string_view value) {
        m_text.append(" ").append(name).append("=");
        add_encoded(m_text, value);
        return *this;
    }
    Line& add_path(const char* name, const fs::path& value) { return add(name, path_to_utf8(value)); }
    template <typename Number> Line& add_number(const char* name, Number value) {
        return add(name, std::to_string(value));
    }
    std::string text() const { return m_text + " ;\n"; }

    // Returns false if it is not a whole line
    static bool read(std::string_view text, Line& line) {
        if (!text.ends_with(" ;"))
            return false;
        text.remove_suffix(2);
        line.m_text = text.substr(0, text.find(' '));
        line.m_values.clear();
        for (std::size_t start = line.m_text.size(); start < text.size();) {
            const std::size_t end = std::min(text.find(' ', start + 1), text.size());
            const std::string_view value = text.substr(start + 1, end - start - 1);
            const std::size_t equals = value.find('=');
            if (equals == std::string_view::npos)
                return false;
            line.m_values.emplace_back(value.substr(0, equals), decode(value.substr(equals + 1)));
            start = end;
        }
        return true;
    }

    const std::string& word() const { return m_text; }
    std::vector<std::string> all(std::string_view name) const {
        std::vector<std::string> values;
        for (const auto& [each, value] : m_values) {
            if (each == name)
                values.push_back(value);
        }
        return values;
    }
    std::string value(std::string_view name) const {
        const std::vector<std::string> values = all(name);
        return values.empty() ? std::string() : values.front();
    }
    fs::path path(std::string_view name) const { return path_from_utf8(value(name)); }
    template <typename Number> bool read_number(std::string_view name, Number& number) const {
        const std::string text = value(name);
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
        return error == std::errc() && end == text.data() + text.size() && !text.empty();
    }

private:
    std::string m_text;
    std::vector<std::pair<std::string, std::string>> m_values;
};

void add_identity(Line& line, const std::string& prefix, const platform::FileIdentity& identity) {
    line.add_number((prefix + "number").c_str(), identity.file);
    line.add_number((prefix + "size").c_str(), identity.size);
    line.add_number((prefix + "modified").c_str(), identity.modified);
}

bool read_identity(const Line& line, const std::string& prefix, platform::FileIdentity& identity) {
    return line.read_number(prefix + "number", identity.file) && line.read_number(prefix + "size", identity.size) &&
           line.read_number(prefix + "modified", identity.modified);
}

std::string step_line(const char* word, std::size_t file, const Step& step) {
    Line line(word);
    line.add_number("file", file).add("way", word_for(kWays, step.way)).add_path("from", step.from);
    if (!step.to.empty())
        line.add_path("to", step.to);
    line.add("kind", word_for(kKinds, step.kind));
    add_identity(line, "", step.identity);
    if (step.way == Way::link)
        add_identity(line, "kept_", step.kept);
    if (!step.mark.empty())
        line.add("mark", step.mark);
    if (!step.note.empty())
        line.add_path(step.into_trash ? "writes_note" : "removes_note", step.note).add("note", step.note_text);
    for (const fs::path& folder : step.folders)
        line.add_path("creates", folder);
    if (step.way == Way::link || step.way == Way::separate) {
        line.add_number("seconds", step.details.seconds).add_number("nanoseconds", step.details.nanoseconds);
        for (const auto& [name, value] : step.details.attributes)
            line.add("attribute", name).add("value", value);
    }
    return line.text();
}

bool read_step(const Line& line, Step& step) {
    if (!read_word(kWays, line.value("way"), step.way) || !read_word(kKinds, line.value("kind"), step.kind) ||
        !read_identity(line, "", step.identity))
        return false;
    step.from = line.path("from");
    step.to = line.path("to");
    step.mark = line.value("mark");
    step.into_trash = !line.all("writes_note").empty();
    step.note = line.path(step.into_trash ? "writes_note" : "removes_note");
    step.note_text = line.value("note");
    for (const std::string& folder : line.all("creates"))
        step.folders.push_back(path_from_utf8(folder));
    if (step.way == Way::link && !read_identity(line, "kept_", step.kept))
        return false;
    if (step.way == Way::link || step.way == Way::separate) {
        if (!line.read_number("seconds", step.details.seconds) ||
            !line.read_number("nanoseconds", step.details.nanoseconds))
            return false;
        const std::vector<std::string> names = line.all("attribute");
        const std::vector<std::string> values = line.all("value");
        for (std::size_t i = 0; i < std::min(names.size(), values.size()); ++i)
            step.details.attributes[names[i]] = values[i];
    }
    const bool needs_place = step.way == Way::move || step.way == Way::copy || step.way == Way::link;
    return step.from.is_absolute() && (!needs_place || step.to.is_absolute());
}

// Adds a line to what is known of an operation. The lines that do not make sense do not count.
void read_line(const Line& line, OperationRecord& record) {
    if (line.word() == "end") {
        for (auto& [number, file] : record.files) {
            if (file.action)
                file.action->settled = true;
            if (file.undoing)
                file.undoing->settled = true;
        }
        record.finished = true;
        return;
    }

    std::size_t number = 0;
    if (!line.read_number("file", number))
        return;
    record.finished = false;
    if (line.word() == "plan" || line.word() == "undo") {
        Attempt attempt;
        if (!read_step(line, attempt.step))
            return;
        const bool undoes = line.word() == "undo";
        attempt.step.comes_back = (record.operation == Operation::restore) != undoes;
        FileRecord& file = record.files[number];
        if (undoes) {
            file.undoing = std::move(attempt);
        } else {
            file.path = attempt.step.from;
            file.action = std::move(attempt);
        }
        return;
    }

    Ending ending;
    if (!read_word(kStates, line.word(), ending.state))
        return;
    FileRecord& file = record.files[number];
    std::optional<Attempt>& attempt = file.undoing ? file.undoing : file.action;
    if (!attempt) {
        file.path = line.path("from");
        return;
    }
    ending.place = line.path("at");
    if (ending.state == FileState::done && !ending.place.empty() && !read_identity(line, "", ending.identity))
        return;
    attempt->ending = std::move(ending);
}

bool read_header(const Line& line, OperationRecord& record) {
    std::int64_t started = 0;
    if (line.word() != "journal" || line.value("version") != "1" || !line.read_number("started", started) ||
        !read_word(kOperations, line.value("operation"), record.operation))
        return false;
    record.started = std::chrono::system_clock::time_point(
        std::chrono::duration_cast<std::chrono::system_clock::duration>(std::chrono::nanoseconds(started)));
    return true;
}

fs::path journal_folder() {
    const fs::path data = platform::data_folder();
    return data.empty() ? data : data / "journal";
}

fs::path path_of(const std::string& id) { return journal_folder() / (id + ".txt"); }

// It can come from the command line, and it must not lead out of the folder
bool is_id(const std::string& id) {
    return !id.empty() && id.size() < 64 && id.find_first_not_of("0123456789abcdef-") == std::string::npos;
}

// 20261230-064501-1a2b3c4d, in universal time, so that the files are in order in the folder
std::string new_id(std::chrono::system_clock::time_point started) {
    const std::time_t now = std::chrono::system_clock::to_time_t(started);
    std::tm parts{};
#ifdef _WIN32
    gmtime_s(&parts, &now);
#else
    gmtime_r(&now, &parts);
#endif
    char text[32];
    const std::size_t size = std::strftime(text, sizeof(text), "%Y%m%d-%H%M%S-", &parts);
    return std::string(text, size) + platform::random_mark().substr(0, 8);
}

} // namespace

FileState FileRecord::state() const {
    if (!action)
        return FileState::left;
    const FileState before = action->ending ? action->ending->state : FileState::interrupted;
    if (before != FileState::done || !undoing)
        return before;
    const FileState after = undoing->ending ? undoing->ending->state : FileState::interrupted;
    if (after == FileState::done)
        return FileState::undone;
    return after == FileState::left ? FileState::done : after;
}

Journal::Journal(Operation operation) {
    const auto now = std::chrono::system_clock::now();
    m_id = new_id(now);
    const auto started = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
    m_waiting = Line("journal")
                    .add_number("version", 1)
                    .add("operation", word_for(kOperations, operation))
                    .add_number("started", started)
                    .text();
}

std::error_code Journal::open(const std::string& id, Journal& journal, OperationRecord& record) {
    if (!is_id(id))
        return std::make_error_code(std::errc::no_such_file_or_directory);
    if (const std::error_code error = platform::LockedFile::open(path_of(id), journal.m_file))
        return error;
    if (const std::error_code error = read_journal(id, record))
        return error;
    journal.m_id = id;
    journal.m_exists = true;
    // If the last line was cut, this ends it. An empty line does not matter.
    journal.m_waiting = record.finished ? "" : "\n";
    return {};
}

void Journal::plan(std::size_t file, const Step& step, bool undoing) {
    m_waiting += step_line(undoing ? "undo" : "plan", file, step);
}

void Journal::end(std::size_t file, const Ending& ending) {
    Line line{std::string(word_for(kStates, ending.state))};
    line.add_number("file", file);
    if (!ending.place.empty()) {
        line.add_path("at", ending.place);
        add_identity(line, "", ending.identity);
    }
    m_waiting += line.text();
}

void Journal::leave(std::size_t file, const fs::path& path) {
    // A relative path says nothing to whoever reads it later from another folder
    std::error_code error;
    const fs::path whole = fs::absolute(path, error).lexically_normal();
    m_waiting += Line("left").add_number("file", file).add_path("from", error ? path : whole).text();
}

void Journal::finish() { m_waiting += kEnd; }

std::error_code Journal::save() {
    if (!m_exists)
        return {};
    const std::error_code error = m_file.append(m_waiting);
    if (!error)
        m_waiting.clear();
    return error;
}

std::error_code Journal::sync() {
    if (m_exists) {
        const std::error_code error = save();
        return error ? error : m_file.sync();
    }

    const fs::path path = path_of(m_id);
    platform::Place place;
    std::error_code error = platform::create_private_folder(path.parent_path());
    if (!error)
        error = platform::LockedFile::create(path, m_file);
    if (error)
        return error;
    m_exists = true;
    error = save();
    if (!error)
        error = m_file.sync();
    // The disk has to know the name of the file too
    if (!error)
        error = platform::Place::open(path, place);
    if (!error)
        error = platform::sync_folder(place);
    if (error) {
        // Without its first lines it is worth nothing
        m_file = {};
        m_exists = false;
        if (!platform::Place::open(path, place))
            platform::discard(place);
    }
    return error;
}

std::vector<std::string> journal_ids() {
    std::vector<std::string> ids;
    std::error_code error;
    for (fs::directory_iterator file(journal_folder(), error); !error && file != fs::directory_iterator();
         file.increment(error)) {
        const std::string id = path_to_utf8(file->path().stem());
        if (file->path().extension() == ".txt" && is_id(id))
            ids.push_back(id);
    }
    return ids;
}

std::error_code read_journal(const std::string& id, OperationRecord& record) {
    std::ifstream file(path_of(id), std::ios::binary);
    if (!is_id(id) || !file)
        return std::make_error_code(std::errc::no_such_file_or_directory);
    record = {};
    record.id = id;
    std::string text;
    Line line("");
    if (!std::getline(file, text) || !Line::read(text, line) || !read_header(line, record))
        return std::make_error_code(std::errc::not_supported);
    while (std::getline(file, text)) {
        if (Line::read(text, line))
            read_line(line, record);
    }
    return file.bad() ? std::make_error_code(std::errc::io_error) : std::error_code();
}

bool is_finished(const std::string& id) {
    std::ifstream file(path_of(id), std::ios::binary);
    std::string last(kEnd.size(), '\0');
    return file.seekg(-static_cast<std::streamoff>(last.size()), std::ios::end) &&
           file.read(last.data(), static_cast<std::streamsize>(last.size())) && last == kEnd;
}

bool is_running(const std::string& id) { return platform::LockedFile::in_use(path_of(id)); }

} // namespace actions
