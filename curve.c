#include "curve.h"
#include "shapes.h"

/* 64 subdivisions in integer cubic Bézier space. Maximum numerator is
 * 640*64^3 on this canvas, so all coordinates fit signed 32-bit math. */
int bb_curve_path(const BBVertex *v,void *arg,BBPlot fn)
{
    BBVertex last=v[0],p;
    long t;
    if(!fn||!fn(arg,last.x,last.y))return 0;
    for(t=1;t<=64;t++){
        long u=64-t,a=u*u*u,b=3*u*u*t,c=3*u*t*t,d=t*t*t;
        p.x=(int)((a*v[0].x+b*v[1].x+c*v[2].x+d*v[3].x+131072L)>>18);
        p.y=(int)((a*v[0].y+b*v[1].y+c*v[2].y+d*v[3].y+131072L)>>18);
        if(!bb_edge(last,p,1,arg,fn))return 0;
        last=p;
    }
    return 1;
}
typedef struct { Image *im;int width;unsigned ink;const U8 *tile; } Pen;
static int draw_point(void *opaque,int x,int y)
{
    Pen *p=(Pen*)opaque;
    return bb_stamp_pattern(p->im,BB_TIP_SQUARE,p->width,x,y,p->ink,p->tile);
}
int bb_draw_curve_pattern(Image *im,const BBVertex *v,int width,unsigned ink,const U8 *tile)
{
    unsigned i;
    Pen p;
    if(width<1||width>BB_MAX_WIDTH||ink>=im->n)return 0;
    for(i=0;tile&&i<BB_TILE_SIZE;i++)if(tile[i]>=im->n)return 0;
    for(i=0;i<4;i++)
        if(v[i].x<0||v[i].x>=(int)im->w||v[i].y<0||v[i].y>=(int)im->h)return 0;
    p.im=im;p.width=width;p.ink=ink;p.tile=tile;
    return bb_curve_path(v,&p,draw_point);
}

int bb_draw_curve(Image *im,const BBVertex *v,int width,unsigned ink)
{
    return bb_draw_curve_pattern(im,v,width,ink,0);
}
