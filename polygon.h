#ifndef BB_POLYGON_H
#define BB_POLYGON_H
#include "canvas.h"

#define BB_POLY_MAX 64
typedef struct { int x,y; } BBVertex;
typedef int (*BBPlot)(void *, int, int);
int bb_edge(BBVertex, BBVertex, int, void *, BBPlot);
int bb_polygon(Image *, const BBVertex *, unsigned, int, int, unsigned, unsigned);
int bb_polygon_pattern(Image *,const BBVertex *,unsigned,int,int,unsigned,unsigned,const U8 *,const U8 *);
BBVertex bb_snap(BBVertex, BBVertex);
#endif
