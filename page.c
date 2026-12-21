#define WINVER 0x0300
#include <windows.h>
#include <string.h>
#include "page.h"

static const char hex[]="0123456789ABCDEF";
void bb_page_default(BBPage *p)
{
    unsigned i;
    memset(p,0,sizeof *p);
    for(i=0;i<4;i++)p->margin[i]=50;
}
static int digit(char c){return c>='0'&&c<='9';}
int bb_page_number(const char *s)
{
    int n=0,i=0,point=0,places=0;
    while(*s==' ')++s;
    while(digit(*s)||*s=='.'){
        if(*s=='.'){
            if(point)return -1;
            point=1;
        }else{
            if((point&&++places>2)||i==3)return -1;
            n=10*n+*s-'0';++i;
        }
        ++s;
    }
    while(*s==' ')++s;
    if(*s||!i)return -1;
    while(places++<2){
        if(n>99)return -1;
        n*=10;
    }
    return n<=999?n:-1;
}
static int page_text(const char *s)
{
    int n=0;
    while(n<=BB_PAGE_TEXT&&s[n]){
        if(s[n]<' '||s[n]>'~')return -1;
        ++n;
    }
    return n<=BB_PAGE_TEXT?n:-1;
}
static unsigned points(unsigned i){return (unsigned)((i*72UL+50)/100);}
int bb_page_valid(const BBPage *p)
{
    unsigned i,w=p->landscape?792:612,h=p->landscape?612:792;
    if(p->landscape<0||p->landscape>1||page_text(p->header)<0||page_text(p->footer)<0)return 0;
    for(i=0;i<4;i++)if(p->margin[i]>999)return 0;
    return points(p->margin[BB_LEFT])+points(p->margin[BB_RIGHT])+16<=w&&
           points(p->margin[BB_TOP])+points(p->margin[BB_BOTTOM])+16+
           (p->header[0]?16:0)+(p->footer[0]?16:0)<=h;
}
/* One private profile value for all fields; the final stop prevents INI
 * whitespace trimming and a bounded prefix keeps embedded '=' ordinary. */
void bb_page_record(const BBPage *p,char *s)
{
    unsigned i,v,h=strlen(p->header),f=strlen(p->footer);
    *s++='1';*s++=(char)('0'+p->landscape);
    for(i=0;i<4;i++){
        v=p->margin[i];*s++=(char)('0'+v/100);*s++=(char)('0'+v/10%10);*s++=(char)('0'+v%10);
    }
    *s++=(char)('0'+h/10);*s++=(char)('0'+h%10);
    *s++=(char)('0'+f/10);*s++=(char)('0'+f%10);
    memcpy(s,p->header,h);s+=h;memcpy(s,p->footer,f);s+=f;
    *s++='.';*s=0;
}
int bb_page_read(const char *s,BBPage *p)
{
    unsigned i,j,h,f,n=strlen(s);
    BBPage next;
    if(n<19||n>=BB_PAGE_STORE||s[0]!='1'||s[n-1]!='.')return 0;
    for(i=1;i<18;i++)if(!digit(s[i]))return 0;
    memset(&next,0,sizeof next);next.landscape=s[1]-'0';
    for(i=0;i<4;i++){j=2+i*3;next.margin[i]=100*(s[j]-'0')+10*(s[j+1]-'0')+s[j+2]-'0';}
    h=10*(s[14]-'0')+s[15]-'0';f=10*(s[16]-'0')+s[17]-'0';
    if(h>BB_PAGE_TEXT||f>BB_PAGE_TEXT||n!=h+f+19)return 0;
    memcpy(next.header,s+18,h);memcpy(next.footer,s+18+h,f);
    if(!bb_page_valid(&next))return 0;
    *p=next;return 1;
}
int bb_page_name(char *s)
{
    unsigned n=0;
    char c,stem[9];
    while((c=s[n])!=0&&c!='.'){
        if(n==8)return 0;
        if(c>='a'&&c<='z')c-='a'-'A';
        if(!digit(c)&&!(c>='A'&&c<='Z')&&c!='_'&&c!='-')return 0;
        stem[n++]=c;
    }
    if(!n)return 0;
    stem[n]=0;
    if(!strcmp(stem,"CON")||!strcmp(stem,"AUX")||!strcmp(stem,"NUL")||!strcmp(stem,"PRN")||
       (n==4&&digit(stem[3])&&(!memcmp(stem,"COM",3)||!memcmp(stem,"LPT",3))))return 0;
    if(!s[n])lstrcpy(s+n,".PS");
    return !lstrcmpi(s+n,".PS");
}
static char *one_hex(char *s,unsigned c)
{
    *s++=hex[(c>>4)&15];*s++=hex[c&15];return s;
}
static int put(void *ctx,WriteBytes write,const char *s){return write(ctx,(const U8*)s,strlen(s));}
static int label(void *ctx,WriteBytes write,unsigned x,unsigned y,const char *text)
{
    char b[100],*s;
    if(!*text)return 1;
    s=b+wsprintf(b,"%u %u moveto <",x,y);
    while(*text)s=one_hex(s,(U8)*text++);
    lstrcpy(s,"> show\r\n");return put(ctx,write,b);
}
int bb_page_write(const BBPage *p,Image *im,void *ctx,WriteBytes write)
{
    unsigned w=p->landscape?792:612,h=p->landscape?612:792;
    unsigned x=points(p->margin[BB_LEFT]),low=points(p->margin[BB_BOTTOM]),top=h-points(p->margin[BB_TOP]);
    unsigned aw=w-x-points(p->margin[BB_RIGHT]),bh=top-low,ah,iw,ih;
    unsigned row,j,k;
    char b[126],*s;
    const U8 *pixels;
    U32 rgb;
    if(!bb_page_valid(p)||!im->w||!im->h||!bb_sync(im))return BB_BAD;
    if(!put(ctx,write,"%!PS-Adobe-3.0\r\n%%Pages: 1\r\n"))return BB_IO;
    wsprintf(b,"%%%%BoundingBox: 0 0 %u %u\r\n%%%%Orientation: %s\r\n%%%%EndComments\r\n",
             w,h,(LPCSTR)(p->landscape?"Landscape":"Portrait"));
    if(!put(ctx,write,b))return BB_IO;
    wsprintf(b,"<< /PageSize [%u %u] >> setpagedevice\r\n%%%%Page: 1 1\r\n",w,h);
    if(!put(ctx,write,b))return BB_IO;
    wsprintf(b,"gsave newpath %u %u moveto %u 0 rlineto 0 %u rlineto -%u 0 rlineto closepath clip newpath\r\n",
             x,low,aw,bh,aw);
    if(!put(ctx,write,b)||!put(ctx,write,"/Courier findfont 10 scalefont setfont\r\n")||
       !label(ctx,write,x,top-10,p->header)||!label(ctx,write,x,low+2,p->footer))return BB_IO;
    if(p->header[0])top-=16;
    if(p->footer[0])low+=16;
    ah=top-low;iw=aw;ih=ah;
    if((U32)aw*im->h<=(U32)ah*im->w)ih=(unsigned)((U32)aw*im->h/im->w);
    else iw=(unsigned)((U32)ah*im->w/im->h);
    if(!iw)iw=1;if(!ih)ih=1;
    wsprintf(b,"%u %u translate %u %u scale\r\n/scan %u string def\r\n%u %u 8 [%u 0 0 -%u 0 %u]\r\n",
             x,top-ih,iw,ih,3*im->w,im->w,im->h,im->w,im->h,im->h);
    if(!put(ctx,write,b)||!put(ctx,write,"{ currentfile scan readhexstring pop } false 3 colorimage\r\n"))return BB_IO;
    for(row=0;row<im->h;row++){
        pixels=bb_row(im,row,0);
        if(!pixels)return BB_IO;
        for(j=0;j<im->w;){
            s=b;
            for(k=0;k<16&&j<im->w;k++,j++){
                if(pixels[j]>=im->n)return BB_BAD;
                rgb=im->rgb[pixels[j]];
                s=one_hex(s,(unsigned)rgb);s=one_hex(s,(unsigned)(rgb>>8));s=one_hex(s,(unsigned)(rgb>>16));
            }
            *s++='\r';*s++='\n';if(!write(ctx,(const U8*)b,s-b))return BB_IO;
        }
    }
    return put(ctx,write,"grestore\r\nshowpage\r\n%%EOF\r\n")?BB_OK:BB_IO;
}
