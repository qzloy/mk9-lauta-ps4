/**
 * @file        rex/platform/ps4_signal_abi.h
 * @brief       The PS4 kernel's (FreeBSD's) signal numbers and flags, in place of the Linux values in OpenOrbis' musl
 *              headers (mk9-lauta, 2026-12-17)
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 *
 * OpenOrbis' headers declare FreeBSD's struct sigaction, siginfo_t and a 16-byte sigset_t, but keep musl's Linux
 * constants. sigaction, pthread_sigmask, pthread_kill, raise and sigaltstack resolve to libkernel, which reads
 * FreeBSD's. With the Linux values, SIGUSR1 (10) is FreeBSD's SIGBUS, SIGUSR2 (12) is SIGSYS (which ends the app
 * with CE-34878-0 and no crash log), SIGBUS (7) is SIGEMT, SA_SIGINFO (4) is SA_RESETHAND, and SIG_BLOCK (0) is
 * nothing. SMW's crash logger (port/ps4_crashlog.cpp) uses the FreeBSD values directly.
 *
 * Force-included into every C and C++ file of the PS4 build (tools/ps4/cmake/ps4-mk9.cmake), after <signal.h>, so
 * that a later #include <signal.h> is a no-op and cannot bring the Linux values back.
 */
#pragma once

#if defined(__PS4__) || defined(__ORBIS__)

#include <signal.h>

// Signal numbers that differ (FreeBSD sys/signal.h). 1-6, 8, 9, 11 and 13-15 are the same.
#undef SIGBUS
#define SIGBUS 10
#undef SIGSYS
#define SIGSYS 12
#undef SIGURG
#define SIGURG 16
#undef SIGSTOP
#define SIGSTOP 17
#undef SIGTSTP
#define SIGTSTP 18
#undef SIGCONT
#define SIGCONT 19
#undef SIGCHLD
#define SIGCHLD 20
#undef SIGTTIN
#define SIGTTIN 21
#undef SIGTTOU
#define SIGTTOU 22
#undef SIGIO
#define SIGIO 23
#undef SIGPOLL
#define SIGPOLL SIGIO
#undef SIGXCPU
#define SIGXCPU 24
#undef SIGXFSZ
#define SIGXFSZ 25
#undef SIGVTALRM
#define SIGVTALRM 26
#undef SIGPROF
#define SIGPROF 27
#undef SIGWINCH
#define SIGWINCH 28
#undef SIGUSR1
#define SIGUSR1 30
#undef SIGUSR2
#define SIGUSR2 31
#undef SIGPWR
#undef SIGSTKFLT
#undef SIGUNUSED

// sigaction flags.
#undef SA_ONSTACK
#define SA_ONSTACK 0x0001
#undef SA_RESTART
#define SA_RESTART 0x0002
#undef SA_RESETHAND
#define SA_RESETHAND 0x0004
#undef SA_NOCLDSTOP
#define SA_NOCLDSTOP 0x0008
#undef SA_NODEFER
#define SA_NODEFER 0x0010
#undef SA_NOCLDWAIT
#define SA_NOCLDWAIT 0x0020
#undef SA_SIGINFO
#define SA_SIGINFO 0x0040
#undef SA_RESTORER

// pthread_sigmask / sigprocmask.
#undef SIG_BLOCK
#define SIG_BLOCK 1
#undef SIG_UNBLOCK
#define SIG_UNBLOCK 2
#undef SIG_SETMASK
#define SIG_SETMASK 3

// sigaltstack.
#undef SS_ONSTACK
#define SS_ONSTACK 0x0001
#undef SS_DISABLE
#define SS_DISABLE 0x0004

#endif
