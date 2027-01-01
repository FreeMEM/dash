/* Los números de las llamadas de Linux que usa DASH_PLAT_LINUX (plat.c y dos.c): el runtime de DashOS probado en el
   PC, en AArch64 con qemu-aarch64 y, desde Dash 3.0 (E12b), en x86-64 tal cual. */
#ifndef DASH_LINUX_NR_H
#define DASH_LINUX_NR_H
#if defined(__x86_64__)
#define LX_READ 0
#define LX_WRITE 1
#define LX_CLOSE 3
#define LX_FSTAT 5
#define LX_MMAP 9
#define LX_MUNMAP 11
#define LX_PREAD 17
#define LX_PWRITE 18
#define LX_NANOSLEEP 35
#define LX_FTRUNCATE 77
#define LX_GETCWD 79
#define LX_SETXATTR 188
#define LX_GETXATTR 191
#define LX_REMOVEXATTR 197
#define LX_GETDENTS64 217
#define LX_CLOCK_GETTIME 228
#define LX_SYSINFO 99
#define LX_EXIT_GROUP 231
#define LX_OPENAT 257
#define LX_MKDIRAT 258
#define LX_NEWFSTATAT 262
#define LX_UNLINKAT 263
#define LX_FCHMODAT 268
#define LX_UTIMENSAT 280
#define LX_RENAMEAT2 316
#define LX_MEMFD_CREATE 319
#define LX_O_DIRECTORY 0200000
#else
#define LX_READ 63
#define LX_WRITE 64
#define LX_CLOSE 57
#define LX_FSTAT 80
#define LX_MMAP 222
#define LX_MUNMAP 215
#define LX_PREAD 67
#define LX_PWRITE 68
#define LX_NANOSLEEP 101
#define LX_FTRUNCATE 46
#define LX_GETCWD 17
#define LX_SETXATTR 5
#define LX_GETXATTR 8
#define LX_REMOVEXATTR 14
#define LX_GETDENTS64 61
#define LX_CLOCK_GETTIME 113
#define LX_SYSINFO 179
#define LX_EXIT_GROUP 94
#define LX_OPENAT 56
#define LX_MKDIRAT 34
#define LX_NEWFSTATAT 79
#define LX_UNLINKAT 35
#define LX_FCHMODAT 53
#define LX_UTIMENSAT 88
#define LX_RENAMEAT2 276
#define LX_MEMFD_CREATE 279
#define LX_O_DIRECTORY 040000
#endif
#endif
