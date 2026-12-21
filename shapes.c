#include "shapes.h"

typedef struct {int lo,hi;} Span;
static Span oval_span(int x0,int x1,int y,int y0,int y1)
{
    Span s;
    long rw=(long)x1-x0+1,rh=(long)y1-y0+1,dy=2L*y-y0-y1;
    long ww=rw*rw,hh=rh*rh,allow,dx;
    int mid=(x0+x1)/2;
    s.lo=1;s.hi=0;
    if(y<y0||y>y1)return s;
    allow=4096L-dy*dy*4096L/hh;
    for(s.lo=x0;s.lo<=mid;s.lo++){
        dx=(long)x0+x1-2L*s.lo;
        if(dx*dx*4096L/ww<=allow){
            s.hi=x0+x1-s.lo;return s;
        }
    }
    s.lo=1;return s;
}

static int shape_pattern(Image *im,int shape,int x0,int y0,int x1,int y1,unsigned ink,const U8 *pattern)
{
    int x,y,v,solid,oval;
    Span prev,row,next;
    if(shape<BB_BOX||shape>BB_OVAL_SOLID||
       !(im->w&&im->w<=BB_W&&im->h&&im->h<=BB_H)||
       ink>=im->n||ink>255||x0<0||x1<0||y0<0||y1<0||
       x0>=(int)im->w||x1>=(int)im->w||y0>=(int)im->h||y1>=(int)im->h)return 0;
    if(x0>x1){v=x1;x1=x0;x0=v;}
    if(y0>y1){v=y1;y1=y0;y0=v;}
    solid=shape==BB_BOX_SOLID||shape==BB_OVAL_SOLID;
    oval=shape>=BB_OVAL && x0!=x1 && y0!=y1;
    prev.lo=row.lo=x0;prev.hi=row.hi=x1;
    if(oval){row=oval_span(x0,x1,y0,y0,y1);prev.lo=1;prev.hi=0;}
    for(y=y0;y<=y1;y++){
        U8 *line=bb_row(im,y,1);
        if(!line)return 0;
        if(oval)next=oval_span(x0,x1,y+1,y0,y1);
        else next=row;
        for(x=row.lo;x<=row.hi;x++){
            if(solid||x==row.lo||x==row.hi||y==y0||y==y1||
                x<prev.lo||x>prev.hi||x<next.lo||x>next.hi)
                line[x]=pattern?pattern[BB_PHASE(x,y)]:(U8)ink;
        }
        prev=row;row=next;
    }
    return 1;
}

int bb_shape(Image *im,int shape,int x0,int y0,int x1,int y1,unsigned ink)
{
    return shape_pattern(im,shape,x0,y0,x1,y1,ink,0);
}

/* Stamp footprint in image pixels, clipped before touching a backing row. */
int bb_stamp_pattern(Image *im,int tip,int size,int x,int y,unsigned ink,const U8 *pattern)
{
    int lo,hi,dx,dy,row,col,mid;
    U8 *line;
    if(tip<0||tip>=BB_TIP_COUNT||size<1||size>BB_MAX_WIDTH||ink>=im->n||ink>255||
       x<0||y<0||x>=(int)im->w||y>=(int)im->h)return 0;
    lo=-(size/2);hi=lo+size-1;mid=lo+hi;
    for(dy=lo;dy<=hi;dy++){
        row=y+dy;
        if(row<0||row>=(int)im->h||(tip==BB_TIP_H&&dy))continue;
        line=bb_row(im,row,1);
        if(!line)return 0;
        for(dx=lo;dx<=hi;dx++){
            col=x+dx;
            if(col<0||col>=(int)im->w)continue;
            if(tip==BB_TIP_ROUND&&
               ((2*dx-mid)*(2*dx-mid)+(2*dy-mid)*(2*dy-mid)>size*size))continue;
            if((tip==BB_TIP_V&&dx)||(tip==BB_TIP_UP&&dx+dy!=mid)||
               (tip==BB_TIP_DOWN&&dx!=dy))continue;
            line[col]=pattern?pattern[BB_PHASE(col,row)]:(U8)ink;
        }
    }
    return 1;
}

int bb_stamp(Image *im,int tip,int size,int x,int y,unsigned ink)
{
    return bb_stamp_pattern(im,tip,size,x,y,ink,0);
}

/* Find before requesting a writable paging row. Preparing an exact palette
 * entry and Undo only on the first matching pixel keeps a miss a no-op.
 * Match the actual color, including duplicate RGB palette entries. */
int bb_replace_rect(Image *im,int left,int top,int right,int bottom,U32 old,BBReplaceInk prepare,void *ctx)
{
    int x,y,ink=-1;
    U8 *line;
    if(!prepare)return -1;
    if(left<0)left=0;if(top<0)top=0;
    if(right>(int)im->w)right=im->w;if(bottom>(int)im->h)bottom=im->h;
    if(left>=right||top>=bottom)return 0;
    for(y=top;y<bottom;y++){
        line=bb_row(im,y,0);if(!line)return -1;
        for(x=left;x<right&&im->rgb[line[x]]!=old;x++);
        if(x>=right)continue;
        if(ink<0){ink=prepare(ctx);if(ink<0||ink>255||ink>=im->n)return -1;}
        line=bb_row(im,y,1);if(!line)return -1;
        for(;x<right;x++)if(im->rgb[line[x]]==old)line[x]=(U8)ink;
    }
    return ink>=0;
}
/* Width-one unfilled shapes retain the original edge raster. Wider edges
 * draw the difference of two shapes by span, once per paged image row. */
int bb_shape_width_pattern(Image *im,int shape,int x0,int y0,int x1,int y1,int width,
                           unsigned ink,unsigned back,const U8 *inkpat,const U8 *backpat)
{
    int solid,oval,y,x,z,lo,hi,outerLo,outerHi;
    int ax,bx,ay,by,ix,jx,iy,jy;
    Span outer,inner;
    U8 *line;
    if(shape<BB_BOX||shape>BB_OVAL_SOLID||width<1||width>BB_MAX_WIDTH||
       ink>=im->n||ink>255||back>=im->n||back>255||
       x0<0||x1<0||y0<0||y1<0||x0>=(int)im->w||x1>=(int)im->w||
       y0>=(int)im->h||y1>=(int)im->h)return 0;
    solid=shape==BB_BOX_SOLID||shape==BB_OVAL_SOLID;
    if(width==1&&!solid)return shape_pattern(im,shape,x0,y0,x1,y1,ink,inkpat);
    if(x0>x1){z=x1;x1=x0;x0=z;}
    if(y0>y1){z=y1;y1=y0;y0=z;}
    oval=shape>=BB_OVAL&&x0!=x1&&y0!=y1;
    lo=-(width/2);hi=lo+width-1;
    ax=x0+lo;bx=x1+hi;ay=y0+lo;by=y1+hi;
    ix=x0+hi+1;jx=x1+lo-1;iy=y0+hi+1;jy=y1+lo-1;
    for(y=ay<0?0:ay;y<=by&&y<(int)im->h;y++){
        if(oval)outer=oval_span(ax,bx,y,ay,by);
        else{outer.lo=ax;outer.hi=bx;}
        if(outer.lo>outer.hi)continue;
        inner.lo=1;inner.hi=0;
        if(ix<=jx&&iy<=jy&&y>=iy&&y<=jy){
            if(oval)inner=oval_span(ix,jx,y,iy,jy);
            else{inner.lo=ix;inner.hi=jx;}
        }
        outerLo=outer.lo<0?0:outer.lo;
        outerHi=outer.hi>=(int)im->w?(int)im->w-1:outer.hi;
        line=bb_row(im,y,1);
        if(!line)return 0;
        for(x=outerLo;x<=outerHi;x++){
            int phase=BB_PHASE(x,y);
            if(x<inner.lo||x>inner.hi)
                line[x]=solid?(backpat?backpat[phase]:(U8)back):(inkpat?inkpat[phase]:(U8)ink);
            else if(solid)line[x]=inkpat?inkpat[phase]:(U8)ink;
        }
    }
    return 1;
}

int bb_shape_width(Image *im,int shape,int x0,int y0,int x1,int y1,int width,
                   unsigned ink,unsigned back)
{
    return bb_shape_width_pattern(im,shape,x0,y0,x1,y1,width,ink,back,0,0);
}
static int min2(int a,int b){return a<b?a:b;}
static int max2(int a,int b){return a>b?a:b;}
static void swap2(int *a,int *b){if(*a>*b){int v=*a;*a=*b;*b=v;}}

/* Small fixed document-space corner arcs, clipped down for narrow
 * boxes. The stock CGA witness rounds about 10 x 5 logical pixels. */
static Span rounded_span(int x0,int x1,int y0,int y1,int y,int rx,int ry)
{
    Span s;
    int edgeDist,d,dx;
    if(y<y0||y>y1){s.lo=1;s.hi=0;return s;}
    rx=min2(rx,(x1-x0)/2);ry=min2(ry,(y1-y0)/2);
    edgeDist=min2(y-y0,y1-y);
    s.lo=x0;s.hi=x1;
    if(rx<1||ry<1||edgeDist>=ry)return s;
    d=ry-edgeDist;
    for(dx=0;dx<rx;dx++){
        int q=rx-dx;
        if((long)q*q*ry*ry+(long)d*d*rx*rx<=(long)rx*rx*ry*ry)break;
    }
    s.lo+=dx;s.hi-=dx;
    return s;
}

int bb_rounded_path(int x0,int y0,int x1,int y1,void *ctx,int (*plot)(void *,int,int))
{
    int rx,ry,y,x,lo,hi;
    Span a,b,c;
    swap2(&x0,&x1);swap2(&y0,&y1);
    rx=min2(10,(x1-x0)/4);ry=min2(5,(y1-y0)/4);
    a=rounded_span(x0,x1,y0,y1,y0-1,rx,ry);
    b=rounded_span(x0,x1,y0,y1,y0,rx,ry);
    for(y=y0;y<=y1;y++){
        c=rounded_span(x0,x1,y0,y1,y+1,rx,ry);
        lo=max2(b.lo+1,max2(a.lo,c.lo));
        hi=min2(b.hi-1,min2(a.hi,c.hi));
        if(a.lo>a.hi||c.lo>c.hi||lo>hi)lo=b.hi+1;
        for(x=b.lo;x<lo;x++)if(!plot(ctx,x,y))return 0;
        if(lo<=hi)for(x=hi+1;x<=b.hi;x++)if(!plot(ctx,x,y))return 0;
        a=b;b=c;
    }
    return 1;
}

int bb_rounded_box(Image *im,int x0,int y0,int x1,int y1,int filled,int width,
                   unsigned ink,unsigned back)
{
    int rx,ry,lo,hi,outerY0,outerY1,innerY0,innerY1,y,x;
    Span o,in;
    if(width<1||width>BB_MAX_WIDTH||ink>=im->n||back>=im->n||
       x0<0||x1<0||y0<0||y1<0||x0>=(int)im->w||x1>=(int)im->w||
       y0>=(int)im->h||y1>=(int)im->h)return 0;
    swap2(&x0,&x1);swap2(&y0,&y1);
    rx=min2(10,(x1-x0)/4);ry=min2(5,(y1-y0)/4);
    lo=width/2;hi=width-1-lo;
    outerY0=y0-lo;outerY1=y1+hi;innerY0=y0+hi+1;innerY1=y1-lo-1;
    for(y=max2(0,outerY0);y<=outerY1&&y<(int)im->h;y++){
        U8 *line;
        o=rounded_span(x0-lo,x1+hi,outerY0,outerY1,y,rx+lo,ry+lo);
        in.lo=1;in.hi=0;
        if(x0+hi+1<=x1-lo-1&&innerY0<=innerY1)
            in=rounded_span(x0+hi+1,x1-lo-1,innerY0,innerY1,y,rx-hi-1,ry-hi-1);
        line=bb_row(im,y,1);
        if(!line)return 0;
        for(x=max2(0,o.lo);x<=o.hi&&x<(int)im->w;x++){
            if(x<in.lo||x>in.hi)line[x]=(U8)(filled?back:ink);
            else if(filled)line[x]=(U8)ink;
        }
    }
    return 1;
}
