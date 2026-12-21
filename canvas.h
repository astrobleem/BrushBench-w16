#ifndef BB_CANVAS_H
#define BB_CANVAS_H
/* Indexed 8x8 document-phase tile. Older color tiles still repeat 2x2. */
#define BB_TILE_SIZE 64
#define BB_PHASE(x,y) ((((y)&7)<<3)|((x)&7))
#define BB_TILE_ROW(a,b) a,b,a,b,a,b,a,b
#define BB_TILE_2(a,b,c,d) { BB_TILE_ROW(a,b),BB_TILE_ROW(c,d), \
    BB_TILE_ROW(a,b),BB_TILE_ROW(c,d),BB_TILE_ROW(a,b),BB_TILE_ROW(c,d), \
    BB_TILE_ROW(a,b),BB_TILE_ROW(c,d) }

#define BB_W 640
#define BB_H 480
#define BB_NEW_W 96
#define BB_NEW_H 64
#define BB_PAGE_ROWS 4
#define BB_PAGE_SIZE (BB_W*BB_PAGE_ROWS)
#define BB_PAGES ((BB_H+BB_PAGE_ROWS-1)/BB_PAGE_ROWS)
typedef unsigned char U8;
typedef unsigned long U32;
typedef int (*BlockIO)(void *, U32, U8 *, unsigned, int);
typedef struct Image {
    unsigned w,h,n,fileDepth;
    U32 rgb[256];
    U8 row[BB_PAGE_SIZE],written[(BB_PAGES+7)/8];
    int page,modified,error;
    void *handle;
    BlockIO io;
    struct Image *backup;
} Image;

void bb_attach(Image *,void *,BlockIO);
int bb_size(Image *,unsigned,unsigned);
U8 *bb_row(Image *,unsigned,int);
int bb_sync(Image *);
int bb_prepare_undo(Image *,Image *);
int bb_apply_undo(Image *,Image *);
int bb_restore_span(Image *,Image *,unsigned,unsigned,unsigned);
int bb_same(Image *,Image *);
#endif
