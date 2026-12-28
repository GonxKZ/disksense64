#include "text.h"

#include <cstdint>

namespace report {

// The bytes of the character that starts here, or 0 if they are not UTF-8 (table 3-7 of the Unicode standard)
static size_t characterLength(std::string_view bytes) {
    const auto inRange = [bytes](size_t position, unsigned char low, unsigned char high) {
        if (position >= bytes.size())
            return false;
        const auto byte = static_cast<unsigned char>(bytes[position]);
        return byte >= low && byte <= high;
    };
    const auto continues = [&](size_t position) { return inRange(position, 0x80, 0xBF); };

    if (inRange(0, 0x00, 0x7F))
        return 1;
    if (inRange(0, 0xC2, 0xDF))
        return continues(1) ? 2 : 0;
    // After some first bytes, the second one would only repeat a shorter character or give one that does not exist
    if ((inRange(0, 0xE0, 0xE0) && inRange(1, 0xA0, 0xBF)) || (inRange(0, 0xED, 0xED) && inRange(1, 0x80, 0x9F)) ||
        ((inRange(0, 0xE1, 0xEC) || inRange(0, 0xEE, 0xEF)) && continues(1)))
        return continues(2) ? 3 : 0;
    if ((inRange(0, 0xF0, 0xF0) && inRange(1, 0x90, 0xBF)) || (inRange(0, 0xF1, 0xF3) && continues(1)) ||
        (inRange(0, 0xF4, 0xF4) && inRange(1, 0x80, 0x8F)))
        return continues(2) && continues(3) ? 4 : 0;
    return 0;
}

std::string toUtf8(std::string_view bytes) {
    std::string text;
    text.reserve(bytes.size());
    while (!bytes.empty()) {
        const size_t length = characterLength(bytes);
        text += length > 0 ? bytes.substr(0, length) : "\uFFFD";
        bytes.remove_prefix(length > 0 ? length : 1);
    }
    return text;
}

std::string toBase64(std::string_view bytes) {
    static constexpr std::string_view digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string text;
    text.reserve((bytes.size() + 2) / 3 * 4);
    for (size_t i = 0; i < bytes.size(); i += 3) {
        const auto byte = [&](size_t position) {
            return position < bytes.size() ? static_cast<unsigned char>(bytes[position]) : uint32_t(0);
        };
        const uint32_t three = byte(i) << 16 | byte(i + 1) << 8 | byte(i + 2);
        text += digits[three >> 18];
        text += digits[three >> 12 & 63];
        text += i + 1 < bytes.size() ? digits[three >> 6 & 63] : '=';
        text += i + 2 < bytes.size() ? digits[three & 63] : '=';
    }
    return text;
}

} // namespace report
