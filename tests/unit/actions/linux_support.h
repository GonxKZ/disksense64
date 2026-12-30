#ifndef TESTS_UNIT_ACTIONS_LINUX_SUPPORT_H
#define TESTS_UNIT_ACTIONS_LINUX_SUPPORT_H

#include "tests/unit/actions/actions_support.h"

#include <functional>

#include <sys/wait.h>
#include <unistd.h>

namespace test_support {

// A folder in the memory, which is another disk than the one of the temporary files
class OtherDisk {
public:
    OtherDisk() {
        std::string name = "/dev/shm/disksense64-test-XXXXXX";
        REQUIRE(mkdtemp(name.data()) != nullptr);
        m_path = name;
        REQUIRE(identityOf(m_path).device != identityOf(fs::temp_directory_path()).device);
    }
    ~OtherDisk() {
        std::error_code error;
        fs::remove_all(m_path, error);
    }
    OtherDisk(const OtherDisk&) = delete;
    OtherDisk& operator=(const OtherDisk&) = delete;

    const fs::path& path() const { return m_path; }

private:
    fs::path m_path;
};

// Runs it in another process, for what cannot be put back afterwards
inline bool inChild(const std::function<bool()>& check) {
    const pid_t child = fork();
    REQUIRE(child >= 0);
    if (child == 0)
        _exit(check() ? 0 : 1);
    int status = 0;
    REQUIRE(waitpid(child, &status, 0) == child);
    return status == 0;
}

} // namespace test_support

#endif // TESTS_UNIT_ACTIONS_LINUX_SUPPORT_H
