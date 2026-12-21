#ifndef BB_IMAGE_UNITS_H
#define BB_IMAGE_UNITS_H
#include "canvas.h"

enum { BB_UNIT_IN, BB_UNIT_CM, BB_UNIT_PEL };
#define BB_UNIT_BAD 0xffffffffUL
#define BB_UNIT_SHIFT_LIMIT 65535U

int bb_unit_dpi(int);
U32 bb_unit_parse(const char *,unsigned);
unsigned bb_unit_convert(U32,unsigned,unsigned,unsigned,int);
#endif

