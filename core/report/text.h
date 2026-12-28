#ifndef CORE_REPORT_TEXT_H
#define CORE_REPORT_TEXT_H

#include <string>
#include <string_view>

namespace report {

// The text as UTF-8, with a U+FFFD in place of each byte that is not. On Linux the name of a file can have any byte
// except the slash and zero, but JSON has to be UTF-8, and whoever reads a CSV expects it.
std::string toUtf8(std::string_view bytes);

std::string toBase64(std::string_view bytes);

} // namespace report

#endif // CORE_REPORT_TEXT_H
