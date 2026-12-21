#ifndef BB_SHAPES_H
#define BB_SHAPES_H
#include "codec.h"
enum { BB_BOX, BB_BOX_SOLID, BB_OVAL, BB_OVAL_SOLID };
enum { BB_TIP_SQUARE, BB_TIP_ROUND, BB_TIP_H, BB_TIP_V, BB_TIP_UP, BB_TIP_DOWN, BB_TIP_COUNT };
#define BB_MAX_WIDTH 7
int bb_stamp(Image *,int,int,int,int,unsigned);
int bb_stamp_pattern(Image *,int,int,int,int,unsigned,const U8 *);
int bb_shape(Image *, int, int, int, int, int, unsigned);
int bb_shape_width(Image *,int,int,int,int,int,int,unsigned,unsigned);
int bb_shape_width_pattern(Image *,int,int,int,int,int,int,unsigned,unsigned,const U8 *,const U8 *);
int bb_rounded_path(int,int,int,int,void *,int (*)(void *,int,int));
int bb_rounded_box(Image *,int,int,int,int,int,int,unsigned,unsigned);
typedef int (*BBReplaceInk)(void *);
int bb_replace_rect(Image *,int,int,int,int,U32,BBReplaceInk,void *);
#endif
