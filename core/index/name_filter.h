#ifndef CORE_INDEX_NAME_FILTER_H
#define CORE_INDEX_NAME_FILTER_H

#include <string>
#include <string_view>
#include <vector>

// The text in small letters and without the accents of the Latin alphabet: "Año" and "ano" are the same. The rest of
// the bytes stay as they are, also those that are not UTF-8.
std::string foldText(std::string_view text);

// Finds the files whose name has a text or one of several extensions. The folders of the path do not count.
class NameFilter {
public:
    // What is empty does not limit anything. The extensions go without the dot.
    NameFilter(const std::string& text, const std::vector<std::string>& extensions);

    bool isEmpty() const { return m_text.empty() && m_extensions.empty(); }
    bool accepts(std::string_view path) const;

private:
    std::string m_text;
    std::vector<std::string> m_extensions;
};

#endif // CORE_INDEX_NAME_FILTER_H
