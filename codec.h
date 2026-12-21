#ifndef BB_CODEC_H
#define BB_CODEC_H
#include "canvas.h"

enum { BB_OK, BB_BAD, BB_UNSUPPORTED, BB_IO, BB_COLORS };
enum { BB_BMP, BB_PCX, BB_TGA, BB_MSP };
typedef int (*ReadAt)(void *, U32, U8 *, unsigned);
typedef int (*WriteBytes)(void *, const U8 *, unsigned);
int bb_load(Image *, int, void *, ReadAt, U32);
typedef struct {
    unsigned depth,colors;
    U8 map[256];
    U32 palette[16];
} BMPPlan;
int bb_plan_bmp(Image *, unsigned, BMPPlan *);
int bb_write_bmp(Image *, const BMPPlan *, void *, WriteBytes);
int bb_save_bmp(Image *, void *, WriteBytes);
int bb_save_pcx(Image *, void *, WriteBytes);
int bb_color(Image *, U32, int);
void bb_blank(Image *,unsigned,unsigned);
void bb_new(Image *);
U32 bb_rgb(int, int, int);
#endif
