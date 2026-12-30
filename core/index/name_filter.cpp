#include "name_filter.h"

#include <algorithm>
#include <filesystem>

// The letter without its accent of each character from U+00C0 to U+017F: the accented letters of the languages that
// use the Latin alphabet. A dot marks those that are a letter of their own, such as Æ, and the signs × and ÷.
static constexpr std::string_view kBaseLetters = "aaaaaa.ceeeeiiii"  // U+00C0
                                                 ".nooooo.ouuuuy.."  // U+00D0
                                                 "aaaaaa.ceeeeiiii"  // U+00E0
                                                 ".nooooo.ouuuuy.y"  // U+00F0
                                                 "aaaaaaccccccccdd"  // U+0100
                                                 "ddeeeeeeeeeegggg"  // U+0110
                                                 "gggghhhhiiiiiiii"  // U+0120
                                                 "ii..jjkk.lllllll"  // U+0130
                                                 "lllnnnnnn...oooo"  // U+0140
                                                 "oo..rrrrrrssssss"  // U+0150
                                                 "ssttttttuuuuuuuu"  // U+0160
                                                 "uuuuwwyyyzzzzzzs"; // U+0170
static_assert(kBaseLetters.size() == 0x180 - 0xC0);

static char32_t smallLetter(char32_t letter) {
    switch (letter) {
    case U'Æ':
    case U'Ð':
    case U'Þ':
        return letter + 0x20;
    case U'Ĳ':
    case U'Ŋ':
    case U'Œ':
        return letter + 1;
    default:
        return letter;
    }
}

std::string foldText(std::string_view text) {
    std::string folded;
    folded.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c >= 'A' && c <= 'Z') {
            folded += static_cast<char>(c - 'A' + 'a');
            continue;
        }

        // Characters from U+0080 to U+07FF take two bytes in UTF-8
        const auto first = static_cast<unsigned char>(c);
        const auto second = static_cast<unsigned char>(i + 1 < text.size() ? text[i + 1] : 0);
        if (first < 0xC3 || first > 0xCD || (second & 0xC0) != 0x80) {
            folded += c;
            continue;
        }
        ++i;
        const char32_t letter = (first & 0x1Fu) << 6 | (second & 0x3Fu);
        if (letter >= 0x300 && letter < 0x370)
            continue; // An accent on its own, after its letter: this is how macOS writes them
        const char base = letter < 0x180 ? kBaseLetters[letter - 0xC0] : '.';
        if (base != '.') {
            folded += base;
        } else {
            const char32_t small = smallLetter(letter);
            folded += static_cast<char>(0xC0 | small >> 6);
            folded += static_cast<char>(0x80 | (small & 0x3F));
        }
    }
    return folded;
}

NameFilter::NameFilter(const std::string& text, const std::vector<std::string>& extensions)
    : m_text(foldText(text)) {
    for (const auto& extension : extensions)
        m_extensions.push_back('.' + foldText(extension));
}

bool NameFilter::accepts(std::string_view path) const {
    const size_t separator = path.rfind(static_cast<char>(std::filesystem::path::preferred_separator));
    const std::string name = foldText(separator == path.npos ? path : path.substr(separator + 1));
    if (name.find(m_text) == name.npos)
        return false;
    // The name of a hidden file starts with a dot: .bashrc does not have an extension
    return m_extensions.empty() || std::any_of(m_extensions.begin(), m_extensions.end(), [&](const auto& extension) {
               return name.size() > extension.size() && name.ends_with(extension);
           });
}
