// Build with the Android NDK. Apply a restrictive filter to one test thread.
// The success criterion is an actual EACCES from getppid on that thread.
#include <errno.h>
#include <jni.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <stddef.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#if defined(__aarch64__)
#define TEST_ARCH AUDIT_ARCH_AARCH64
#elif defined(__x86_64__)
#define TEST_ARCH AUDIT_ARCH_X86_64
#else
#error Build for arm64-v8a or x86_64
#endif

JNIEXPORT jint JNICALL Java_org_example_armcheck_Probe_check(JNIEnv *env, jclass cls, jint mode)
{
    (void)env;
    (void)cls;
    struct sock_filter code[] = {
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, arch)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, TEST_ARCH, 1, 0),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO | EPERM),
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_getppid, 0, 1),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO | EACCES),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
    };
    // Mode 0 checks only the syscall number. Mode 1 also checks the ABI.
    const int start = mode == 0 ? 3 : 0;
    struct sock_fprog program = {sizeof(code) / sizeof(code[0]) - start, code + start};
    if (syscall(SYS_getppid) < 0)
        return -1;
    if (prctl(PR_SET_NO_NEW_PRIVS, 1L, 0L, 0L, 0L))
        return -2;
    if (prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &program, 0L, 0L))
        return -100 - errno;
    if (syscall(SYS_getppid) != -1)
        return -3;
    return errno == EACCES ? 0 : -200 - errno;
}
