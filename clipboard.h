#ifndef BB_CLIPBOARD_H
#define BB_CLIPBOARD_H
#include "codec.h"
int bb_copy_dib(HWND,Image *);
int bb_paste_dib(HWND,Image *);
int bb_clip_available(void);
#endif
