#include "codec.h"
#include <string.h>

typedef struct {
    ReadAt read;
    void *handle;
    U32 length,pos,at;
    unsigned avail;
    int error;
    U8 buf[512];
} Reader;

static unsigned byte(Reader *r)
{
    if(r->pos>=r->length){r->error=1;return 0;}
    if(r->pos<r->at || r->pos-r->at>=r->avail){
        U32 left=r->length-r->pos;
        r->at=r->pos;
        r->avail=left>sizeof r->buf?sizeof r->buf:(unsigned)left;
        if(!r->read(r->handle,r->at,r->buf,r->avail)){
            r->error=1;return 0;
        }
    }
    return r->buf[(unsigned)(r->pos++-r->at)];
}
static unsigned word(Reader *r)
{
    unsigned a=byte(r);
    return a+(byte(r)<<8);
}
static U32 dword(Reader *r)
{
    U32 a=word(r);
    return a+((U32)word(r)<<16);
}
static int extent(U32 w,U32 h)
{
    return w>=1&&w<=BB_W&&h>=1&&h<=BB_H;
}
U32 bb_rgb(int r,int g,int b)
{
    return (U32)r|((U32)g<<8)|((U32)b<<16);
}
static U32 bgr(Reader *r, int spare)
{
    unsigned b=byte(r),g=byte(r),red=byte(r);
    if(spare)byte(r);
    return bb_rgb(red,g,b);
}
void bb_blank(Image *im,unsigned w,unsigned h)
{
    if(!bb_size(im,w,h))return;
    im->n=2;im->rgb[0]=0xffffffUL;im->rgb[1]=0;
}
void bb_new(Image *im){bb_blank(im,BB_NEW_W,BB_NEW_H);}
int bb_color(Image *im,U32 color,int allow_nearest)
{
    unsigned j,best=0;
    U32 bestdist=0xffffffffUL;
    for(j=0;j<im->n;j++)if(im->rgb[j]==color)return (int)j;
    if(im->n<256){im->rgb[im->n]=color;return (int)im->n++;}
    if(!allow_nearest)return -1;
    for(j=0;j<im->n;j++){
        U32 v=im->rgb[j],d;
        long r=(long)(v&255)-(long)(color&255);
        long g=(long)((v>>8)&255)-(long)((color>>8)&255);
        long b=(long)((v>>16)&255)-(long)((color>>16)&255);
        d=(U32)(r*r+g*g+b*b);
        if(d<bestdist){bestdist=d;best=j;}
    }
    return (int)best;
}
static int bmp(Image *im,Reader *r)
{
    U32 off,sz,w,h,used,row,header,limit;
    unsigned depth,x,y,j,pack;
    int top=0;
    if(word(r)!=0x4d42)return BB_BAD;
    sz=dword(r);dword(r);off=dword(r);
    header=dword(r);
    if(header!=40)return BB_UNSUPPORTED;
    w=dword(r);h=dword(r);
    if(h&0x80000000UL){top=1;h=((~h)&0xffffffffUL)+1; }
    if(!extent(w,h)||word(r)!=1)return BB_UNSUPPORTED;
    depth=word(r);
    if((depth!=1&&depth!=4&&depth!=8&&depth!=24)||dword(r)!=0)return BB_UNSUPPORTED;
    dword(r);dword(r);dword(r);used=dword(r);dword(r);
    if(r->error)return BB_BAD;
    row=((w*depth+31UL)/32UL)*4UL;
    limit=sz?sz:r->length;
    if(limit>r->length||off<54||off>limit||row*h>limit-off)return BB_BAD;
    if(!bb_size(im,(unsigned)w,(unsigned)h))return BB_IO;
    im->fileDepth=depth;
    if(depth<24){
        unsigned n=1U<<depth;
        if(!used)used=n;
        if(used>n||off<54UL+used*4UL)return BB_BAD;
        im->n=(unsigned)used;
        for(j=0;j<im->n;j++)im->rgb[j]=bgr(r,1);
    }
    for(y=0;y<im->h;y++){
        U8 *out=bb_row(im,top?y:im->h-1-y,1);
        if(!out)return BB_IO;
        r->pos=off+row*y;
        pack=0;
        for(x=0;x<im->w;x++){
            if(depth==24){
                int t=bb_color(im,bgr(r,0),0);
                if(t<0)return BB_UNSUPPORTED;
                j=(unsigned)t;
            }else{
                unsigned px=8/depth,shift;
                if(x%px==0)pack=byte(r);
                shift=(px-1-x%px)*depth;
                j=(pack>>shift)&((1U<<depth)-1U);
                if(j>=im->n)return BB_BAD;
            }
            out[x]=(U8)j;
        }
    }
    return BB_OK;
}
static int pcx(Image *im,Reader *r)
{
    unsigned depth,enc,x0,x1,y0,y1,planes,stride,i,j,x,y,pack,n,v;
    unsigned head[16][3];
    U32 bound;
    if(byte(r)!=10)return BB_BAD;
    v=byte(r);enc=byte(r);depth=byte(r);
    if(v!=0&&v!=2&&v!=3&&v!=4&&v!=5)return BB_BAD;
    if(enc>1||(depth!=1&&depth!=2&&depth!=4&&depth!=8))return BB_UNSUPPORTED;
    x0=word(r);y0=word(r);x1=word(r);y1=word(r);
    if(x0>x1||y0>y1||!extent((U32)x1-x0+1,(U32)y1-y0+1))return BB_UNSUPPORTED;
    if(!bb_size(im,x1-x0+1,y1-y0+1))return BB_IO;
    word(r);word(r);
    for(i=0;i<16;i++)for(j=0;j<3;j++)head[i][j]=byte(r);
    byte(r);planes=byte(r);stride=word(r);
    if(r->length<128)return BB_BAD;
    if((!stride)||(stride>1024)||stride<(im->w*depth+7U)/8U)return BB_BAD;
    if(depth==8&&planes==1){
        if(r->length<897)return BB_BAD;
        r->pos=r->length-769UL;
        if(byte(r)!=12)return BB_BAD;
        bound=r->length-769UL;
        im->n=256;
        for(i=0;i<256;i++){
            unsigned red=byte(r),green=byte(r),blue=byte(r);
            im->rgb[i]=bb_rgb(red,green,blue);
        }
    }else if((depth==1&&planes>=1&&planes<=4)||
             ((depth==2||depth==4)&&planes==1)){
        im->n=1U<<(depth*planes);
        for(i=0;i<im->n;i++)im->rgb[i]=bb_rgb(head[i][0],head[i][1],head[i][2]);
        bound=r->length;
    }else return BB_UNSUPPORTED;
    r->pos=128;
    for(y=0;y<im->h;y++){
        U8 *dst=bb_row(im,y,1);
        if(!dst)return BB_IO;
        memset(dst,0,im->w);
        /* Count strictly within one scanline (can cross plane boundaries). */
        j=0;n=0;v=0;
        while(j<stride*planes){
            if(!n){
                if(r->pos>=bound)return BB_BAD;
                pack=byte(r);
                n=1;v=pack;
                if(enc&&(pack&0xc0)==0xc0){
                    n=pack&0x3f;
                    if(!n||r->pos>=bound)return BB_BAD;
                    v=byte(r);
                    if(n>stride*planes-j)return BB_BAD;
                }
            }
            i=j%stride;
            if(depth==8){
                if(i<im->w)dst[i]=(U8)v;
            }else{
                unsigned bit=8/depth;
                for(x=0;x<bit&&i*bit+x<im->w;x++)
                    dst[i*bit+x]|=(U8)(((v>>((bit-1-x)*depth))&((1U<<depth)-1U))<<(j/stride));
            }
            --n;++j;
        }
    }
    return BB_OK;
}
static int tga(Image *im,Reader *r)
{
    unsigned id=byte(r),cm=byte(r),type=byte(r);
    unsigned first=word(r),count=word(r),pb=byte(r);
    unsigned w,h,depth,flags,k,j,x,y;
    U32 i,total;
    int idx=0,repeat=0,map,compressed,n=0;
    word(r);word(r);w=word(r);h=word(r);depth=byte(r);flags=byte(r);
    map=type==1||type==9;compressed=type==9||type==10||type==11;
    if(r->error)return BB_BAD;
    if(!extent(w,h)||(flags&0xcf)||cm!=(unsigned)map)return BB_UNSUPPORTED;
    if((map&&(depth!=8||pb!=24||!count||first>255||count>256-first))||
       ((type==2||type==10)&&depth!=24)||
       ((type==3||type==11)&&depth!=8)||
       (!map&&type!=2&&type!=3&&type!=10&&type!=11))return BB_UNSUPPORTED;
    r->pos=18U+id;
    if(r->pos>r->length)return BB_BAD;
    if(!bb_size(im,w,h))return BB_IO;
    if(map)im->n=count;
    for(k=0;k<im->n;k++)im->rgb[k]=bgr(r,0);
    total=(U32)w*h;i=0;
    for(y=0;y<h;y++){
      U8 *out=bb_row(im,(flags&32)?y:h-1-y,1);
      if(!out)return BB_IO;
      for(x=0;x<w;x++,i++){
        int reread=!repeat;
        if(!n){
            if(compressed){
                j=byte(r);repeat=!!(j&128);n=(j&127)+1;
                if((unsigned)n>total-i)return BB_BAD;
            }else n=1;
            reread=1;
        }
        if(reread){
            if(map){
                j=byte(r);
                if(j<first||j-first>=count)return BB_BAD;
                idx=j-first;
            }else if(depth==8){j=byte(r);idx=bb_color(im,bb_rgb(j,j,j),0);}
            else idx=bb_color(im,bgr(r,0),0);
            if(idx<0)return BB_UNSUPPORTED;
        }
        --n;out[(flags&16)?w-1-x:x]=(U8)idx;
      }
    }
    return BB_OK;
}
/* Microsoft SDK KB Q79342: each LinS scanline has a separate
 * length and separate literal/repeat groups. Ignore legacy aspect,
 * printer and checksum fields, as Windows 3.0 Paintbrush does. */
static int msp(Image *im,Reader *r)
{
    U8 packed[(BB_W+7)/8],map[64],*out;
    unsigned a=word(r),b=word(r),w=word(r),h=word(r);
    unsigned x,y,used,n,k,entry,bytes,padded,stride=0;
    int rle=a==0x694c&&b==0x536e;
    U32 end;
    if(r->length<32||(!rle&&(a!=0x6144||b!=0x4d6e)))return BB_BAD;
    if(!extent(w,h))return BB_UNSUPPORTED;
    bytes=(w+7U)/8U;
    padded=(bytes+1U)&~1U;
    r->pos=32;
    if(rle){
        r->pos+=2UL*h;
        if(r->pos>r->length)return BB_BAD;
    }else if(r->length==32UL+(U32)bytes*h)stride=bytes;
    else return BB_BAD;
    if(!bb_size(im,w,h))return BB_IO;
    im->n=2;im->rgb[0]=0xffffffUL;im->rgb[1]=0;
    for(y=0;y<h;y++){
        if(rle){
            entry=(y&31U)*2U;
            if(!entry){
                n=h-y;if(n>32)n=32;
                if(!r->read(r->handle,32UL+2UL*y,map,n*2U))return BB_IO;
            }
            n=(unsigned)map[entry]+((unsigned)map[entry+1]<<8);
            if(!n){
                /* Win3 Paintbrush treats empty entries as white, not as a
                 * repeat of the previous row. They consume no data. */
                out=bb_row(im,y,1);
                if(!out)return BB_IO;
                memset(out,0,w);
                continue;
            }
            if(n>r->length-r->pos||n>3U*padded)return BB_BAD;
            end=r->pos+n;
            for(used=0;r->pos<end;){
                n=byte(r);
                if(!n){
                    if(end-r->pos<2)return BB_BAD;
                    n=byte(r);k=byte(r);
                    if(!n||n>padded-used||r->error)return BB_BAD;
                    while(n--)packed[used++]=(U8)k;
                }else{
                    if(n>end-r->pos||n>padded-used)return BB_BAD;
                    while(n--)packed[used++]=(U8)byte(r);
                    if(r->error)return BB_BAD;
                }
            }
            if((used!=bytes&&used!=padded)||(stride&&stride!=used))return BB_BAD;
            stride=used;
        }else for(x=0;x<stride;x++)packed[x]=(U8)byte(r);
        if(r->error)return BB_BAD;
        out=bb_row(im,y,1);
        if(!out)return BB_IO;
        for(x=0;x<w;x++)out[x]=(U8)(1U-((packed[x>>3]>>(7U-(x&7U)))&1U));
    }
    return r->pos==r->length?BB_OK:BB_BAD;
}
int bb_load(Image *im,int format,void *handle,ReadAt read,U32 length)
{
    static Reader r;
    int code;
    if(length<18||length>0x7fffffffUL||!read)return BB_BAD;
    r.read=read;r.handle=handle;r.length=length;
    r.pos=0;r.at=0;r.avail=0;r.error=0;
    if(format==BB_PCX)code=pcx(im,&r);
    else if(format==BB_TGA)code=tga(im,&r);
    else if(format==BB_MSP)code=msp(im,&r);
    else code=bmp(im,&r);
    return code==BB_OK&&!bb_sync(im)?BB_IO:r.error?BB_BAD:code;
}
static void le(U8 *p,U32 x,unsigned n)
{
    while(n--){*p++=(U8)x;x>>=8;}
}
/* Save As preflights before the caller creates or truncates any file.
 * Eligible 1/4-bit outputs remap used colors, never quantize. */
int bb_plan_bmp(Image *im,unsigned depth,BMPPlan *plan)
{
    unsigned x,y,n=0,lim,j;
    if(depth!=1&&depth!=4&&depth!=8&&depth!=24)return BB_UNSUPPORTED;
    if(!extent(im->w,im->h)||im->n<1||im->n>256)return BB_BAD;
    plan->depth=depth;
    lim=depth<8?1U<<depth:0;
    plan->colors=lim?lim:depth==8?im->n:0;
    if(lim)memset(plan->map,0,sizeof plan->map);
    for(y=0;y<im->h;y++){
        U8 *line=bb_row(im,y,0);
        if(!line)return BB_IO;
        for(x=0;x<im->w;x++){
            unsigned idx=line[x];
            if(idx>=im->n)return BB_BAD;
            if(lim)plan->map[idx]=1;
        }
    }
    if(lim){
        for(x=0;x<im->n;x++)if(plan->map[x]){
            for(j=0;j<n&&plan->palette[j]!=im->rgb[x];j++);
            if(j==n){
                if(n==lim)return BB_COLORS;
                plan->palette[n++]=im->rgb[x];
            }
            plan->map[x]=(U8)j;
        }
        while(n<lim)plan->palette[n++]=0;
    }
    return BB_OK;
}
/* BMP and PCX save synchronously; a single shared row avoids a second
 * permanent 1.2 KiB scan buffer in the Win16 data segment. */
static U8 output[3*BB_W];

int bb_write_bmp(Image *im,const BMPPlan *plan,void *h,WriteBytes write)
{
    unsigned y,x,depth=plan->depth,row=((im->w*depth+31U)/32U)*4U;
    U32 off=54UL+4UL*plan->colors;
    U8 *data=output;
    if(!write||!row||row>sizeof output)return BB_BAD;
    memset(data,0,54);data[0]='B';data[1]='M';
    le(data+2,off+(U32)row*im->h,4);
    le(data+10,off,4);le(data+14,40,4);
    le(data+18,im->w,4);le(data+22,im->h,4);
    data[26]=1;data[28]=(U8)depth;
    le(data+34,(U32)row*im->h,4);le(data+46,plan->colors,4);
    if(!write(h,data,54))return BB_IO;
    for(x=0;x<plan->colors;x++){
        U32 c=depth==8?im->rgb[x]:plan->palette[x];
        data[0]=(U8)(c>>16);data[1]=(U8)(c>>8);data[2]=(U8)c;data[3]=0;
        if(!write(h,data,4))return BB_IO;
    }
    for(y=im->h;y>0;y--){
        U8 *line=bb_row(im,y-1,0);
        if(!line)return BB_IO;
        if(depth==8){
            memcpy(data,line,im->w);
            memset(data+im->w,0,row-im->w);
        }else if(depth==24){
            U8 *dst=data;
            for(x=0;x<im->w;x++){
                U32 c=im->rgb[line[x]];
                *dst++=(U8)(c>>16);*dst++=(U8)(c>>8);*dst++=(U8)c;
            }
            memset(dst,0,row-3U*im->w);
        }else{
            unsigned pos=0,shift=8-depth;
            memset(data,0,row);
            for(x=0;x<im->w;x++){
                data[pos]|=plan->map[line[x]]<<shift;
                if(shift)shift-=depth;
                else{++pos;shift=8-depth;}
            }
        }
        if(!write(h,data,row))return BB_IO;
    }
    return BB_OK;
}
int bb_save_bmp(Image *im,void *h,WriteBytes write)
{
    BMPPlan plan;
    int status=bb_plan_bmp(im,8,&plan);
    return status==BB_OK?bb_write_bmp(im,&plan,h,write):status;
}

int bb_save_pcx(Image *im,void *h,WriteBytes write)
{
    U8 *packet=output;
    unsigned stride,at,x,y,next,v,n,j;
    if(!extent(im->w,im->h)||im->n<1||im->n>256||!write)return BB_BAD;
    for(y=0;y<im->h;y++){
        U8 *p=bb_row(im,y,0);
        if(!p)return BB_IO;
        for(x=0;x<im->w;x++)if(p[x]>=im->n)return BB_BAD;
    }
    stride=(im->w+1U)&~1U;
    memset(packet,0,128);
    packet[0]=10;packet[1]=5;packet[2]=1;packet[3]=8;
    le(packet+8,im->w-1,2);le(packet+10,im->h-1,2);
    le(packet+12,96,2);le(packet+14,96,2);
    for(j=0;j<im->n&&j<16;j++)le(packet+16+3*j,im->rgb[j],3);
    packet[65]=1;le(packet+66,stride,2);packet[68]=1;
    le(packet+70,im->w,2);le(packet+72,im->h,2);
    if(!write(h,packet,128))return BB_IO;
    for(y=0;y<im->h;y++){
        U8 *p=bb_row(im,y,0);
        if(!p)return BB_IO;
        x=at=0;
        while(x<stride){
            v=x<im->w?p[x]:0;
            next=x+1;
            while(next<stride&&next-x<63&&(next<im->w?p[next]:0)==v)++next;
            n=next-x;
            if(n>1||v>=0xc0)packet[at++]=(U8)(0xc0|n);
            packet[at++]=(U8)v;
            x=next;
        }
        if(!write(h,packet,at))return BB_IO;
    }
    memset(packet,0,769);
    packet[0]=12;
    for(j=0;j<im->n;j++)le(packet+1+3*j,im->rgb[j],3);
    return write(h,packet,769)?BB_OK:BB_IO;
}
