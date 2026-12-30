#ifndef TESTS_UNIT_PLATFORM_CUT_PROCESS_H
#define TESTS_UNIT_PLATFORM_CUT_PROCESS_H

#include "tests/unit/platform/old_disk.h"

#include <cerrno>
#include <csignal>
#include <functional>
#include <stdexcept>

#include <fcntl.h>
#include <sys/ptrace.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

namespace test_support {

// From now on, the process stops before each call to the system that would change what there is in the disk, so that
// whoever follows it with ptrace can decide. A move that an old disk refuses does not count.
inline bool stopBeforeChanges() {
    std::vector<sock_filter> filter{
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(seccomp_data, nr)),
    };
    for (const unsigned call : {
             SYS_write,   SYS_ftruncate, SYS_fchmod,   SYS_fchown,    SYS_fsetxattr, SYS_fremovexattr, SYS_utimensat,
             SYS_mkdirat, SYS_renameat2, SYS_linkat,   SYS_symlinkat, SYS_unlinkat,
#ifdef SYS_rename // the newer architectures only have the ones above
             SYS_mkdir,   SYS_rename,    SYS_renameat, SYS_link,      SYS_symlink,   SYS_unlink,       SYS_rmdir,
#endif
         }) {
        filter.push_back(BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, call, 0, 1));
        filter.push_back(BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_TRACE));
    }
    // Opening a file changes something if it can create it
    filter.insert(filter.end(),
                  {
                      BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_openat, 0, 3),
                      BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(seccomp_data, args) + 2 * sizeof(__u64)),
                      BPF_JUMP(BPF_JMP | BPF_JSET | BPF_K, O_CREAT, 0, 1),
                      BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_TRACE),
                      BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
                  });
    return filterCalls(std::move(filter));
}

// Runs `work` in another process and stops it just before each of those calls, from the number `point` on. Then it runs
// `meanwhile`, and if that returns true, the work goes on; if not, it is killed there, and nothing of that process runs
// afterwards, not even destructors. Returns false if the work ended before that call.
inline bool stopAt(int point, const std::function<void()>& work, const std::function<bool()>& meanwhile) {
    const pid_t child = fork();
    if (child < 0)
        throw std::runtime_error("fork failed");
    if (child == 0) {
        ptrace(PTRACE_TRACEME, 0, nullptr, nullptr);
        raise(SIGSTOP);
        if (!stopBeforeChanges())
            _exit(1);
        work();
        _exit(0);
    }

    const auto wait = [child] {
        int status = 0;
        while (waitpid(child, &status, 0) < 0) {
            if (errno != EINTR)
                throw std::runtime_error("waitpid failed");
        }
        return status;
    };
    int calls = 0;
    int status = wait();
    ptrace(PTRACE_SETOPTIONS, child, nullptr, PTRACE_O_TRACESECCOMP | PTRACE_O_EXITKILL);
    while (WIFSTOPPED(status)) {
        const int stop = WSTOPSIG(status);
        const bool before_change = status >> 8 == (SIGTRAP | (PTRACE_EVENT_SECCOMP << 8));
        if (before_change && ++calls >= point && !meanwhile()) {
            kill(child, SIGKILL);
            wait();
            return true;
        }
        // A signal that comes from the work itself goes on to it
        ptrace(PTRACE_CONT, child, nullptr, before_change || stop == SIGSTOP ? 0 : stop);
        status = wait();
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        throw std::runtime_error("the work that had to be stopped failed by itself");
    return calls >= point;
}

inline bool cutAt(int point, const std::function<void()>& work) {
    return stopAt(point, work, [] { return false; });
}

} // namespace test_support

#endif // TESTS_UNIT_PLATFORM_CUT_PROCESS_H
