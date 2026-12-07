/* Dash en Windows (Dash 3.0, fase E6): lo que pone runtime/anfitrion/win32.c (aparte: windows.h choca con los
   tipos del Amiga). Lo incluye posix.h en Windows; el resto de plat.c y dos.c va sobre la ucrt. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <io.h>

int dash_posix_map(unsigned long at, unsigned long bytes);
long dash_plat_read(void *buf, long len);
long long dash_win_free_bytes(const char *path);
