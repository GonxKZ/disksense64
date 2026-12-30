#include "console.h"

#include <stdexcept>

#include "libs/utils/utils.h"

namespace cli {

Console::Console(std::ostream& out, std::ostream& err, bool attended)
    : m_out(out)
    , m_err(err)
    , m_attended(attended) {}

void Console::print(const std::string& line) {
    clearProgress();
    m_out << StringUtils::printable(line) << '\n';
}

void Console::say(const std::string& line) {
    if (quiet)
        return;
    clearProgress();
    (json || m_hasDocument ? m_err : m_out) << StringUtils::printable(line) << '\n';
}

void Console::progress(const std::string& line) {
    if (quiet || !m_attended)
        return;
    clearProgress();
    // The scanner writes its warnings by itself. With the cursor back at the start, they cover this line
    m_err << line << '\r' << std::flush;
    m_progressLength = line.size();
}

void Console::error(const std::string& line) {
    clearProgress();
    m_err << StringUtils::printable(line) << '\n';
}

std::ostream& Console::document() {
    clearProgress();
    m_hasDocument = true;
    return m_out;
}

void Console::checkOutput() {
    clearProgress();
    if (!m_out.flush())
        throw std::runtime_error("The standard output could not be written");
}

void Console::clearProgress() {
    if (m_progressLength > 0)
        m_err << std::string(m_progressLength, ' ') << '\r' << std::flush;
    m_progressLength = 0;
}

} // namespace cli
