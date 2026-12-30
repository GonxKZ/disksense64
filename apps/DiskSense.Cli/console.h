#ifndef APPS_DISKSENSE_CLI_CONSOLE_H
#define APPS_DISKSENSE_CLI_CONSOLE_H

#include <ostream>
#include <string>

namespace cli {

// Where a command writes. This is the only place that knows what --json and --quiet change, and the one that keeps the
// name of a file from giving orders to the terminal.
class Console {
public:
    // "attended" is whether a person is looking at the error output
    Console(std::ostream& out, std::ostream& err, bool attended);

    bool json = false;
    bool quiet = false;

    // What the command was asked for
    void print(const std::string& line);
    // How it went. If a document has the standard output, this goes to the error output. With --quiet, nowhere
    void say(const std::string& line);
    // How far it has got. Each line takes the place of the previous one, and the last one disappears
    void progress(const std::string& line);
    void error(const std::string& line);

    // The standard output as it is, for a text with several lines or a document that another program is going to read
    std::ostream& document();

    // Fails if something of the standard output could not be written, as when it is a file and the disk is full
    void checkOutput();

private:
    void clearProgress();

    std::ostream& m_out;
    std::ostream& m_err;
    bool m_attended;
    bool m_hasDocument = false;
    size_t m_progressLength = 0;
};

} // namespace cli

#endif // APPS_DISKSENSE_CLI_CONSOLE_H
