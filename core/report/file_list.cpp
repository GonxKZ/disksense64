#include "file_list.h"

#include "text.h"

namespace report {

// CSV cannot escape a control character, and as it is it would give orders to the terminal that shows the list
static std::string withoutControlCharacters(const std::string& text) {
    std::string result;
    result.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        const auto byte = static_cast<unsigned char>(text[i]);
        const auto next = static_cast<unsigned char>(i + 1 < text.size() ? text[i + 1] : 0);
        if (byte == 0xC2 && next < 0xA0) { // U+0080 to U+009F
            result += "\uFFFD";
            ++i;
        } else if ((byte < 0x20 && byte != '\t' && byte != '\n' && byte != '\r') || byte == 0x7F) {
            result += "\uFFFD";
        } else {
            result += text[i];
        }
    }
    return result;
}

static std::string quoted(const std::string& text) {
    std::string result = "\"";
    for (const char c : text) {
        if (c == '"')
            result += '"';
        result += c;
    }
    return result + '"';
}

FileList::FileList(std::ostream& out, Format format)
    : m_out(out) {
    if (format == Format::Json) {
        m_json.emplace(out);
        m_json->beginArray();
    } else {
        m_out << "path,size,path_base64\n";
    }
}

void FileList::add(const FileEntry& file) {
    if (m_json) {
        m_json->beginObject();
        m_json->path("path", file.fullPath);
        m_json->field("size", file.sizeLogical);
        m_json->endObject();
        return;
    }
    const std::string path = withoutControlCharacters(toUtf8(file.fullPath));
    m_out << quoted(path) + ',' + std::to_string(file.sizeLogical) + ',' +
                 (path == file.fullPath ? "" : toBase64(file.fullPath)) + '\n';
}

void FileList::finish() {
    if (m_json)
        m_json->endArray();
}

} // namespace report
