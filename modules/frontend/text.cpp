#include "modules/frontend/text.h"

#include <algorithm>

#include <QLocale>

namespace modules::frontend {

static bool isDisguise(QChar character) {
    const char16_t code = character.unicode();
    return character.category() == QChar::Other_Control || code == u'\u2028' || code == u'\u2029'   // Start a line
           || code == u'\uFDD0' || code == u'\uFDD1'                                                // So they do in Qt
           || (code >= u'\u202A' && code <= u'\u202E') || (code >= u'\u2066' && code <= u'\u2069'); // Turn it around
}

QString printable(const QString& text) {
    QString line = text;
    std::replace_if(line.begin(), line.end(), isDisguise, QChar(u'?'));
    return line;
}

QString printable(const std::string& text) { return printable(QString::fromStdString(text)); }

QString sizeText(std::uint64_t bytes) {
    return QLocale().formattedDataSize(static_cast<qint64>(bytes), 1, QLocale::DataSizeTraditionalFormat);
}

} // namespace modules::frontend
