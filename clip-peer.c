/* Separate Windows task for the stock clipboard interoperability fixture.
 * It does not link any editor or DIB codec code. */
#define WINVER 0x0300
#include <windows.h>
#include <string.h>
#include "ids.h"
#include "layout.h"
#define WHITE 0xffffffUL
static int scale;

static LPARAM pt(int x,int y){return MAKELONG(LX+x*scale,LY+y*scale);}
static void drag(HWND w,int x,int y,int nx,int ny)
{
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,pt(x,y));
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,pt(nx,ny));
    SendMessage(w,WM_LBUTTONUP,0,pt(nx,ny));
    UpdateWindow(w);
}
static COLORREF window_at(HWND w,int x,int y)
{
    HDC dc=GetDC(w);
    COLORREF c=0xffffffffUL;
    if(dc){c=GetPixel(dc,LX+x*scale,LY+y*scale);ReleaseDC(w,dc);}
    return c;
}
static int packed_rgb(const BYTE FAR *p,unsigned colors,unsigned x,unsigned y,COLORREF expected)
{
    unsigned idx=p[40+4*colors+(6-y)*8+x],at;
    if(idx>=colors)return 0;
    at=40+4*idx;
    return RGB(p[at+2],p[at+1],p[at])==expected;
}
static int receive(HWND peer,HWND editor,int *bitmap_ok)
{
    HGLOBAL dib;
    HBITMAP bitmap,old;
    HDC mem;
    BITMAP info;
    BYTE FAR *p;
    int ok=0;
    *bitmap_ok=0;
    if(!OpenClipboard(peer))return 0;
    if(GetClipboardOwner()==editor){
        dib=GetClipboardData(CF_DIB);
        bitmap=GetClipboardData(CF_BITMAP);
        if(dib&&GlobalSize(dib)>=104UL&&(p=(BYTE FAR*)GlobalLock(dib))!=0){
            unsigned entries=p[32];
            ok=p[0]==40&&p[4]==7&&p[8]==7&&p[14]==8&&entries==2&&
               packed_rgb(p,entries,2,2,0)&&packed_rgb(p,entries,4,5,0)&&packed_rgb(p,entries,3,2,WHITE);
            GlobalUnlock(dib);
        }
        if(bitmap&&GetObject(bitmap,sizeof info,&info)&&info.bmWidth==7&&info.bmHeight==7&&
           (mem=CreateCompatibleDC(0))!=0){
            old=SelectObject(mem,bitmap);
            if(old){
                *bitmap_ok=GetPixel(mem,2,2)==0&&GetPixel(mem,3,2)==WHITE;
                SelectObject(mem,old);
            }
            DeleteDC(mem);
        }
    }
    CloseClipboard();
    return ok;
}
static int publish(HWND peer,UINT format,HANDLE h)
{
    int ok;
    if(!OpenClipboard(peer))return 0;
    ok=EmptyClipboard()&&SetClipboardData(format,h);
    CloseClipboard();
    return ok!=0;
}
static int offer_bitmap(HWND peer)
{
    HDC dc=GetDC(0),mem;
    HBITMAP bitmap,old;
    HBRUSH prior;
    int ok=0;
    if(!dc)return 0;
    bitmap=CreateCompatibleBitmap(dc,3,3);
    mem=CreateCompatibleDC(dc);
    ReleaseDC(0,dc);
    if(bitmap&&mem&&(old=SelectObject(mem,bitmap))!=0){
        prior=SelectObject(mem,GetStockObject(WHITE_BRUSH));
        PatBlt(mem,0,0,3,3,PATCOPY);
        SelectObject(mem,prior);
        SetPixel(mem,1,1,0);
        SelectObject(mem,old);
        ok=publish(peer,CF_BITMAP,bitmap);
    }
    if(mem)DeleteDC(mem);
    if(bitmap&&!ok)DeleteObject(bitmap);
    return ok;
}
static int offer_dib(HWND peer)
{
    HGLOBAL h;
    BYTE FAR *p;
    unsigned i;
    h=GlobalAlloc(GMEM_MOVEABLE|GMEM_DDESHARE,60);
    if(!h)return 0;
    p=(BYTE FAR*)GlobalLock(h);
    if(!p){GlobalFree(h);return 0;}
    for(i=0;i<60;i++)p[i]=0;
    p[0]=40;p[4]=3;p[8]=3;p[12]=1;p[14]=8;p[20]=12;p[32]=2;
    p[40]=p[41]=p[42]=255;p[48+4+1]=1;
    GlobalUnlock(h);
    if(publish(peer,CF_DIB,h))return 1;
    GlobalFree(h);return 0;
}
static int accepts(HWND w,int x,int y)
{
    int floating,landed;
    SendMessage(w,WM_COMMAND,M_PASTE,0);
    floating=window_at(w,1,1)==0;
    drag(w,1,1,x,y);
    drag(w,35,25,35,25);
    landed=window_at(w,x,y)==0&&window_at(w,1,1)==WHITE&&window_at(w,6,6)==0;
    return floating&&landed;
}
static void show_editor(HWND w)
{
    BringWindowToTop(w);UpdateWindow(w);Yield();UpdateWindow(w);
}
static HWND await_editor(LPCSTR caption)
{
    HWND w;
    DWORD start=GetTickCount();
    while(!(w=FindWindow("BrushBench",caption))&&GetTickCount()-start<5000)Yield();
    return w;
}
static int paste_handoff(HWND second,int x,int y)
{
    int floating,committed;
    show_editor(second);
    SendMessage(second,WM_COMMAND,M_PASTE,0L);
    floating=window_at(second,2,2)==0&&window_at(second,4,5)==0;
    drag(second,2,2,x,y);
    drag(second,38,29,38,29);
    committed=window_at(second,x,y)==0&&window_at(second,x+2,y+3)==0;
    SendMessage(second,WM_COMMAND,M_UNDO,0L);
    return floating&&committed&&window_at(second,x,y)==WHITE&&
        window_at(second,x+2,y+3)==WHITE&&window_at(second,6,6)==0;
}
int PASCAL WinMain(HINSTANCE instance,HINSTANCE previous,LPSTR command,int show)
{
    HFILE h;
    RECT area;
    HWND source=0,second=0,peer;
    int first=0,started=0,independent=0,cut=0,after_close=0,shared=0;
    int dib=0,bitmap=0,frombitmap=0,fromdib=0,pass=0;
    char text[245];
    (void)previous;(void)command;(void)show;
    peer=CreateWindow("STATIC","Clipboard witness",WS_POPUP,0,0,1,1,0,0,instance,0);
    if(peer){
        first=WinExec("BRUSH.EXE CCSRC.BMP",SW_SHOWNORMAL);
        if(first>31)source=await_editor("BrushBench - CCSRC.BMP");
        started=WinExec("BRUSH.EXE",SW_SHOWNORMAL);
        if(started>31)second=await_editor("BrushBench - Untitled");
    }
    if(source&&second&&source!=second){
        GetClientRect(source,&area);
        scale=area.right>=2*96+2*LX&&area.bottom>=2*64+LY+7?2:1;
        show_editor(source);
        independent=window_at(source,6,6)==0&&window_at(source,8,9)==0;
        SendMessage(source,WM_COMMAND,M_SELECT,0L);drag(source,4,4,10,10);
        SendMessage(source,WM_COMMAND,M_COPY,0L);
        dib=receive(peer,source,&bitmap);
        SendMessage(source,WM_COMMAND,M_CUT,0L);
        cut=window_at(source,6,6)==WHITE&&window_at(source,8,9)==WHITE;
        SendMessage(source,WM_COMMAND,M_UNDO,0L);
        cut=cut&&window_at(source,6,6)==0&&window_at(source,8,9)==0;
        show_editor(second);
        independent=independent&&window_at(second,6,6)==WHITE&&window_at(second,8,9)==WHITE;
        SendMessage(second,WM_COMMAND,M_PEN,0L);drag(second,6,6,6,6);
        show_editor(source);
        SendMessage(source,WM_CLOSE,0,0L);
        after_close=!FindWindow("BrushBench","BrushBench - CCSRC.BMP")&&
                    !GetClipboardOwner()&&IsClipboardFormatAvailable(CF_DIB)&&IsClipboardFormatAvailable(CF_BITMAP);
        shared=paste_handoff(second,16,13);
        if(offer_bitmap(peer))frombitmap=accepts(second,22,19);
        if(offer_dib(peer))fromdib=accepts(second,26,22);
        PostMessage(second,WM_DESTROY,0L,0L);
    }
    if(peer)DestroyWindow(peer);
    pass=independent&&cut&&after_close&&shared&&dib&&bitmap&&frombitmap&&fromdib;
    h=_lcreat("BBPEER.OK",0);
    if(h!=HFILE_ERROR){
        wsprintf(text,"START_A=%d START_B=%d SCALE=%d\r\nINDEPENDENT=%d\r\nCUT_UNDO=%d\r\nOWNER_EXIT=%d\r\nCROSS_PASTE_UNDO=%d\r\nDIB_TO_PEER=%d\r\nBITMAP_TO_PEER=%d\r\nDIB_FROM_PEER=%d\r\nBITMAP_FROM_PEER=%d\r\nPASS=%d\r\n",
                 first,started,scale,independent,cut,after_close,shared,dib,bitmap,fromdib,frombitmap,pass);
        _lwrite(h,text,lstrlen(text));_lclose(h);
    }
    return !pass;
}
