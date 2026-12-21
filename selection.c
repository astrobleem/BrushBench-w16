#include "selection.h"
#include <string.h>

static int clip(int i,int max){return i<0?0:i>max?max:i;}
static int valid(const Image *im,const BBBox *b)
{
    return b->left>=0&&b->top>=0&&b->right<=(int)im->w&&b->bottom<=(int)im->h&&
        b->left<b->right&&b->top<b->bottom&&im->n>0&&im->n<=256;
}
int bb_pick_box(const Image *im,BBBox *b,int x1,int y1,int x2,int y2)
{
    int left=x1<x2?x1:x2,top=y1<y2?y1:y2;
    int right=x1>x2?x1:x2,bottom=y1>y2?y1:y2;
    b->left=clip(left,im->w);b->top=clip(top,im->h);
    b->right=clip(right,im->w);b->bottom=clip(bottom,im->h);
    return valid(im,b);
}
int bb_lasso_add(BBLasso *l,int x,int y)
{
    BBVertex *b;
    if(x<0||x>=BB_W||y<0||y>=BB_H||l->n>BB_LASSO_MAX)return 0;
    if(l->n){
        b=l->v+l->n-1;
        if(x==b->x&&y==b->y)return 1;
        if(l->n>1){
            BBVertex *a=b-1;
            /* Do not turn round-trips into straight, forward motion. */
            if((b->x-a->x)*(long)(y-b->y)==(b->y-a->y)*(long)(x-b->x)&&
               (x-b->x)*(long)(b->x-a->x)+(y-b->y)*(long)(b->y-a->y)>=0){
                b->x=x;b->y=y;return 1;
            }
        }
    }
    if(l->n==BB_LASSO_MAX)return 0;
    l->v[l->n].x=x;l->v[l->n++].y=y;
    return 1;
}
int bb_lasso_valid(const BBLasso *l)
{
    unsigned i;
    BBVertex a,b;
    if(l->n<3||l->n>BB_LASSO_MAX)return 0;
    a=l->v[0];b=l->v[1];
    for(i=2;i<l->n;i++)
        if((b.x-a.x)*(long)(l->v[i].y-a.y)!=(b.y-a.y)*(long)(l->v[i].x-a.x))return 1;
    return 0;
}
static void mask_span(U8 *bits,int x,int z,int width)
{
    if(x<0)x=0;if(z>=width)z=width-1;
    for(;x<=z;x++)bits[x>>3]|=(U8)(1U<<(x&7));
}
/* One even-odd scan row; include the traced boundary as well. The
 * caller's masks total 80 bytes per row at 640 pixels, never a frame. */
void bb_lasso_row(const BBLasso *l,int y,int left,int width,U8 *bits)
{
    static int hit[BB_LASSO_MAX];
    int x,j,k=0;
    unsigned i;
    BBVertex a,b,top;
    memset(bits,0,BB_MASK_BYTES);
    if(l->n<3||l->n>BB_LASSO_MAX||width<1||width>BB_W)return;
    a=l->v[l->n-1];
    for(i=0;i<l->n;i++){
        top=a;b=l->v[i];a=b;
        if(top.y>b.y){b=top;top=a;}
        if(y<top.y||y>b.y)continue;
        if(top.y==b.y){
            int lo=top.x<b.x?top.x:b.x,hi=top.x>b.x?top.x:b.x;
            mask_span(bits,lo-left,hi-left,width);continue;
        }
        x=16*top.x+(int)((long)(y-top.y)*(b.x-top.x)*16L/(b.y-top.y));
        {
            int e=((x+8)>>4)-left;
            mask_span(bits,e,e,width);
        }
        if(y==b.y)continue;
        for(j=k;j&&hit[j-1]>x;j--)hit[j]=hit[j-1];
        hit[j]=x;++k;
    }
    for(j=0;j+1<k;j+=2)
        mask_span(bits,((hit[j]+15)>>4)-left,(hit[j+1]>>4)-left,width);
}
int bb_capture(Image *im,const BBBox *b,Image *copy)
{
    int y,x,w=b->right-b->left,h=b->bottom-b->top;
    if(im==copy||!valid(im,b)||!bb_size(copy,w,h))return BB_BAD;
    copy->n=im->n;
    memcpy(copy->rgb,im->rgb,im->n*sizeof im->rgb[0]);
    for(y=0;y<h;y++){
        U8 *src=bb_row(im,y+b->top,0),*dst=bb_row(copy,y,1);
        if(!src||!dst)return BB_IO;
        for(x=0;x<w;x++)if(src[x+b->left]>=im->n)return BB_BAD;
        memcpy(dst,src+b->left,w);
    }
    return bb_sync(copy)?BB_OK:BB_IO;
}
int bb_clear(Image *im,const BBBox *b,unsigned ink)
{
    int y;
    if(!valid(im,b)||ink>=im->n)return BB_BAD;
    for(y=b->top;y<b->bottom;y++){
        U8 *row=bb_row(im,y,1);
        if(!row)return BB_IO;
        memset(row+b->left,ink,b->right-b->left);
    }
    return BB_OK;
}
int bb_capture_mask(Image *im,const BBBox *b,Image *copy,const BBLasso *l,U32 back)
{
    int y,x,c,r=bb_capture(im,b,copy);
    U8 bits[BB_MASK_BYTES];
    if(!l||r!=BB_OK)return r;
    c=bb_color(copy,back,0);if(c<0)return BB_UNSUPPORTED;
    for(y=0;y<(int)copy->h;y++){
        U8 *row=bb_row(copy,y,1);if(!row)return BB_IO;
        bb_lasso_row(l,b->top+y,b->left,copy->w,bits);
        for(x=0;x<(int)copy->w;x++)if(!bb_mask_bit(bits,x))row[x]=(U8)c;
    }
    return bb_sync(copy)?BB_OK:BB_IO;
}
int bb_clear_mask(Image *im,const BBBox *b,unsigned ink,const BBLasso *l)
{
    int x,y,w=b->right-b->left;
    U8 bits[BB_MASK_BYTES];
    if(!l)return bb_clear(im,b,ink);
    if(!valid(im,b)||ink>=im->n)return BB_BAD;
    for(y=b->top;y<b->bottom;y++){
        U8 *row=bb_row(im,y,1);if(!row)return BB_IO;
        bb_lasso_row(l,y,b->left,w,bits);
        for(x=0;x<w;x++)if(bb_mask_bit(bits,x))row[x+b->left]=(U8)ink;
    }
    return BB_OK;
}
U32 bb_pick_color(U32 rgb,int flags)
{
    return rgb^((flags&BB_INVERSE)?0xffffffUL:0);
}
int bb_pick_coord(int index,int extent,int original,int flip)
{
    int p=extent==original?index:(int)((U32)index*original/extent);
    return flip?original-1-p:p;
}
int bb_pick_skew(int row,int height,int skew)
{
    int shift;
    if(height<2||!skew)return 0;
    shift=(int)((U32)row*(skew<0?-(long)skew:(long)skew)/(height-1));
    return skew<0?-shift:shift;
}
static int clipped_row(int x,int width,int rightEdge,int *left,int *right)
{
    if(x<=-width||x>=rightEdge)return 0;
    *left=x<0?-x:0;
    *right=x+width>rightEdge?rightEdge-x:width;
    return 1;
}
int bb_place_mask(Image *im,Image *copy,int x,int y,int width,int height,int skew,
                  int transparent,U32 key,int flags,const BBLasso *l,const BBBox *b)
{
    U8 map[256],known[32],mask[BB_MASK_BYTES],*src,*dst;
    int u,v,left,top,right,bottom,old,j,flipx,flipy,origin;
    if(im==copy||!im->n||im->n>256||!copy->n||copy->n>256||
       (l&&(!b||copy->w!=b->right-b->left||copy->h!=b->bottom-b->top))||
       !copy->w||copy->w>BB_W||!copy->h||copy->h>BB_H||
       width<1||width>BB_W||height<1||height>BB_H||skew < -BB_W||skew>BB_W)return BB_BAD;
    if(x<=-width-BB_W||x>=(int)im->w+BB_W||y<=-height||y>=(int)im->h)return BB_OK;
    top=y<0?-y:0;bottom=height;
    if(bottom+y>(int)im->h)bottom=(int)im->h-y;
    flipx=(flags&BB_FLIP_H)!=0;flipy=(flags&BB_FLIP_V)!=0;
    memset(known,0,sizeof known);
    old=im->n;
    /* Resolve every required color before the first edit, including when
     * the destination palette is full. The user's undo covers IO failures. */
    for(v=top;v<bottom;v++){
        int row=bb_pick_coord(v,height,copy->h,flipy);
        origin=x+bb_pick_skew(v,height,skew);
        if(!clipped_row(origin,width,im->w,&left,&right))continue;
        if(l)bb_lasso_row(l,b->top+row,b->left,copy->w,mask);
        src=bb_row(copy,row,0);
        if(!src){im->n=old;return BB_IO;}
        for(u=left;u<right;u++){
            int q=bb_pick_coord(u,width,copy->w,flipx);
            unsigned idx=src[q];
            U8 bit=(U8)(1U<<(idx&7));
            U32 color;
            if(l&&!bb_mask_bit(mask,q))continue;
            if(idx>=copy->n){im->n=old;return BB_BAD;}
            if(known[idx>>3]&bit)continue;
            color=bb_pick_color(copy->rgb[idx],flags);
            if(transparent&&color==key)continue;
            j=bb_color(im,color,0);
            if(j<0){im->n=old;return BB_UNSUPPORTED;}
            known[idx>>3]|=bit;map[idx]=(U8)j;
        }
    }
    for(v=top;v<bottom;v++){
        int row=bb_pick_coord(v,height,copy->h,flipy);
        origin=x+bb_pick_skew(v,height,skew);
        if(!clipped_row(origin,width,im->w,&left,&right))continue;
        if(l)bb_lasso_row(l,b->top+row,b->left,copy->w,mask);
        src=bb_row(copy,row,0);dst=bb_row(im,v+y,1);
        if(!src||!dst)return BB_IO;
        for(u=left;u<right;u++){
            int q=bb_pick_coord(u,width,copy->w,flipx);
            unsigned idx=src[q];
            if(l&&!bb_mask_bit(mask,q))continue;
            if(!transparent||bb_pick_color(copy->rgb[idx],flags)!=key)dst[u+origin]=map[idx];
        }
    }
    return BB_OK;
}

int bb_place_sheared(Image *im,Image *copy,int x,int y,int width,int height,int skew,
                     int transparent,U32 key,int flags)
{
    return bb_place_mask(im,copy,x,y,width,height,skew,transparent,key,flags,0,0);
}

int bb_place_scaled(Image *im,Image *copy,int x,int y,int width,int height,
                    int transparent,U32 key,int flags)
{
    return bb_place_sheared(im,copy,x,y,width,height,0,transparent,key,flags);
}

int bb_place_transform(Image *im,Image *copy,int x,int y,int transparent,U32 key,int flags)
{
    return bb_place_scaled(im,copy,x,y,copy->w,copy->h,transparent,key,flags);
}
int bb_place(Image *im,Image *copy,int x,int y,int transparent,U32 key)
{
    return bb_place_transform(im,copy,x,y,transparent,key,0);
}
