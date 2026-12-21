#ifndef BB_SPRAY_H
#define BB_SPRAY_H
#include "canvas.h"

/* Negative on storage/argument failure, otherwise newly painted dots. */
int bb_spray(Image *, int, int, int, unsigned, unsigned short *);
#endif
