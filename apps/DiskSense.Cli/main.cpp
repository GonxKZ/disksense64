#include <cstdio>
#include <iostream>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

#include "platform/util/paths.h"
#include "program.h"

static bool errorsGoToATerminal() {
#ifdef _WIN32
    return _isatty(_fileno(stderr)) != 0;
#else
    return isatty(STDERR_FILENO) != 0;
#endif
}

int main(int argc, char* argv[]) {
    const auto openIndex = [] { return std::make_unique<LSMIndex>(platform::data_folder().string()); };
    return static_cast<int>(
        cli::run({argv + 1, argv + argc}, {std::cout, std::cerr, errorsGoToATerminal(), openIndex}));
}
