#ifndef TESTS_UNIT_PLATFORM_CUT_PROCESS_H
#define TESTS_UNIT_PLATFORM_CUT_PROCESS_H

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

// Whether a call to the system changes what there is in the disk
inline bool changesFiles(const __ptrace_syscall_info& call) {
    switch (call.entry.nr) {
    case SYS_openat:
        return (call.entry.args[2] & O_CREAT) != 0;
    case SYS_write:
    case SYS_ftruncate:
    case SYS_fchmod:
    case SYS_fchown:
    case SYS_fsetxattr:
    case SYS_fremovexattr:
    case SYS_utimensat:
    case SYS_mkdirat:
    case SYS_renameat2:
    case SYS_linkat:
    case SYS_symlinkat:
    case SYS_unlinkat:
#ifdef SYS_rename // the newer architectures only have the ones above
    case SYS_mkdir:
    case SYS_rename:
    case SYS_renameat:
    case SYS_link:
    case SYS_symlink:
    case SYS_unlink:
    case SYS_rmdir:
#endif
        return true;
    default:
        return false;
    }
}

// Runs `work` in another process and kills it just before the call number `cut` that would change something in the
// disk. Nothing of that process runs afterwards, not even destructors. Returns false if the work ended before that.
inline bool cutAt(int cut, const std::function<void()>& work) {
    const pid_t child = fork();
    if (child < 0)
        throw std::runtime_error("fork failed");
    if (child == 0) {
        ptrace(PTRACE_TRACEME, 0, nullptr, nullptr);
        raise(SIGSTOP);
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
    constexpr int kCallStop = SIGTRAP | 0x80;
    int calls = 0;
    int status = wait();
    ptrace(PTRACE_SETOPTIONS, child, nullptr, PTRACE_O_TRACESYSGOOD | PTRACE_O_EXITKILL);
    while (WIFSTOPPED(status)) {
        const int stop = WSTOPSIG(status);
        __ptrace_syscall_info info{};
        if (stop == kCallStop && ptrace(PTRACE_GET_SYSCALL_INFO, child, sizeof(info), &info) > 0 &&
            info.op == PTRACE_SYSCALL_INFO_ENTRY && changesFiles(info) && ++calls == cut) {
            kill(child, SIGKILL);
            wait();
            return true;
        }
        // A signal that comes from the work itself goes on to it
        ptrace(PTRACE_SYSCALL, child, nullptr, stop == kCallStop || stop == SIGSTOP ? 0 : stop);
        status = wait();
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        throw std::runtime_error("the work that had to be cut failed by itself");
    return false;
}

} // namespace test_support

#endif // TESTS_UNIT_PLATFORM_CUT_PROCESS_H
