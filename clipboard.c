#define WINVER 0x0300
#include <windows.h>
#include <i86.h>
#include <string.h>
#include "clipboard.h"

/* Lock only a contiguous Win16 segment. The editor's local selection is
 * independently paged and can be much larger than a clipboard DIB. */
#define DIB_MAX 0xfff0UL
typedef struct {
    U8 FAR *bits;
    U8 head[14];
    U32 size,pos;
} DIB;

static U32 le(const U8 FAR *p,unsigned n)
{
    U32 x=0;
    while(n)x=(x<<8)|p[--n];
    return x;
}
static void put(U8 *p,U32 value)
{
    int n;
    for(n=0;n<4;n++){p[n]=(U8)value;value>>=8;}
}
static int write_dib(void *h,const U8 *bytes,unsigned n)
{
    DIB *d=(DIB*)h;
    if(d->pos==0){
        if(n!=54)return 0;
        bytes+=14;n-=14;
    }
    if(n>d->size-d->pos)return 0;
    _fmemcpy(d->bits+(unsigned)d->pos,bytes,n);
    d->pos+=n;return 1;
}
static int read_dib(void *h,U32 pos,U8 *bytes,unsigned n)
{
    DIB *d=(DIB*)h;
    unsigned count;
    if(pos>d->size+14||n>d->size+14-pos)return 0;
    if(pos<14){
        count=(unsigned)(14-pos);
        if(count>n)count=n;
        memcpy(bytes,d->head+(unsigned)pos,count);
        pos+=count;n-=count;bytes+=count;
    }
    if(n)_fmemcpy(bytes,d->bits+(unsigned)(pos-14),n);
    return 1;
}
static int lock_dib(DIB *d,HGLOBAL h)
{
    d->bits=(U8 FAR*)GlobalLock(h);
    if(!d->bits)return 0;
    if((U32)FP_OFF(d->bits)+d->size>DIB_MAX){
        GlobalUnlock(h);return 0;
    }
    return 1;
}
/* CF_BITMAP is a display-format fallback, not a replacement for the
 * authoritative, unquantized CF_DIB. Keep its cost bounded on an 8086. */
#define BITMAP_PIXELS 16384UL
int bb_clip_available(void)
{
    return IsClipboardFormatAvailable(CF_DIB)||IsClipboardFormatAvailable(CF_BITMAP);
}
static HBITMAP make_bitmap(HWND w,Image *image)
{
    HDC dc,mem;
    HBITMAP bitmap=0,old=0;
    HBRUSH brush=0,prior=0;
    U8 *row;
    int x,y,end,previous=-1,ok=0;
    if((U32)image->w*image->h>BITMAP_PIXELS)return 0;
    dc=GetDC(w);
    if(!dc)return 0;
    mem=CreateCompatibleDC(dc);
    if(mem)bitmap=CreateCompatibleBitmap(dc,image->w,image->h);
    ReleaseDC(w,dc);
    if(bitmap)old=SelectObject(mem,bitmap);
    if(!old)goto done;
    for(y=0;y<image->h;y++){
        row=bb_row(image,y,0);
        if(!row)goto done;
        for(x=0;x<image->w;x=end){
            unsigned color=row[x];
            if(color>=image->n)goto done;
            end=x+1;while(end<image->w&&row[end]==color)end++;
            if(color!=previous){
                HBRUSH fresh=CreateSolidBrush(image->rgb[color]);
                HBRUSH replaced;
                if(!fresh)goto done;
                replaced=SelectObject(mem,fresh);
                if(!replaced){DeleteObject(fresh);goto done;}
                if(brush)DeleteObject(brush);
                else prior=replaced;
                brush=fresh;previous=color;
            }
            if(!PatBlt(mem,x,y,end-x,1,PATCOPY))goto done;
        }
    }
    ok=1;
done:
    if(prior)SelectObject(mem,prior);
    if(brush)DeleteObject(brush);
    if(old)SelectObject(mem,old);
    if(mem)DeleteDC(mem);
    if(!ok&&bitmap){DeleteObject(bitmap);bitmap=0;}
    return bitmap;
}
static int read_bitmap(HWND w,HBITMAP bitmap,Image *image)
{
    BITMAP info;
    HDC dc,mem;
    HBITMAP old;
    int x,y,rc=BB_IO,idx;
    U8 *row;
    U32 color;
    if(!GetObject(bitmap,sizeof info,&info)||info.bmWidth<=0||info.bmHeight<=0||
       info.bmWidth>BB_W||info.bmHeight>BB_H||
       (U32)info.bmWidth*info.bmHeight>BITMAP_PIXELS)return BB_UNSUPPORTED;
    dc=GetDC(w);
    if(!dc)return BB_IO;
    mem=CreateCompatibleDC(dc);ReleaseDC(w,dc);
    if(!mem)return BB_IO;
    old=SelectObject(mem,bitmap);
    if(!old||!bb_size(image,info.bmWidth,info.bmHeight))goto done;
    for(y=0;y<info.bmHeight;y++){
        row=bb_row(image,y,1);
        if(!row)goto done;
        for(x=0;x<info.bmWidth;x++){
            color=GetPixel(mem,x,y);
            if(color>0xffffffUL)goto done;
            idx=bb_color(image,color,0);
            if(idx<0){rc=BB_UNSUPPORTED;goto done;}
            row[x]=(U8)idx;
        }
    }
    if(bb_sync(image))rc=BB_OK;
done:
    if(old)SelectObject(mem,old);
    DeleteDC(mem);
    return rc;
}
int bb_copy_dib(HWND w,Image *image)
{
    HGLOBAL h;
    HBITMAP bitmap=0;
    DIB d;
    int rc;
    d.size=40UL+4UL*image->n+((image->w+3U)&~3U)*(U32)image->h;
    if(d.size>DIB_MAX)return BB_UNSUPPORTED;
    d.pos=0;
    h=GlobalAlloc(GMEM_MOVEABLE|GMEM_DDESHARE,d.size);
    if(!h)return BB_IO;
    if(!lock_dib(&d,h)){GlobalFree(h);return BB_IO;}
    rc=bb_save_bmp(image,&d,write_dib);
    GlobalUnlock(h);
    if(rc==BB_OK&&d.pos!=d.size)rc=BB_IO;
    if(rc==BB_OK){
        bitmap=make_bitmap(w,image);
        if(OpenClipboard(w)){
            if(EmptyClipboard()&&SetClipboardData(CF_DIB,h)){
                h=0;
                if(bitmap&&SetClipboardData(CF_BITMAP,bitmap))bitmap=0;
            }else rc=BB_IO;
            CloseClipboard();
        }else rc=BB_IO;
    }
    if(bitmap)DeleteObject(bitmap);
    if(h)GlobalFree(h);
    return rc;
}
int bb_paste_dib(HWND w,Image *image)
{
    HGLOBAL h;
    DIB d;
    unsigned depth;
    U32 colors;
    int rc=BB_UNSUPPORTED;
    if(!OpenClipboard(w))return BB_IO;
    h=GetClipboardData(CF_DIB);
    if(h){
        d.size=GlobalSize(h);
        if(d.size>=40UL&&d.size<=DIB_MAX&&lock_dib(&d,h)){
            /* Infer the default pixel offset for the supported packed DIB.
             * The shared BMP decoder validates the remaining fields. */
            depth=(unsigned)le(d.bits+14,2);
            colors=le(d.bits+32,4);
            if(le(d.bits,4)==40UL&&colors<=256UL&&
                    (depth==1||depth==4||depth==8||depth==24)){
                if(depth!=24&&!colors)colors=1U<<depth;
                memset(d.head,0,sizeof d.head);
                d.head[0]='B';d.head[1]='M';
                put(d.head+2,d.size+14);
                put(d.head+10,54UL+4UL*colors);
                rc=bb_load(image,BB_BMP,&d,read_dib,d.size+14);
            }
            GlobalUnlock(h);
        }
    }
    /* Some consumers supply a newer packed DIB alongside an ordinary
     * device bitmap. Prefer an exact supported DIB, but use the bounded
     * GDI bitmap when that DIB is not a format we can decode. A backing
     * I/O error isn't an alternate-format request. */
    if((rc==BB_UNSUPPORTED||rc==BB_BAD)&&(h=GetClipboardData(CF_BITMAP))!=0)
        rc=read_bitmap(w,(HBITMAP)h,image);
    CloseClipboard();
    return rc;
}
