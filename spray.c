#include "spray.h"
#include "shapes.h"

static unsigned next_spray(unsigned short *state)
{
    unsigned short n=*state?*state:1;
    n^=(unsigned short)(n<<7);
    n^=(unsigned short)(n>>9);
    n^=(unsigned short)(n<<8);
    *state=n;
    return n>>8;
}

int bb_spray(Image *im,int x,int y,int width,unsigned ink,unsigned short *state)
{
    unsigned i,j;
    int added=0,low=width/2,half=!(width&1);
    if(width<1||width>BB_MAX_WIDTH||ink>=im->n)return -1;
    for(i=0;i<3;i++){
        int dx=0,dy=0;
        for(j=0;j<16;j++){
            int a,b;
            dx=(int)(next_spray(state)%(unsigned)width)-low;
            dy=(int)(next_spray(state)%(unsigned)width)-low;
            a=2*dx+half;b=2*dy+half;
            if(a*a+b*b<width*width)break;
        }
        if(j==16)dx=dy=0;
        dx+=x;dy+=y;
        if(dx>=0&&dx<(int)im->w&&dy>=0&&dy<(int)im->h){
            U8 *row=bb_row(im,(unsigned)dy,0);
            if(!row)return -1;
            if(row[dx]!=(U8)ink){
                row=bb_row(im,(unsigned)dy,1);
                if(!row)return -1;
                row[dx]=(U8)ink;
                ++added;
            }
        }
    }
    return added;
}
