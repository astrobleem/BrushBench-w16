#ifndef BB_MONOCHROME_H
#define BB_MONOCHROME_H
#include "canvas.h"
int bb_mono_light(int slot,int x,int y);
int bb_mono_order(int well);
int bb_mono_patterned(int slot);
U32 bb_mono_rgb(int slot);
void bb_mono_set_rgb(int slot,U32 color);
int bb_mono_file_slot(int slot);
void bb_mono_paste(Image *);
#endif
