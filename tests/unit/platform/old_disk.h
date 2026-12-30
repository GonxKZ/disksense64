#ifndef TESTS_UNIT_PLATFORM_OLD_DISK_H
#define TESTS_UNIT_PLATFORM_OLD_DISK_H

#include <cerrno>
#include <cstddef>
#include <vector>

#include <linux/filter.h>
#include <linux/seccomp.h>
#include <sys/prctl.h>
#include <sys/syscall.h>

namespace test_support {

// Puts a program of the kernel before each call to the system, until the process ends. There is no way back.
inline bool filterCalls(std::vector<sock_filter> filter) {
    const sock_fprog program{static_cast<unsigned short>(filter.size()), filter.data()};
    return prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) == 0 && prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &program) == 0;
}

// From now on, and until the process ends, every disk answers like the ones that can neither move without replacing nor
// exchange two files in one step: NFS, NTFS and some others. Only for child processes: there is no way back.
inline bool pretendOldDisk() {
    return filterCalls({
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(seccomp_data, nr)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, __NR_renameat2, 0, 3),
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(seccomp_data, args) + 4 * sizeof(__u64)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, 0, 1, 0),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO | EINVAL),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
    });
}

} // namespace test_support

#endif // TESTS_UNIT_PLATFORM_OLD_DISK_H
