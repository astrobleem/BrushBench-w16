#ifndef BB_TEXTEDIT_H
#define BB_TEXTEDIT_H
#define WINVER 0x0300
#include <windows.h>
#include "canvas.h"
#define BB_TEXT_LINES 4
#define BB_TEXT_CHARS 48
#define BB_TEXT_FACES 10
#define BB_TEXT_BOLD 1
#define BB_TEXT_ITALIC 2
typedef struct {
    HGLOBAL bits;
    unsigned w,h,stride;
} BBGlyphs;
typedef struct {
    char line[BB_TEXT_LINES][BB_TEXT_CHARS+1];
    BBGlyphs mask[BB_TEXT_LINES];
    int x,y,active,row,height,face,underline,doubleSize,style;
} BBText;
#define bb_text_step(t) ((t)->doubleSize?2:1)
#define bb_text_ink(bits,x) (!((bits)[(x)>>3]&(0x80U>>((x)&7))))
void bb_font_list(HWND,HINSTANCE);
int bb_font_count(void);
int bb_font_double(HWND,int);
int bb_font_styles(HWND,int);
LPCSTR bb_font_name(int);
void bb_fonts_close(void);
HFONT bb_font_get(int);
void bb_font_release(int,HFONT);
void bb_text_free(BBText *);
int bb_text_layout(HWND,BBText *,unsigned,unsigned);
int bb_text_paste(BBText *,Image *,unsigned);
#endif
