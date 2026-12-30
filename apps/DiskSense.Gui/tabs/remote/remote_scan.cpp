#include "tabs/remote/remote_scan.h"

#include "services/run_program.h"

// The other computer gives the order to its shell, and between these quotes it reads everything as it is
static QString quoted(QString text) { return "'" + text.replace("'", R"('\'')") + "'"; }

RemoteFolder readRemoteFolder(const QString& host, const QString& folder, TaskControl& control) {
    // If it does not begin with a slash or a dot, find may take the name of the folder for an order, such as -delete
    const QString path = folder.startsWith('/') ? folder : "./" + folder;
    // Only the sizes: a name could have a line break and look like another file
    const QString order = "find " + quoted(path) + R"( -type f -printf '%s\n')";
    // After --, a name that begins with a hyphen is not an option of ssh
    const ProgramResult result =
        runProgram("ssh", {"-o", "BatchMode=yes", "-o", "ConnectTimeout=10", "--", host, order}, control);

    RemoteFolder found;
    for (const QByteArray& size : result.output.split('\n')) {
        if (!size.isEmpty()) {
            ++found.files;
            found.bytes += size.toULongLong();
        }
    }
    if (result.exitCode != 0)
        found.error = result.error.isEmpty() ? QString("ssh: %1").arg(result.exitCode) : result.error;
    return found;
}
