#ifndef MODULES_FRONTEND_TEXT_H
#define MODULES_FRONTEND_TEXT_H

#include <cstdint>
#include <string>

#include <QString>

namespace modules::frontend {

// The text on one line, with a question mark in place of what would start another one, give orders to the screen or
// turn around what comes next. Anybody can put such characters in the name of a file to disguise it.
QString printable(const QString& text);
QString printable(const std::string& text);

// Such as "1.2 MB", where each unit is 1024 times the one before
QString sizeText(std::uint64_t bytes);

} // namespace modules::frontend

#endif // MODULES_FRONTEND_TEXT_H
