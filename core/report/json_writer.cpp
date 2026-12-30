#include "json_writer.h"

#include "text.h"

namespace report {

static std::string quoted(std::string_view bytes) {
    static constexpr std::string_view digits = "0123456789abcdef";
    const std::string text = toUtf8(bytes);
    std::string result = "\"";
    result.reserve(text.size() + 2);
    const auto escape = [&](unsigned code) {
        result += "\\u00";
        result += digits[code >> 4];
        result += digits[code & 15];
    };
    for (size_t i = 0; i < text.size(); ++i) {
        const auto byte = static_cast<unsigned char>(text[i]);
        const auto next = static_cast<unsigned char>(i + 1 < text.size() ? text[i + 1] : 0);
        if (byte == '"' || byte == '\\') {
            result += '\\';
            result += text[i];
        } else if (byte == '\n') {
            result += "\\n";
        } else if (byte == '\r') {
            result += "\\r";
        } else if (byte == '\t') {
            result += "\\t";
        } else if (byte < 0x20 || byte == 0x7F) {
            escape(byte);
        } else if (byte == 0xC2 && next < 0xA0) { // U+0080 to U+009F, which JSON allows but some terminals obey
            escape(next);
            ++i;
        } else {
            result += text[i];
        }
    }
    return result + '"';
}

void JsonWriter::key(std::string_view name) {
    separate();
    m_out << quoted(name) << ": ";
    m_afterKey = true;
}

void JsonWriter::value(std::string_view text) { write(quoted(text)); }

void JsonWriter::path(std::string_view name, std::string_view bytes) {
    field(name, bytes);
    if (toUtf8(bytes) != bytes)
        field(std::string(name) + "_base64", toBase64(bytes));
}

void JsonWriter::open(char begin, char end) {
    separate();
    m_out << begin;
    // What is inside an element of a list goes on the line of that element
    const bool inList = !m_levels.empty() && (m_levels.back().oneLine || m_levels.back().end == ']');
    m_levels.push_back({end, inList});
}

void JsonWriter::close() {
    const Level level = m_levels.back();
    m_levels.pop_back();
    if (!level.empty && !level.oneLine)
        m_out << '\n' << std::string(2 * m_levels.size(), ' ');
    m_out << level.end;
    if (m_levels.empty())
        m_out << '\n';
}

// Writes the comma and the space that go before the next piece
void JsonWriter::separate() {
    if (m_afterKey) {
        m_afterKey = false;
        return;
    }
    if (m_levels.empty())
        return;
    Level& level = m_levels.back();
    if (!level.empty)
        m_out << (level.oneLine ? ", " : ",");
    if (!level.oneLine)
        m_out << '\n' << std::string(2 * m_levels.size(), ' ');
    level.empty = false;
}

void JsonWriter::write(std::string_view token) {
    separate();
    m_out << token;
    if (m_levels.empty())
        m_out << '\n';
}

} // namespace report
