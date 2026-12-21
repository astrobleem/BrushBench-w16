#include "textedit.h"
#include <string.h>

static HGLOBAL fontMemory;
static LOGFONT FAR *faces;
static int faceCount,doubleSystem=-1;
static U8 stylesKnown[BB_TEXT_FACES],stylesAvailable[BB_TEXT_FACES];
int CALLBACK __export BBFontProc(const LOGFONT FAR *font,const TEXTMETRIC FAR *metric,int kind,LPARAM data)
{
    int i;
    (void)data;
    if(!(kind&RASTER_FONTTYPE)||metric->tmHeight<1||metric->tmHeight>32||!font->lfFaceName[0])return 1;
    if(!lstrcmpi(font->lfFaceName,"System"))return 1;
    for(i=1;i<faceCount;i++)if(!lstrcmpi(faces[i-1].lfFaceName,font->lfFaceName))return 1;
    if(faceCount==BB_TEXT_FACES)return 0;
    if(!faces){
        fontMemory=GlobalAlloc(GMEM_MOVEABLE,(BB_TEXT_FACES-1)*sizeof *faces);
        if(!fontMemory)return 0;
        faces=(LOGFONT FAR*)GlobalLock(fontMemory);
        if(!faces){GlobalFree(fontMemory);fontMemory=0;return 0;}
    }
    _fmemcpy(&faces[faceCount-1],font,sizeof *font);
    faces[faceCount-1].lfFaceName[LF_FACESIZE-1]=0;
    ++faceCount;
    return faceCount<BB_TEXT_FACES;
}
void bb_font_list(HWND w,HINSTANCE h)
{
    HDC dc;
    FARPROC proc;
    if(faceCount)return;
    faceCount=1;
    dc=GetDC(w);if(!dc)return;
    proc=MakeProcInstance((FARPROC)BBFontProc,h);
    if(proc){
        EnumFonts(dc,0,(FONTENUMPROC)proc,0L);
        FreeProcInstance(proc);
    }
    ReleaseDC(w,dc);
}
int bb_font_count(void){return faceCount;}
LPCSTR bb_font_name(int n){return n>0&&n<faceCount?faces[n-1].lfFaceName:"System";}
void bb_fonts_close(void)
{
    if(fontMemory){GlobalUnlock(fontMemory);GlobalFree(fontMemory);}
    faces=0;fontMemory=0;faceCount=0;
}
HFONT bb_font_get(int n)
{
    return n>0&&n<faceCount?CreateFontIndirect(&faces[n-1]):GetStockObject(SYSTEM_FONT);
}
void bb_font_release(int n,HFONT font){if(n&&font)DeleteObject(font);}
static int system_logfont(HFONT font,LOGFONT *request)
{
    /* Win3 returns only the used face-name bytes; unchanged W16 returns 0. */
    memset(request,0,sizeof *request);
    return GetObject(font,sizeof *request,request)>
           sizeof *request-sizeof request->lfFaceName&&request->lfFaceName[0];
}
static int font_request(HFONT base,int face,LOGFONT *r)
{
    if(!face)return system_logfont(base,r);
    if(face<0||face>=faceCount)return 0;
    *r=faces[face-1];return 1;
}
int bb_font_styles(HWND w,int face)
{
    LOGFONT request;
    TEXTMETRIC tm;
    HDC dc;
    HFONT base,probe=0,old=0;
    int cap=0;
    if(face<0||face>=BB_TEXT_FACES)return 0;
    if(stylesKnown[face])return stylesAvailable[face];
    dc=GetDC(w);if(!dc)return 0;
    base=bb_font_get(face);
    if(base&&font_request(base,face,&request)){
        request.lfWeight=FW_BOLD;request.lfItalic=1;
        probe=CreateFontIndirect(&request);
        if(probe&&(old=SelectObject(dc,probe))&&GetTextMetrics(dc,&tm)){
            if(tm.tmItalic)cap|=BB_TEXT_ITALIC;
            if(tm.tmWeight>=FW_BOLD)cap|=BB_TEXT_BOLD;
        }
    }
    if(old)SelectObject(dc,old);
    if(probe)DeleteObject(probe);
    bb_font_release(face,base);ReleaseDC(w,dc);
    stylesKnown[face]=1;stylesAvailable[face]=(U8)cap;
    return cap;
}
int bb_font_double(HWND w,int face)
{
    HFONT base,old;
    LOGFONT logfont;
    TEXTMETRIC tm;
    HDC dc;
    if(face)return 0;
    if(doubleSystem>=0)return doubleSystem;
    base=GetStockObject(SYSTEM_FONT);
    if(!base||!system_logfont(base,&logfont)||lstrcmpi(logfont.lfFaceName,"System"))
        return doubleSystem=0;
    dc=GetDC(w);if(!dc)return 0;
    old=SelectObject(dc,base);
    /* Retail VGA's doubled System raster is not a scalable GDI font.
     * Other profiles keep the default native raster. */
    if(old&&GetTextMetrics(dc,&tm))
        doubleSystem=tm.tmHeight==16&&tm.tmAscent==13&&tm.tmInternalLeading==3;
    if(old)SelectObject(dc,old);
    ReleaseDC(w,dc);return doubleSystem>0;
}
static void clear_masks(BBGlyphs *mask)
{
    int i;
    for(i=0;i<BB_TEXT_LINES;i++)if(mask[i].bits)GlobalFree(mask[i].bits);
    memset(mask,0,BB_TEXT_LINES*sizeof *mask);
}
void bb_text_free(BBText *t)
{
    int face=t->face,underline=t->underline,doubleSize=t->doubleSize,style=t->style;
    clear_masks(t->mask);memset(t,0,sizeof *t);t->face=face;t->underline=underline;t->doubleSize=doubleSize;t->style=style;
}
/* Read a native GDI raster into one WORD-aligned monochrome mask. The document
 * palette is never involved. Bits are device bitmap polarity: 0 = black. */
static int make_mask(HDC dc,const char *line,BBGlyphs *m,unsigned width,unsigned height,int underline)
{
    HBITMAP bm,old;
    U8 FAR *bits;
    LONG count;
    int ok=0;
    m->w=width;m->h=height;m->stride=((width+15)/16)*2;
    count=(LONG)m->stride*height;
    bm=CreateBitmap(width,height,1,1,0);
    if(!bm)return 0;
    old=SelectObject(dc,bm);
    if(old){
        if(PatBlt(dc,0,0,width,height,WHITENESS)&&TextOut(dc,0,0,line,lstrlen(line))&&
           (underline<0||PatBlt(dc,0,underline,width,1,BLACKNESS))){
            m->bits=GlobalAlloc(GMEM_MOVEABLE,(DWORD)count);
            bits=m->bits?GlobalLock(m->bits):0;
            if(bits){
                ok=GetBitmapBits(bm,count,bits)==count;
                GlobalUnlock(m->bits);
            }
        }
        SelectObject(dc,old);
    }
    DeleteObject(bm);
    return ok;
}
/* Use the underlying font when its driver provides an actual underline.
 * Some Win16 hosts accept a logical font but still raster the normal one.
 * In that case add only the decoration, not a replacement glyph or face. */
static HFONT styled_font(HDC dc,HFONT base,const BBText *t,TEXTMETRIC *normal)
{
    LOGFONT request;
    TEXTMETRIC metrics;
    HFONT styled;
    if(!font_request(base,t->face,&request))return 0;
    if(t->underline)request.lfUnderline=1;
    if(t->style&BB_TEXT_BOLD)request.lfWeight=FW_BOLD;
    if(t->style&BB_TEXT_ITALIC)request.lfItalic=1;
    styled=CreateFontIndirect(&request);
    if(!styled)return 0;
    if(SelectObject(dc,styled)&&GetTextMetrics(dc,&metrics)&&
       metrics.tmHeight==normal->tmHeight&&metrics.tmAscent==normal->tmAscent&&
       (!(t->style&BB_TEXT_BOLD)||metrics.tmWeight>=FW_BOLD)&&
       (!(t->style&BB_TEXT_ITALIC)||metrics.tmItalic)&&
       (t->style||(metrics.tmAveCharWidth==normal->tmAveCharWidth&&
                  metrics.tmWeight==normal->tmWeight&&metrics.tmUnderlined))){
        *normal=metrics;return styled;
    }
    SelectObject(dc,base);DeleteObject(styled);return 0;
}
int bb_text_layout(HWND w,BBText *t,unsigned width,unsigned height)
{
    BBGlyphs fresh[BB_TEXT_LINES];
    HDC screen=GetDC(w),dc=0;
    HFONT font=0,old=0,styled=0;
    TEXTMETRIC tm;
    unsigned extent,i,step=bb_text_step(t);
    int ok=0,underline=-1;
    if(!screen)return 0;
    memset(fresh,0,sizeof fresh);
    dc=CreateCompatibleDC(screen);ReleaseDC(w,screen);
    if(!dc)goto done;
    font=bb_font_get(t->face);
    if(!font||(old=SelectObject(dc,font))==0||!GetTextMetrics(dc,&tm)||
        tm.tmHeight<1||tm.tmHeight>32)goto done;
    if(step==2&&(!bb_font_double(w,t->face)||(t->row+1)*tm.tmHeight*step>height))goto done;
    if(t->style||t->underline){
        styled=styled_font(dc,font,t,&tm);
        if(t->style&&!styled)goto done;
        if(t->underline&&(!styled||!tm.tmUnderlined)){
            underline=tm.tmAscent+1;
            if(underline>=tm.tmHeight)underline=tm.tmHeight-1;
        }
    }
    SetBkMode(dc,OPAQUE);SetBkColor(dc,0xfffffful);SetTextColor(dc,0);
    for(i=0;i<BB_TEXT_LINES;i++){
        if(!t->line[i][0])continue;
        extent=LOWORD(GetTextExtent(dc,t->line[i],lstrlen(t->line[i])));
        if(!extent||extent>width/step||
           !make_mask(dc,t->line[i],&fresh[i],extent,tm.tmHeight,underline))goto done;
    }
    clear_masks(t->mask);memcpy(t->mask,fresh,sizeof fresh);
    t->height=tm.tmHeight*step;ok=1;
done:
    if(!ok)clear_masks(fresh);
    if(old)SelectObject(dc,old);
    if(dc)DeleteDC(dc);
    if(styled)DeleteObject(styled);
    bb_font_release(t->face,font);
    return ok;
}
int bb_text_paste(BBText *t,Image *im,unsigned ink)
{
    unsigned i,x,y,k,pos,step=bb_text_step(t);
    if(ink>=im->n||t->x<0||t->y<0||t->x>=im->w||t->y>=im->h)return 0;
    for(i=0;i<BB_TEXT_LINES;i++){
        BBGlyphs *m=t->mask+i;
        U8 const FAR *bits;
        if(!m->bits)continue;
        bits=GlobalLock(m->bits);
        if(!bits)return 0;
        pos=t->y+i*t->height;
        for(y=0;y<m->h&&pos<im->h;y++){
            const U8 FAR *src=bits+y*m->stride;
            for(k=0;k<step&&pos<im->h;k++,pos++){
                U8 *dst=bb_row(im,pos,1);
                if(!dst){GlobalUnlock(m->bits);return 0;}
                for(x=0;x<m->w&&t->x+x*step<im->w;x++)
                    if(bb_text_ink(src,x)){
                        unsigned at=t->x+x*step;
                        dst[at]=(U8)ink;
                        if(step==2&&at+1<im->w)dst[at+1]=(U8)ink;
                    }
            }
        }
        GlobalUnlock(m->bits);
    }
    return 1;
}
