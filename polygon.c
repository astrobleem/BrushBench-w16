#include "polygon.h"
#include "shapes.h"

static int mag(int n){return n<0?-n:n;}
static int step(int n){return (n>0)-(n<0);}

BBVertex bb_snap(BBVertex start,BBVertex end)
{
    int dx=end.x-start.x,dy=end.y-start.y;
    int ax=mag(dx),ay=mag(dy);
    if(ax*5<ay*2)end.x=start.x;
    else if(ay*5<ax*2)end.y=start.y;
    else{
        int span=ax<ay?ax:ay;
        end.x=start.x+step(dx)*span;end.y=start.y+step(dy)*span;
    }
    return end;
}

int bb_edge(BBVertex a,BBVertex b,int skip,void *arg,BBPlot plot)
{
    int dx=mag(b.x-a.x),dy=-mag(b.y-a.y),e=dx+dy;
    int sx=step(b.x-a.x),sy=step(b.y-a.y);
    for(;;){
        int d;
        if(!skip&&!plot(arg,a.x,a.y))return 0;
        skip=0;
        if(a.x==b.x&&a.y==b.y)return 1;
        d=e*2;
        if(d>=dy){e+=dy;a.x+=sx;}
        if(d<=dx){e+=dx;a.y+=sy;}
    }
}

typedef struct {Image *im;int width;unsigned ink;const U8 *pattern;} Border;
static int border_plot(void *ctx,int x,int y)
{
    Border *b=(Border*)ctx;
    return bb_stamp_pattern(b->im,BB_TIP_SQUARE,b->width,x,y,b->ink,b->pattern);
}

/* Even/odd fill: include the low end of each nonhorizontal edge, not
 * the high end. Intersections use 8 fractional bits at pixel centers. */
static int fill_polygon(Image *im,const BBVertex *v,unsigned n,unsigned ink,int low,int high,const U8 *tile)
{
    long xhit[BB_POLY_MAX];
    int y;
    for(y=low;y<high;y++){
        unsigned i,j,x,end,k=0;
        U8 *r=0;
        BBVertex a=v[n-1],b;
        for(i=0;i<n;i++){
            BBVertex top=a,bot=b=v[i];long x;
            a=b;
            if(top.y>bot.y){b=top;top=bot;bot=b;}
            if(y<top.y||y>=bot.y)continue;
            x=(long)top.x*256L+(long)(2*(y-top.y)+1)*(bot.x-top.x)*128L/(bot.y-top.y);
            for(j=k;j&&xhit[j-1]>x;j--)xhit[j]=xhit[j-1];
            xhit[j]=x;++k;
        }
        for(i=0;i+1<k;i+=2){
            x=(unsigned)((xhit[i]+127L)>>8);
            end=(unsigned)((xhit[i+1]+127L)>>8);
            if(end>im->w)end=im->w;
            if(x>=end)continue;
            if(!r)r=bb_row(im,(unsigned)y,1);
            if(!r)return 0;
            if(tile)for(;x<end;x++)r[x]=tile[BB_PHASE(x,y)];
            else while(x<end)r[x++]=(U8)ink;
        }
    }
    return 1;
}
int bb_polygon_pattern(Image *im,const BBVertex *v,unsigned n,int filled,int width,
                       unsigned fill,unsigned edge,const U8 *fillTile,const U8 *edgeTile)
{
    unsigned i;
    int low=BB_H,high=0;
    Border ctx;
    if(n<3||n>BB_POLY_MAX||width<1||width>BB_MAX_WIDTH||fill>=im->n||edge>=im->n)return 0;
    for(i=0;i<BB_TILE_SIZE;i++)if((fillTile&&fillTile[i]>=im->n)||
                        (filled&&edgeTile&&edgeTile[i]>=im->n))return 0;
    for(i=0;i<n;i++){
        if(v[i].x<0||v[i].x>=(int)im->w||v[i].y<0||v[i].y>=(int)im->h)return 0;
        if(v[i].y<low)low=v[i].y;
        if(v[i].y>high)high=v[i].y;
    }
    if(filled&&!fill_polygon(im,v,n,fill,low,high,fillTile))return 0;
    ctx.im=im;ctx.width=width;ctx.ink=filled?edge:fill;ctx.pattern=filled?edgeTile:fillTile;
    for(i=0;i<n;i++)if(!bb_edge(v[i],v[(i+1)%n],0,&ctx,border_plot))return 0;
    return 1;
}

int bb_polygon(Image *im,const BBVertex *v,unsigned n,int filled,int width,unsigned fill,unsigned edge)
{
    return bb_polygon_pattern(im,v,n,filled,width,fill,edge,0,0);
}
