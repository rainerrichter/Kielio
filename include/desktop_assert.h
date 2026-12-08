#pragma once
#include <stdio.h>
#include <stdlib.h>
static inline void kielio_desktop_assert(const char *file, int line) {
    fprintf(stderr,"LVGL assertion: %s:%d\n",file,line);
    abort();
}
