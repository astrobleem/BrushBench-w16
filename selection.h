#ifndef BB_SELECTION_H
#define BB_SELECTION_H
#include "codec.h"
#include "polygon.h"
#define BB_FLIP_H 1
#define BB_FLIP_V 2
#define BB_INVERSE 4
typedef struct {int left,top,right,bottom;} BBBox;
#define BB_LASSO_MAX 144
#define BB_MASK_BYTES ((BB_W+7)/8)
typedef struct {BBVertex v[BB_LASSO_MAX];unsigned n;} BBLasso;
#define bb_mask_bit(bits,x) ((bits)[(x)>>3]&(1U<<((x)&7)))
int bb_lasso_add(BBLasso *,int,int);
int bb_lasso_valid(const BBLasso *);
void bb_lasso_row(const BBLasso *,int,int,int,U8 *);
int bb_capture_mask(Image *,const BBBox *,Image *,const BBLasso *,U32);
int bb_clear_mask(Image *,const BBBox *,unsigned,const BBLasso *);
int bb_place_mask(Image *,Image *,int,int,int,int,int,int,U32,int,const BBLasso *,const BBBox *);
int bb_pick_box(const Image *,BBBox *,int,int,int,int);
int bb_capture(Image *,const BBBox *,Image *);
int bb_clear(Image *,const BBBox *,unsigned);
U32 bb_pick_color(U32,int);
int bb_pick_coord(int,int,int,int);
int bb_pick_skew(int,int,int);
int bb_place_sheared(Image *,Image *,int,int,int,int,int,int,U32,int);
int bb_place_scaled(Image *,Image *,int,int,int,int,int,U32,int);
int bb_place_transform(Image *,Image *,int,int,int,U32,int);
int bb_place(Image *,Image *,int,int,int,U32);
#endif
