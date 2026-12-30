#include <doctest/doctest.h>

#include <algorithm>
#include <cerrno>
#include <unistd.h>

#include "libs/utils/file_handle.h"
#include "tests/support/test_support.h"

static int calls = 0;

// The linker changes pread() for this one. As a network disk can do, it gives three bytes at a time, and a signal
// interrupts one call out of two.
// NOLINTBEGIN(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp): the linker chooses the names
extern "C" ssize_t __real_pread(int file, void* buffer, size_t size, off_t offset);
extern "C" ssize_t __wrap_pread(int file, void* buffer, size_t size, off_t offset) {
    if (++calls % 2 == 1) {
        errno = EINTR;
        return -1;
    }
    return __real_pread(file, buffer, std::min<size_t>(size, 3), offset);
}
// NOLINTEND(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp)

TEST_CASE("a read goes on until it has everything") {
    test_support::TemporaryFolder folder;
    const std::string content = "the last bytes also count";
    test_support::writeFile(folder.path() / "file", content);
    const FileHandle file(FileUtils::open_file((folder.path() / "file").string()));
    REQUIRE(file.isValid());

    std::string bytes(100, '\0');
    std::error_code error;
    bytes.resize(FileUtils::read_at(file.get(), bytes.data(), bytes.size(), 0, error));

    CHECK(bytes == content);
    CHECK_FALSE(error);
    CHECK(calls > 10); // the change of the linker was in use
}
