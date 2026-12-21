#ifndef BB_CURVE_H
#define BB_CURVE_H
#include "polygon.h"

int bb_curve_path(const BBVertex *, void *, BBPlot);
int bb_draw_curve(Image *, const BBVertex *, int, unsigned);
int bb_draw_curve_pattern(Image *,const BBVertex *,int,unsigned,const U8 *);
#endif
