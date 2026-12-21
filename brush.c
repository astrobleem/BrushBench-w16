#define WINVER 0x0300
#include <windows.h>
#include <string.h>
#include "codec.h"
#include "ids.h"
#include "layout.h"
#include "shapes.h"
#include "bucket.h"
#include "selection.h"
#include "clipboard.h"
#include "spray.h"
#include "polygon.h"
#include "curve.h"
#include "textedit.h"
#include "page.h"
#include "imageunits.h"
#include "monochrome.h"

#ifndef BB_SMOKE
#define BB_SMOKE 0
#endif
#define TEST_BASE (BB_SMOKE==1||BB_SMOKE==4)
#define TEST_PICK (BB_SMOKE==2||BB_SMOKE==4)
#define TEST_VIEW (BB_SMOKE==3||BB_SMOKE==4)
#define TEST_ART (BB_SMOKE==4||BB_SMOKE==5||BB_SMOKE==6)
#define TEST_FORMAT (TEST_BASE||BB_SMOKE==5)
#define TEST_CURVE (BB_SMOKE==4||BB_SMOKE==6||BB_SMOKE==7)
#define TEST_ROUND (BB_SMOKE==4||BB_SMOKE==7)
#define TEST_LASSO (BB_SMOKE==8)
#define TEST_TEXT (BB_SMOKE==9)
#define TEST_STYLE (BB_SMOKE==17)
#define TEST_PAGE (BB_SMOKE==18)
#define TEST_SIZE (BB_SMOKE==19)
#define TEST_COLOR_ERASE (BB_SMOKE==10)
#define TEST_KEY_PEN (BB_SMOKE==11)
#define TEST_RGB (BB_SMOKE==12||BB_SMOKE==13)
#define TEST_PAL (BB_SMOKE==13)
#define TEST_PATTERN (BB_SMOKE==14)
#define TEST_ROLL_PATTERN (BB_SMOKE==15)
#define TEST_CLIP_DESKTOP (BB_SMOKE==16)

#define PATH_LEN 78
#define WIN_TITLE "BrushBench"
#define PICTURE_CLASS "BrushBench Picture"
#define WHITE 0xffffffUL
#define SWATCH_X (LX+130)
#define SWATCH_STEP 9
#define SWATCH_COLS 14
#define SWATCH_TOP 4
#define SWATCH_BOTTOM 16
#define SWATCH_HEIGHT 10
#define SEL_NONE 0
#define SEL_BOX 1
#define SEL_FLOAT 2
#define ZOOM_NONE 0
#define ZOOM_TARGET 1
#define ZOOM_GRID 2
#define ZOOM_PIXELS 8
#define AIR_TIMER 78
#define AIR_INTERVAL 70
#define PATH_OPEN 0
#define PATH_SAVE 1
#define PATH_COPY 2
#define PATH_CUT 3
#define PATH_PASTE 4
#define PATH_GET_COLORS 5
#define PATH_SAVE_COLORS 6
#define PATH_PAGE_FILE 7
#define PAL_HEAD 50
#define PAL_SLOTS 28
#define SOLID_SLOTS 16
#define PAL_BYTES (PAL_HEAD+PAL_SLOTS*4)
#define BB_EXISTS 10
static Image buffers[3],*live=&buffers[0],*loadBuffer=&buffers[2];
#define drawing (*live)
#define undoImage (buffers[1])
#define spare (*loadBuffer)
typedef struct { HFILE file; char name[128]; } Scratch;
static Scratch backing[3];
static int viewX,viewY,viewW,viewH,layoutBusy;
static HINSTANCE instance;
static HWND picture,pictureOwner;
static unsigned pictureSerial;
static BBText words;
static BBPage page;
static unsigned newWidth=BB_NEW_W,newHeight=BB_NEW_H;
static unsigned pictureDpiX,pictureDpiY,pictureUnit=BB_UNIT_IN,draftUnit;
static int newMono,draftMono,monoDrawing;
#if TEST_PAGE
static int pageSmoke,pageSmokeInvalid,pageSmokeError,pageSmokeCancel;
#endif
static int text_drop(HWND);
static int scale=1,tool=M_PEN,ink=0,dirty,undoDirty,canUndo,drag,pathMode;
static int sx,sy,ex,ey,which,whichBack,preview;
static U8 strokeTile[BB_TILE_SIZE],backTile[BB_TILE_SIZE];
static const U8 *strokePattern,*backPattern;
static int airOn,airInside;
static int colorIndex,colorError,colorAxis;
#define KEY_PEN_INSERT 1
#define KEY_PEN_LATCH 2
static int keyPen,keyKnown,keyX,keyY;
static U32 colorFrom,colorTo;
static void replace_visible(HWND);
static void color_cancel(HWND);
static BBVertex poly[BB_POLY_MAX],polyCursor;
static unsigned polyCount;
static int polyHeld;
static BBVertex curve[4];
static int curvePhase,curveHeld;
static int roundHeld,roundX,roundY;
static int round_tool(void){return tool==M_ROUND_BOX||tool==M_ROUND_SOLID;}
static void round_discard(HWND);
static void curve_discard(HWND);
static void poly_discard(HWND);
static int poly_tool(void){return tool==M_POLY||tool==M_POLY_SOLID;}
static unsigned short airState=0xa3b7;
#if TEST_ART
static unsigned airSerial;
#endif
static unsigned currentDepth=8,depthChoice;
static const unsigned bmpDepths[]={1,4,8,24};
static int lineWidth=1,brushShape=BB_TIP_SQUARE,brushPending;
static int smokeBrush=-1,smokeBrushAccept,smokeBrushChecked;
static U32 activeInk,activeBack=WHITE;
static int backgroundInk=1;
static BBBox selection,movedBox;
static BBLasso lasso;
static U8 sourceMask[BB_MASK_BYTES],destMask[BB_MASK_BYTES];
static int lasso_tool(void){return tool==M_SELECT||tool==M_SCISSORS;}
static int selecting,moving,transparent,selState,floatX,floatY,holdX,holdY,selTransform;
static int floatW,floatH,keepSource,resizePick,clearPick,tiltPick,floatSkew,tiltBase;
static int zoomMode,zoomEdited,zoomMini=1,zoomX,zoomY,zoomW,zoomH,priorX,priorY;
static int fitMode,fitW,fitH,fitPriorX,fitPriorY;
static void edit_menu(HWND);
static char path[PATH_LEN],fullTitle[PATH_LEN+25];
static char current[PATH_LEN];
static const char *smoke_path;
static int smoke_transfer;
#if TEST_TEXT
static int smoke_font=-1,smoke_font_ok,smoke_fonts;
#endif
#if TEST_FORMAT
static int smoke_import=1,smoke_error;
static int smoke_depth=-1,smoke_overwrite,smoke_depth_checked;
#endif
#if BB_SMOKE
static void smoke(HWND);
#endif
static void refresh(HWND,const RECT FAR *,int);
static unsigned paintSerial;
#define DEFAULT_SWATCHES {0,0xffffffUL,0x0000ffUL,0x00ff00UL, \
                          0xff0000UL,0x00ffffUL,0xffff00UL,0xff00ffUL, \
                          0xc0c0c0UL,0x808080UL,0x000080UL,0x008080UL, \
                          0x008000UL,0x808000UL,0x800000UL,0x800080UL, \
                          0x80ffffUL,0x408080UL,0x80ff00UL,0x404000UL, \
                          0xffff80UL,0xff8000UL,0xff8080UL,0x804000UL, \
                          0x8000ffUL,0x800040UL,0x4080ffUL,0x004080UL}
static const U32 defaultInks[PAL_SLOTS]=DEFAULT_SWATCHES;
static U32 inks[PAL_SLOTS]=DEFAULT_SWATCHES;
/* Win3.0 PBRUSH Save Colors: preserve the preamble and fourth byte
 * of each color record, even when all 28 RGB swatches are exposed. */
static U8 palData[PAL_BYTES]={
    0x43,28,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc0, 0xc0, 0xc0, 0x00, 0x80, 0x80, 0x80, 0x00,
    0xff, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00,
    0x00, 0xff, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0x80, 0x80, 0x00,
    0x00, 0x00, 0xff, 0x00, 0x00, 0x00, 0x80, 0x00, 0xff, 0x00, 0xff, 0x00, 0x80, 0x00, 0x80, 0x00,
    0xff, 0xff, 0x80, 0x00, 0x80, 0x80, 0x40, 0x00, 0x00, 0xff, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00,
    0x80, 0xff, 0xff, 0x00, 0x00, 0x80, 0xff, 0x00, 0x80, 0x80, 0xff, 0x00, 0x00, 0x40, 0x80, 0x00,
    0xff, 0x00, 0x80, 0x00, 0x40, 0x00, 0x80, 0x00, 0xff, 0x80, 0x40, 0x00, 0x80, 0x40, 0x00, 0x00,
};
static const U8 palSlot[PAL_SLOTS]={1,0,4,8,12,6,10,14,2,3,5,7,9,11,13,15,
                                         16,17,18,19,20,21,22,23,24,25,26,27};
/* 2x2 raster phase lives in document coordinates, not in the swatch,
 * view origin, cursor or stroke. Values are BrushBench solid slots. */
static const U8 defaultTile[PAL_SLOTS-SOLID_SLOTS][4]={
    {5,1,1,5}, {11,9,9,11}, {3,6,6,3}, {0,13,13,0},
    {6,1,1,6}, {4,6,6,4}, {4,1,1,4}, {14,13,13,14},
    {2,7,7,2}, {14,15,15,14}, {2,1,5,2}, {10,11,11,10}
};
static U32 palette_value(int slot){return monoDrawing?bb_mono_rgb(slot):inks[slot];}
/* Pattern-capable tools use both binary phases. Keep the established
 * black fallback for colored tools until their stipple support is explicit. */
static U32 palette_color(int slot)
{
    return monoDrawing?((!bb_mono_patterned(slot)&&bb_mono_light(slot,0,0))?WHITE:0):inks[slot];
}
static int palette_command_id(int slot,int back)
{
    if(monoDrawing&&slot>=2){
        if(slot==2)return back?M_MONO_BG_CHECK:M_MONO_CHECK;
        return (back?M_MONO_BACK_FIRST:M_MONO_INK_FIRST)+slot;
    }
    return (back?M_BG_FIRST:M_FIRST)+slot;
}
static const U8 monoPair[4]={0,1,0,1};
static const U8 *pattern_tile(int slot)
{
    if(monoDrawing)return slot>=0&&slot<PAL_SLOTS&&bb_mono_patterned(slot)?monoPair:0;
    if(slot<SOLID_SLOTS||slot>=PAL_SLOTS||inks[slot]!=defaultInks[slot])return 0;
    return defaultTile[slot-SOLID_SLOTS];
}
static const U8 *pattern_ink(int slot,U8 *indices)
{
    const U8 *tile=pattern_tile(slot);
    U8 index[4];
    int x,y;
    if(!tile)return 0;
    if(monoDrawing){
        index[0]=(U8)bb_color(&drawing,0,1);
        index[1]=(U8)bb_color(&drawing,WHITE,1);
        for(y=0;y<8;y++)for(x=0;x<8;x++)indices[BB_PHASE(x,y)]=index[bb_mono_light(slot,x,y)];
    }else{
        for(x=0;x<4;x++)index[x]=(U8)bb_color(&drawing,defaultInks[tile[x]],1);
        for(y=0;y<8;y++)for(x=0;x<8;x++)indices[BB_PHASE(x,y)]=index[((y&1)<<1)|(x&1)];
    }
    return indices;
}
#if TEST_PAL||TEST_PATTERN
static int palSmokeError,palSmokeCancel;
#endif
static int rgbSlot,rgbBusy,rgbValid;
static U32 rgbDraft;
#if TEST_RGB||TEST_PATTERN
static int rgbSmoke,rgbSmokePass;
static U32 rgbSmokeTarget;
#endif
static void edit_palette(HWND);

static int read_at(void *opaque,U32 off,U8 *data,unsigned len)
{
    HFILE h=*(HFILE*)opaque;
    return _llseek(h,(long)off,0)==(long)off && _lread(h,data,len)==len;
}
static int write_bytes(void *opaque,const U8 *data,unsigned len)
{
    HFILE h=*(HFILE*)opaque;
    return _lwrite(h,(const char FAR*)data,len)==len;
}
static int block_io(void *opaque,U32 pos,U8 *data,unsigned len,int write)
{
    Scratch *t=(Scratch*)opaque;
    if(_llseek(t->file,(long)pos,0)!=(long)pos)return 0;
    return write?_lwrite(t->file,(LPCSTR)data,len)==len:_lread(t->file,data,len)==len;
}
static void close_stores(void)
{
    unsigned i;
    OFSTRUCT info;
    for(i=0;i<3;i++)if(backing[i].name[0]){
        if(backing[i].file!=HFILE_ERROR)_lclose(backing[i].file);
        OpenFile(backing[i].name,&info,OF_DELETE);
        backing[i].name[0]=0;backing[i].file=HFILE_ERROR;
    }
}
static int open_stores(void)
{
    unsigned i;
    for(i=0;i<3;i++){
        backing[i].file=HFILE_ERROR;
        if(!GetTempFileName(0,"BB",0,backing[i].name)){backing[i].name[0]=0;break;}
        backing[i].file=_lopen(backing[i].name,OF_READWRITE);
        if(backing[i].file==HFILE_ERROR)break;
        bb_attach(&buffers[i],&backing[i],block_io);
    }
    if(i==3)return 1;
    close_stores();
    return 0;
}
static void adopt(void)
{
    Image *old=live;
    old->backup=0;
    live=loadBuffer;loadBuffer=old;
    currentDepth=drawing.fileDepth?drawing.fileDepth:8;
    viewX=viewY=0;
    dirty=canUndo=0;
}
static const char FAR *file_ext(const char FAR *name)
{
    const char FAR *ext=0;
    for(;*name;name++){
        if(*name=='.')ext=name;
        else if(*name=='\\'||*name=='/'||*name==':')ext=0;
    }
    return ext;
}
static int msp_name(const char FAR *file)
{
    const char FAR *ext=file_ext(file);
    return ext&&!lstrcmpi(ext,".MSP");
}
static int load_path(Image *doc,const char FAR *file)
{
    const char FAR *ext=file_ext(file);
    long size;
    int format,result;
    HFILE f;
    if(!ext)return BB_UNSUPPORTED;
    if(!lstrcmpi(ext,".BMP"))format=BB_BMP;
    else if(!lstrcmpi(ext,".PCX"))format=BB_PCX;
    else if(!lstrcmpi(ext,".TGA"))format=BB_TGA;
    else if(!lstrcmpi(ext,".MSP"))format=BB_MSP;
    else return BB_UNSUPPORTED;
    f=_lopen(file,OF_READ);
    if(f==HFILE_ERROR)return BB_IO;
    size=_llseek(f,0L,2);
    result=size<0?BB_IO:bb_load(doc,format,&f,read_at,(U32)size);
    _lclose(f);
    return result;
}
static int save_type(const char *file)
{
    const char FAR *ext=file_ext(file);
    if(!ext)return -1;
    if(!lstrcmpi(ext,".BMP"))return BB_BMP;
    if(!lstrcmpi(ext,".PCX"))return BB_PCX;
    return -1;
}
static void save_default(void)
{
    if(msp_name(current)){
        lstrcpy(path,current);
        lstrcpy(path+lstrlen(path)-4,".BMP");
    }else lstrcpy(path,save_type(current)<0?"ART.BMP":current);
}
static int check_new_path(const char *name);
static void delete_path(const char *name);
static int write_image(Image *image,const char *file,int type,unsigned depth,int *created)
{
    HFILE f;
    int result;
    BMPPlan plan;
    if(type<0)return BB_UNSUPPORTED;
    if(!bb_sync(image))return BB_IO;
    if(type==BB_BMP){
        result=bb_plan_bmp(image,depth,&plan);
        if(result!=BB_OK)return result;
    }
    result=check_new_path(file);
    if(result!=BB_OK)return result;
    f=_lcreat(file,0);
    if(f==HFILE_ERROR)return BB_IO;
    if(created)*created=1;
    result=type==BB_PCX?bb_save_pcx(image,&f,write_bytes):bb_write_bmp(image,&plan,&f,write_bytes);
    if(_lclose(f)==HFILE_ERROR)result=BB_IO;
    if(result!=BB_OK){
        delete_path(file);
        if(created)*created=0;
    }
    return result;
}
#if BB_SMOKE
static int save_path(const char *file)
{
    return write_image(&drawing,file,save_type(file),8,0);
}
#endif
static int check_new_path(const char *name)
{
    OFSTRUCT result;
    memset(&result,0,sizeof result);
    if(OpenFile(name,&result,OF_EXIST)!=HFILE_ERROR)return BB_EXISTS;
    return result.nErrCode==2?BB_OK:BB_IO;
}
static void delete_path(const char *name)
{
    OFSTRUCT result;
    OpenFile(name,&result,OF_DELETE);
}
static void title(HWND w)
{
    lstrcpy(fullTitle,WIN_TITLE);
    lstrcat(fullTitle," - ");
    lstrcat(fullTitle,*current?current:"Untitled");
    if(dirty)lstrcat(fullTitle," *");
    SetWindowText(w,fullTitle);
}
static void announce(HWND w,int err)
{
    LPSTR msg;
#if TEST_FORMAT
    if(smoke_path){smoke_error=err;return;}
#endif
    if(err==BB_BAD)msg="Incomplete or invalid image. The current canvas was kept.";
    else if(err==BB_UNSUPPORTED)msg="Unsupported image. Limit: 640 x 480, 256 exact colors. Use BMP, PCX, TGA or MSP.";
    else if(err==BB_COLORS)msg="Too many colors for this BMP depth. Choose a higher depth in Save As. No file was changed.";
    else msg="The file could not be read or written.";
    MessageBox(w,msg,WIN_TITLE,MB_OK|MB_ICONEXCLAMATION);
}
static int discard(HWND w)
{
    return !dirty||MessageBox(w,"Discard unsaved changes?",WIN_TITLE,
                              MB_YESNO|MB_ICONQUESTION)==IDYES;
}
BOOL CALLBACK __export PathDlg(HWND w,UINT msg,WPARAM a,LPARAM info)
{
    (void)info;
    if(msg==WM_INITDIALOG){
        static char *titles[]={"Open image","Save As","Copy To","Cut To File","Paste From",
                               "Get Colors","Save Colors As","Export PostScript"};
        SetWindowText(w,titles[pathMode]);
        SetDlgItemText(w,ID_HINT,pathMode==PATH_PAGE_FILE?"Type a local DOS name ending in .PS:":
                      pathMode>=PATH_GET_COLORS?"Type a DOS path for a Paintbrush .PAL file:":
                      pathMode>=PATH_SAVE&&pathMode<=PATH_CUT?
                      "Type a DOS path ending in .BMP or .PCX:":
                      "Type a DOS path: .BMP, .PCX, .TGA, .MSP");
        if(pathMode>=PATH_GET_COLORS)SendDlgItemMessage(w,ID_EDIT,EM_LIMITTEXT,PATH_LEN-1,0L);
        SetDlgItemText(w,ID_EDIT,smoke_path?smoke_path:path);
#if TEST_PAL||TEST_PATTERN
        if(smoke_path&&(pathMode==PATH_GET_COLORS||pathMode==PATH_SAVE_COLORS)&&palSmokeCancel){
            EndDialog(w,IDCANCEL);return FALSE;
        }
#endif
        if(pathMode==PATH_SAVE){
            CheckRadioButton(w,ID_DEPTH_1,ID_DEPTH_24,ID_DEPTH_FIRST+depthChoice);
#if TEST_FORMAT
            if(smoke_depth>=0){
                SendMessage(w,WM_COMMAND,ID_DEPTH_FIRST+smoke_depth,0);
                smoke_depth_checked=IsDlgButtonChecked(w,ID_DEPTH_FIRST+smoke_depth)!=0;
            }
#endif
        }
#if TEST_PAGE
        if(pathMode==PATH_PAGE_FILE&&pageSmokeCancel){EndDialog(w,IDCANCEL);return FALSE;}
#endif
        if(smoke_path){
            /* EndDialog is valid from WM_INITDIALOG; the native fixture
             * supplies text without relying on a modal queue's idle timing. */
            if(GetDlgItemText(w,ID_EDIT,path,sizeof path))EndDialog(w,IDOK);
            else EndDialog(w,IDCANCEL);
            return FALSE;
        }
        return TRUE;
    }
    if(msg==WM_COMMAND&&pathMode==PATH_SAVE&&a>=ID_DEPTH_1&&a<=ID_DEPTH_24){
        depthChoice=a-ID_DEPTH_FIRST;
        CheckRadioButton(w,ID_DEPTH_1,ID_DEPTH_24,a);
        return TRUE;
    }
    if(msg==WM_COMMAND&&a==IDOK){
        if(!GetDlgItemText(w,ID_EDIT,path,sizeof path))return TRUE;
        EndDialog(w,IDOK);return TRUE;
    }
    if(msg==WM_COMMAND&&a==IDCANCEL){EndDialog(w,IDCANCEL);return TRUE;}
    return FALSE;
}
static int pathdialog(HWND w,int mode)
{
    FARPROC proc=MakeProcInstance((FARPROC)PathDlg,instance);
    int r;
    if(!proc)return 0;
    pathMode=mode;
    if(mode==PATH_SAVE){
        save_default();
        for(depthChoice=0;depthChoice<3&&bmpDepths[depthChoice]!=currentDepth;depthChoice++);
    }else if(mode==PATH_COPY||mode==PATH_CUT)lstrcpy(path,"PICK.BMP");
    else path[0]=0;
    r=DialogBox(instance,MAKEINTRESOURCE(mode==PATH_SAVE?ID_SAVE_PATH:ID_PATH),w,(DLGPROC)proc);
    FreeProcInstance(proc);
    return r==IDOK;
}
static const char pageFile[]="BRUSH.INI",pageGroup[]="Page",pageKey[]="Layout";
static void page_read(void)
{
    char record[BB_PAGE_STORE];
    bb_page_default(&page);
    GetPrivateProfileString(pageGroup,pageKey,"",record,sizeof record,pageFile);
    bb_page_read(record,&page);
}
BOOL CALLBACK __export PageDlg(HWND w,UINT msg,WPARAM command,LPARAM param)
{
    char v[8],record[BB_PAGE_STORE];
    int i,n;
    BBPage draft;
    (void)param;
    if(msg==WM_INITDIALOG){
        SetDlgItemText(w,ID_PAGE_HEAD,page.header);SetDlgItemText(w,ID_PAGE_FOOT,page.footer);
        SendDlgItemMessage(w,ID_PAGE_HEAD,EM_LIMITTEXT,BB_PAGE_TEXT,0);
        SendDlgItemMessage(w,ID_PAGE_FOOT,EM_LIMITTEXT,BB_PAGE_TEXT,0);
        for(i=0;i<4;i++){
            wsprintf(v,"%u.%02u",page.margin[i]/100,page.margin[i]%100);
            SetDlgItemText(w,ID_PAGE_TOP+i,v);
            SendDlgItemMessage(w,ID_PAGE_TOP+i,EM_LIMITTEXT,5,0);
        }
        CheckRadioButton(w,ID_PAGE_PORTRAIT,ID_PAGE_LANDSCAPE,ID_PAGE_PORTRAIT+page.landscape);
#if TEST_PAGE
        if(pageSmoke){
            SetDlgItemText(w,ID_PAGE_HEAD,pageSmoke==2?"different":"HEAD (<) %");
            SetDlgItemText(w,ID_PAGE_FOOT,"FOOT >");
            SetDlgItemText(w,ID_PAGE_TOP,pageSmoke==3?"9.99":"0.75");
            SetDlgItemText(w,ID_PAGE_BOTTOM,"1.25");SetDlgItemText(w,ID_PAGE_LEFT,"0.90");
            SetDlgItemText(w,ID_PAGE_RIGHT,"0.60");
            SendMessage(w,WM_COMMAND,ID_PAGE_LANDSCAPE,0);
            SendMessage(w,WM_COMMAND,pageSmoke==2?IDCANCEL:IDOK,0);
            if(pageSmoke==3)EndDialog(w,IDCANCEL);
            return FALSE;
        }
#endif
        return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    if(command==ID_PAGE_PORTRAIT||command==ID_PAGE_LANDSCAPE){
        CheckRadioButton(w,ID_PAGE_PORTRAIT,ID_PAGE_LANDSCAPE,command);return TRUE;
    }
    if(command==IDCANCEL){EndDialog(w,IDCANCEL);return TRUE;}
    if(command==IDOK){
        memset(&draft,0,sizeof draft);
        GetDlgItemText(w,ID_PAGE_HEAD,draft.header,sizeof draft.header);
        GetDlgItemText(w,ID_PAGE_FOOT,draft.footer,sizeof draft.footer);
        draft.landscape=IsDlgButtonChecked(w,ID_PAGE_LANDSCAPE)!=0;
        for(i=0;i<4;i++){
            GetDlgItemText(w,ID_PAGE_TOP+i,v,sizeof v);
            n=bb_page_number(v);
            if(n<0)goto invalid;
            draft.margin[i]=n;
        }
        if(!bb_page_valid(&draft))goto invalid;
        bb_page_record(&draft,record);
        if(!WritePrivateProfileString(pageGroup,pageKey,record,pageFile)){
            SetDlgItemText(w,ID_PAGE_STATUS,"Could not save the page settings.");return TRUE;
        }
        page=draft;EndDialog(w,IDOK);return TRUE;
invalid:
#if TEST_PAGE
        ++pageSmokeInvalid;
#endif
        SetDlgItemText(w,ID_PAGE_STATUS,"Use printable text and margins that fit on the page.");
        return TRUE;
    }
    return FALSE;
}
static void page_setup(HWND w)
{
    FARPROC f=MakeProcInstance((FARPROC)PageDlg,instance);
    if(!f)return;
    page_read();
    DialogBox(instance,MAKEINTRESOURCE(ID_PAGE_SETUP),w,(DLGPROC)f);
    FreeProcInstance(f);
}
static void page_export(HWND w)
{
    HFILE f;
    int result;
    if(words.active||selState==SEL_FLOAT||polyCount||curvePhase||drag||roundHeld||zoomMode){
        MessageBox(w,"Finish or cancel the active edit before exporting.",WIN_TITLE,MB_OK);
        return;
    }
    if(!pathdialog(w,PATH_PAGE_FILE))return;
    page_read();
    result=bb_page_name(path)?check_new_path(path):BB_UNSUPPORTED;
    if(result==BB_OK){
        f=_lcreat(path,0);
        if(f==HFILE_ERROR)result=BB_IO;
        else{
            result=bb_page_write(&page,&drawing,&f,write_bytes);
            if(_lclose(f)==HFILE_ERROR)result=BB_IO;
            if(result!=BB_OK)delete_path(path);
        }
    }
#if TEST_PAGE
    pageSmokeError=result;
    if(smoke_path)return;
#endif
    if(result!=BB_OK)
        MessageBox(w,result==BB_EXISTS?"That file exists; no output was replaced.":
                   result==BB_UNSUPPORTED?"Use a local DOS name ending in .PS, for example PRINT.PS.":
                   "Could not write the PostScript output.",WIN_TITLE,MB_OK|MB_ICONEXCLAMATION);
}
static const char pictureGroup[]="Image",pictureSizeKey[]="NewSize";
static void picture_attributes_read(void)
{
    char record[12],*height;
    U32 x,y;
    unsigned n=GetPrivateProfileString(pictureGroup,pictureSizeKey,"",record,sizeof record,pageFile);
    if(!n||n>=sizeof record-1||!(height=strchr(record,'x')))return;
    *height++=0;
    x=bb_unit_parse(record,BB_UNIT_PEL);y=bb_unit_parse(height,BB_UNIT_PEL);
    if(x&&x<=BB_W&&y&&y<=BB_H){newWidth=(unsigned)x;newHeight=(unsigned)y;}
}
static int picture_physical(void)
{
    return bb_unit_dpi(pictureDpiX)&&bb_unit_dpi(pictureDpiY);
}
static void picture_notice(HWND w)
{
    char text[72];
    if(picture_physical())
        wsprintf(text,"Logical DPI: %u x %u. Defaults apply to File > New.",pictureDpiX,pictureDpiY);
    else lstrcpy(text,"Logical DPI unavailable. Pels apply to File > New.");
    SetDlgItemText(w,ID_IMAGE_STATUS,text);
}
static void picture_values(HWND w,unsigned x,unsigned y)
{
    char text[16];
    int i;
    for(i=0;i<2;i++){
        unsigned value=i?y:x;
        if(draftUnit==BB_UNIT_PEL)wsprintf(text,"%u",value);
        else wsprintf(text,"%u.%02u",value/100,value%100);
        SetDlgItemText(w,ID_IMAGE_W+i,text);
    }
    CheckRadioButton(w,ID_IMAGE_IN,ID_IMAGE_PEL,ID_IMAGE_IN+draftUnit);
    picture_notice(w);
}
static U32 picture_value(HWND w,int id)
{
    char number[12];
    unsigned n=GetDlgItemText(w,id,number,sizeof number);
    return n&&n<sizeof number-1?bb_unit_parse(number,draftUnit):BB_UNIT_BAD;
}
BOOL CALLBACK __export AttributesDlg(HWND w,UINT msg,WPARAM a,LPARAM b)
{
    unsigned x,y,next;
    (void)b;
    if(msg==WM_INITDIALOG){
        draftUnit=picture_physical()?pictureUnit:BB_UNIT_PEL;
        draftMono=newMono;
        CheckRadioButton(w,ID_IMAGE_MONO,ID_IMAGE_COLOR,draftMono?ID_IMAGE_MONO:ID_IMAGE_COLOR);
        if(!picture_physical()){
            EnableWindow(GetDlgItem(w,ID_IMAGE_IN),FALSE);
            EnableWindow(GetDlgItem(w,ID_IMAGE_CM),FALSE);
        }
        picture_values(w,bb_unit_convert(newWidth,BB_UNIT_PEL,draftUnit,pictureDpiX,1),
                         bb_unit_convert(newHeight,BB_UNIT_PEL,draftUnit,pictureDpiY,1));
        return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    if(a==IDCANCEL){EndDialog(w,IDCANCEL);return TRUE;}
    if(a==ID_IMAGE_MONO||a==ID_IMAGE_COLOR){
        draftMono=a==ID_IMAGE_MONO;
        CheckRadioButton(w,ID_IMAGE_MONO,ID_IMAGE_COLOR,a);
        return TRUE;
    }
    if(a==ID_IMAGE_DEFAULT){
        /* Reset exactly, not through a rounded physical representation. */
        draftUnit=BB_UNIT_PEL;picture_values(w,BB_NEW_W,BB_NEW_H);
        return TRUE;
    }
    if(a>=ID_IMAGE_IN&&a<=ID_IMAGE_PEL){
        next=a-ID_IMAGE_IN;
        if(next==draftUnit)return TRUE;
        if(next!=BB_UNIT_PEL&&!picture_physical())return TRUE;
        x=bb_unit_convert(picture_value(w,ID_IMAGE_W),draftUnit,next,pictureDpiX,1);
        y=bb_unit_convert(picture_value(w,ID_IMAGE_H),draftUnit,next,pictureDpiY,1);
        if(x==BB_UNIT_SHIFT_LIMIT||y==BB_UNIT_SHIFT_LIMIT){
            SetDlgItemText(w,ID_IMAGE_STATUS,"Enter two numeric dimensions before switching units.");
            CheckRadioButton(w,ID_IMAGE_IN,ID_IMAGE_PEL,ID_IMAGE_IN+draftUnit);
        }else{draftUnit=next;picture_values(w,x,y);}
        return TRUE;
    }
    if(a!=IDOK)return FALSE;
    x=bb_unit_convert(picture_value(w,ID_IMAGE_W),draftUnit,BB_UNIT_PEL,pictureDpiX,0);
    y=bb_unit_convert(picture_value(w,ID_IMAGE_H),draftUnit,BB_UNIT_PEL,pictureDpiY,0);
    if(!x||x>BB_W||!y||y>BB_H){
        SetDlgItemText(w,ID_IMAGE_STATUS,"Result must fit 1-640 by 1-480 pels.");
        return TRUE;
    }
    newWidth=x;newHeight=y;pictureUnit=draftUnit;newMono=draftMono;
    EndDialog(w,IDOK);
    return TRUE;
}
static void picture_attributes(HWND w)
{
    char record[12];
    unsigned oldWidth=newWidth,oldHeight=newHeight;
    FARPROC f=MakeProcInstance((FARPROC)AttributesDlg,instance);
    HDC dc;
    int result;
    if(!f)return;
    pictureDpiX=pictureDpiY=0;
    dc=GetDC(w);
    if(dc){
        pictureDpiX=GetDeviceCaps(dc,LOGPIXELSX);pictureDpiY=GetDeviceCaps(dc,LOGPIXELSY);
        ReleaseDC(w,dc);
    }
    result=DialogBox(instance,MAKEINTRESOURCE(ID_IMAGE_ATTRIBUTES),w,(DLGPROC)f);
    FreeProcInstance(f);
    if(result!=IDOK||(oldWidth==newWidth&&oldHeight==newHeight))return;
    wsprintf(record,"%ux%u",newWidth,newHeight);
    if(!WritePrivateProfileString(pictureGroup,pictureSizeKey,record,pageFile))
        MessageBox(w,"These settings apply until BrushBench exits.",WIN_TITLE,MB_OK|MB_ICONEXCLAMATION);
}
static int bounded(int x,int n){return x<0?0:x>n?n:x;}
static void resize(HWND w)
{
    RECT r,actual;
    int pass;
    if(layoutBusy||!drawing.w||!drawing.h)return;
    layoutBusy=1;
    if(fitMode){
        int maxW,maxH;
        SetScrollRange(w,SB_HORZ,0,0,FALSE);
        SetScrollRange(w,SB_VERT,0,0,FALSE);
        GetClientRect(w,&r);
        maxW=r.right-LX-2;maxH=r.bottom-LY-2;
        if(maxW<1)maxW=1;if(maxH<1)maxH=1;
        fitW=drawing.w;fitH=drawing.h;
        if(fitW>maxW||fitH>maxH){
            if((U32)maxW*fitH<=(U32)maxH*fitW){
                fitH=(int)((U32)fitH*maxW/fitW);fitW=maxW;
            }else{
                fitW=(int)((U32)fitW*maxH/fitH);fitH=maxH;
            }
            if(!fitW)fitW=1;if(!fitH)fitH=1;
        }
        viewX=viewY=0;viewW=drawing.w;viewH=drawing.h;scale=1;
        refresh(w,0,TRUE);layoutBusy=0;return;
    }
    /* Win3 USER changes the client extent when a range creates/removes a
     * bar. Re-measure that extent before using the far viewport edge. */
    for(pass=0;pass<3;pass++){
        GetClientRect(w,&r);
        scale=ZOOM_PIXELS;
        if(zoomMode!=ZOOM_GRID){
            scale=2;
            if(r.right<2*(int)drawing.w+2*LX ||
               r.bottom<2*(int)drawing.h+LY+7)scale=1;
        }
        viewW=bounded((r.right-LX-2)/scale,(int)drawing.w);
        viewH=bounded((r.bottom-LY-2)/scale,(int)drawing.h);
        if(!viewW)viewW=1;if(!viewH)viewH=1;
        SetScrollRange(w,SB_HORZ,0,drawing.w-viewW,FALSE);
        SetScrollRange(w,SB_VERT,0,drawing.h-viewH,FALSE);
        GetClientRect(w,&actual);
        if(actual.right==r.right&&actual.bottom==r.bottom)break;
    }
    viewX=bounded(viewX,(int)drawing.w-viewW);
    viewY=bounded(viewY,(int)drawing.h-viewH);
    SetScrollPos(w,SB_HORZ,viewX,TRUE);
    SetScrollPos(w,SB_VERT,viewY,TRUE);
    refresh(w,0,TRUE);
    layoutBusy=0;
}
static void scroll_canvas(HWND w,int bar,WORD msg,LPARAM pos)
{
    int *origin=bar==SB_HORZ?&viewX:&viewY;
    int shown=bar==SB_HORZ?viewW:viewH;
    int limit=(bar==SB_HORZ?drawing.w:drawing.h)-shown;
    int next=*origin;
    if(drag||fitMode)return;
    switch(msg){
    case SB_LINEUP:next-=8;break;
    case SB_LINEDOWN:next+=8;break;
    case SB_PAGEUP:next-=shown;break;
    case SB_PAGEDOWN:next+=shown;break;
    case SB_THUMBPOSITION:case SB_THUMBTRACK:next=LOWORD(pos);break;
    case SB_TOP:next=0;break;
    case SB_BOTTOM:next=limit;break;
    default:return;
    }
    next=bounded(next,limit);
    if(*origin!=next){*origin=next;SetScrollPos(w,bar,next,TRUE);refresh(w,0,TRUE);}
}
static int remember(void)
{
    if(drawing.error||!bb_prepare_undo(&drawing,&undoImage))return 0;
    undoDirty=dirty;canUndo=1;
    return 1;
}
static int fit_edge(int src,int extent,int real)
{
    long position=(long)src*extent;
    if(position>0)position+=real-1;
    return (int)(position/real);
}
static void damage_rect(RECT *r)
{
    int x0=bounded(r->left-viewX,viewW),y0=bounded(r->top-viewY,viewH);
    int x1=bounded(r->right-viewX,viewW),y1=bounded(r->bottom-viewY,viewH);
    if(fitMode){
        int left=fit_edge(x0,fitW,drawing.w),top=fit_edge(y0,fitH,drawing.h);
        int right=fit_edge(x1,fitW,drawing.w),bottom=fit_edge(y1,fitH,drawing.h);
        if(x0<x1&&right==left&&right<fitW)right++;
        if(y0<y1&&bottom==top&&bottom<fitH)bottom++;
        SetRect(r,LX+left,LY+top,LX+right,LY+bottom);
    }else SetRect(r,LX+x0*scale,LY+y0*scale,LX+x1*scale,LY+y1*scale);
}
static int sgn(int x){return (x>0)-(x<0);}
static int absval(int x){return x<0?-x:x;}
static void stroke(HWND w,int x,int y,int tx,int ty)
{
    RECT r;
    int dx=absval(tx-x),dy=-absval(ty-y),e=dx+dy;
    int ix=sgn(tx-x),iy=sgn(ty-y);
    int repeat=1,size=(tool==M_BRUSH||tool==M_ERASE||tool==M_LINE)?lineWidth:1;
    int low=-(size/2),high=low+size-1,tip=tool==M_BRUSH?brushShape:BB_TIP_SQUARE;
    SetRect(&r,(x<tx?x:tx)+low,(y<ty?y:ty)+low,
               (x>tx?x:tx)+1+high,(y>ty?y:ty)+1+high);
    damage_rect(&r);
    while(repeat){
        int d=2*e;
        if(!bb_stamp_pattern(&drawing,tip,size,x,y,(unsigned)which,strokePattern)){announce(w,BB_IO);return;}
        repeat=x!=tx||y!=ty;
        if(d>=dy){e+=dy;x+=ix;}
        if(d<=dx){e+=dx;y+=iy;}
    }
    if(!dirty){dirty=1;title(w);}
    refresh(w,&r,FALSE);
}
static int prepare_replace(void *unused)
{
    (void)unused;
    if(colorIndex>=0)return colorIndex;
    if(drawing.n==256&&bb_color(&drawing,colorTo,0)<0){colorError=BB_COLORS;return -1;}
    if(!remember())return -1;
    colorIndex=bb_color(&drawing,colorTo,0);
    return colorIndex;
}
static int replace_area(const RECT FAR *r)
{
    return bb_replace_rect(&drawing,r->left,r->top,r->right,r->bottom,colorFrom,prepare_replace,0);
}
static void color_reset(void)
{
    colorFrom=activeInk;colorTo=activeBack;colorIndex=-1;colorError=BB_IO;colorAxis=0;
}
static void color_cancel(HWND w)
{
    if(colorIndex>=0&&bb_apply_undo(&drawing,&undoImage)){dirty=undoDirty;canUndo=0;}
    drawing.backup=0;colorIndex=-1;
    if(drag){drag=0;ReleaseCapture();}
    title(w);refresh(w,0,FALSE);
}
static void color_failed(HWND w)
{
    color_cancel(w);
    if(colorError==BB_COLORS)
        MessageBox(w,"The canvas palette is full. Its pixels were not changed.",WIN_TITLE,MB_OK|MB_ICONEXCLAMATION);
    else announce(w,colorError);
}
static void color_track(HWND w,int x,int y,WPARAM keys)
{
    RECT dab,changed;
    int result,any=0,lo=lineWidth/2,hi=lineWidth-lo;
    int a=ex,b=ey,dx,dy,e,ix,iy;
    if((keys&MK_SHIFT)&&!colorAxis&&(x!=sx||y!=sy))
        colorAxis=absval(x-sx)>=absval(y-sy)?1:2;
    if(colorAxis==1)y=sy;
    if(colorAxis==2)x=sx;
    dx=absval(x-a);dy=-absval(y-b);e=dx+dy;ix=sgn(x-a);iy=sgn(y-b);
    SetRect(&changed,(x<a?x:a)-lo,(y<b?y:b)-lo,(x>a?x:a)+hi,(y>b?y:b)+hi);
    for(;;){
        int d=2*e;
        SetRect(&dab,a-lo,b-lo,a+hi,b+hi);
        result=replace_area(&dab);
        if(result<0){color_failed(w);return;}
        any|=result;
        if(a==x&&b==y)break;
        if(d>=dy){e+=dy;a+=ix;}
        if(d<=dx){e+=dx;b+=iy;}
    }
    ex=x;ey=y;
    if(any){
        if(!dirty){dirty=1;title(w);}
        damage_rect(&changed);refresh(w,&changed,FALSE);
    }
}
static void replace_visible(HWND w)
{
    RECT r;
    int result;
    if(fitMode||zoomMode||activeInk==activeBack)return;
    color_reset();
    SetRect(&r,viewX,viewY,viewX+viewW,viewY+viewH);
    result=replace_area(&r);
    if(result<0){color_failed(w);return;}
    drawing.backup=0;colorIndex=-1;
    if(result){dirty=1;title(w);refresh(w,0,FALSE);}
}
static void stop_air(HWND w)
{
    if(airOn)KillTimer(w,AIR_TIMER);
    airOn=airInside=0;
}
static void spray(HWND w)
{
    RECT r;
    int result,before=lineWidth/2,after=lineWidth-before;
    if(!airOn||!airInside)return;
    result=bb_spray(&drawing,ex,ey,lineWidth,(unsigned)which,&airState);
    if(result<0){
        stop_air(w);
        if(bb_apply_undo(&drawing,&undoImage)){dirty=undoDirty;canUndo=0;}
        drawing.backup=0;drag=0;ReleaseCapture();
        refresh(w,0,TRUE);title(w);announce(w,BB_IO);
        return;
    }
    if(!result)return;
    if(!dirty){dirty=1;title(w);}
    SetRect(&r,ex-before,ey-before,ex+after,ey+after);
    damage_rect(&r);refresh(w,&r,FALSE);
}
static int point(LPARAM p,int *x,int *y,int clip)
{
    int a=(short)LOWORD(p)-LX,b=(short)HIWORD(p)-LY;
    if(fitMode){
        if(!clip&&(a<0||b<0||a>=fitW||b>=fitH))return 0;
        *x=(int)((U32)bounded(a,fitW-1)*drawing.w/fitW);
        *y=(int)((U32)bounded(b,fitH-1)*drawing.h/fitH);
        return 1;
    }
    if(!clip&&(a<0||b<0||a>=scale*viewW||b>=scale*viewH))return 0;
    *x=viewX+bounded(a/scale,viewW-1);
    *y=viewY+bounded(b/scale,viewH-1);
    return 1;
}
static int keyboard_available(void)
{
    return tool==M_PEN&&!drag&&!fitMode&&!zoomMode&&viewW>0&&viewH>0;
}
static void keyboard_aim(HWND w)
{
    POINT p;
    int x,y;
    if(keyKnown){
        keyX=viewX+bounded(keyX-viewX,viewW-1);
        keyY=viewY+bounded(keyY-viewY,viewH-1);
        return;
    }
    GetCursorPos(&p);ScreenToClient(w,&p);
    if(point(MAKELONG(p.x,p.y),&x,&y,0)){keyX=x;keyY=y;}
    else{keyX=viewX+viewW/2;keyY=viewY+viewH/2;}
    keyKnown=1;
}
static void keyboard_cursor(HWND w)
{
    POINT p;
    p.x=LX+(keyX-viewX)*scale;p.y=LY+(keyY-viewY)*scale;
    ClientToScreen(w,&p);SetCursorPos(p.x,p.y);
}
static void keyboard_label(HWND w)
{
    RECT band;
    CheckMenuItem(GetMenu(w),M_KEY_PEN,keyPen?MF_CHECKED:MF_UNCHECKED);
    SetRect(&band,LX,0,LX+91,LY);
    refresh(w,&band,FALSE);
}
static void keyboard_stop(HWND w)
{
    if(!keyPen)return;
    keyPen=0;drawing.backup=0;keyboard_label(w);
}
static void keyboard_start(HWND w,int mode)
{
    if(!keyboard_available()||keyPen)return;
    keyboard_aim(w);
    if(!remember()){announce(w,BB_IO);return;}
    keyPen=mode;strokePattern=pattern_ink(ink,strokeTile);
    which=strokePattern?strokeTile[0]:bb_color(&drawing,activeInk,1);
    keyboard_cursor(w);
    stroke(w,keyX,keyY,keyX,keyY);
    keyboard_label(w);
}
static void keyboard_toggle(HWND w,int mode)
{
    if(keyPen)keyboard_stop(w);
    else keyboard_start(w,mode);
}
static void keyboard_move(HWND w,WPARAM key)
{
    int x,y,pan=0;
    keyboard_aim(w);
    x=keyX;y=keyY;
    if(key==VK_LEFT&&x>0)--keyX;
    if(key==VK_RIGHT&&x+1<drawing.w)++keyX;
    if(key==VK_UP&&y>0)--keyY;
    if(key==VK_DOWN&&y+1<drawing.h)++keyY;
    if(keyX<viewX||keyX>=viewX+viewW){
        viewX=keyX<viewX?keyX:keyX-viewW+1;
        SetScrollPos(w,SB_HORZ,viewX,TRUE);pan=1;
    }
    if(keyY<viewY||keyY>=viewY+viewH){
        viewY=keyY<viewY?keyY:keyY-viewH+1;
        SetScrollPos(w,SB_VERT,viewY,TRUE);pan=1;
    }
    if(pan)refresh(w,0,TRUE);
    if(keyPen&&(x!=keyX||y!=keyY))stroke(w,x,y,keyX,keyY);
    keyboard_cursor(w);
}
static int hit_box(const BBBox *b,int x,int y)
{
    return x>=b->left&&x<b->right&&y>=b->top&&y<b->bottom;
}
static void sel_bounds(BBBox *b)
{
    if(selState==SEL_FLOAT){
        int bottomSkew=bb_pick_skew(floatH-1,floatH,floatSkew);
        b->left=floatX+(bottomSkew<0?bottomSkew:0);
        b->top=floatY;
        b->right=floatX+floatW+(bottomSkew>0?bottomSkew:0);
        b->bottom=floatY+floatH;
    }else *b=selection;
}
static void sel_draw(HWND w,const BBBox *old)
{
    BBBox b;
    RECT r;
    if(selState)sel_bounds(&b);
    else if(old)b=*old;
    else return;
    if(old){
        if(old->left<b.left)b.left=old->left;
        if(old->top<b.top)b.top=old->top;
        if(old->right>b.right)b.right=old->right;
        if(old->bottom>b.bottom)b.bottom=old->bottom;
    }
    if(moving){
        if(movedBox.left<b.left)b.left=movedBox.left;
        if(movedBox.top<b.top)b.top=movedBox.top;
        if(movedBox.right>b.right)b.right=movedBox.right;
        if(movedBox.bottom>b.bottom)b.bottom=movedBox.bottom;
    }
    SetRect(&r,b.left,b.top,b.right,b.bottom);
    damage_rect(&r);
    refresh(w,&r,FALSE);
}
static int float_left(int y)
{
    return floatX+bb_pick_skew(y-floatY,floatH,floatSkew);
}
static void composite_masks(int y,int paste)
{
    if(!lasso.n)return;
    if(moving&&!keepSource&&y>=movedBox.top&&y<movedBox.bottom)
        bb_lasso_row(&lasso,y,movedBox.left,spare.w,sourceMask);
    if(paste)
        bb_lasso_row(&lasso,movedBox.top+bb_pick_coord(y-floatY,floatH,spare.h,selTransform&BB_FLIP_V),
                     movedBox.left,spare.w,destMask);
}
static int inside_lasso(int x,int y)
{
    if(!lasso.n||selecting==5)return 1;
    if(selState==SEL_FLOAT){
        U8 bits[BB_MASK_BYTES];
        bb_lasso_row(&lasso,movedBox.top+bb_pick_coord(y-floatY,floatH,spare.h,selTransform&BB_FLIP_V),
                     movedBox.left,spare.w,bits);
        x=bb_pick_coord(x-float_left(y),floatW,spare.w,selTransform&BB_FLIP_H);
        return bb_mask_bit(bits,x)!=0;
    }
    bb_lasso_row(&lasso,y,selection.left,selection.right-selection.left,sourceMask);
    x-=selection.left;return bb_mask_bit(sourceMask,x)!=0;
}
static U32 composite(const U8 *base,const U8 *paste,int x,int y)
{
    if(paste){
        int px=x-float_left(y);
        if(px>=0&&px<floatW){
            int q=bb_pick_coord(px,floatW,spare.w,selTransform&BB_FLIP_H);
            unsigned i=paste[q];
            if(i<spare.n&&(!lasso.n||bb_mask_bit(destMask,q))){
                U32 color=bb_pick_color(spare.rgb[i],selTransform);
                if(!transparent||color!=activeBack)return color;
            }
        }
    }
    if(selState==SEL_FLOAT&&moving&&!keepSource&&hit_box(&movedBox,x,y)){
        int q=x-movedBox.left;
        if(!lasso.n||bb_mask_bit(sourceMask,q))return activeBack;
    }
    return drawing.rgb[base[x]];
}
/* Draw display samples without modifying the source pixels, selection,
 * document palette, viewport, or undo. Horizontal division is per column
 * interval rather than per pixel on an 8086. */
static void picture_pixels(HDC h,const RECT FAR *damage,int dx,int dy,int dw,int dh,
                           int ix,int iy,int iw,int ih)
{
    HBRUSH own=0;
    RECT r;
    int x,y,sx,sy,next,left,right,top,bottom,base,rem,step;
    U32 first,last=0xffffffffUL,color;
    if(dw<1||dh<1||iw<1||ih<1)return;
    left=bounded(damage->left-dx,dw);right=bounded(damage->right-dx,dw);
    top=bounded(damage->top-dy,dh);bottom=bounded(damage->bottom-dy,dh);
    first=(U32)left*iw;base=(int)(first/dw);rem=(int)(first%dw);
    step=iw/dw;
    for(y=top;y<bottom;y++){
        U8 *row,*paste=0;
        int xr=rem,fx=iw%dw,over=0;
        sy=iy+(dh==ih?y:(int)((U32)y*ih/dh));
        row=bb_row(&drawing,sy,0);
        if(!row)break;
        if(selState==SEL_FLOAT&&sy>=floatY&&sy<floatY+floatH)
            paste=bb_row(&spare,bb_pick_coord(sy-floatY,floatH,spare.h,selTransform&BB_FLIP_V),0);
        over=paste||(moving&&!keepSource&&sy>=movedBox.top&&sy<movedBox.bottom);
        if(over)composite_masks(sy,paste!=0);
        sx=ix+base;
        for(x=left;x<right;x=next){
            if(over)color=composite(row,paste,sx,sy);
            else color=drawing.rgb[row[sx]];
            next=x;
            do{
                sx+=step;xr+=fx;
                if(xr>=dw){sx++;xr-=dw;}
                ++next;
            }while(next<right&&color==(over?composite(row,paste,sx,sy):drawing.rgb[row[sx]]));
            if(color!=last){
                HBRUSH b=CreateSolidBrush(color);
                if(!b)continue;
                if(own)DeleteObject(own);
                own=b;last=color;
            }
            SetRect(&r,dx+x,dy+y,dx+next,dy+y+1);FillRect(h,&r,own);
        }
    }
    if(own)DeleteObject(own);
}
static void draw_picture(HWND w,HDC h,const RECT FAR *damage)
{
    RECT r;
    int width,height;
    GetClientRect(w,&r);
    FillRect(h,damage,GetStockObject(WHITE_BRUSH));
    width=bounded(r.right,drawing.w);height=bounded(r.bottom,drawing.h);
    picture_pixels(h,damage,0,0,width,height,0,0,width,height);
}
static void close_picture(HWND w)
{
    DestroyWindow(w);
    if(pictureOwner&&IsWindow(pictureOwner)){
        SetActiveWindow(pictureOwner);
        SetFocus(pictureOwner);
        refresh(pictureOwner,0,TRUE);
    }
    pictureOwner=0;
}
long CALLBACK __export PictureWnd(HWND w,UINT msg,WPARAM a,LPARAM b)
{
    PAINTSTRUCT p;
    HDC h;
    switch(msg){
    case WM_PAINT:
        h=BeginPaint(w,&p);
        if(h){++pictureSerial;draw_picture(w,h,&p.rcPaint);EndPaint(w,&p);}
        return 0;
    case WM_KEYDOWN:
        if(a==VK_ESCAPE)close_picture(w);
        return 0;
    case WM_SYSKEYDOWN:return 0;
    case WM_CLOSE:case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:case WM_MBUTTONDOWN:
        close_picture(w);return 0;
    case WM_DESTROY:
        picture=0;return 0;
    }
    return DefWindowProc(w,msg,a,b);
}
static void view_picture(HWND w)
{
    HDC h;
    RECT r;
    unsigned before=pictureSerial;
    if(picture)return;
    picture=CreateWindow(PICTURE_CLASS,"",WS_POPUP,0,0,GetSystemMetrics(SM_CXSCREEN),
                         GetSystemMetrics(SM_CYSCREEN),w,0,instance,0);
    if(!picture)return;
    pictureOwner=w;
    ShowWindow(picture,SW_SHOWNORMAL);
    SetActiveWindow(picture);
    SetFocus(picture);
    InvalidateRect(picture,0,TRUE);
    UpdateWindow(picture);
    if(before==pictureSerial&&(h=GetDC(picture))!=0){
        GetClientRect(picture,&r);draw_picture(picture,h,&r);ReleaseDC(picture,h);
    }
}
static int project_pick_x(int x)
{
    return LX+(fitMode?fit_edge(x,fitW,drawing.w):(x-viewX)*scale);
}
static int unproject_pick_y(int y)
{
    if(fitMode)return (int)((U32)(y-LY)*drawing.h/fitH);
    return viewY+(y-LY)/scale;
}
typedef struct {HDC dc;RECT clip;unsigned step;int solid;} LassoPaint;
static int lasso_pixel(void *opaque,int x,int y)
{
    LassoPaint *p=(LassoPaint*)opaque;
    RECT dot;
    unsigned step=p->step++;
    if(x>=p->clip.left&&y>=p->clip.top&&x<p->clip.right&&y<p->clip.bottom){
        SetRect(&dot,x,y,x+1,y+1);
        FillRect(p->dc,&dot,GetStockObject(!p->solid&&(step&2)?WHITE_BRUSH:BLACK_BRUSH));
    }
    return 1;
}
static BBVertex lasso_vertex(unsigned i)
{
    BBVertex p=lasso.v[i];
    if(selState==SEL_FLOAT){
        int x=p.x-movedBox.left,y=p.y-movedBox.top;
        if(selTransform&BB_FLIP_H)x=spare.w-1-x;
        if(selTransform&BB_FLIP_V)y=spare.h-1-y;
        y=(int)((long)y*floatH/spare.h);
        p.y=floatY+y;p.x=float_left(p.y)+(int)((long)x*floatW/spare.w);
    }
    p.x=project_pick_x(p.x);
    p.y=LY+(fitMode?fit_edge(p.y,fitH,drawing.h):(p.y-viewY)*scale);
    return p;
}
static void lasso_border(HDC dc,const RECT FAR *area,int width,int height)
{
    LassoPaint paint;
    BBVertex a,b;
    unsigned i,end=lasso.n+(selecting!=5);
    paint.dc=dc;paint.step=0;paint.solid=selecting==5;
    paint.clip.left=area->left>LX?area->left:LX;
    paint.clip.top=area->top>LY?area->top:LY;
    paint.clip.right=area->right<LX+width?area->right:LX+width;
    paint.clip.bottom=area->bottom<LY+height?area->bottom:LY+height;
    if(lasso.n<2)return;
    a=lasso_vertex(0);
    for(i=1;i<end;i++,a=b){
        b=lasso_vertex(i==lasso.n?0:i);
        if((a.x<paint.clip.left&&b.x<paint.clip.left)||
           (a.y<paint.clip.top&&b.y<paint.clip.top)||
           (a.x>=paint.clip.right&&b.x>=paint.clip.right)||
           (a.y>=paint.clip.bottom&&b.y>=paint.clip.bottom)){
            unsigned w=absval(b.x-a.x),h=absval(b.y-a.y);
            paint.step+=(w>h?w:h)+(i==1);
        }else bb_edge(a,b,i>1,&paint,lasso_pixel);
    }
}
static void selection_edge(HDC h,const RECT FAR *area)
{
    BBBox b;
    RECT r;
    int l,t,rr,bb,x,y,i,visibleW=scale*viewW,visibleH=scale*viewH;
    int tilted=selState==SEL_FLOAT&&floatSkew!=0;
    if(selState&&lasso.n){lasso_border(h,area,fitMode?fitW:visibleW,fitMode?fitH:visibleH);return;}
    if(selState)sel_bounds(&b);
    else if(zoomMode==ZOOM_TARGET){
        b.left=zoomX;b.top=zoomY;b.right=zoomX+zoomW;b.bottom=zoomY+zoomH;
    }else return;
    if(fitMode){
        visibleW=fitW;visibleH=fitH;
        l=LX+fit_edge(b.left,fitW,drawing.w);t=LY+fit_edge(b.top,fitH,drawing.h);
        rr=LX+fit_edge(b.right,fitW,drawing.w)-1;bb=LY+fit_edge(b.bottom,fitH,drawing.h)-1;
        if(rr<l)rr=l;if(bb<t)bb=t;
    }else{
        l=LX+(b.left-viewX)*scale;t=LY+(b.top-viewY)*scale;
        rr=LX+(b.right-viewX)*scale-1;bb=LY+(b.bottom-viewY)*scale-1;
    }
    /* Clip horizontal and vertical spans independently. The lines stay
     * attached to the actual selection when it crosses the viewport. */
    for(i=0;i<2;i++){
        int a=l,z=rr;
        y=i?bb:t;
        if(i&&t==bb)continue;
        if(y<LY||y>=LY+visibleH||y<area->top||y>=area->bottom)continue;
        if(tilted){
            int topX=float_left(i?floatY+floatH-1:floatY);
            a=project_pick_x(topX);z=project_pick_x(topX+floatW)-1;
            if(z<a)z=a;
        }
        for(x=a>LX?a:LX;x<=z&&x<LX+visibleW&&x<area->right;x++){
            if(x<area->left)continue;
            SetRect(&r,x,y,x+1,y+1);
            FillRect(h,&r,GetStockObject(((x-a)&2)?WHITE_BRUSH:BLACK_BRUSH));
        }
    }
    for(i=0;i<2;i++){
        if(i&&l==rr&&!tilted)continue;
        for(y=t+1>LY?t+1:LY;y<bb&&y<LY+visibleH&&y<area->bottom;y++){
            if(y<area->top)continue;
            x=i?rr:l;
            if(tilted){
                int lrow=float_left(unproject_pick_y(y));
                x=project_pick_x(lrow);
                if(i){
                    int edge=project_pick_x(lrow+floatW)-1;
                    if(edge<=x)continue;
                    x=edge;
                }
            }
            if(x<LX||x>=LX+visibleW||x<area->left||x>=area->right)continue;
            SetRect(&r,x,y,x+1,y+1);
            FillRect(h,&r,GetStockObject(((y-t)&2)?WHITE_BRUSH:BLACK_BRUSH));
        }
    }
}
static void zoom_layers(HDC h,const RECT FAR *damage)
{
    RECT r;
    HBRUSH brush=0,black=GetStockObject(BLACK_BRUSH),white=GetStockObject(WHITE_BRUSH);
    int x,y,step,edge,last=-1;
    for(x=1;x<=viewW;x++){
        edge=LX+x*ZOOM_PIXELS-1;
        if(edge<damage->left||edge>=damage->right)continue;
        SetRect(&r,edge,LY,edge+1,LY+viewH*ZOOM_PIXELS);
        FillRect(h,&r,black);
    }
    for(y=1;y<=viewH;y++){
        edge=LY+y*ZOOM_PIXELS-1;
        if(edge<damage->top||edge>=damage->bottom)continue;
        SetRect(&r,LX,edge,LX+viewW*ZOOM_PIXELS,edge+1);
        FillRect(h,&r,black);
    }
    if(!zoomMini||damage->left>=LX+viewW+3||damage->top>=LY+viewH+3||
       damage->right<=LX+1||damage->bottom<=LY+1)return;
    SetRect(&r,LX+1,LY+1,LX+viewW+3,LY+viewH+3);
    FillRect(h,&r,white);FrameRect(h,&r,black);
    for(y=0;y<viewH;y++){
        U8 *line=bb_row(&drawing,viewY+y,0);
        if(!line)break;
        for(x=0;x<viewW;x=step){
            unsigned index=line[viewX+x];
            step=x+1;while(step<viewW&&line[viewX+step]==index)step++;
            if(index>=drawing.n)continue;
            if((int)index!=last){
                HBRUSH old=brush;
                brush=CreateSolidBrush(drawing.rgb[index]);
                if(old)DeleteObject(old);
                last=brush?(int)index:-1;
            }
            if(brush){
                SetRect(&r,LX+2+x,LY+2+y,LX+2+step,LY+3+y);
                FillRect(h,&r,brush);
            }
        }
    }
    if(brush)DeleteObject(brush);
}
static void draw_swatch(HDC h,int x,int y,int size,U32 color,int slot)
{
    const U8 *tile=pattern_tile(slot);
    unsigned base=tile?(monoDrawing?bb_mono_light(slot,0,0):tile[0]):0;
    HBRUSH brush=CreateSolidBrush(tile?defaultInks[base]:color);
    RECT r;
    int a,b;
    SetRect(&r,x,y,x+size,y+SWATCH_HEIGHT);
    if(brush){FillRect(h,&r,brush);DeleteObject(brush);}
    if(tile){
        for(b=1;b<SWATCH_HEIGHT-1;b++)for(a=1;a<size-1;a++){
            unsigned index=monoDrawing?bb_mono_light(slot,a-1,b-1):
                                          tile[(((b-1)&1)<<1)|((a-1)&1)];
            if(index!=base||!brush)SetPixel(h,x+a,y+b,defaultInks[index]);
        }
    }
    FrameRect(h,&r,GetStockObject(BLACK_BRUSH));
}
static int rgb_channel(HWND w,int i)
{
    char text[8];
    int j,n=GetDlgItemText(w,ID_RGB_RED+i,text,sizeof text),v=0;
    if(n<1||n>3)return -1;
    for(j=0;j<n;j++){
        if(text[j]<'0'||text[j]>'9')return -1;
        v=10*v+text[j]-'0';
    }
    return v<=255?v:-1;
}
static void rgb_preview_box(HWND w,RECT *r)
{
    SetRect(r,168,22,208,59);MapDialogRect(w,r);
}
static void rgb_update(HWND w)
{
    int i,v[3];
    RECT r;
    if(rgbBusy)return;
    rgbValid=1;
    for(i=0;i<3;i++){
        v[i]=rgb_channel(w,i);
        if(v[i]<0)rgbValid=0;
        else{
            HWND slider=GetDlgItem(w,ID_RGB_SLIDER_RED+i);
            if(slider)SetScrollPos(slider,SB_CTL,v[i],TRUE);
        }
    }
    if(rgbValid)rgbDraft=(U32)v[0]|((U32)v[1]<<8)|((U32)v[2]<<16);
    EnableWindow(GetDlgItem(w,IDOK),rgbValid);
    SetDlgItemText(w,ID_RGB_STATUS,rgbValid?"0 to 255 per channel":"Enter three numbers from 0 to 255.");
    rgb_preview_box(w,&r);
    InvalidateRect(w,&r,FALSE);UpdateWindow(w);
}
static void rgb_fields(HWND w,U32 color)
{
    int i;
    rgbBusy=1;
    for(i=0;i<3;i++)SetDlgItemInt(w,ID_RGB_RED+i,(unsigned)((color>>(i*8))&255),FALSE);
    rgbBusy=0;rgb_update(w);
}
BOOL CALLBACK __export ColorDlg(HWND w,UINT msg,WPARAM a,LPARAM b)
{
    int i,value;
    if(msg==WM_INITDIALOG){
        rgbBusy=1;
        for(i=0;i<3;i++){
            RECT track;
            HWND slider;
            /* Create real controls: the ELKS Win16 loader does not yet
             * instantiate template SCROLLBARs, but CreateWindow does. */
            SetRect(&track,73,12+i*18,159,23+i*18);MapDialogRect(w,&track);
            slider=CreateWindow("SCROLLBAR",0,WS_CHILD|WS_VISIBLE|WS_TABSTOP|SBS_HORZ,
                                track.left,track.top,track.right-track.left,track.bottom-track.top,
                                w,(HMENU)(ID_RGB_SLIDER_RED+i),instance,0);
            if(slider)SetScrollRange(slider,SB_CTL,0,255,FALSE);
            SendDlgItemMessage(w,ID_RGB_RED+i,EM_LIMITTEXT,3,0L);
        }
        rgb_fields(w,palette_value(rgbSlot));
#if TEST_RGB||TEST_PATTERN
        if(rgbSmoke){
            HWND blue=GetDlgItem(w,ID_RGB_SLIDER_BLUE);
            U32 entry=rgbDraft;
            rgb_fields(w,rgbSmokeTarget);
            rgbSmokePass=rgbValid&&rgbDraft==rgbSmokeTarget&&
                GetScrollPos(blue,SB_CTL)==(int)(rgbSmokeTarget>>16);
            if(rgbSmoke==3){
                SendMessage(w,WM_HSCROLL,SB_LINERIGHT,MAKELONG(0,blue));
                rgbSmokePass=rgbSmokePass&&rgb_channel(w,2)==(int)(rgbSmokeTarget>>16)+1&&
                    GetScrollPos(blue,SB_CTL)==rgb_channel(w,2);
                SendMessage(w,WM_COMMAND,ID_RGB_RESET,0);
                rgbSmokePass=rgbSmokePass&&rgbValid&&rgbDraft==entry;
            }else if(rgbSmoke==4){
                SetDlgItemText(w,ID_RGB_RED,"256");rgb_update(w);
                SendMessage(w,WM_COMMAND,IDOK,0);
                rgbSmokePass=rgbSmokePass&&!rgbValid;
            }
            SendMessage(w,WM_COMMAND,(rgbSmoke==2||rgbSmoke==3)?IDOK:IDCANCEL,0);
            return FALSE;
        }
#endif
        return TRUE;
    }
    if(msg==WM_PAINT){
        HDC dc;
        HBRUSH shade;
        PAINTSTRUCT ps;
        RECT r;
        dc=BeginPaint(w,&ps);
        if(!dc)return FALSE;
        rgb_preview_box(w,&r);
        shade=rgbValid?CreateSolidBrush(rgbDraft):0;
        FillRect(dc,&r,shade?shade:GetStockObject(WHITE_BRUSH));
        FrameRect(dc,&r,GetStockObject(BLACK_BRUSH));
        if(shade)DeleteObject(shade);
        EndPaint(w,&ps);return TRUE;
    }
    if(msg==WM_HSCROLL&&HIWORD(b)){
        i=GetDlgCtrlID((HWND)HIWORD(b))-ID_RGB_SLIDER_RED;
        if(i<0||i>2)return FALSE;
        value=GetScrollPos((HWND)HIWORD(b),SB_CTL);
        switch(a){
        case SB_LINELEFT:--value;break;
        case SB_LINERIGHT:++value;break;
        case SB_PAGELEFT:value-=16;break;
        case SB_PAGERIGHT:value+=16;break;
        case SB_LEFT:value=0;break;
        case SB_RIGHT:value=255;break;
        case SB_THUMBTRACK:case SB_THUMBPOSITION:value=LOWORD(b);break;
        default:return TRUE;
        }
        value=bounded(value,255);
        if(monoDrawing)rgb_fields(w,(U32)value*0x010101UL);
        else{
            rgbBusy=1;SetDlgItemInt(w,ID_RGB_RED+i,value,FALSE);rgbBusy=0;
            rgb_update(w);
        }
        return TRUE;
    }
    if(msg==WM_COMMAND){
        if(a>=ID_RGB_RED&&a<=ID_RGB_BLUE&&HIWORD(b)==EN_CHANGE){
            if(monoDrawing&&!rgbBusy&&(value=rgb_channel(w,a-ID_RGB_RED))>=0){
                /* Retail B/W editors link all three channels. Leave the
                 * focused field alone so typing another digit keeps its caret. */
                rgbBusy=1;
                for(i=0;i<3;i++)if(i!=(int)a-ID_RGB_RED)SetDlgItemInt(w,ID_RGB_RED+i,value,FALSE);
                rgbBusy=0;
            }
            rgb_update(w);return TRUE;
        }
        if(a==ID_RGB_RESET){rgb_fields(w,palette_value(rgbSlot));return TRUE;}
        if(a==IDOK){rgb_update(w);if(rgbValid)EndDialog(w,IDOK);return TRUE;}
        if(a==IDCANCEL){EndDialog(w,IDCANCEL);return TRUE;}
    }
    return FALSE;
}
static void palette_names(HWND w,int slot)
{
    static const char *names[]={"Blac&k","&White","&Red","&Green","&Blue","&Yellow","&Cyan","&Magenta"};
    char label[32];
    LPCSTR name;
    HMENU menu;
    U32 v;
    if(slot<0||slot>=8)return;
    name=names[slot];menu=GetMenu(w);v=inks[slot];
    if(!monoDrawing&&v!=defaultInks[slot]){
        wsprintf(label,"RGB %u,%u,%u",(unsigned)(v&255),(unsigned)((v>>8)&255),(unsigned)(v>>16));
        name=label;
    }
    ModifyMenu(menu,M_FIRST+slot,MF_BYCOMMAND|(slot==ink?MF_CHECKED:MF_UNCHECKED),M_FIRST+slot,name);
    ModifyMenu(menu,M_BG_FIRST+slot,MF_BYCOMMAND|(slot==backgroundInk?MF_CHECKED:MF_UNCHECKED),M_BG_FIRST+slot,name);
}
static int palette_filename(char *file)
{
    const char FAR *ext=file_ext(file);
    unsigned len=lstrlen(file);
    if(!len||file[len-1]=='\\'||file[len-1]=='/'||file[len-1]==':'||
       strchr(file,'*')||strchr(file,'?'))return 0;
    if(ext)return !lstrcmpi(ext,".PAL");
    if(len+4>=PATH_LEN)return 0;
    lstrcpy(file+len,".PAL");return 1;
}
static int read_palette(const char *file,U8 *source)
{
    HFILE f=_lopen(file,OF_READ);
    int result=BB_BAD;
    long size;
    if(f==HFILE_ERROR)return BB_IO;
    size=_llseek(f,0L,2);
    if(size<0)result=BB_IO;
    else if(size==PAL_BYTES&&read_at(&f,0,source,PAL_BYTES)&&
            source[0]==0x43&&source[1]==PAL_SLOTS)result=BB_OK;
    if(_lclose(f)==HFILE_ERROR)return BB_IO;
    return result;
}
/* Gray shades are stored as normal .PAL records, alternating top and bottom
 * wells by column. Keep auxiliary bytes separate between the two modes. */
static U8 monoPalMeta[PAL_HEAD+PAL_SLOTS]={0x43,PAL_SLOTS};
static int palette_offset(int i)
{
    return PAL_HEAD+4*(monoDrawing?bb_mono_file_slot(i):palSlot[i]);
}
static int write_palette(const char *file)
{
    U8 data[PAL_BYTES];
    HFILE f;
    int i,at,result=check_new_path(file);
    if(result!=BB_OK)return result;
    if(monoDrawing){
        memcpy(data,monoPalMeta,PAL_HEAD);
        for(i=0;i<PAL_SLOTS;i++)data[PAL_HEAD+4*i+3]=monoPalMeta[PAL_HEAD+i];
    }else memcpy(data,palData,PAL_BYTES);
    for(i=0;i<PAL_SLOTS;i++){
        U32 v=palette_value(i);
        at=palette_offset(i);
        data[at]=(U8)v;data[at+1]=(U8)(v>>8);data[at+2]=(U8)(v>>16);
    }
    f=_lcreat(file,0);
    if(f==HFILE_ERROR)return BB_IO;
    result=write_bytes(&f,data,PAL_BYTES)?BB_OK:BB_IO;
    if(_lclose(f)==HFILE_ERROR)result=BB_IO;
    if(result!=BB_OK)delete_path(file);
    return result;
}
static void palette_command(HWND w,int save)
{
    U8 data[PAL_BYTES];
    int i,at,result;
    if(!pathdialog(w,save?PATH_SAVE_COLORS:PATH_GET_COLORS))return;
    if(!palette_filename(path))result=BB_UNSUPPORTED;
    else result=save?write_palette(path):read_palette(path,data);
#if TEST_PAL||TEST_PATTERN
    if(smoke_path)palSmokeError=result;
#endif
    if(result!=BB_OK){
        LPCSTR problem;
#if TEST_PAL||TEST_PATTERN
        if(smoke_path)return;
#endif
        if(result==BB_EXISTS)problem="That palette file already exists. Choose another name. Nothing was replaced.";
        else if(result==BB_UNSUPPORTED)problem="Choose a name ending in .PAL.";
        else if(result==BB_BAD)problem="Not a Windows 3.0 Paintbrush palette. No colors were changed.";
        else problem="Could not read or write the palette file.";
        MessageBox(w,problem,WIN_TITLE,MB_OK|MB_ICONEXCLAMATION);return;
    }
    if(save)return;
    if(monoDrawing){
        memcpy(monoPalMeta,data,PAL_HEAD);
        for(i=0;i<PAL_SLOTS;i++)monoPalMeta[PAL_HEAD+i]=data[PAL_HEAD+4*i+3];
    }else memcpy(palData,data,PAL_BYTES);
    for(i=0;i<PAL_SLOTS;i++){
        U32 v;
        at=palette_offset(i);
        v=(U32)data[at]|((U32)data[at+1]<<8)|((U32)data[at+2]<<16);
        if(monoDrawing)bb_mono_set_rgb(i,v);
        else {inks[i]=v;palette_names(w,i);}
    }
    if(ink>=0)activeInk=palette_color(ink);
    activeBack=palette_color(backgroundInk);
    refresh(w,0,FALSE);
}
static void edit_palette(HWND w)
{
    FARPROC f;
    int result;
    if(ink<0)return;
    rgbSlot=ink;rgbBusy=0;rgbValid=0;rgbDraft=palette_value(rgbSlot);
    f=MakeProcInstance((FARPROC)ColorDlg,instance);
    if(!f)return;
    result=DialogBox(instance,MAKEINTRESOURCE(ID_EDIT_COLORS),w,(DLGPROC)f);
    FreeProcInstance(f);
    if(result==IDOK){
        if(monoDrawing)bb_mono_set_rgb(rgbSlot,rgbDraft);
        else {inks[rgbSlot]=rgbDraft;palette_names(w,rgbSlot);}
        activeInk=palette_color(rgbSlot);
        if(backgroundInk==rgbSlot)activeBack=activeInk;
        /* Swatches are future paint, never the indexed document palette. */
        refresh(w,0,FALSE);
    }
}
BOOL CALLBACK __export BrushDlg(HWND w,UINT msg,WPARAM a,LPARAM b)
{
    (void)b;
    if(msg==WM_INITDIALOG){
        CheckRadioButton(w,ID_TIP_FIRST,ID_TIP_FIRST+BB_TIP_COUNT-1,ID_TIP_FIRST+brushPending);
        if(smokeBrush>=0){
            SendMessage(w,WM_COMMAND,ID_TIP_FIRST+smokeBrush,0);
            smokeBrushChecked=IsDlgButtonChecked(w,ID_TIP_FIRST+smokeBrush)!=0;
            EndDialog(w,smokeBrushAccept?IDOK:IDCANCEL);
            return FALSE;
        }
        return TRUE;
    }
    if(msg==WM_COMMAND){
        if(a>=ID_TIP_FIRST&&a<ID_TIP_FIRST+BB_TIP_COUNT){
            brushPending=a-ID_TIP_FIRST;
            CheckRadioButton(w,ID_TIP_FIRST,ID_TIP_FIRST+BB_TIP_COUNT-1,a);
            return TRUE;
        }
        if(a==IDOK||a==IDCANCEL){EndDialog(w,a);return TRUE;}
    }
    return FALSE;
}
static void brush_dialog(HWND w)
{
    FARPROC f=MakeProcInstance((FARPROC)BrushDlg,instance);
    if(!f)return;
    brushPending=brushShape;
    if(DialogBox(instance,MAKEINTRESOURCE(ID_BRUSH_SHAPES),w,(DLGPROC)f)==IDOK)
        brushShape=brushPending;
    FreeProcInstance(f);
}
int CALLBACK __export FontDlg(HWND w,UINT msg,WPARAM code,LPARAM param)
{
    int i;
    (void)param;
    if(msg==WM_INITDIALOG){
        for(i=0;i<bb_font_count();i++)
            SendDlgItemMessage(w,ID_FONT_LIST,LB_ADDSTRING,0,(LPARAM)(LPCSTR)bb_font_name(i));
        SendDlgItemMessage(w,ID_FONT_LIST,LB_SETCURSEL,words.face,0L);
#if TEST_TEXT
        if(smoke_font>=0){
            smoke_fonts=(int)SendDlgItemMessage(w,ID_FONT_LIST,LB_GETCOUNT,0,0L);
            SendDlgItemMessage(w,ID_FONT_LIST,LB_SETCURSEL,smoke_font,0L);
            SendMessage(w,WM_COMMAND,smoke_font_ok?IDOK:IDCANCEL,0L);
        }
#endif
        return 1;
    }
    if(msg==WM_COMMAND){
        if(code==ID_FONT_LIST&&HIWORD(param)!=LBN_DBLCLK)return 0;
        if(code==IDOK||code==ID_FONT_LIST){
            i=(int)SendDlgItemMessage(w,ID_FONT_LIST,LB_GETCURSEL,0,0L);
            if(i>=0&&i<bb_font_count())EndDialog(w,10+i);
            return 1;
        }
        if(code==IDCANCEL){EndDialog(w,0);return 1;}
    }
    return 0;
}
static int text_layout(HWND w)
{
    if(words.x>=viewX+viewW||words.y>=viewY+viewH)return 0;
    return bb_text_layout(w,&words,viewX+viewW-words.x,viewY+viewH-words.y);
}
static void text_fonts(HWND w)
{
    int pick,old=words.face,oldSize=words.doubleSize,oldStyle=words.style;
    FARPROC f;
    bb_font_list(w,instance);
    f=MakeProcInstance((FARPROC)FontDlg,instance);if(!f)return;
    pick=DialogBox(instance,MAKEINTRESOURCE(ID_TEXT_FONT),w,(DLGPROC)f)-10;
    FreeProcInstance(f);
    if(pick<0||pick>=bb_font_count()||pick==old)return;
    words.face=pick;
    if(!bb_font_double(w,pick))words.doubleSize=0;
    if(words.style)words.style&=bb_font_styles(w,pick);
    if(words.active&&!text_layout(w)){
        words.face=old;words.doubleSize=oldSize;words.style=oldStyle;MessageBeep(0);return;
    }
    edit_menu(w);
    refresh(w,0,FALSE);
}
static void text_style(HWND w,WPARAM command)
{
    int old=words.underline,oldStyle=words.style;
    if(command==M_TEXT_NORMAL){words.underline=0;words.style=0;}
    else if(command==M_TEXT_UNDERLINE)words.underline=!words.underline;
    else {
        int bit=command==M_TEXT_BOLD?BB_TEXT_BOLD:BB_TEXT_ITALIC;
        if(!(bb_font_styles(w,words.face)&bit))return;
        words.style^=bit;
    }
    if(words.underline==old&&words.style==oldStyle)return;
    if(words.active&&!text_layout(w)){
        words.underline=old;words.style=oldStyle;MessageBeep(0);return;
    }
    edit_menu(w);
    if(words.active)refresh(w,0,FALSE);
}
static void text_size(HWND w,int large)
{
    int old=words.doubleSize;
    if(old==large||(large&&!bb_font_double(w,words.face)))return;
    words.doubleSize=large;
    if(words.active&&!text_layout(w)){
        words.doubleSize=old;MessageBeep(0);return;
    }
    edit_menu(w);
    if(words.active)refresh(w,0,FALSE);
}
static void text_anchor(HWND w,int x,int y)
{
    if(!text_drop(w))return;
    bb_font_list(w,instance);
    words.x=x;words.y=y;words.active=1;
    if(!text_layout(w)){
        bb_text_free(&words);
        MessageBox(w,"The selected text size does not fit here or could not be prepared.",WIN_TITLE,MB_OK);
    }
    refresh(w,0,FALSE);
}
static void text_key(HWND w,unsigned ch)
{
    char *line=words.line[words.row];
    unsigned n=strlen(line);
    if(ch=='\r'){
        int y=words.y+(words.row+1)*words.height;
        if(words.row+1<BB_TEXT_LINES&&y<viewY+viewH&&
           (!words.doubleSize||y+words.height<=viewY+viewH))++words.row;
        else MessageBeep(0);
    }else if(ch==8){
        if(n){
            char last=line[n-1];
            line[n-1]=0;
            if(!text_layout(w))line[n-1]=last;
        }else if(words.row)--words.row;
    }else{
        if(ch<32||ch>255||ch==127)return;
        if(n==BB_TEXT_CHARS){MessageBeep(0);return;}
        line[n]=(char)ch;line[n+1]=0;
        if(!text_layout(w)){line[n]=0;MessageBeep(0);return;}
    }
    refresh(w,0,FALSE);
}
static int text_drop(HWND w)
{
    int i,ink,result,has=0;
    if(!words.active)return 1;
    for(i=0;i<BB_TEXT_LINES;i++)if(words.mask[i].bits){has=1;break;}
    if(!has){bb_text_free(&words);refresh(w,0,FALSE);return 1;}
    /* Fail before replacing Undo when the requested exact drawing color
     * cannot be represented. The native glyph mask is monochrome. */
    if(drawing.n==256&&bb_color(&drawing,activeInk,0)<0){
        announce(w,BB_UNSUPPORTED);return 0;
    }
    if(!remember()){announce(w,BB_IO);return 0;}
    ink=bb_color(&drawing,activeInk,0);
    result=ink>=0&&bb_text_paste(&words,&drawing,ink);
    drawing.backup=0;
    if(!result){
        if(bb_apply_undo(&drawing,&undoImage)){dirty=undoDirty;canUndo=0;}
        announce(w,BB_IO);return 0;
    }
    bb_text_free(&words);dirty=1;
    title(w);refresh(w,0,FALSE);
    return 1;
}
static void text_mark(HDC dc,const RECT FAR *area,HBRUSH brush,int x,int y,int n,int h)
{
    RECT d;
    int lo=LX+(x-viewX)*scale,up=LY+(y-viewY)*scale;
    int hi=lo+n*scale,down=up+h*scale;
    if(lo<LX)lo=LX;if(up<LY)up=LY;
    if(hi>LX+viewW*scale)hi=LX+viewW*scale;
    if(down>LY+viewH*scale)down=LY+viewH*scale;
    if(lo<area->left)lo=area->left;if(up<area->top)up=area->top;
    if(hi>area->right)hi=area->right;if(down>area->bottom)down=area->bottom;
    if(lo<hi&&up<down){SetRect(&d,lo,up,hi,down);FillRect(dc,&d,brush);}
}
static void text_overlay(HDC dc,const RECT FAR *area)
{
    unsigned i,y,x,a,step=bb_text_step(&words);
    const U8 FAR *bits;
    HBRUSH brush;
    if(!words.active)return;
    brush=CreateSolidBrush(activeInk);if(!brush)return;
    for(i=0;i<BB_TEXT_LINES;i++){
        BBGlyphs *m=words.mask+i;
        if(!m->bits)continue;
        bits=GlobalLock(m->bits);if(!bits)continue;
        for(y=0;y<m->h;y++){
            const U8 FAR *p=bits+y*m->stride;
            for(x=0;x<m->w;){
                while(x<m->w&&!bb_text_ink(p,x))++x;
                a=x;
                while(x<m->w&&bb_text_ink(p,x))++x;
                if(x>a)text_mark(dc,area,brush,words.x+a*step,words.y+i*words.height+y*step,(x-a)*step,step);
            }
        }
        GlobalUnlock(m->bits);
    }
    DeleteObject(brush);
    text_mark(dc,area,GetStockObject(BLACK_BRUSH),words.x+words.mask[words.row].w*step,
              words.y+words.row*words.height,1,words.height);
}
static const char *tool_name(int id)
{
    static const char *names[]={"Pen","Line","Eraser","Box","Filled box",
                               "Oval","Filled oval","Eyedropper","Paint roller"};
    if(id==M_SELECT)return "Select";
    if(id==M_SCISSORS)return "Scissors";
    if(id==M_TEXT)return "Text";
    if(id==M_COLOR_ERASE)return "Color eraser";
    if(id==M_BRUSH)return "Brush";
    if(id==M_AIRBRUSH)return "Airbrush";
    if(id==M_POLY)return "Polygon";
    if(id==M_POLY_SOLID)return "Filled polygon";
    if(id==M_CURVE)return "Curve";
    if(id==M_ROUND_BOX)return "Rounded box";
    if(id==M_ROUND_SOLID)return "Filled round";
    if(id>=M_PEN&&id<=M_BUCKET)return names[id-M_PEN];
    return 0;
}
typedef struct { HDC dc;const RECT FAR *clip; } PolyPaint;
static int poly_pixel(void *opaque,int x,int y)
{
    PolyPaint *p=(PolyPaint*)opaque;
    const RECT FAR *r=p->clip;
    int a,b,ix=x,iy=y;
    if(x<viewX||x>=viewX+viewW||y<viewY||y>=viewY+viewH)return 1;
    x=LX+(x-viewX)*scale;y=LY+(y-viewY)*scale;
    a=x+scale;b=y+scale;
    if(x<r->left)x=r->left;if(y<r->top)y=r->top;
    if(a>r->right)a=r->right;if(b>r->bottom)b=r->bottom;
    if(x<a&&y<b){
        U8 *line=bb_row(&drawing,iy,0);
        U32 rgb=line?drawing.rgb[line[ix]]:WHITE;
        unsigned sum=(unsigned)(rgb&255U)+(unsigned)((rgb>>8)&255U)+(unsigned)(rgb>>16);
        RECT px;
        SetRect(&px,x,y,a,b);
        FillRect(p->dc,&px,GetStockObject(sum>=384?BLACK_BRUSH:WHITE_BRUSH));
    }
    return 1;
}
static void paint_polygon(HDC h,const RECT FAR *r)
{
    PolyPaint paint;
    unsigned i;
    if(!polyCount&&!curvePhase&&!roundHeld)return;
    paint.dc=h;paint.clip=r;
    if(roundHeld){bb_rounded_path(sx,sy,ex,ey,&paint,poly_pixel);return;}
    if(curvePhase){
        if(curvePhase==1)bb_edge(curve[0],curve[3],0,&paint,poly_pixel);
        else bb_curve_path(curve,&paint,poly_pixel);
        return;
    }
    for(i=1;i<polyCount;i++)bb_edge(poly[i-1],poly[i],i>1,&paint,poly_pixel);
    if(polyHeld)bb_edge(poly[polyCount-1],polyCursor,polyCount>1,&paint,poly_pixel);
}
static void render(HDC h,const RECT FAR *area)
{
    HBRUSH own=0;
    RECT rect;
    int x,y,x1,y1;
    U32 last=0xffffffffUL;
    LPCSTR cap=keyPen?"Pen down":tool_name(tool);
    if(!cap)cap="Pen";
    if(area->top<LY){
        int i;
        if(area->left<LX+91){
            SetRect(&rect,LX,3,LX+91,19);
            FillRect(h,&rect,GetStockObject(LTGRAY_BRUSH));
            TextOut(h,LX,4,cap,lstrlen(cap));
        }
        if(area->left<LX+109&&area->right>LX+94)
            draw_swatch(h,LX+94,SWATCH_TOP,15,activeInk,ink);
        if(area->left<LX+126&&area->right>LX+111)
            draw_swatch(h,LX+111,SWATCH_TOP,15,activeBack,backgroundInk);
        for(i=0;i<PAL_SLOTS;i++){
            int slot=monoDrawing?bb_mono_order(i):i;
            x=SWATCH_X+SWATCH_STEP*(i%SWATCH_COLS);y=i<SWATCH_COLS?SWATCH_TOP:SWATCH_BOTTOM;
            if(area->left<x+SWATCH_STEP-1&&area->right>x&&area->bottom>y&&area->top<y+SWATCH_HEIGHT)
                draw_swatch(h,x,y,SWATCH_STEP-1,palette_color(slot),slot);
        }
    }
    if(fitMode){
        SetRect(&rect,LX-1,LY-1,LX+fitW+1,LY+fitH+1);
        FrameRect(h,&rect,GetStockObject(BLACK_BRUSH));
        picture_pixels(h,area,LX,LY,fitW,fitH,0,0,drawing.w,drawing.h);
        selection_edge(h,area);
        return;
    }
    SetRect(&rect,LX-1,LY-1,LX+scale*viewW+1,LY+scale*viewH+1);
    FrameRect(h,&rect,GetStockObject(BLACK_BRUSH));
    y=bounded((area->top-LY)/scale,viewH);
    y1=bounded((area->bottom-LY+scale-1)/scale,viewH);
    x1=bounded((area->right-LX+scale-1)/scale,viewW);
    for(;y<y1;y++){
        int ry=viewY+y;
        U8 *line=bb_row(&drawing,ry,0);
        U8 *paste=0;
        int over;
        if(!line)break;
        if(selState==SEL_FLOAT&&ry>=floatY&&ry<floatY+floatH){
            int py=ry-floatY;
            paste=bb_row(&spare,bb_pick_coord(py,floatH,spare.h,selTransform&BB_FLIP_V),0);
        }
        over=paste||(moving&&!keepSource&&ry>=movedBox.top&&ry<movedBox.bottom);
        if(over)composite_masks(ry,paste!=0);
        x=bounded((area->left-LX)/scale,viewW);
        while(x<x1){
            int next=x+1,d=line[viewX+x];
            U32 color;
            if(d>=drawing.n){x=next;continue;}
            if(over){
                color=composite(line,paste,viewX+x,ry);
                while(next<x1&&composite(line,paste,viewX+next,ry)==color)next++;
            }else{
                color=drawing.rgb[d];
                while(next<x1&&line[viewX+next]==(U8)d)next++;
            }
            if(color!=last){
                HBRUSH b=CreateSolidBrush(color);
                if(!b){x=next;continue;}
                if(own)DeleteObject(own);
                own=b;last=color;
            }
            SetRect(&rect,LX+x*scale,LY+y*scale,LX+next*scale,LY+(y+1)*scale);
            FillRect(h,&rect,own);
            x=next;
        }
    }
    if(own)DeleteObject(own);
    if(zoomMode==ZOOM_GRID)zoom_layers(h,area);
    else selection_edge(h,area);
    paint_polygon(h,area);
    text_overlay(h,area);
}

static void paint(HWND w)
{
    PAINTSTRUCT p;
    HDC h=BeginPaint(w,&p);
    if(h){
        ++paintSerial;
        render(h,&p.rcPaint);
        EndPaint(w,&p);
    }
}
/* Redraw stroke feedback now even when USER defers WM_PAINT. An eventual
 * expose still uses the same renderer with the real paint clip. */
static void refresh(HWND w,const RECT FAR *area,int erase)
{
    unsigned before=paintSerial;
    RECT client;
    HDC h;
    InvalidateRect(w,area,erase);
    UpdateWindow(w);
    if(before==paintSerial&&IsWindowVisible(w)){
        h=GetDC(w);
        if(h){
            if(!area){GetClientRect(w,&client);area=&client;}
            if(erase)FillRect(h,area,GetStockObject(LTGRAY_BRUSH));
            render(h,area);ReleaseDC(w,h);
        }
    }
}

static void edit_menu(HWND w)
{
    HMENU menu=GetMenu(w);
    UINT state=MF_BYCOMMAND|(selState==SEL_BOX?MF_ENABLED:MF_GRAYED);
    int textStyles=bb_font_styles(w,words.face);
    EnableMenuItem(menu,M_TEXT_BOLD,(textStyles&BB_TEXT_BOLD)?MF_ENABLED:MF_GRAYED);
    EnableMenuItem(menu,M_TEXT_ITALIC,(textStyles&BB_TEXT_ITALIC)?MF_ENABLED:MF_GRAYED);
    CheckMenuItem(menu,M_TEXT_BOLD,(words.style&BB_TEXT_BOLD)?MF_CHECKED:MF_UNCHECKED);
    CheckMenuItem(menu,M_TEXT_ITALIC,(words.style&BB_TEXT_ITALIC)?MF_CHECKED:MF_UNCHECKED);
    EnableMenuItem(menu,M_TEXT_SIZE_DOUBLE,MF_BYCOMMAND|
        (bb_font_double(w,words.face)?MF_ENABLED:MF_GRAYED));
    CheckMenuItem(menu,M_TEXT_SIZE_NATIVE,words.doubleSize?MF_UNCHECKED:MF_CHECKED);
    CheckMenuItem(menu,M_TEXT_SIZE_DOUBLE,words.doubleSize?MF_CHECKED:MF_UNCHECKED);
    CheckMenuItem(menu,M_TEXT_NORMAL,(words.underline||words.style)?MF_UNCHECKED:MF_CHECKED);
    CheckMenuItem(menu,M_TEXT_UNDERLINE,words.underline?MF_CHECKED:MF_UNCHECKED);
    EnableMenuItem(menu,PICK_MENU_POSITION,MF_BYPOSITION|(selState?MF_ENABLED:MF_GRAYED));
    EnableMenuItem(menu,M_COPY,state);EnableMenuItem(menu,M_CUT,state);
    EnableMenuItem(menu,M_COPY_TO,state);EnableMenuItem(menu,M_CUT_TO,state);
    EnableMenuItem(menu,M_PASTE_FROM,MF_BYCOMMAND|(selState==SEL_FLOAT?MF_GRAYED:MF_ENABLED));
    EnableMenuItem(menu,M_EDIT_COLORS,MF_BYCOMMAND|(ink>=0?MF_ENABLED:MF_GRAYED));
    EnableMenuItem(menu,M_MONO_CHECK,monoDrawing?MF_ENABLED:MF_GRAYED);
    EnableMenuItem(menu,M_MONO_BG_CHECK,monoDrawing?MF_ENABLED:MF_GRAYED);
    {
        unsigned i,state=monoDrawing?MF_GRAYED:MF_ENABLED;
        for(i=2;i<8;i++){
            EnableMenuItem(menu,M_FIRST+i,state);
            EnableMenuItem(menu,M_BG_FIRST+i,state);
        }
    }
    EnableMenuItem(menu,M_KEY_PEN,MF_BYCOMMAND|(keyboard_available()?MF_ENABLED:MF_GRAYED));
    EnableMenuItem(menu,M_PASTE,MF_BYCOMMAND|
        (bb_clip_available()?MF_ENABLED:MF_GRAYED));
    EnableMenuItem(menu,M_ZOOM_IN,MF_BYCOMMAND|(zoomMode==ZOOM_GRID?MF_GRAYED:MF_ENABLED));
    EnableMenuItem(menu,M_ZOOM_OUT,MF_BYCOMMAND|(fitMode?MF_GRAYED:MF_ENABLED));
    CheckMenuItem(menu,M_MINI,zoomMini?MF_CHECKED:MF_UNCHECKED);
}
static void unselect(HWND w)
{
    BBBox old;
    if(!selState)return;
    sel_bounds(&old);selState=SEL_NONE;resizePick=tiltPick=0;lasso.n=0;
    sel_draw(w,&old);moving=0;
    /* A floating edit masks its source only until committed. */
    edit_menu(w);
}
static void select_error(HWND w,int err)
{
    LPSTR msg=err==BB_UNSUPPORTED?
        "This selection does not fit the clipboard or the exact-color palette.":
        "Could not read or write the selection. No cut was made.";
    MessageBox(w,msg,WIN_TITLE,MB_OK|MB_ICONEXCLAMATION);
}
static int drop_selection(HWND w)
{
    BBBox affected;
    int r=BB_OK;
    if(selState!=SEL_FLOAT)return 1;
    if(!remember()){select_error(w,BB_IO);return 0;}
    if(moving&&!keepSource&&(transparent||floatSkew||(lasso.n&&selTransform)||floatX!=movedBox.left||floatY!=movedBox.top||
                           floatW!=movedBox.right-movedBox.left||floatH!=movedBox.bottom-movedBox.top)){
        int white=bb_color(&drawing,activeBack,0);
        r=white<0?BB_UNSUPPORTED:bb_clear_mask(&drawing,&movedBox,white,lasso.n?&lasso:0);
    }
    if(r==BB_OK)r=bb_place_mask(&drawing,&spare,floatX,floatY,floatW,floatH,floatSkew,
                                transparent,activeBack,selTransform,lasso.n?&lasso:0,&movedBox);
    drawing.backup=0;
    if(r==BB_OK)dirty=1;
    else if(bb_apply_undo(&drawing,&undoImage)){dirty=undoDirty;canUndo=0;}
    sel_bounds(&affected);selState=SEL_NONE;resizePick=tiltPick=0;lasso.n=0;
    sel_draw(w,&affected);moving=0;
    title(w);edit_menu(w);
    if(r!=BB_OK)select_error(w,r);
    return r==BB_OK;
}
static void float_image(HWND w)
{
    HMENU menu=GetMenu(w);
    if(monoDrawing)bb_mono_paste(&spare);
    unselect(w);
    CheckMenuItem(menu,tool,MF_UNCHECKED);
    tool=M_SELECT;CheckMenuItem(menu,tool,MF_CHECKED);
    selState=SEL_FLOAT;moving=transparent=selTransform=keepSource=resizePick=tiltPick=floatSkew=0;
    floatX=viewX;floatY=viewY;floatW=spare.w;floatH=spare.h;
    refresh(w,0,FALSE);edit_menu(w);
}
static int erase_selection(HWND w)
{
    int white,r;
    if(drawing.n==256&&bb_color(&drawing,activeBack,0)<0)return BB_UNSUPPORTED;
    if(!remember())return BB_IO;
    white=bb_color(&drawing,activeBack,0);
    r=white<0?BB_UNSUPPORTED:bb_clear_mask(&drawing,&selection,white,lasso.n?&lasso:0);
    drawing.backup=0;
    if(r==BB_OK){dirty=1;unselect(w);title(w);}
    else if(bb_apply_undo(&drawing,&undoImage)){dirty=undoDirty;canUndo=0;}
    return r;
}
static int float_pick(void)
{
    int r;
    if(selState!=SEL_BOX)return BB_BAD;
    r=bb_capture(&drawing,&selection,&spare);
    if(r!=BB_OK)return r;
    movedBox=selection;moving=1;selState=SEL_FLOAT;
    floatX=selection.left;floatY=selection.top;floatW=spare.w;floatH=spare.h;
    transparent=selTransform=keepSource=resizePick=tiltPick=floatSkew=0;
    return BB_OK;
}
static void transform_pick(HWND w,WPARAM m)
{
    int r;
    if(!selState)return;
    if(m==M_CLEAR){
        clearPick=!clearPick;
        CheckMenuItem(GetMenu(w),M_CLEAR,clearPick?MF_CHECKED:MF_UNCHECKED);
        return;
    }
    if(selState==SEL_BOX){
        r=float_pick();
        if(r!=BB_OK){select_error(w,r);return;}
    }
    tiltPick=resizePick=0;
    if(m==M_TILT)tiltPick=1;
    else if(m==M_SCALE)resizePick=1;
    else{
        if(m==M_FLIP_H)selTransform^=BB_FLIP_H;
        else if(m==M_FLIP_V)selTransform^=BB_FLIP_V;
        else selTransform^=BB_INVERSE;
    }
    sel_draw(w,0);edit_menu(w);
}
static void clipboard_command(HWND w,WPARAM m)
{
    int r;
    if(m==M_PASTE){
        if(selState==SEL_FLOAT&&!drop_selection(w))return;
        r=bb_paste_dib(w,&spare);
        if(r==BB_OK)float_image(w);
        else select_error(w,r);
    }else if(selState==SEL_BOX){
        if(m==M_CUT&&drawing.n==256&&bb_color(&drawing,activeBack,0)<0){
            select_error(w,BB_UNSUPPORTED);return;
        }
        r=bb_capture_mask(&drawing,&selection,&spare,lasso.n?&lasso:0,activeBack);
        if(r==BB_OK)r=bb_copy_dib(w,&spare);
        if(r==BB_OK&&m==M_CUT)r=erase_selection(w);
        if(r!=BB_OK)select_error(w,r);
    }
    edit_menu(w);
}
static int export_selection(HWND w,int cut)
{
    int r,created=0,type=save_type(path);
    if(type<0)return BB_UNSUPPORTED;
    if(cut&&drawing.n==256&&bb_color(&drawing,activeBack,0)<0)return BB_UNSUPPORTED;
    r=check_new_path(path);
    if(r!=BB_OK)return r;
    r=bb_capture_mask(&drawing,&selection,&spare,lasso.n?&lasso:0,activeBack);
    if(r!=BB_OK)return r;
    /* No replacement fallback: the Win16 runtimes do not both provide a
     * rename API. Keep an existing file intact and ask for a fresh name. */
    r=write_image(&spare,path,type,8,&created);
    if(r==BB_OK&&cut)r=erase_selection(w);
    if(r!=BB_OK&&created)delete_path(path);
    return r;
}
static void file_edit(HWND w,WPARAM m)
{
    int mode,r;
    if(m==M_PASTE_FROM){
        if(selState==SEL_FLOAT)return;
        mode=PATH_PASTE;
    }else{
        if(selState!=SEL_BOX)return;
        mode=m==M_CUT_TO?PATH_CUT:PATH_COPY;
    }
    if(!pathdialog(w,mode))return;
    if(mode==PATH_PASTE){
        r=load_path(&spare,path);
        if(r==BB_OK)float_image(w);
    }else r=export_selection(w,mode==PATH_CUT);
    if(smoke_path){smoke_transfer=r;return;}
    if(r==BB_EXISTS)
        MessageBox(w,"This file already exists. Choose a new name so the original is kept.",
                   WIN_TITLE,MB_OK|MB_ICONEXCLAMATION);
    else if(r!=BB_OK)announce(w,r);
}
static void target_size(HWND w)
{
    RECT r;
    int width,height;
    GetClientRect(w,&r);
    width=r.right-LX-2;height=r.bottom-LY-2;
    if(viewH==(int)drawing.h&&height/ZOOM_PIXELS<(int)drawing.h)
        width-=GetSystemMetrics(SM_CXVSCROLL);
    if(viewW==(int)drawing.w&&width/ZOOM_PIXELS<(int)drawing.w)
        height-=GetSystemMetrics(SM_CYHSCROLL);
    zoomW=bounded(width/ZOOM_PIXELS,drawing.w);
    zoomH=bounded(height/ZOOM_PIXELS,drawing.h);
    if(!zoomW)zoomW=1;if(!zoomH)zoomH=1;
}
static void aim_zoom(HWND w,int x,int y)
{
    RECT r;
    int oldX=zoomX,oldY=zoomY;
    zoomX=bounded(x,(int)drawing.w-zoomW);
    zoomY=bounded(y,(int)drawing.h-zoomH);
    SetRect(&r,oldX<zoomX?oldX:zoomX,oldY<zoomY?oldY:zoomY,
        (oldX>zoomX?oldX:zoomX)+zoomW,(oldY>zoomY?oldY:zoomY)+zoomH);
    damage_rect(&r);refresh(w,&r,FALSE);
}
static void begin_zoom(HWND w)
{
    if(zoomMode!=ZOOM_NONE)return;
    if(selState==SEL_FLOAT&&!drop_selection(w))return;
    unselect(w);
    priorX=viewX;priorY=viewY;
    target_size(w);
    zoomMode=ZOOM_TARGET;
    zoomX=viewX;zoomY=viewY;
    aim_zoom(w,viewX,viewY);
    edit_menu(w);
}
static void undo_zoom(HWND w)
{
    if(!zoomEdited)return;
    if(bb_apply_undo(&drawing,&undoImage)){
        dirty=undoDirty;canUndo=zoomEdited=0;title(w);refresh(w,0,FALSE);
    }else announce(w,BB_IO);
}
static void end_zoom(HWND w,int cancel)
{
    if(!zoomMode)return;
    if(cancel)undo_zoom(w);
    drawing.backup=0;zoomEdited=0;zoomMode=ZOOM_NONE;
    viewX=priorX;viewY=priorY;
    resize(w);edit_menu(w);
}
static void zoom_input(HWND w,LPARAM p,int right)
{
    int x,y,k,a=(short)LOWORD(p),b=(short)HIWORD(p);
    U8 *row;
    U32 color=right?activeBack:activeInk;
    RECT r;
    if(!point(p,&x,&y,0))return;
    if(zoomMode==ZOOM_TARGET){
        if(right){end_zoom(w,1);return;}
        aim_zoom(w,x,y);
        zoomMode=ZOOM_GRID;
        viewX=zoomX;viewY=zoomY;
        resize(w);edit_menu(w);return;
    }
    if(zoomMini&&a>=LX+1&&a<LX+viewW+3&&b>=LY+1&&b<LY+viewH+3)return;
    row=bb_row(&drawing,y,0);
    if(!row){announce(w,BB_IO);return;}
    if(drawing.rgb[row[x]]==color)return;
    if(drawing.n==256&&bb_color(&drawing,color,1)==row[x])return;
    if(!zoomEdited){
        if(!remember()){announce(w,BB_IO);return;}
        zoomEdited=1;
    }
    k=bb_color(&drawing,color,1);
    row=bb_row(&drawing,y,1);
    if(!row){announce(w,BB_IO);return;}
    row[x]=(U8)k;dirty=1;title(w);
    SetRect(&r,x,y,x+1,y+1);damage_rect(&r);
    refresh(w,&r,FALSE);
    if(zoomMini){
        SetRect(&r,LX+1,LY+1,LX+viewW+3,LY+viewH+3);
        refresh(w,&r,FALSE);
    }
}
static void toggle_fit(HWND w,int enter)
{
    if(enter){
        if(fitMode)return;
        fitPriorX=viewX;fitPriorY=viewY;fitMode=1;
    }else{
        if(!fitMode)return;
        fitMode=0;viewX=fitPriorX;viewY=fitPriorY;
    }
    resize(w);edit_menu(w);
}
static int palette_index(WPARAM m,int base,int extra)
{
    if(m>=base&&m<base+8)return m-base;
    if(m>=extra&&m<extra+PAL_SLOTS-8)return m-extra+8;
    return -1;
}
static void picture_palette(HWND w,int mono)
{
    HMENU menu;
    if(monoDrawing==mono)return;
    menu=GetMenu(w);
    if(ink>=0&&ink<8)CheckMenuItem(menu,palette_command_id(ink,0),MF_UNCHECKED);
    if(backgroundInk<8)CheckMenuItem(menu,palette_command_id(backgroundInk,1),MF_UNCHECKED);
    monoDrawing=mono;ink=0;backgroundInk=1;
    activeInk=palette_color(ink);activeBack=palette_color(backgroundInk);
    palette_names(w,0);palette_names(w,1);
    edit_menu(w);
}
static void action(HWND w,WPARAM m)
{
    int err,fg=palette_index(m,M_FIRST,M_PAL_MORE),bg=palette_index(m,M_BG_FIRST,M_PAL_MORE_BACK);
    HMENU menu=GetMenu(w);
    if(monoDrawing){
        if(fg>1||bg>1)return;
        if(m==M_MONO_CHECK)fg=2;
        if(m==M_MONO_BG_CHECK)bg=2;
        if(m>=M_MONO_INK_FIRST+3&&m<M_MONO_INK_FIRST+PAL_SLOTS)fg=m-M_MONO_INK_FIRST;
        if(m>=M_MONO_BACK_FIRST+3&&m<M_MONO_BACK_FIRST+PAL_SLOTS)bg=m-M_MONO_BACK_FIRST;
    }
    if(m==M_KEY_PEN){keyboard_toggle(w,KEY_PEN_LATCH);return;}
    keyboard_stop(w);keyKnown=0;
    if(m==M_IMAGE_ATTRIBUTES){picture_attributes(w);return;}
    if(m==M_PAGE_SETUP){page_setup(w);return;}
    if(m==M_PAGE_FILE){page_export(w);return;}
    if(m==M_TEXT_FONT){text_fonts(w);return;}
    if(m==M_TEXT_SIZE_NATIVE||m==M_TEXT_SIZE_DOUBLE){text_size(w,m==M_TEXT_SIZE_DOUBLE);return;}
    if(m==M_TEXT_NORMAL||m==M_TEXT_UNDERLINE||m==M_TEXT_BOLD||m==M_TEXT_ITALIC){
        text_style(w,m);return;
    }
    if(m==M_EDIT_COLORS){edit_palette(w);return;}
    if(m==M_GET_COLORS||m==M_SAVE_COLORS){palette_command(w,m==M_SAVE_COLORS);return;}
    if(words.active){
        if(m==M_UNDO){
            int i,pending=0;
            for(i=0;i<BB_TEXT_LINES;i++)if(words.mask[i].bits){pending=1;break;}
            bb_text_free(&words);refresh(w,0,FALSE);
            if(pending)return;
        }
        if(fg<0&&bg<0&&
           !(m>=M_WIDTH_FIRST&&m<M_WIDTH_FIRST+BB_MAX_WIDTH)&&!text_drop(w))return;
    }
    if(polyCount){poly_discard(w);if(m==M_UNDO)return;}
    if(curvePhase){curve_discard(w);if(m==M_UNDO)return;}
    if(m>=M_WIDTH_FIRST&&m<M_WIDTH_FIRST+BB_MAX_WIDTH){
        CheckMenuItem(menu,M_WIDTH_FIRST+lineWidth-1,MF_UNCHECKED);
        lineWidth=m-M_WIDTH_FIRST+1;
        CheckMenuItem(menu,m,MF_CHECKED);
        return;
    }
    if(m==M_BRUSH_SHAPES){brush_dialog(w);return;}
    if(bg>=0){
        RECT r;
        if(backgroundInk<8)CheckMenuItem(menu,palette_command_id(backgroundInk,1),MF_UNCHECKED);
        backgroundInk=bg;activeBack=palette_color(backgroundInk);
        if(bg<8)CheckMenuItem(menu,m,MF_CHECKED);
        if(selState==SEL_FLOAT)refresh(w,0,FALSE);
        else{SetRect(&r,LX+111,SWATCH_TOP,LX+126,SWATCH_TOP+SWATCH_HEIGHT);refresh(w,&r,FALSE);}
        return;
    }
    if(m==M_PICTURE){view_picture(w);return;}
    if(m==M_ZOOM_IN){if(fitMode)toggle_fit(w,0);else begin_zoom(w);return;}
    if(m==M_ZOOM_OUT){if(zoomMode)end_zoom(w,0);else toggle_fit(w,1);return;}
    if(m==M_MINI){zoomMini=!zoomMini;edit_menu(w);refresh(w,0,TRUE);return;}
    if(zoomMode&&m==M_UNDO){end_zoom(w,1);return;}
    if(zoomMode&&fg<0)end_zoom(w,0);
    if(m==M_COPY||m==M_CUT||m==M_PASTE){clipboard_command(w,m);return;}
    if(m==M_COPY_TO||m==M_CUT_TO||m==M_PASTE_FROM){file_edit(w,m);return;}
    if((m>=M_FLIP_H&&m<=M_SCALE)||m==M_TILT){transform_pick(w,m);return;}
    if(selState==SEL_FLOAT){
        if(m==M_UNDO){unselect(w);return;}
        if(m!=tool&&fg<0&&!drop_selection(w))return;
    }
    if(selState==SEL_BOX&&m!=tool&&fg<0)unselect(w);
    if(fg>=0){
        RECT r;
        if(ink>=0&&ink<8)CheckMenuItem(menu,palette_command_id(ink,0),MF_UNCHECKED);
        ink=fg;activeInk=palette_color(ink);
        if(fg<8)CheckMenuItem(menu,m,MF_CHECKED);
        if(words.active)refresh(w,0,TRUE);
        else{SetRect(&r,LX+94,SWATCH_TOP,LX+109,SWATCH_TOP+SWATCH_HEIGHT);refresh(w,&r,FALSE);}
    }else if(tool_name(m)){
        CheckMenuItem(menu,tool,MF_UNCHECKED);
        tool=m;CheckMenuItem(menu,tool,MF_CHECKED);
        refresh(w,0,TRUE);
    }else switch(m){
    case M_COLOR_REPLACE: replace_visible(w);break;
    case M_NEW:case M_LARGE:
        if(discard(w)){
            if(fitMode)toggle_fit(w,0);
            bb_blank(&drawing,m==M_LARGE?BB_W:newWidth,m==M_LARGE?BB_H:newHeight);
            picture_palette(w,newMono);
            *current=0;currentDepth=8;dirty=canUndo=viewX=viewY=0;title(w);resize(w);
        }
        break;
    case M_OPEN:
        if(discard(w)&&pathdialog(w,PATH_OPEN)){
            err=load_path(&spare,path);
            if(err!=BB_OK){announce(w,err);break;}
            if(msp_name(path)&&!(
#if TEST_FORMAT
                smoke_path?smoke_import:
#endif
                MessageBox(w,"Open this Paint image for conversion? Save writes a BMP, not MSP.",
                           WIN_TITLE,MB_OKCANCEL|MB_ICONQUESTION)==IDOK
            ))break;
            if(fitMode)toggle_fit(w,0);
            adopt();picture_palette(w,0);lstrcpy(current,path);
            dirty=canUndo=0;title(w);resize(w);
        }
        break;
    case M_SAVE_NOW:
        if(msp_name(current)){
            save_default();
            /* Convert next to the source only if no BMP already exists.
             * Otherwise the ordinary Save As dialog asks for a different name. */
            if(check_new_path(path)==BB_OK){
                int created=0;
                err=write_image(&drawing,path,BB_BMP,8,&created);
                if(err==BB_OK){lstrcpy(current,path);currentDepth=8;dirty=0;undoDirty=1;title(w);}
                else{
                    if(created)delete_path(path);
                    announce(w,err);
                }
                break;
            }
        }
        /* New documents and other read-only formats use Save As. */
    case M_SAVE:
        if(pathdialog(w,PATH_SAVE)){
            int type=save_type(path);
            if(type<0){
                MessageBox(w,"Choose a name ending in .BMP or .PCX.",WIN_TITLE,MB_OK);break;
            }
            err=write_image(&drawing,path,type,bmpDepths[depthChoice],0);
            if(err==BB_OK){
                lstrcpy(current,path);
                currentDepth=type==BB_BMP?bmpDepths[depthChoice]:8;
                dirty=0;undoDirty=1;title(w);
            }else if(err==BB_EXISTS){
                MessageBox(w,"Choose a new filename. The original was not changed.",
                           WIN_TITLE,MB_OK|MB_ICONEXCLAMATION);
            }else announce(w,err);
        }
        break;
    case M_UNDO:
        if(canUndo){
            if(bb_apply_undo(&drawing,&undoImage)){canUndo=0;dirty=undoDirty;title(w);refresh(w,0,FALSE);}
            else announce(w,BB_IO);
        }
        break;
    case M_EXIT: SendMessage(w,WM_CLOSE,0,0L);break;
    }
}
static void shape_rect(RECT *r,int x,int y)
{
    int before=lineWidth/2,after=lineWidth-before;
    r->left=bounded((x<sx?x:sx)-before,drawing.w);
    r->right=bounded((x>sx?x:sx)+after,drawing.w);
    r->top=bounded((y<sy?y:sy)-before,drawing.h);
    r->bottom=bounded((y>sy?y:sy)+after,drawing.h);
}
static int drawing_shape(void){return tool>=M_BOX&&tool<=M_OVAL_SOLID;}
static void shape_preview(HWND w,int x,int y)
{
    RECT old,now,damage;
    int i;
    shape_rect(&now,x,y);
    damage=now;
    if(preview){
        shape_rect(&old,ex,ey);
        for(i=old.top;i<old.bottom;i++)
            if(!bb_restore_span(&drawing,&undoImage,i,old.left,old.right)){
                announce(w,BB_IO);return;
            }
        if(damage.left>old.left)damage.left=old.left;
        if(damage.top>old.top)damage.top=old.top;
        if(damage.right<old.right)damage.right=old.right;
        if(damage.bottom<old.bottom)damage.bottom=old.bottom;
    }
    if(!bb_shape_width_pattern(&drawing,tool-M_BOX,sx,sy,x,y,lineWidth,
                               (unsigned)which,(unsigned)whichBack,strokePattern,backPattern)){
        announce(w,BB_IO);return;
    }
    preview=1;ex=x;ey=y;
    damage_rect(&damage);
    refresh(w,&damage,FALSE);
}
static void sample_ink(HWND w,int x,int y)
{
    HMENU menu=GetMenu(w);
    unsigned i;
    U8 *line=bb_row(&drawing,y,0);
    if(!line){announce(w,BB_IO);return;}
    if(ink>=0&&ink<8)CheckMenuItem(menu,palette_command_id(ink,0),MF_UNCHECKED);
    activeInk=drawing.rgb[line[x]];
    ink=-1;
    for(i=0;i<(monoDrawing?2:SOLID_SLOTS);i++)if(activeInk==palette_color(i)){ink=i;break;}
    if(ink>=0&&ink<8)CheckMenuItem(menu,M_FIRST+ink,MF_CHECKED);
    action(w,M_PEN);
}
#if TEST_ROLL_PATTERN
static int watchRollRefusal,rollRefused;
#endif
static int roller_neighbor(int x,int y,U32 color)
{
    U8 *line;
    if(x<0||x>=drawing.w||y<0||y>=drawing.h)return 0;
    line=bb_row(&drawing,y,0);
    if(!line)return -1;
    return drawing.rgb[line[x]]==color;
}
static int pattern_room(const U8 *a,const U8 *b)
{
    unsigned i,j,need=0,seen=0;
    for(i=0;i<4;i++){
        if(a)seen|=1U<<a[i];
        if(b)seen|=1U<<b[i];
    }
    for(i=0;i<SOLID_SLOTS;i++)if(seen&(1U<<i)){
        /* bb_color inserts even when nearest-color fallback is disabled. */
        for(j=0;j<drawing.n&&drawing.rgb[j]!=defaultInks[i];j++);
        if(j==drawing.n)++need;
    }
    return need<=256-drawing.n;
}
static void roller(HWND w,int x,int y)
{
    U8 *line=bb_row(&drawing,y,0);
    U8 indices[BB_TILE_SIZE];
    const U8 *tile=pattern_tile(ink);
    int c,result;
    if(!line){announce(w,BB_IO);return;}
    if(tile){
        U32 seed=drawing.rgb[line[x]];
        unsigned slot=monoDrawing?bb_mono_light(ink,x,y):tile[((y&1)<<1)|(x&1)];
        /* Reapplying to an isolated unchanged pixel should preserve Undo.
         * Wider stipples may contain connected equal-color phases. */
        if(defaultInks[slot]==seed){
            int a=roller_neighbor(x-1,y,seed),b=roller_neighbor(x+1,y,seed);
            int c=roller_neighbor(x,y-1,seed),d=roller_neighbor(x,y+1,seed);
            if(a<0||b<0||c<0||d<0){announce(w,BB_IO);return;}
            if(!(a||b||c||d))return;
        }
        if(!pattern_room(tile,0)){
#if TEST_ROLL_PATTERN
            if(watchRollRefusal){rollRefused=1;return;}
#endif
            MessageBox(w,"This pattern exceeds the 256-color image palette. No pixels were changed.",
                       WIN_TITLE,MB_OK|MB_ICONEXCLAMATION);
            return;
        }
    }else{
        if(drawing.rgb[line[x]]==activeInk)return;
        if(drawing.n==256){
            c=bb_color(&drawing,activeInk,1);
            if(drawing.rgb[line[x]]==drawing.rgb[c])return;
        }
    }
    if(!remember()){announce(w,BB_IO);return;}
    if(tile){
        pattern_ink(ink,indices);
        result=bb_bucket_pattern(&drawing,&spare,x,y,indices);
    }else{
        c=bb_color(&drawing,activeInk,1);
        result=bb_bucket(&drawing,&spare,x,y,c);
    }
    drawing.backup=0;
    if(result==BB_OK)dirty=1;
    else{
        if(bb_apply_undo(&drawing,&undoImage)){dirty=undoDirty;canUndo=0;}
        announce(w,result);
    }
    title(w);refresh(w,0,TRUE);
}
static void begin_selection(HWND w,LPARAM p,int right,WPARAM keys)
{
    BBBox old;
    int x,y,inside=point(p,&x,&y,0);
    if(tiltPick&&selState==SEL_FLOAT){
        if(!inside||right)return;
        sel_bounds(&old);
        keepSource=!clearPick;transparent=0;
        floatX=sx=x;floatY=sy=y;tiltBase=floatSkew;
        selecting=4;drag=1;SetCapture(w);sel_draw(w,&old);return;
    }
    if(resizePick&&selState==SEL_FLOAT){
        if(!inside||right)return;
        sel_bounds(&old);
        keepSource=!clearPick;transparent=0;
        floatX=sx=x;floatY=sy=y;floatW=floatH=1;
        selecting=3;drag=1;SetCapture(w);sel_draw(w,&old);return;
    }
    if(selState){
        sel_bounds(&old);
        if(inside&&hit_box(&old,x,y)&&
                  (selState!=SEL_FLOAT||(x>=float_left(y)&&x<float_left(y)+floatW))&&inside_lasso(x,y)){
            if(selState==SEL_BOX){
                int r=float_pick();
                if(r!=BB_OK){select_error(w,r);return;}
            }
            transparent=!right;
            if(keys&MK_SHIFT)keepSource=1;
            holdX=x-floatX;holdY=y-floatY;
            drag=1;selecting=2;
            SetCapture(w);sel_draw(w,0);
            return;
        }
        if(selState==SEL_FLOAT){drop_selection(w);return;}
        unselect(w);
    }
    if(!inside||right)return;
    selecting=tool==M_SCISSORS?5:1;drag=1;sx=x;sy=y;selState=SEL_BOX;
    lasso.n=0;if(selecting==5)bb_lasso_add(&lasso,x,y);
    bb_pick_box(&drawing,&selection,x,y,x+1,y+1);
    SetCapture(w);sel_draw(w,0);
}
static void track_selection(HWND w,int x,int y,WPARAM keys)
{
    BBBox old;
    sel_bounds(&old);
    if(selecting==5){
        BBVertex last=lasso.v[lasso.n-1];
        RECT mark;
        if(last.x==x&&last.y==y)return;
        if(!bb_lasso_add(&lasso,x,y)){
            selecting=drag=0;ReleaseCapture();unselect(w);
            MessageBox(w,"This outline has too many bends. Try a simpler cutout.",WIN_TITLE,MB_OK);
            return;
        }
        if(x<selection.left)selection.left=x;if(x>=selection.right)selection.right=x+1;
        if(y<selection.top)selection.top=y;if(y>=selection.bottom)selection.bottom=y+1;
        SetRect(&mark,x<last.x?x:last.x,y<last.y?y:last.y,
                     (x>last.x?x:last.x)+1,(y>last.y?y:last.y)+1);
        damage_rect(&mark);refresh(w,&mark,FALSE);return;
    }
    if(selecting==1){
        bb_pick_box(&drawing,&selection,sx<x?sx:x,sy<y?sy:y,
                    (sx>x?sx:x)+1,(sy>y?sy:y)+1);
    }else if(selecting==2){
        if(keys&MK_SHIFT)keepSource=1;
        floatX=x-holdX;floatY=y-holdY;
    }else if(selecting==3){
        int width=(x>=sx?x-sx:0)+1,height=(y>=sy?y-sy:0)+1;
        unsigned byWidth,byHeight;
        if(keys&MK_SHIFT){
            byWidth=(unsigned)((U32)width*spare.h/spare.w);
            byHeight=(unsigned)((U32)height*spare.w/spare.h);
            if(byWidth<=(unsigned)height)height=byWidth?byWidth:1;
            else width=byHeight?byHeight:1;
        }
        floatW=width;floatH=height;
    }else{
        int delta=tiltBase+x-sx;
        floatSkew=delta < -BB_W?-BB_W:delta>BB_W?BB_W:delta;
    }
    sel_draw(w,&old);
}
static int pick_palette(HWND w,LPARAM p,int right)
{
    int x=(short)LOWORD(p)-SWATCH_X,y=(short)HIWORD(p),slot;
    if(drag||x<0||x>=SWATCH_COLS*SWATCH_STEP)return 0;
    slot=x/SWATCH_STEP;
    if(y>=SWATCH_BOTTOM&&y<SWATCH_BOTTOM+SWATCH_HEIGHT)slot+=SWATCH_COLS;
    else if(y<SWATCH_TOP||y>=SWATCH_TOP+SWATCH_HEIGHT)return 0;
    if(monoDrawing){
        action(w,palette_command_id(bb_mono_order(slot),right));
        return 1;
    }
    if(slot<8)action(w,(right?M_BG_FIRST:M_FIRST)+slot);
    else action(w,(right?M_PAL_MORE_BACK:M_PAL_MORE)+slot-8);
    return 1;
}
static void poly_discard(HWND w)
{
    polyCount=0;
    if(polyHeld){polyHeld=drag=0;ReleaseCapture();}
    refresh(w,0,FALSE);
}
static void poly_follow(HWND w,LPARAM at,WPARAM keys)
{
    BBVertex p,last=poly[polyCount-1],old=polyCursor;
    RECT r;
    if(!point(at,&p.x,&p.y,1))return;
    if(keys&MK_SHIFT)p=bb_snap(last,p);
    if(old.x==p.x&&old.y==p.y)return;
    SetRect(&r,last.x,last.y,last.x+1,last.y+1);
    if(old.x<r.left)r.left=old.x;
    if(p.x<r.left)r.left=p.x;
    if(old.y<r.top)r.top=old.y;
    if(p.y<r.top)r.top=p.y;
    if(old.x>=r.right)r.right=old.x+1;
    if(p.x>=r.right)r.right=p.x+1;
    if(old.y>=r.bottom)r.bottom=old.y+1;
    if(p.y>=r.bottom)r.bottom=p.y+1;
    polyCursor=p;damage_rect(&r);refresh(w,&r,FALSE);
}
static void poly_begin(HWND w,LPARAM at,WPARAM keys)
{
    BBVertex v;
    if(drag||!point(at,&v.x,&v.y,0))return;
    if(!polyCount)poly[polyCount++]=v;
    if(polyCount>=BB_POLY_MAX){MessageBeep(0);return;}
    polyHeld=drag=1;SetCapture(w);
    polyCursor=poly[polyCount-1];
    poly_follow(w,at,keys);
}
static void poly_anchor(void)
{
    BBVertex p=poly[polyCount-1];
    if(polyCount<BB_POLY_MAX&&(p.x!=polyCursor.x||p.y!=polyCursor.y))poly[polyCount++]=polyCursor;
}
typedef struct { U8 indices[BB_TILE_SIZE];const U8 *pattern;unsigned solid; } ShapeInk;
static int shape_inks(int filled,ShapeInk *fg,ShapeInk *bg)
{
    const U8 *front=pattern_tile(ink),*back=filled?pattern_tile(backgroundInk):0;
    if((front||back)&&!pattern_room(front,back))return BB_COLORS;
    if(!remember())return BB_IO;
    /* Allocate exact pattern phases before any flat color can take a slot. */
    fg->pattern=pattern_ink(ink,fg->indices);
    bg->pattern=filled?pattern_ink(backgroundInk,bg->indices):0;
    fg->solid=fg->pattern?fg->indices[0]:(unsigned)bb_color(&drawing,activeInk,1);
    bg->solid=bg->pattern?bg->indices[0]:filled?(unsigned)bb_color(&drawing,activeBack,1):fg->solid;
    return BB_OK;
}
static void shape_ink_error(HWND w,int err)
{
    if(err!=BB_COLORS)announce(w,err);
    else MessageBox(w,"This pattern exceeds the 256-color image palette. No pixels were changed.",
                    WIN_TITLE,MB_OK|MB_ICONEXCLAMATION);
}
static void poly_finish(HWND w,LPARAM at,WPARAM keys)
{
    BBVertex v;
    ShapeInk fg,bg;
    int err,filled=tool==M_POLY_SOLID;
    if(polyCount<2||!point(at,&v.x,&v.y,0))return;
    if(keys&MK_SHIFT)v=bb_snap(poly[polyCount-1],v);
    polyCursor=v;poly_anchor();
    if(polyCount<3)return;
    err=shape_inks(filled,&fg,&bg);
    if(err!=BB_OK){poly_discard(w);shape_ink_error(w,err);return;}
    if(!bb_polygon_pattern(&drawing,poly,polyCount,filled,lineWidth,fg.solid,bg.solid,fg.pattern,bg.pattern)){
        if(bb_apply_undo(&drawing,&undoImage)){dirty=undoDirty;canUndo=0;}
        drawing.backup=0;poly_discard(w);title(w);announce(w,BB_IO);return;
    }
    drawing.backup=0;dirty=1;title(w);poly_discard(w);
}
/* The three mouse-up events are distinct: anchor the second endpoint,
 * keep the first bend staged, then commit. Clicking the second endpoint
 * on the last gesture leaves its control there, giving one bend. */
static void curve_discard(HWND w)
{
    curvePhase=0;
    if(curveHeld){curveHeld=drag=0;ReleaseCapture();}
    refresh(w,0,FALSE);
}
static void curve_follow(HWND w,LPARAM at)
{
    BBVertex p;
    RECT r;
    unsigned i,k=curvePhase==1?3:curvePhase-1;
    if(!point(at,&p.x,&p.y,1)||(p.x==curve[k].x&&p.y==curve[k].y))return;
    SetRect(&r,p.x,p.y,p.x+1,p.y+1);
    for(i=0;i<4;i++){
        if(curve[i].x<r.left)r.left=curve[i].x;
        if(curve[i].y<r.top)r.top=curve[i].y;
        if(curve[i].x>=r.right)r.right=curve[i].x+1;
        if(curve[i].y>=r.bottom)r.bottom=curve[i].y+1;
    }
    curve[k]=p;damage_rect(&r);refresh(w,&r,FALSE);
}
static void curve_begin(HWND w,LPARAM at)
{
    BBVertex p;
    if(drag||!point(at,&p.x,&p.y,0))return;
    if(!curvePhase){curve[0]=curve[1]=curve[2]=curve[3]=p;curvePhase=1;}
    curveHeld=drag=1;SetCapture(w);curve_follow(w,at);
}
static void curve_release(HWND w,LPARAM at)
{
    ShapeInk fg,bg;
    int err;
    curve_follow(w,at);
    curveHeld=drag=0;ReleaseCapture();
    if(curvePhase==1){
        if(curve[0].x==curve[3].x&&curve[0].y==curve[3].y){curve_discard(w);return;}
        curve[2]=curve[3];curvePhase=2;return;
    }
    if(curvePhase==2){curvePhase=3;return;}
    err=shape_inks(0,&fg,&bg);
    if(err!=BB_OK){curve_discard(w);shape_ink_error(w,err);return;}
    if(!bb_draw_curve_pattern(&drawing,curve,lineWidth,fg.solid,fg.pattern)){
        if(bb_apply_undo(&drawing,&undoImage)){dirty=undoDirty;canUndo=0;}
        drawing.backup=0;curve_discard(w);title(w);announce(w,BB_IO);return;
    }
    drawing.backup=0;dirty=1;title(w);curve_discard(w);
}
static void round_discard(HWND w)
{
    if(!roundHeld)return;
    roundHeld=drag=0;ReleaseCapture();refresh(w,0,FALSE);
}
static void round_track(HWND w,int x,int y,WPARAM keys)
{
    RECT before,after;
    roundX=x;roundY=y;
    if(keys&MK_SHIFT){
        int dx=x-sx,dy=y-sy,ax=absval(dx),ay=absval(dy);
        int span=ax>ay?ax:ay;
        int directionX=dx<0||(!dx&&sx>drawing.w/2)?-1:1;
        int directionY=dy<0||(!dy&&sy>drawing.h/2)?-1:1;
        span=bounded(span,directionX<0?sx:drawing.w-1-sx);
        span=bounded(span,directionY<0?sy:drawing.h-1-sy);
        x=sx+span*directionX;y=sy+span*directionY;
    }
    if(x==ex&&y==ey)return;
    shape_rect(&before,ex,ey);shape_rect(&after,x,y);
    if(after.left<before.left)before.left=after.left;
    if(after.top<before.top)before.top=after.top;
    if(after.right>before.right)before.right=after.right;
    if(after.bottom>before.bottom)before.bottom=after.bottom;
    ex=x;ey=y;damage_rect(&before);refresh(w,&before,FALSE);
}
static void round_finish(HWND w,LPARAM at,WPARAM keys)
{
    int x,y,filled=tool==M_ROUND_SOLID;
    unsigned fg,bg;
    if(point(at,&x,&y,1))round_track(w,x,y,keys);
    if(!remember()){round_discard(w);announce(w,BB_IO);return;}
    fg=(unsigned)bb_color(&drawing,activeInk,1);
    bg=filled?(unsigned)bb_color(&drawing,activeBack,1):fg;
    if(bb_rounded_box(&drawing,sx,sy,ex,ey,filled,lineWidth,fg,bg))dirty=1;
    else{
        if(bb_apply_undo(&drawing,&undoImage)){dirty=undoDirty;canUndo=0;}
        drawing.backup=0;round_discard(w);title(w);announce(w,BB_IO);return;
    }
    drawing.backup=0;title(w);round_discard(w);
}
long CALLBACK __export BrushWnd(HWND w,UINT msg,WPARAM a,LPARAM b)
{
    int x,y;
    switch(msg){
    case WM_PAINT: paint(w);return 0;
    case WM_SIZE: keyboard_stop(w);keyKnown=0;if(text_drop(w))resize(w);return 0;
    case WM_HSCROLL: keyboard_stop(w);keyKnown=0;if(text_drop(w))scroll_canvas(w,SB_HORZ,a,b);return 0;
    case WM_VSCROLL: keyboard_stop(w);keyKnown=0;if(text_drop(w))scroll_canvas(w,SB_VERT,a,b);return 0;
    case WM_KILLFOCUS: keyboard_stop(w);keyKnown=0;break;
    case WM_INITMENU: edit_menu(w);return 0;
    case WM_KEYUP:
        if(a==VK_INSERT&&keyPen==KEY_PEN_INSERT){keyboard_stop(w);return 0;}
        if(a==VK_SHIFT&&roundHeld){round_track(w,roundX,roundY,0);return 0;}
        break;
    case WM_CHAR:
        if(words.active){text_key(w,a);return 0;}
        break;
    case WM_KEYDOWN:
        if(a==VK_ESCAPE&&keyPen){keyboard_stop(w);return 0;}
        if(keyboard_available()&&!(GetKeyState(VK_CONTROL)&0x8000)){
            int shifted=(GetKeyState(VK_SHIFT)&0x8000)!=0;
            if(a=='K'){
                if(!(b&0x40000000UL))keyboard_toggle(w,KEY_PEN_LATCH);
                return 0;
            }
            if(a==VK_INSERT){keyboard_start(w,KEY_PEN_INSERT);return 0;}
            if(a>=VK_LEFT&&a<=VK_DOWN&&(!shifted||keyPen)){keyboard_move(w,a);return 0;}
            if(!keyPen&&(a==VK_HOME||a==VK_END||a==VK_PRIOR||a==VK_NEXT)){
                WORD step=a==VK_HOME?SB_TOP:a==VK_END?SB_BOTTOM:a==VK_PRIOR?SB_PAGEUP:SB_PAGEDOWN;
                keyKnown=0;scroll_canvas(w,shifted?SB_HORZ:SB_VERT,step,0);return 0;
            }
        }
        /* Escape is an explicit BrushBench cancel; retail Win3 does
         * not erase the pending text when Escape is pressed. */
        if(a==VK_ESCAPE&&words.active){bb_text_free(&words);refresh(w,0,FALSE);return 0;}
        if(a==VK_SHIFT&&roundHeld){round_track(w,roundX,roundY,MK_SHIFT);return 0;}
        if(a==VK_ESCAPE&&drag&&tool==M_COLOR_ERASE){color_cancel(w);return 0;}
        if(a==VK_ESCAPE&&roundHeld){round_discard(w);return 0;}
        if(a==VK_ESCAPE&&polyCount){poly_discard(w);return 0;}
        if(a==VK_ESCAPE&&curvePhase){curve_discard(w);return 0;}
        if(a==VK_ESCAPE&&drag&&tool==M_AIRBRUSH){
            SendMessage(w,WM_CANCELMODE,0,0L);return 0;
        }
        if(a==VK_ESCAPE&&selecting==5){SendMessage(w,WM_CANCELMODE,0,0);return 0;}
        if(a==VK_ESCAPE&&fitMode){toggle_fit(w,0);return 0;}
        if(a==VK_ESCAPE&&zoomMode){end_zoom(w,1);return 0;}
        if(a==VK_ESCAPE&&selState){
            if(drag){drag=selecting=0;ReleaseCapture();}
            unselect(w);return 0;
        }
        if(a==VK_LEFT||a==VK_RIGHT){keyKnown=0;if(text_drop(w))scroll_canvas(w,SB_HORZ,a==VK_LEFT?SB_LINEUP:SB_LINEDOWN,0);return 0;}
        if(a==VK_UP||a==VK_DOWN){keyKnown=0;if(text_drop(w))scroll_canvas(w,SB_VERT,a==VK_UP?SB_LINEUP:SB_LINEDOWN,0);return 0;}
        break;
    case WM_TIMER:
        if(a==AIR_TIMER){
#if TEST_ART
            if(airOn)++airSerial;
#endif
            spray(w);return 0;
        }
#if BB_SMOKE
        if(a==77){KillTimer(w,77);smoke(w);return 0;}
#endif
        break;
    case WM_CLOSE:
        keyboard_stop(w);
        if(!text_drop(w))return 0;
        if(roundHeld)round_discard(w);
        if(polyCount)poly_discard(w);
        if(curvePhase)curve_discard(w);
        if(drag&&tool==M_AIRBRUSH)SendMessage(w,WM_CANCELMODE,0,0L);
        if((selState!=SEL_FLOAT||drop_selection(w))&&discard(w))DestroyWindow(w);
        return 0;
    case WM_DESTROY: bb_text_free(&words);stop_air(w);PostQuitMessage(0);return 0;
    case WM_COMMAND: if(!drag)action(w,a);return 0;
    case WM_RBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
        keyboard_stop(w);keyKnown=0;
        if(roundHeld){round_discard(w);return 0;}
        if(polyCount){poly_discard(w);return 0;}
        if(curvePhase){curve_discard(w);return 0;}
        if(selecting==5){SendMessage(w,WM_CANCELMODE,0,0);return 0;}
        if(pick_palette(w,b,1))return 0;
        if(zoomMode){zoom_input(w,b,1);return 0;}
        if(lasso_tool()&&!drag)begin_selection(w,b,1,a);
        return 0;
    case WM_LBUTTONDBLCLK:
        if(pick_palette(w,b,0)){edit_palette(w);return 0;}
        if(poly_tool()&&polyCount&&!fitMode&&!zoomMode){poly_finish(w,b,a);return 0;}
        /* Other tools keep treating a second click as a left-button press. */
    case WM_LBUTTONDOWN:
        keyboard_stop(w);keyKnown=0;
        if(pick_palette(w,b,0))return 0;
        if(zoomMode){zoom_input(w,b,0);return 0;}
        if(lasso_tool()){if(!drag)begin_selection(w,b,0,a);return 0;}
        if(fitMode)return 0;
        if(tool==M_TEXT){if(point(b,&x,&y,0))text_anchor(w,x,y);return 0;}
        if(poly_tool()){poly_begin(w,b,a);return 0;}
        if(tool==M_CURVE){curve_begin(w,b);return 0;}
        if(!drag&&point(b,&x,&y,0)){
            if(tool==M_COLOR_ERASE){
                if(activeInk!=activeBack){
                    color_reset();sx=ex=x;sy=ey=y;drag=1;SetCapture(w);
                    color_track(w,x,y,a);
                }
                return 0;
            }
            if(round_tool()){
                sx=ex=roundX=x;sy=ey=roundY=y;roundHeld=drag=1;SetCapture(w);
                return 0;
            }
            if(tool==M_PICK){sample_ink(w,x,y);return 0;}
            if(tool==M_BUCKET){roller(w,x,y);return 0;}
            if(!remember()){announce(w,BB_IO);return 0;}
            strokePattern=tool==M_AIRBRUSH?0:pattern_ink(tool==M_ERASE?backgroundInk:ink,strokeTile);
            which=strokePattern?strokeTile[0]:bb_color(&drawing,tool==M_ERASE?activeBack:activeInk,1);
            backPattern=0;whichBack=which;
            if(tool==M_BOX_SOLID||tool==M_OVAL_SOLID){
                backPattern=pattern_ink(backgroundInk,backTile);
                whichBack=backPattern?backTile[0]:bb_color(&drawing,activeBack,1);
            }
            drag=1;preview=0;SetCapture(w);sx=ex=x;sy=ey=y;
            if(tool==M_AIRBRUSH){
                if(!SetTimer(w,AIR_TIMER,AIR_INTERVAL,0)){
                    bb_apply_undo(&drawing,&undoImage);
                    drawing.backup=0;canUndo=drag=0;ReleaseCapture();
                    announce(w,BB_IO);return 0;
                }
                airOn=airInside=1;spray(w);
            }else if(drawing_shape())shape_preview(w,x,y);
            else if(tool!=M_LINE)stroke(w,x,y,x,y);
        }
        return 0;
    case WM_MOUSEMOVE:
        if(!keyPen&&!drag&&tool==M_PEN){
            keyKnown=point(b,&keyX,&keyY,0);
        }
        if(drag&&tool==M_COLOR_ERASE){if(point(b,&x,&y,1))color_track(w,x,y,a);return 0;}
        if(roundHeld){if(point(b,&x,&y,1))round_track(w,x,y,a);return 0;}
        if(curveHeld){curve_follow(w,b);return 0;}
        if(polyHeld){poly_follow(w,b,a);return 0;}
        if(zoomMode){if(zoomMode==ZOOM_TARGET&&point(b,&x,&y,0))aim_zoom(w,x,y);return 0;}
        if(selecting&&point(b,&x,&y,1)){track_selection(w,x,y,a);return 0;}
        if(airOn){
            airInside=point(b,&x,&y,0);
            if(airInside){ex=x;ey=y;}
            return 0;
        }
        if(drag&&tool!=M_LINE&&point(b,&x,&y,1)&&(x!=ex||y!=ey)){
            if(drawing_shape())shape_preview(w,x,y);
            else {stroke(w,ex,ey,x,y);ex=x;ey=y;}
        }
        return 0;
    case WM_CANCELMODE:
        keyboard_stop(w);keyKnown=0;
        if(drag&&tool==M_COLOR_ERASE){color_cancel(w);return 0;}
        if(roundHeld){round_discard(w);return 0;}
        if(curvePhase){curve_discard(w);return 0;}
        if(polyCount){poly_discard(w);return 0;}
        if(selecting){selecting=drag=0;ReleaseCapture();unselect(w);return 0;}
        if(drag){
            if(drawing_shape()||airOn){
                stop_air(w);
                if(bb_apply_undo(&drawing,&undoImage)){dirty=undoDirty;canUndo=0;}
            }
            drawing.backup=0;
            drag=preview=0;ReleaseCapture();refresh(w,0,TRUE);title(w);
        }
        return 0;
    case WM_RBUTTONUP:
        if(!selecting||selecting==5)return 0;
        /* Same selection tracking for the opaque mouse button. */
    case WM_LBUTTONUP:
        if(drag&&tool==M_COLOR_ERASE){
            if(point(b,&x,&y,1))color_track(w,x,y,a);
            if(drag){drawing.backup=0;colorIndex=-1;drag=0;ReleaseCapture();}
            return 0;
        }
        if(roundHeld){round_finish(w,b,a);return 0;}
        if(curveHeld){curve_release(w,b);return 0;}
        if(polyHeld){
            poly_follow(w,b,a);poly_anchor();polyHeld=drag=0;ReleaseCapture();return 0;
        }
        if(selecting){
            int was=selecting;
            if(point(b,&x,&y,1))track_selection(w,x,y,a);
            if(!selecting)return 0; /* A complex trace may have been canceled. */
            if(selecting==3)resizePick=0;
            if(selecting==4)tiltPick=0;
            selecting=drag=0;ReleaseCapture();
            if(was==5){if(bb_lasso_valid(&lasso))sel_draw(w,0);else unselect(w);}
            edit_menu(w);return 0;
        }
        if(airOn){
            stop_air(w);drawing.backup=0;drag=0;ReleaseCapture();return 0;
        }
        if(drag&&point(b,&x,&y,1)){
            if(drawing_shape()){
                if(x!=ex||y!=ey)shape_preview(w,x,y);
                if(!dirty){dirty=1;title(w);}
            }else if(tool==M_LINE)stroke(w,sx,sy,x,y);
            else stroke(w,ex,ey,x,y);
            drawing.backup=0;drag=0;ReleaseCapture();
        }
        return 0;
    }
    return DefWindowProc(w,msg,a,b);
}
#if BB_SMOKE
static void testdrag(HWND w,int x,int y,int tx,int ty)
{
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,MAKELONG(LX+x*scale,LY+y*scale));
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,MAKELONG(LX+tx*scale,LY+ty*scale));
    SendMessage(w,WM_LBUTTONUP,0,MAKELONG(LX+tx*scale,LY+ty*scale));
    UpdateWindow(w);
}
static U32 at(Image *i,int x,int y)
{
    U8 *p=bb_row(i,y,0);
    return p?i->rgb[p[x]]:0xffffffffUL;
}
static DWORD where(int x,int y){return MAKELONG(LX+x*scale,LY+y*scale);}
static int onscreen(HWND w,int x,int y,U32 color)
{
    HDC h=GetDC(w);
    int ok=h&&GetPixel(h,LX+x*scale,LY+y*scale)==color;
    if(h)ReleaseDC(w,h);
    return ok;
}
static U32 pixel(HWND w,int x,int y)
{
    HDC h=GetDC(w);
    U32 c=0xffffffffUL;
    if(h){c=GetPixel(h,x,y);ReleaseDC(w,h);}
    return c;
}
#if TEST_BASE
static void brush_checks(HWND w,int *out)
{
    static const U8 tips[BB_TIP_COUNT][5]={
        {31,31,31,31,31},{14,31,31,31,14},{0,0,31,0,0},
        {4,4,4,4,4},{16,8,4,2,1},{1,2,4,8,16}
    };
    int i,x,y,c;
    for(i=0;i<6;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;
    resize(w);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_BRUSH,0);
    SendMessage(w,WM_COMMAND,M_WIDTH_5,0);
    smokeBrush=BB_TIP_ROUND;smokeBrushAccept=1;smokeBrushChecked=0;
    SendMessage(w,WM_COMMAND,M_BRUSH_SHAPES,0);
    out[0]=tool==M_BRUSH&&lineWidth==5&&brushShape==BB_TIP_ROUND&&smokeBrushChecked;
    smokeBrush=BB_TIP_V;smokeBrushAccept=0;smokeBrushChecked=0;
    SendMessage(w,WM_COMMAND,M_BRUSH_SHAPES,0);
    out[0]=out[0]&&brushShape==BB_TIP_ROUND&&smokeBrushChecked;
    out[1]=1;
    for(i=0;i<BB_TIP_COUNT;i++){
        c=6+9*i;
        smokeBrush=i;smokeBrushAccept=1;smokeBrushChecked=0;
        SendMessage(w,WM_COMMAND,M_BRUSH_SHAPES,0);
        testdrag(w,c,8,c,8);
        out[1]=out[1]&&brushShape==i&&smokeBrushChecked&&onscreen(w,c,8,0);
        for(y=0;y<5;y++)for(x=0;x<5;x++)
            out[1]=out[1]&&at(&drawing,c-2+x,6+y)==((tips[i][y]&(1<<x))?0:WHITE);
    }
    smokeBrush=BB_TIP_SQUARE;
    SendMessage(w,WM_COMMAND,M_BRUSH_SHAPES,0);
    smokeBrush=-1;
    testdrag(w,0,0,0,0);
    out[2]=at(&drawing,0,0)==0&&at(&drawing,2,2)==0&&at(&drawing,3,2)==WHITE;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[2]=out[2]&&at(&drawing,0,0)==WHITE&&at(&drawing,6,8)==0;
    SendMessage(w,WM_COMMAND,M_LINE,0);
    SendMessage(w,WM_COMMAND,M_WIDTH_3,0);
    testdrag(w,10,20,22,20);
    out[3]=at(&drawing,16,18)==WHITE&&at(&drawing,16,19)==0&&
        at(&drawing,16,20)==0&&at(&drawing,16,21)==0&&at(&drawing,16,22)==WHITE&&
        onscreen(w,16,21,0);
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[3]=out[3]&&at(&drawing,16,20)==WHITE;
    SendMessage(w,WM_COMMAND,M_BOX,0);
    testdrag(w,33,19,43,29);
    out[4]=at(&drawing,38,18)==0&&at(&drawing,38,20)==0&&
        at(&drawing,38,21)==WHITE&&onscreen(w,38,20,0);
    SendMessage(w,WM_COMMAND,M_BG_RED,0);
    SendMessage(w,WM_COMMAND,M_BOX_SOLID,0);
    testdrag(w,48,19,58,29);
    out[4]=out[4]&&at(&drawing,53,18)==0xffUL&&at(&drawing,53,20)==0xffUL&&
        at(&drawing,53,21)==0&&at(&drawing,53,24)==0&&at(&drawing,53,17)==WHITE;
    delete_path("BBBRUSH.BMP");
    smoke_path="BBBRUSH.BMP";
    SendMessage(w,WM_COMMAND,M_SAVE_NOW,0);
    smoke_path=0;
    out[5]=load_path(&spare,"BBBRUSH.BMP")==BB_OK&&bb_same(&drawing,&spare)&&
        at(&spare,51,8)==0&&at(&spare,53,18)==0xffUL&&at(&spare,16,20)==WHITE;
    SendMessage(w,WM_COMMAND,M_WIDTH_1,0);
    SendMessage(w,WM_COMMAND,M_BG_WHITE,0);
    *current=0;
}
#endif
#if TEST_BASE
static void file_command_checks(HWND w,int *out)
{
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;
    resize(w);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    SendMessage(w,WM_COMMAND,M_LARGE,0);
    out[0]=drawing.w==640&&drawing.h==480&&tool==M_PEN&&
           at(&drawing,639,479)==WHITE&&!dirty;
    SendMessage(w,WM_COMMAND,M_NEW,0);
    out[0]=out[0]&&drawing.w==BB_NEW_W&&drawing.h==BB_NEW_H&&tool==M_PEN;
    delete_path("BBSHORT.BMP");
    testdrag(w,12,12,12,12);
    smoke_path="BBSHORT.BMP";
    SendMessage(w,WM_COMMAND,M_SAVE_NOW,0);
    smoke_path=0;
    out[1]=!dirty&&tool==M_PEN&&!lstrcmpi(current,"BBSHORT.BMP")&&
           load_path(&spare,"BBSHORT.BMP")==BB_OK&&at(&spare,12,12)==0;
    testdrag(w,13,13,13,13);
    SendMessage(w,WM_COMMAND,M_SAVE_NOW,0);
    out[1]=out[1]&&!dirty&&tool==M_PEN&&load_path(&spare,"BBSHORT.BMP")==BB_OK&&
           bb_same(&drawing,&spare)&&at(&spare,13,13)==0;
    SendMessage(w,WM_COMMAND,M_SELECT,0);
    out[0]=out[0]&&tool==M_SELECT&&!lstrcmp(tool_name(tool),"Select");
    *current=0;
}
#endif
#if TEST_PICK
static void tilt_checks(HWND w,int *out)
{
    unsigned i;
    for(i=0;i<5;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;
    resize(w);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,5,5,5,5);testdrag(w,6,6,6,6);
    testdrag(w,5,7,5,7);testdrag(w,7,8,7,8);testdrag(w,12,9,12,9);
    SendMessage(w,WM_COMMAND,M_SELECT,0);
    testdrag(w,5,5,8,8);
    SendMessage(w,WM_COMMAND,M_TILT,0);
    testdrag(w,20,12,26,12);
    out[0]=selState==SEL_FLOAT&&floatSkew==6&&floatX==20&&floatY==12&&
        onscreen(w,23,13,0)&&at(&drawing,5,5)==0&&at(&drawing,23,13)==WHITE;
    out[1]=pixel(w,LX+26*scale,LY+16*scale-1)==0&&
           pixel(w,LX+20*scale,LY+16*scale-1)==WHITE;
    SendMessage(w,WM_COMMAND,M_PEN,0);
    out[0]=out[0]&&at(&drawing,20,12)==0&&at(&drawing,23,13)==0&&
        at(&drawing,24,14)==0&&at(&drawing,28,15)==0&&at(&drawing,5,5)==0&&at(&drawing,12,9)==0;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[0]=out[0]&&at(&drawing,28,15)==WHITE&&at(&drawing,5,5)==0;
    SendMessage(w,WM_COMMAND,M_SELECT,0);
    testdrag(w,5,5,8,8);
    SendMessage(w,WM_COMMAND,M_TILT,0);
    testdrag(w,20,12,22,12);
    SendMessage(w,WM_COMMAND,M_TILT,0);
    testdrag(w,20,12,24,12);
    out[2]=selState==SEL_FLOAT&&floatSkew==6&&onscreen(w,23,13,0);
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
    out[2]=out[2]&&selState==SEL_NONE&&at(&drawing,23,13)==WHITE&&at(&drawing,5,5)==0;
    testdrag(w,5,5,8,8);
    SendMessage(w,WM_COMMAND,M_CLEAR,0);
    SendMessage(w,WM_COMMAND,M_TILT,0);
    testdrag(w,26,12,22,12);
    out[3]=selState==SEL_FLOAT&&floatSkew==-4&&floatX==26&&
        onscreen(w,26,13,0)&&onscreen(w,5,5,WHITE)&&at(&drawing,5,5)==0;
    delete_path("BBTILT.BMP");
    smoke_path="BBTILT.BMP";
    SendMessage(w,WM_COMMAND,M_SAVE,0);
    smoke_path=0;
    out[3]=out[3]&&selState==SEL_NONE&&at(&drawing,5,5)==WHITE&&
        at(&drawing,26,12)==0&&at(&drawing,26,13)==0&&at(&drawing,24,14)==0&&at(&drawing,24,15)==0;
    out[4]=load_path(&spare,"BBTILT.BMP")==BB_OK&&bb_same(&drawing,&spare)&&
        at(&spare,12,9)==0&&at(&spare,5,5)==WHITE;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[4]=out[4]&&at(&drawing,5,5)==0&&at(&drawing,24,15)==WHITE&&at(&drawing,12,9)==0;
    testdrag(w,5,5,8,8);
    SendMessage(w,WM_COMMAND,M_CLEAR,0);
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
    *current=0;
}
#endif
#if TEST_VIEW
static void background_checks(HWND w,int *out)
{
    int x,y;
    out[0]=out[1]=out[2]=out[3]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;
    resize(w);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,MAKELONG(SWATCH_X+SWATCH_STEP+4,8));
    SendMessage(w,WM_RBUTTONDOWN,MK_RBUTTON,MAKELONG(SWATCH_X+4,8));
    out[0]=activeInk==WHITE&&activeBack==0&&!dirty&&
        pixel(w,LX+98,7)==WHITE&&pixel(w,LX+115,7)==0&&at(&drawing,4,4)==WHITE;
    SendMessage(w,WM_COMMAND,M_BG_RED,0);
    out[0]=out[0]&&activeBack==0xffUL&&activeInk==WHITE;
    SendMessage(w,WM_COMMAND,M_BG_BLACK,0);
    SendMessage(w,WM_COMMAND,M_ZOOM_IN,0);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(34,20));
    SendMessage(w,WM_LBUTTONUP,0,where(34,20));
    if(zoomMode==ZOOM_GRID){
        x=51-viewX;y=27-viewY;
        SendMessage(w,WM_RBUTTONDOWN,MK_RBUTTON,where(x,y));
        SendMessage(w,WM_RBUTTONUP,0,where(x,y));
        out[1]=at(&drawing,51,27)==0&&onscreen(w,x,y,0);
        SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(x,y));
        SendMessage(w,WM_LBUTTONUP,0,where(x,y));
        out[1]=out[1]&&at(&drawing,51,27)==WHITE&&onscreen(w,x,y,WHITE);
        SendMessage(w,WM_COMMAND,M_ZOOM_OUT,0);
    }
    SendMessage(w,WM_COMMAND,M_ERASE,0);
    SendMessage(w,WM_COMMAND,M_WIDTH_3,0);
    testdrag(w,14,13,14,13);
    out[2]=at(&drawing,14,13)==0&&at(&drawing,15,14)==0&&onscreen(w,14,13,0);
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    SendMessage(w,WM_COMMAND,M_WIDTH_1,0);
    out[2]=out[2]&&at(&drawing,14,13)==WHITE;
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_BOX_SOLID,0);
    testdrag(w,4,4,10,10);
    SendMessage(w,WM_COMMAND,M_WHITE,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,6,6,6,6);
    SendMessage(w,WM_COMMAND,M_RED,0);
    testdrag(w,17,15,17,15);testdrag(w,18,16,18,16);
    SendMessage(w,WM_COMMAND,M_SELECT,0);
    testdrag(w,4,4,10,10);
    SendMessage(w,WM_COMMAND,M_COPY,0);
    SendMessage(w,WM_COMMAND,M_PASTE,0);
    testdrag(w,2,2,18,16);
    testdrag(w,30,22,30,22);
    out[3]=selState==SEL_NONE&&at(&drawing,17,15)==0xffUL&&at(&drawing,18,16)==WHITE;
    SendMessage(w,WM_COMMAND,M_BG_WHITE,0);
}
#endif
#if TEST_BASE
static void shape_checks(HWND w,int *out)
{
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;
    resize(w);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_BOX,0);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(6,5));
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,where(9,8));
    out[0]=onscreen(w,9,8,0)&&at(&drawing,9,8)==0;
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,where(1,1));
    SendMessage(w,WM_LBUTTONUP,0,where(1,1));
    UpdateWindow(w);
    out[0]=out[0]&&onscreen(w,9,8,0xffffffUL)&&onscreen(w,1,1,0);
    out[1]=at(&drawing,1,1)==0&&at(&drawing,6,5)==0&&
           at(&drawing,3,3)==0xffffffUL&&onscreen(w,3,3,0xffffffUL);
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[1]=out[1]&&at(&drawing,1,1)==0xffffffUL&&onscreen(w,1,1,0xffffffUL);
    SendMessage(w,WM_COMMAND,M_BOX_SOLID,0);
    testdrag(w,1,1,6,5);
    out[2]=at(&drawing,3,3)==0&&onscreen(w,3,3,0);
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    SendMessage(w,WM_COMMAND,M_OVAL,0);
    testdrag(w,1,1,8,6);
    out[3]=onscreen(w,4,1,0)&&onscreen(w,1,1,0xffffffUL)&&
           onscreen(w,4,3,0xffffffUL)&&at(&drawing,4,1)==0;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    SendMessage(w,WM_COMMAND,M_OVAL_SOLID,0);
    testdrag(w,8,6,1,1);
    out[4]=at(&drawing,4,3)==0&&onscreen(w,4,3,0)&&onscreen(w,1,1,0xffffffUL);
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(1,1));
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,where(8,6));
    out[5]=onscreen(w,4,3,0);
    SendMessage(w,WM_CANCELMODE,0,0);
    out[5]=out[5]&&onscreen(w,4,3,0xffffffUL)&&!dirty&&!drag;
    { U8 *p=bb_row(&drawing,0,1);
      if(!p){out[6]=0;return;}
      p[0]=(U8)bb_color(&drawing,0x32af8bUL,1); }
    SendMessage(w,WM_COMMAND,M_PICK,0);
    testdrag(w,0,0,0,0);
    testdrag(w,2,2,4,2);
    out[6]=(ink==-1&&tool==M_PEN&&at(&drawing,4,2)==0x32af8bUL);
}
#endif
#if TEST_BASE
static int roller_check(HWND w)
{
    int filled;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;
    resize(w);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_BOX,0);
    testdrag(w,1,1,12,10);
    SendMessage(w,WM_COMMAND,M_BUCKET,0);
    testdrag(w,4,4,4,4);
    filled=onscreen(w,4,4,0)&&onscreen(w,1,1,0)&&
        onscreen(w,0,0,0xffffffUL)&&at(&drawing,4,4)==0;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    return filled&&onscreen(w,4,4,0xffffffUL)&&onscreen(w,1,1,0)&&
        at(&drawing,4,4)==0xffffffUL;
}
#endif
#if TEST_PICK
static void select_checks(HWND w,int *out)
{
    HGLOBAL data;
    U8 FAR *payload;
    int i;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;
    resize(w);
    for(i=0;i<6;i++)out[i]=0;
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,6,6,6,6);
    SendMessage(w,WM_COMMAND,M_SELECT,0);
    testdrag(w,10,10,4,4);
    out[0]=selState==SEL_BOX&&selection.left==4&&selection.top==4&&
          selection.right==11&&selection.bottom==11&&
          onscreen(w,4,4,0)&&at(&drawing,4,4)==WHITE;
    SendMessage(w,WM_COMMAND,M_COPY,0);
    if(OpenClipboard(w)){
        data=GetClipboardData(CF_DIB);
        if(data){
            payload=(U8 FAR*)GlobalLock(data);
            if(payload){
                out[1]=GlobalSize(data)>=104UL&&payload[0]==40&&payload[4]==7&&
                       payload[8]==7&&payload[14]==8&&payload[48+4*8+2]==1;
                GlobalUnlock(data);
            }
        }
        CloseClipboard();
    }
    out[1]=out[1]&&at(&drawing,6,6)==0&&selState==SEL_BOX;
    SendMessage(w,WM_COMMAND,M_CUT,0);
    out[2]=selState==SEL_NONE&&at(&drawing,6,6)==WHITE&&onscreen(w,6,6,WHITE);
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[2]=out[2]&&at(&drawing,6,6)==0&&onscreen(w,6,6,0);
    SendMessage(w,WM_COMMAND,M_PASTE,0);
    out[3]=selState==SEL_FLOAT&&floatX==0&&floatY==0&&onscreen(w,2,2,0)&&
           at(&drawing,2,2)==WHITE;
    testdrag(w,2,2,18,15);
    out[3]=out[3]&&onscreen(w,18,15,0)&&at(&drawing,18,15)==WHITE;
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
    out[3]=out[3]&&selState==SEL_NONE&&onscreen(w,18,15,WHITE)&&at(&drawing,6,6)==0;
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,17,14,17,14);
    SendMessage(w,WM_COMMAND,M_PASTE,0);
    testdrag(w,2,2,18,15);
    testdrag(w,28,18,28,18);
    out[4]=selState==SEL_NONE&&at(&drawing,17,14)==0&&at(&drawing,18,15)==0;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[4]=out[4]&&at(&drawing,17,14)==0&&at(&drawing,18,15)==WHITE;
    SendMessage(w,WM_COMMAND,M_PASTE,0);
    SendMessage(w,WM_RBUTTONDOWN,MK_RBUTTON,where(2,2));
    SendMessage(w,WM_MOUSEMOVE,MK_RBUTTON,where(18,15));
    SendMessage(w,WM_RBUTTONUP,0,where(18,15));
    testdrag(w,28,18,28,18);
    out[4]=out[4]&&at(&drawing,17,14)==WHITE&&at(&drawing,18,15)==0;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    testdrag(w,4,4,10,10);
    testdrag(w,6,6,26,10);
    out[5]=selState==SEL_FLOAT&&moving&&onscreen(w,6,6,WHITE)&&
           onscreen(w,26,10,0)&&at(&drawing,26,10)==WHITE&&at(&drawing,6,6)==0;
    testdrag(w,35,15,35,15);
    out[5]=out[5]&&at(&drawing,6,6)==WHITE&&at(&drawing,26,10)==0;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[5]=out[5]&&at(&drawing,6,6)==0&&at(&drawing,26,10)==WHITE;
}
#endif
#if TEST_PICK
static void bitmap_clip_checks(HWND w,int *out)
{
    HDC window,mem;
    HBITMAP bitmap=0,old;
    BITMAP info;
    HBRUSH brush;
    HWND owner=w;
    out[0]=out[1]=0;
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,6,6,6,6);
    SendMessage(w,WM_COMMAND,M_SELECT,0);
    testdrag(w,4,4,10,10);
    SendMessage(w,WM_COMMAND,M_COPY,0);
    if(OpenClipboard(w)){
        bitmap=GetClipboardData(CF_BITMAP);
        out[0]=bitmap&&GetObject(bitmap,sizeof info,&info)&&
               info.bmWidth==7&&info.bmHeight==7&&GetClipboardData(CF_DIB);
        CloseClipboard();
    }
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
    window=GetDC(w);
    if(!window)return;
    mem=CreateCompatibleDC(window);
    bitmap=CreateCompatibleBitmap(window,3,3);
    ReleaseDC(w,window);
    if(mem&&bitmap&&(old=SelectObject(mem,bitmap))!=0){
        brush=SelectObject(mem,GetStockObject(WHITE_BRUSH));
        PatBlt(mem,0,0,3,3,PATCOPY);
        SelectObject(mem,brush);
        SetPixel(mem,1,2,0);
        SelectObject(mem,old);
        if(OpenClipboard(owner)){
            if(EmptyClipboard()&&SetClipboardData(CF_BITMAP,bitmap))bitmap=0;
            CloseClipboard();
        }
        if(!bitmap){
            SendMessage(w,WM_COMMAND,M_PASTE,0);
            out[1]=selState==SEL_FLOAT&&spare.w==3&&spare.h==3&&
                   at(&spare,1,2)==0&&at(&spare,1,1)==WHITE&&at(&drawing,1,2)==WHITE&&
                   onscreen(w,1,2,0);
            SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
        }
    }
    if(bitmap)DeleteObject(bitmap);
    if(mem)DeleteDC(mem);
}
#endif
#if TEST_VIEW
static void fit_checks(HWND w,int *out)
{
    RECT rect;
    LPARAM dark,light,corner;
    int x,y,dx,dy,px,py,nx,ny;
    out[0]=out[1]=out[2]=out[3]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;
    if(!bb_size(&drawing,640,480))return;
    drawing.n=2;
    for(y=440;y<480;y++){
        U8 *row=bb_row(&drawing,y,1);
        if(!row)return;
        memset(row+600,1,40);
    }
    resize(w);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    SendMessage(w,WM_HSCROLL,SB_BOTTOM,0);
    SendMessage(w,WM_VSCROLL,SB_BOTTOM,0);
    nx=viewX;ny=viewY;
    SendMessage(w,WM_COMMAND,M_ZOOM_OUT,0);
    GetClientRect(w,&rect);
    if(!fitMode||fitW<15||fitH<15)return;
    dx=LX+fitW-3;dy=LY+fitH-3;
    dark=MAKELONG(dx,dy);light=MAKELONG(LX+3,LY+3);
    out[0]=nx>0&&ny>0&&zoomMode==ZOOM_NONE&&fitW<640&&fitH<480&&
        LX+fitW<rect.right&&LY+fitH<rect.bottom&&viewX==0&&viewY==0&&
        viewW==640&&viewH==480&&pixel(w,dx,dy)==0&&pixel(w,LX+3,LY+3)==WHITE;
    point(dark,&x,&y,0);point(light,&px,&py,0);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,light);
    SendMessage(w,WM_LBUTTONUP,0,light);
    SendMessage(w,WM_COMMAND,M_ERASE,0);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,dark);
    SendMessage(w,WM_LBUTTONUP,0,dark);
    out[1]=at(&drawing,x,y)==0&&at(&drawing,px,py)==WHITE&&!dirty&&!canUndo;
    SendMessage(w,WM_COMMAND,M_SELECT,0);
    corner=MAKELONG(LX+fitW-10,LY+fitH-10);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,corner);
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,dark);
    SendMessage(w,WM_LBUTTONUP,0,dark);
    out[2]=selState==SEL_BOX&&selection.right==x+1&&selection.bottom==y+1&&
        selection.right>selection.left+1&&selection.bottom>selection.top+1;
    SendMessage(w,WM_COMMAND,M_CUT,0);
    out[2]=out[2]&&fitMode&&selState==SEL_NONE&&at(&drawing,x,y)==WHITE&&pixel(w,dx,dy)==WHITE;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[2]=out[2]&&at(&drawing,x,y)==0&&pixel(w,dx,dy)==0;
    /* PCX stores a padded 256-entry palette. Compare visible witnesses
     * here; the exported image is also compared pixel-wise independently. */
    out[3]=save_path("BBFIT.PCX")==BB_OK&&load_path(&spare,"BBFIT.PCX")==BB_OK&&
        spare.w==640&&spare.h==480&&at(&spare,x,y)==0&&at(&spare,599,440)==WHITE&&
        at(&spare,600,439)==WHITE&&at(&spare,600,440)==0&&at(&spare,639,479)==0;
    SendMessage(w,WM_COMMAND,M_ZOOM_IN,0);
    out[3]=out[3]&&!fitMode&&zoomMode==ZOOM_NONE&&viewX==nx&&viewY==ny;
    SendMessage(w,WM_COMMAND,M_ZOOM_OUT,0);
    out[3]=out[3]&&fitMode;
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
    out[3]=out[3]&&!fitMode&&viewX==nx&&viewY==ny&&at(&drawing,x,y)==0;
}
#endif
#if TEST_VIEW
static void picture_checks(HWND w,int *out)
{
    RECT r;
    int normal=scale,nx=viewX,ny=viewY;
    HWND viewer;
    out[0]=out[1]=out[2]=out[3]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;
    resize(w);normal=scale;nx=viewX;ny=viewY;
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,13,12,13,12);testdrag(w,20,15,20,15);
    SendMessage(w,WM_COMMAND,M_PICTURE,0);
    viewer=picture;
    if(!viewer)return;
    GetClientRect(viewer,&r);
    out[0]=IsWindowVisible(viewer)&&r.left==0&&r.top==0&&
           r.right==GetSystemMetrics(SM_CXSCREEN)&&r.bottom==GetSystemMetrics(SM_CYSCREEN)&&
           !GetMenu(viewer)&&GetParent(viewer)==w;
    out[1]=pixel(viewer,13,12)==0&&pixel(viewer,14,12)==WHITE&&
           pixel(viewer,20,15)==0&&pixel(viewer,101,53)==WHITE;
    SendMessage(viewer,WM_LBUTTONDOWN,MK_LBUTTON,MAKELONG(23,19));
    out[2]=!picture&&dirty&&canUndo&&tool==M_PEN&&scale==normal&&
        viewX==nx&&viewY==ny&&at(&drawing,13,12)==0&&at(&drawing,20,15)==0&&
        at(&drawing,23,19)==WHITE&&onscreen(w,13,12,0);
    SendMessage(w,WM_COMMAND,M_SELECT,0);
    testdrag(w,10,10,18,18);
    SendMessage(w,WM_COMMAND,M_FLIP_H,0);
    SendMessage(w,WM_COMMAND,M_PICTURE,0);
    viewer=picture;
    if(viewer){
        out[3]=selState==SEL_FLOAT&&at(&drawing,13,12)==0&&
               pixel(viewer,13,12)==WHITE&&pixel(viewer,15,12)==0&&pixel(viewer,20,15)==0;
        SendMessage(viewer,WM_KEYDOWN,VK_SPACE,0);
        out[3]=out[3]&&picture==viewer;
        if(picture)SendMessage(viewer,WM_KEYDOWN,VK_ESCAPE,0);
        out[3]=out[3]&&!picture&&dirty&&selState==SEL_FLOAT&&onscreen(w,15,12,0);
    }
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
    delete_path("BBVIEW.BMP");
    smoke_path="BBVIEW.BMP";
    SendMessage(w,WM_COMMAND,M_SAVE,0);
    smoke_path=0;
    out[2]=out[2]&&load_path(&spare,"BBVIEW.BMP")==BB_OK&&bb_same(&drawing,&spare)&&
        at(&spare,13,12)==0&&at(&spare,20,15)==0&&at(&spare,15,12)==WHITE;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[2]=out[2]&&at(&drawing,20,15)==WHITE&&at(&drawing,13,12)==0;
    *current=0;
}
#endif
#if TEST_VIEW
static void zoom_checks(HWND w,int *out)
{
    int i,x,y,ax,ay,size,nx,ny,sx0,sy0;
    for(i=0;i<5;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;
    if(!bb_size(&drawing,95,63))return;
    drawing.n=2;
    resize(w);size=scale;sx0=viewX;sy0=viewY;
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,3,3,3,3);
    SendMessage(w,WM_COMMAND,M_ZOOM_IN,0);
    SendMessage(w,WM_MOUSEMOVE,0,where(34,20));
    out[0]=zoomMode==ZOOM_TARGET&&scale==size&&zoomX==34&&zoomY==20&&
        at(&drawing,3,3)==0&&at(&drawing,34,20)==WHITE&&onscreen(w,34,20,0);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(34,20));
    SendMessage(w,WM_LBUTTONUP,0,where(34,20));
    out[0]=out[0]&&zoomMode==ZOOM_GRID&&scale==8&&viewX==34&&viewY==20;
    x=51-viewX;y=27-viewY;
    if(!out[0]||x<0||x+1>=viewW||y<0||y+1>=viewH)return;
    ax=LX+x*scale;ay=LY+y*scale;
    if(ax<LX+viewW+3&&ay<LY+viewH+3)return;
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(x,y));
    SendMessage(w,WM_LBUTTONUP,0,where(x,y));
    out[1]=at(&drawing,51,27)==0&&at(&drawing,52,27)==WHITE;
    for(i=0;i<7;i++)out[1]=out[1]&&pixel(w,ax+i,ay+3)==0&&pixel(w,ax+3,ay+i)==0;
    out[1]=out[1]&&pixel(w,ax+7,ay+3)==0&&pixel(w,ax+8,ay+3)==WHITE&&
                   pixel(w,ax+3,ay+8)==WHITE;
    nx=LX+2+x;ny=LY+2+y;
    out[2]=pixel(w,nx,ny)==0&&pixel(w,nx+1,ny)==WHITE&&pixel(w,nx,ny+1)==WHITE&&
        pixel(w,LX+ZOOM_PIXELS-1,LY+3)==WHITE;
    SendMessage(w,WM_COMMAND,M_MINI,0);
    out[2]=out[2]&&!zoomMini&&pixel(w,LX+ZOOM_PIXELS-1,LY+3)==0;
    SendMessage(w,WM_COMMAND,M_MINI,0);
    out[2]=out[2]&&zoomMini&&pixel(w,nx,ny)==0&&pixel(w,LX+ZOOM_PIXELS-1,LY+3)==WHITE;
    SendMessage(w,WM_RBUTTONDOWN,MK_RBUTTON,where(x,y));
    SendMessage(w,WM_RBUTTONUP,0,where(x,y));
    out[3]=at(&drawing,51,27)==WHITE&&pixel(w,ax+3,ay+3)==WHITE&&pixel(w,nx,ny)==WHITE;
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(x+1,y));
    SendMessage(w,WM_LBUTTONUP,0,where(x+1,y));
    out[3]=out[3]&&at(&drawing,52,27)==0;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[3]=out[3]&&zoomMode==ZOOM_NONE&&scale==size&&viewX==sx0&&viewY==sy0&&
        at(&drawing,52,27)==WHITE&&at(&drawing,51,27)==WHITE&&at(&drawing,3,3)==0;
    SendMessage(w,WM_COMMAND,M_ZOOM_IN,0);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(34,20));
    SendMessage(w,WM_LBUTTONUP,0,where(34,20));
    if(zoomMode!=ZOOM_GRID||viewX<=0||viewY<=0)return;
    x=51-viewX;y=27-viewY;
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(x,y));
    SendMessage(w,WM_LBUTTONUP,0,where(x,y));
    SendMessage(w,WM_COMMAND,M_ZOOM_OUT,0);
    delete_path("BBZOOM.BMP");
    smoke_path="BBZOOM.BMP";
    SendMessage(w,WM_COMMAND,M_SAVE,0);
    smoke_path=0;
    out[4]=zoomMode==ZOOM_NONE&&scale==size&&viewX==sx0&&viewY==sy0&&
        load_path(&spare,"BBZOOM.BMP")==BB_OK&&spare.w==95&&spare.h==63&&bb_same(&drawing,&spare)&&
        at(&spare,3,3)==0&&at(&spare,51,27)==0&&at(&spare,52,27)==WHITE;
    *current=0;
}
#endif
#if TEST_PICK
static void transform_checks(HWND w,int *out)
{
    unsigned state;
    int i;
    for(i=0;i<8;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;
    resize(w);
    SendMessage(w,WM_COMMAND,M_FLIP_H,0);
    state=GetMenuState(GetMenu(w),PICK_MENU_POSITION,MF_BYPOSITION);
    out[0]=state!=0xffff&&(state&(MF_DISABLED|MF_GRAYED))&&selState==SEL_NONE&&!dirty;
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,6,5,6,5);testdrag(w,5,7,5,7);testdrag(w,12,9,12,9);
    SendMessage(w,WM_COMMAND,M_SELECT,0);
    testdrag(w,4,4,10,10);
    state=GetMenuState(GetMenu(w),PICK_MENU_POSITION,MF_BYPOSITION);
    out[0]=out[0]&&state!=0xffff&&!(state&(MF_DISABLED|MF_GRAYED));
    SendMessage(w,WM_COMMAND,M_FLIP_H,0);
    out[1]=selState==SEL_FLOAT&&onscreen(w,8,5,0)&&onscreen(w,6,5,WHITE)&&
           onscreen(w,9,7,0)&&at(&drawing,6,5)==0&&at(&drawing,8,5)==WHITE;
    SendMessage(w,WM_COMMAND,M_FLIP_V,0);
    out[2]=selState==SEL_FLOAT&&onscreen(w,8,9,0)&&onscreen(w,8,5,WHITE)&&
           onscreen(w,9,7,0)&&at(&drawing,12,9)==0;
    SendMessage(w,WM_COMMAND,M_INVERSE,0);
    out[3]=selState==SEL_FLOAT&&onscreen(w,8,9,WHITE)&&onscreen(w,6,6,0)&&
           onscreen(w,12,9,0)&&at(&drawing,6,6)==WHITE;
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0L);
    out[3]=out[3]&&selState==SEL_NONE&&onscreen(w,6,5,0)&&onscreen(w,6,6,WHITE);
    testdrag(w,4,4,10,10);
    SendMessage(w,WM_COMMAND,M_FLIP_H,0);
    SendMessage(w,WM_COMMAND,M_FLIP_V,0);
    SendMessage(w,WM_COMMAND,M_INVERSE,0);
    delete_path("BBXFORM.BMP");
    smoke_path="BBXFORM.BMP";
    SendMessage(w,WM_COMMAND,M_SAVE,0);
    smoke_path=0;
    out[4]=selState==SEL_NONE&&at(&drawing,8,9)==WHITE&&at(&drawing,9,7)==WHITE&&
        at(&drawing,6,6)==0&&at(&drawing,12,9)==0&&
        load_path(&spare,"BBXFORM.BMP")==BB_OK&&bb_same(&drawing,&spare);
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[4]=out[4]&&at(&drawing,6,5)==0&&at(&drawing,6,6)==WHITE&&at(&drawing,12,9)==0;
    testdrag(w,4,4,10,10);
    SendMessage(w,WM_COMMAND,M_CLEAR,0);
    state=GetMenuState(GetMenu(w),M_CLEAR,MF_BYCOMMAND);
    out[5]=state!=0xffff&&(state&MF_CHECKED)&&selState==SEL_BOX&&
        at(&drawing,6,5)==0&&onscreen(w,6,5,0);
    SendMessage(w,WM_COMMAND,M_SCALE,0);
    testdrag(w,20,12,33,25);
    out[6]=selState==SEL_FLOAT&&floatW==14&&floatH==14&&
        at(&drawing,6,5)==0&&onscreen(w,6,5,WHITE)&&at(&drawing,24,14)==WHITE;
    SendMessage(w,WM_COMMAND,M_PEN,0);
    out[6]=out[6]&&selState==SEL_NONE&&at(&drawing,6,5)==WHITE&&
        at(&drawing,24,14)==0&&at(&drawing,25,15)==0&&at(&drawing,12,9)==0;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[6]=out[6]&&at(&drawing,6,5)==0&&at(&drawing,24,14)==WHITE;
    SendMessage(w,WM_COMMAND,M_SELECT,0);
    testdrag(w,4,4,10,10);
    SendMessage(w,WM_COMMAND,M_CLEAR,0);
    state=GetMenuState(GetMenu(w),M_CLEAR,MF_BYCOMMAND);
    out[5]=out[5]&&state!=0xffff&&!(state&MF_CHECKED)&&selState==SEL_BOX;
    SendMessage(w,WM_COMMAND,M_SCALE,0);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON|MK_SHIFT,where(20,12));
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON|MK_SHIFT,where(33,20));
    SendMessage(w,WM_LBUTTONUP,MK_SHIFT,where(33,20));
    out[7]=selState==SEL_FLOAT&&floatW==9&&floatH==9&&onscreen(w,6,5,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    out[7]=out[7]&&at(&drawing,6,5)==0&&at(&drawing,23,14)==0&&at(&drawing,24,14)==WHITE;
    *current=0;
}
#endif
#if TEST_PICK
static int transfer_test(HWND w,int m,const char *name)
{
    smoke_transfer=-1;smoke_path=name;
    SendMessage(w,WM_COMMAND,m,0);
    smoke_path=0;return smoke_transfer;
}
#endif
#if TEST_PICK
static void file_edit_checks(HWND w,int *out)
{
    int i;
    for(i=0;i<5;i++)out[i]=0;
    delete_path("BBPICK.BMP");delete_path("BBCUT.PCX");
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;
    lstrcpy(current,"ORIG.BMP");resize(w);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,6,6,8,6);
    SendMessage(w,WM_COMMAND,M_SELECT,0);
    testdrag(w,4,3,10,9);
    out[0]=transfer_test(w,M_COPY_TO,"BBPICK.BMP")==BB_OK&&
        load_path(&spare,"BBPICK.BMP")==BB_OK&&spare.w==7&&spare.h==7&&
        at(&spare,2,3)==0&&at(&spare,4,3)==0&&at(&spare,2,4)==WHITE&&
        at(&drawing,6,6)==0&&selState==SEL_BOX&&!lstrcmp(current,"ORIG.BMP");
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
    testdrag(w,5,5,8,7);
    out[1]=transfer_test(w,M_CUT_TO,"BBPICK.BMP")==BB_EXISTS&&
        transfer_test(w,M_CUT_TO,"")==-1&&
        transfer_test(w,M_CUT_TO,"NOFOLDER\\NEW.PCX")==BB_IO&&
        load_path(&spare,"BBPICK.BMP")==BB_OK&&spare.w==7&&spare.h==7&&
        at(&spare,2,3)==0&&at(&drawing,6,6)==0&&selState==SEL_BOX;
    out[2]=transfer_test(w,M_CUT_TO,"BBCUT.PCX")==BB_OK&&
        load_path(&spare,"BBCUT.PCX")==BB_OK&&spare.w==4&&spare.h==3&&
        at(&spare,1,1)==0&&at(&spare,0,1)==WHITE&&at(&drawing,6,6)==WHITE&&selState==SEL_NONE;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[2]=out[2]&&at(&drawing,6,6)==0;
    testdrag(w,5,5,8,7);
    out[3]=transfer_test(w,M_PASTE_FROM,"NOFILE.BMP")==BB_IO&&
        transfer_test(w,M_PASTE_FROM,"")==-1&&at(&drawing,6,6)==0&&
        selState==SEL_BOX&&selection.left==5&&selection.top==5&&
        !lstrcmp(current,"ORIG.BMP");
    out[4]=transfer_test(w,M_PASTE_FROM,"BBPICK.BMP")==BB_OK&&
        selState==SEL_FLOAT&&spare.w==7&&spare.h==7&&
        onscreen(w,2,3,0)&&at(&drawing,2,3)==WHITE;
    testdrag(w,2,3,16,15);
    testdrag(w,28,18,28,18);
    out[4]=out[4]&&at(&drawing,16,15)==0&&selState==SEL_NONE&&
        !lstrcmp(current,"ORIG.BMP");
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[4]=out[4]&&at(&drawing,16,15)==WHITE&&at(&drawing,6,6)==0;
    *current=0;
}
#endif
#if TEST_BASE
static void large_checks(HWND w,int *out)
{
    int targetX,targetY;
    out[0]=out[1]=out[2]=0;
    if(load_path(&spare,"BBBIG.BMP")!=BB_OK)return;
    adopt();resize(w);
    if(drawing.w!=640||drawing.h!=480||at(&drawing,636,476)!=0)return;
    SendMessage(w,WM_HSCROLL,SB_BOTTOM,0);
    SendMessage(w,WM_VSCROLL,SB_BOTTOM,0);
    out[0]=viewX>0&&viewY>0&&viewX+viewW==640&&viewY+viewH==480;
    if(!out[0])return;
    targetX=viewW-9;targetY=viewH-4;
    out[0]=onscreen(w,viewW-4,viewH-4,0)&&onscreen(w,targetX,targetY,0xffffffUL);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,targetX,targetY,targetX,targetY+2);
    out[1]=onscreen(w,targetX,targetY+2,0)&&at(&drawing,631,478)==0;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[1]=out[1]&&onscreen(w,targetX,targetY+2,0xffffffUL)&&at(&drawing,631,478)==0xffffffUL;
    testdrag(w,targetX,targetY,targetX,targetY+2);
    out[2]=save_path("BBIGOUT.BMP")==BB_OK&&load_path(&spare,"BBIGOUT.BMP")==BB_OK&&
        bb_same(&drawing,&spare)&&at(&spare,631,478)==0&&at(&spare,636,476)==0;
}
#endif
#if TEST_FORMAT
static void msp_open_test(HWND w,const char *name)
{
    smoke_path=name;smoke_error=BB_OK;
    SendMessage(w,WM_COMMAND,M_OPEN,0);
    smoke_path=0;UpdateWindow(w);
}
static int same_msp(Image *p)
{
    unsigned x,y;
    if(p->w!=17||p->h!=5||p->n!=2)return 0;
    for(y=0;y<p->h;y++)for(x=0;x<p->w;x++){
        int black=(x==0&&y==0)||(x==16&&y==1)||(x==8&&y==2)||(x==1&&y==4);
        if(at(p,x,y)!=(black?0:WHITE))return 0;
    }
    return 1;
}
static void msp_checks(HWND w,int *out)
{
    dirty=0;
    msp_open_test(w,"BBRAW.MSP");
    out[0]=!lstrcmpi(current,"BBRAW.MSP")&&same_msp(&drawing)&&onscreen(w,0,0,0);
    smoke_import=0;
    msp_open_test(w,"BBRLE.MSP");
    smoke_import=1;
    out[1]=!lstrcmpi(current,"BBRAW.MSP")&&same_msp(&drawing);
    msp_open_test(w,"BBBAD.MSP");
    out[2]=smoke_error==BB_BAD&&!lstrcmpi(current,"BBRAW.MSP")&&same_msp(&drawing);
    msp_open_test(w,"BBRLE.MSP");
    out[3]=!lstrcmpi(current,"BBRLE.MSP")&&same_msp(&drawing)&&onscreen(w,16,1,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    testdrag(w,7,3,7,3);
    delete_path("BBRLE.BMP");
    pathMode=-1;smoke_path="BBRLE.BMP";
    SendMessage(w,WM_COMMAND,M_SAVE_NOW,0);
    smoke_path=0;
    out[4]=pathMode==-1&&!dirty&&!lstrcmpi(current,"BBRLE.BMP")&&
           load_path(&spare,"BBRLE.BMP")==BB_OK&&bb_same(&drawing,&spare)&&
           at(&spare,7,3)==0&&at(&spare,8,2)==0&&at(&spare,12,3)==WHITE&&
           load_path(&spare,"BBRLE.MSP")==BB_OK&&same_msp(&spare)&&
           at(&spare,7,3)==WHITE;
    msp_open_test(w,"BBRLE.MSP");
    smoke_path=""; /* Cancel Save As rather than overwrite the existing BMP. */
    SendMessage(w,WM_COMMAND,M_SAVE_NOW,0);
    smoke_path=0;
    out[5]=!lstrcmpi(current,"BBRLE.MSP")&&same_msp(&drawing)&&
           load_path(&spare,"BBRLE.BMP")==BB_OK&&at(&spare,7,3)==0;
    msp_open_test(w,"BBZERO.MSP");
    out[6]=!lstrcmpi(current,"BBZERO.MSP")&&at(&drawing,8,2)==WHITE&&
           at(&drawing,16,2)==WHITE&&at(&drawing,1,4)==0;
}
static int same_colors(Image *a,Image *b)
{
    unsigned x,y;
    if(a->w!=b->w||a->h!=b->h)return 0;
    for(y=0;y<a->h;y++){
        U8 *left=bb_row(a,y,0),*right=bb_row(b,y,0);
        if(!left||!right)return 0;
        for(x=0;x<a->w;x++)if(a->rgb[left[x]]!=b->rgb[right[x]])return 0;
    }
    return 1;
}
static void depth_save_test(HWND w,const char *name,int choice,int overwrite)
{
    smoke_path=name;smoke_depth=choice;smoke_error=BB_OK;
    smoke_depth_checked=smoke_overwrite=overwrite;
    SendMessage(w,WM_COMMAND,M_SAVE,0);
    smoke_path=0;smoke_depth=-1;smoke_overwrite=0;
}
static void depth_checks(HWND w,int *out)
{
    static const char *names[]={"DEPTH1.BMP","DEPTH4.BMP","DEPTH8.BMP","DEPTH24.BMP"};
    unsigned i;
    msp_open_test(w,"BBRLE.MSP");
    for(i=0;i<4;i++){
        if(i==1)msp_open_test(w,"BBTEST.BMP");
        delete_path(names[i]);
        depth_save_test(w,names[i],i,0);
        out[i]=smoke_depth_checked&&currentDepth==bmpDepths[i]&&!dirty&&
               !lstrcmpi(current,names[i])&&load_path(&spare,names[i])==BB_OK&&
               spare.fileDepth==bmpDepths[i]&&same_colors(&drawing,&spare);
    }
    depth_save_test(w,names[0],0,1);
    out[4]=smoke_error==BB_COLORS&&!lstrcmpi(current,names[3])&&currentDepth==24&&
           load_path(&spare,names[0])==BB_OK&&spare.fileDepth==1&&same_msp(&spare);
    delete_path("NONE1.BMP");
    depth_save_test(w,"NONE1.BMP",0,0);
    out[4]=out[4]&&smoke_error==BB_COLORS&&check_new_path("NONE1.BMP")==BB_OK;
    depth_save_test(w,"",1,0);
    out[5]=currentDepth==24&&!lstrcmpi(current,names[3])&&
           load_path(&spare,names[3])==BB_OK&&spare.fileDepth==24&&same_colors(&drawing,&spare);
    msp_open_test(w,names[0]);
    SendMessage(w,WM_COMMAND,M_RED,0);
    testdrag(w,7,3,7,3);
    smoke_path="unused";smoke_error=BB_OK;
    SendMessage(w,WM_COMMAND,M_SAVE_NOW,0);
    smoke_path=0;
    out[6]=currentDepth==1&&dirty&&smoke_error==BB_COLORS&&at(&drawing,7,3)==0xffUL&&
           load_path(&spare,names[0])==BB_OK&&spare.fileDepth==1&&same_msp(&spare);
}
#endif
#if TEST_ART
static int air_wait(HWND w,unsigned amount)
{
    MSG m;
    unsigned start=airSerial;
    int rc=1,timeout=0;
    if(!airOn||!SetTimer(w,79,2500,0))return 0;
    while(airSerial-start<amount&&airOn&&!timeout&&(rc=GetMessage(&m,w,WM_TIMER,WM_TIMER))>0){
        if(m.wParam==79)timeout=1;
        else DispatchMessage(&m);
    }
    KillTimer(w,79);
    return rc>0&&!timeout&&airSerial-start==amount;
}
static unsigned air_count(int x,int y,int radius,U32 color)
{
    unsigned n=0;
    int xx,yy;
    for(yy=0;yy<(int)drawing.h;yy++){
        U8 *row=bb_row(&drawing,yy,0);
        if(!row)return 0;
        for(xx=0;xx<(int)drawing.w;xx++)
            if(absval(xx-x)<=radius&&absval(yy-y)<=radius&&drawing.rgb[row[xx]]==color)n++;
    }
    return n;
}
static int air_shown(HWND w,int x,int y)
{
    int dx,dy;
    for(dy=-3;dy<=3;dy++)for(dx=-3;dx<=3;dx++)
        if(at(&drawing,x+dx,y+dy)==0&&onscreen(w,x+dx,y+dy,0))return 1;
    return 0;
}
static void air_checks(HWND w,int *out)
{
    unsigned i,n,start,slow,fast,all,menuState;
    int delivered,second,outside;
    LPARAM p,q;
    char menuText[18];
    for(i=0;i<6;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=8;
    resize(w);p=where(20,16);q=where(36,16);
    SendMessage(w,WM_COMMAND,M_AIRBRUSH,0);
    SendMessage(w,WM_COMMAND,M_RED,0);
    SendMessage(w,WM_COMMAND,M_WIDTH_1,0);
    testdrag(w,5,8,5,8);
    menuState=GetMenuState(GetMenu(w),M_AIRBRUSH,MF_BYCOMMAND);
    out[0]=tool==M_AIRBRUSH&&menuState!=0xffffU&&(menuState&MF_CHECKED)&&
           GetMenuString(GetMenu(w),M_AIRBRUSH,menuText,sizeof menuText,MF_BYCOMMAND)>0&&
           !lstrcmp(menuText,"&Airbrush")&&
           at(&drawing,5,8)==0xffUL&&air_count(0,0,96,0xffUL)==1;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_WIDTH_7,0);
    airState=0x1234;
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,p);
    n=air_count(20,16,3,0);
    delivered=air_wait(w,6);
    slow=air_count(20,16,3,0);
    out[1]=n>0&&n<=3&&delivered&&slow>n&&air_shown(w,20,16);
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,q);
    second=air_wait(w,2);
    fast=air_count(36,16,3,0);
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,MAKELONG(-1,-1));
    outside=air_wait(w,2);
    all=air_count(0,0,96,0);
    out[2]=second&&outside&&fast>0&&fast<slow&&all==slow+fast;
    SendMessage(w,WM_LBUTTONUP,0,q);
    start=airSerial;
    SendMessage(w,WM_TIMER,AIR_TIMER,0);
    out[3]=!drag&&!airOn&&airSerial==start&&all==air_count(0,0,96,0);
    delete_path("BBAIR.BMP");smoke_path="BBAIR.BMP";
    SendMessage(w,WM_COMMAND,M_SAVE,0);
    smoke_path=0;
    out[4]=load_path(&spare,"BBAIR.BMP")==BB_OK&&bb_same(&drawing,&spare)&&
           all>0;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[4]=out[4]&&air_count(0,0,96,0)==0;
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(0,0));
    delivered=air_wait(w,6);
    n=air_count(0,0,3,0);
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
    SendMessage(w,WM_TIMER,AIR_TIMER,0);
    out[5]=delivered&&n>0&&!airOn&&!drag&&air_count(0,0,96,0)==0;
}
static void poly_click(HWND w,int x,int y)
{
    LPARAM p=where(x,y);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,p);
    SendMessage(w,WM_LBUTTONUP,0,p);
}
static void poly_double(HWND w,int x,int y)
{
    LPARAM p=where(x,y);
    SendMessage(w,WM_LBUTTONDBLCLK,MK_LBUTTON,p);
    SendMessage(w,WM_LBUTTONUP,0,p);
}
static void polygon_checks(HWND w,int *out)
{
    LPARAM q;
    unsigned i;
    for(i=0;i<6;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=8;
    resize(w);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,3,3,3,3);
    SendMessage(w,WM_COMMAND,M_POLY,0);
    SendMessage(w,WM_COMMAND,M_WIDTH_1,0);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(10,10));
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,where(25,10));
    out[0]=polyHeld&&polyCount==1&&at(&drawing,20,10)==WHITE&&onscreen(w,20,10,0);
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,where(10,20));
    out[0]=out[0]&&onscreen(w,20,10,WHITE)&&onscreen(w,10,16,0);
    SendMessage(w,WM_LBUTTONUP,0,where(10,20));
    SendMessage(w,WM_RBUTTONDOWN,MK_RBUTTON,where(10,20));
    out[1]=!drag&&!polyCount&&at(&drawing,3,3)==0&&onscreen(w,10,16,WHITE);
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[1]=out[1]&&at(&drawing,3,3)==WHITE;
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(10,10));
    q=where(25,14);
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON|MK_SHIFT,q);
    SendMessage(w,WM_LBUTTONUP,MK_SHIFT,q);
    out[2]=polyCount==2&&poly[1].x==25&&poly[1].y==10&&at(&drawing,20,10)==WHITE;
    poly_click(w,25,24);
    poly_double(w,25,24);
    out[3]=!polyCount&&!drag&&dirty&&at(&drawing,20,10)==0&&
           at(&drawing,17,17)==0&&at(&drawing,25,19)==0&&at(&drawing,22,13)==WHITE;
    SendMessage(w,WM_COMMAND,M_POLY_SOLID,0);
    SendMessage(w,WM_COMMAND,M_BG_RED,0);
    SendMessage(w,WM_COMMAND,M_WIDTH_3,0);
    testdrag(w,45,10,64,10);
    poly_click(w,64,17);poly_click(w,53,17);poly_click(w,53,30);poly_click(w,45,30);
    poly_double(w,45,30);
    out[4]=!polyCount&&at(&drawing,48,20)==0&&at(&drawing,60,24)==WHITE&&
           at(&drawing,52,20)==0xffUL&&at(&drawing,54,20)==0xffUL&&
           at(&drawing,55,20)==WHITE;
    delete_path("BBPOLY.BMP");smoke_path="BBPOLY.BMP";SendMessage(w,WM_COMMAND,M_SAVE,0);smoke_path=0;
    out[5]=load_path(&spare,"BBPOLY.BMP")==BB_OK&&bb_same(&drawing,&spare);
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[5]=out[5]&&at(&drawing,48,20)==WHITE&&at(&drawing,20,10)==0;
}
#endif
#if TEST_CURVE
static int curve_ink_box(int x,int y,U32 color)
{
    int i,j;
    for(j=y-2;j<=y+2;j++)for(i=x-2;i<=x+2;i++)
        if(at(&drawing,i,j)==color)return 1;
    return 0;
}
static void curve_checks(HWND w,int *out)
{
    LPARAM p=where(12,30),q=where(72,30);
    unsigned i;
    U32 red=0xffUL,blue=0xff0000UL;
    for(i=0;i<6;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=8;
    resize(w);p=where(12,30);q=where(72,30);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,3,3,3,3);
    SendMessage(w,WM_COMMAND,M_CURVE,0);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,p);
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,q);
    out[0]=curvePhase==1&&curveHeld&&onscreen(w,30,30,0)&&at(&drawing,30,30)==WHITE;
    SendMessage(w,WM_LBUTTONUP,0,q);
    out[0]=out[0]&&curvePhase==2&&!curveHeld&&onscreen(w,30,30,0)&&at(&drawing,30,30)==WHITE;
    testdrag(w,26,19,24,8);
    out[1]=curvePhase==3&&!curveHeld&&onscreen(w,30,30,WHITE)&&at(&drawing,24,24)==WHITE;
    SendMessage(w,WM_RBUTTONDOWN,MK_RBUTTON,where(24,8));
    out[2]=!curvePhase&&!drag&&onscreen(w,30,30,WHITE)&&at(&drawing,3,3)==0;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[2]=out[2]&&at(&drawing,3,3)==WHITE;
    SendMessage(w,WM_COMMAND,M_RED,0);
    SendMessage(w,WM_COMMAND,M_WIDTH_3,0);
    testdrag(w,12,30,72,30);
    testdrag(w,26,19,24,8);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,where(50,43));
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,where(56,52));
    out[3]=curvePhase==3&&at(&drawing,12,30)==WHITE;
    SendMessage(w,WM_LBUTTONUP,0,where(56,52));
    out[3]=out[3]&&!curvePhase&&at(&drawing,12,30)==red&&at(&drawing,72,30)==red&&
           curve_ink_box(24,24,red)&&curve_ink_box(58,36,red)&&at(&drawing,12,31)==red;
    SendMessage(w,WM_COMMAND,M_BLUE,0);
    SendMessage(w,WM_COMMAND,M_WIDTH_1,0);
    testdrag(w,10,51,55,52);testdrag(w,27,44,27,35);
    out[4]=curvePhase==3&&at(&drawing,55,52)==WHITE;
    testdrag(w,55,52,55,52);
    out[4]=out[4]&&!curvePhase&&at(&drawing,55,52)==blue&&at(&drawing,10,51)==blue&&
           curve_ink_box(27,44,blue)&&at(&drawing,27,55)==WHITE;
    delete_path("BBCURVE.BMP");smoke_path="BBCURVE.BMP";SendMessage(w,WM_COMMAND,M_SAVE,0);smoke_path=0;
    out[5]=load_path(&spare,"BBCURVE.BMP")==BB_OK&&bb_same(&drawing,&spare);
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[5]=out[5]&&at(&drawing,55,52)==WHITE&&at(&drawing,72,30)==red;
}
#endif
#if TEST_ROUND
static void rounded_checks(HWND w,int *out)
{
    LPARAM p,q;
    unsigned i;
    U32 red=0xffUL;
    for(i=0;i<6;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=8;
    resize(w);p=where(12,8);q=where(37,25);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    SendMessage(w,WM_COMMAND,M_PEN,0);
    testdrag(w,3,3,3,3);
    SendMessage(w,WM_COMMAND,M_ROUND_BOX,0);
    SendMessage(w,WM_COMMAND,M_WIDTH_1,0);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,p);
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,q);
    out[0]=roundHeld&&onscreen(w,37,16,0)&&at(&drawing,37,16)==WHITE&&
           onscreen(w,12,8,WHITE);
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,where(32,20));
    out[0]=out[0]&&onscreen(w,37,16,WHITE)&&onscreen(w,32,16,0);
    SendMessage(w,WM_RBUTTONDOWN,MK_LBUTTON|MK_RBUTTON,where(32,20));
    SendMessage(w,WM_LBUTTONUP,0,where(32,20));
    out[1]=!roundHeld&&!drag&&onscreen(w,32,16,WHITE)&&at(&drawing,3,3)==0;
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[1]=out[1]&&at(&drawing,3,3)==WHITE;
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,p);
    q=where(32,19);
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,q);
    SendMessage(w,WM_KEYDOWN,VK_SHIFT,0);
    out[2]=ex==32&&ey==28&&onscreen(w,23,28,0)&&at(&drawing,23,28)==WHITE;
    SendMessage(w,WM_KEYUP,VK_SHIFT,0);
    out[2]=out[2]&&ex==32&&ey==19&&onscreen(w,23,28,WHITE);
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON|MK_SHIFT,q);
    SendMessage(w,WM_LBUTTONUP,MK_SHIFT,q);
    out[3]=!roundHeld&&at(&drawing,23,8)==0&&at(&drawing,23,28)==0&&
           at(&drawing,12,18)==0&&at(&drawing,32,18)==0&&
           at(&drawing,12,8)==WHITE&&at(&drawing,22,17)==WHITE;
    SendMessage(w,WM_COMMAND,M_ROUND_SOLID,0);
    SendMessage(w,WM_COMMAND,M_BG_RED,0);
    SendMessage(w,WM_COMMAND,M_WIDTH_3,0);
    p=where(51,15);q=where(75,40);
    SendMessage(w,WM_LBUTTONDOWN,MK_LBUTTON,p);
    SendMessage(w,WM_MOUSEMOVE,MK_LBUTTON,q);
    out[4]=roundHeld&&at(&drawing,63,26)==WHITE&&onscreen(w,63,26,WHITE);
    SendMessage(w,WM_LBUTTONUP,0,q);
    out[4]=out[4]&&!roundHeld&&at(&drawing,63,26)==0&&at(&drawing,50,29)==red&&
           at(&drawing,62,14)==red&&at(&drawing,50,14)==WHITE&&at(&drawing,49,29)==WHITE;
    delete_path("BBROUND.BMP");smoke_path="BBROUND.BMP";SendMessage(w,WM_COMMAND,M_SAVE,0);smoke_path=0;
    out[5]=load_path(&spare,"BBROUND.BMP")==BB_OK&&bb_same(&drawing,&spare);
    SendMessage(w,WM_COMMAND,M_UNDO,0);
    out[5]=out[5]&&at(&drawing,63,26)==WHITE&&at(&drawing,23,28)==0;
}
#endif
#if TEST_LASSO
static void lasso_test_command(HWND w,int command)
{
    SendMessage(w,WM_COMMAND,command,0);
}
static void lasso_test_at(HWND w,int msg,int flags,int x,int y)
{
    SendMessage(w,msg,flags,where(x,y));
}
static void lasso_trace(HWND w,int release)
{
    lasso_test_at(w,WM_LBUTTONDOWN,MK_LBUTTON,9,8);
    lasso_test_at(w,WM_MOUSEMOVE,MK_LBUTTON,31,8);
    lasso_test_at(w,WM_MOUSEMOVE,MK_LBUTTON,31,16);
    lasso_test_at(w,WM_MOUSEMOVE,MK_LBUTTON,19,16);
    lasso_test_at(w,WM_MOUSEMOVE,MK_LBUTTON,19,28);
    lasso_test_at(w,WM_MOUSEMOVE,MK_LBUTTON,9,28);
    lasso_test_at(w,WM_MOUSEMOVE,MK_LBUTTON,9,19);
    if(release)lasso_test_at(w,WM_LBUTTONUP,0,9,19);
}
static void lasso_marks(HWND w)
{
    lasso_test_command(w,M_PEN);
    lasso_test_command(w,M_WIDTH_1);
    lasso_test_command(w,M_BLACK);
    testdrag(w,12,23,14,23);
    lasso_test_command(w,M_RED);
    testdrag(w,8,10,8,10);
    testdrag(w,26,23,28,23);
    lasso_test_command(w,M_BLUE);
    testdrag(w,52,10,52,10);
    testdrag(w,69,23,69,23);
}
static void lasso_checks(HWND w,int *out)
{
    U32 red=0xffUL,blue=0xff0000UL;
    unsigned i;
    char label[14];
    for(i=0;i<9;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=8;
    resize(w);lasso_marks(w);
    lasso_test_command(w,M_SCISSORS);
    lasso_trace(w,0);
    out[0]=drag&&selecting==5&&tool==M_SCISSORS&&
        GetMenuString(GetMenu(w),M_SCISSORS,label,sizeof label,MF_BYCOMMAND)>0&&
        !lstrcmp(label,"Sc&issors")&&at(&drawing,25,8)==WHITE&&onscreen(w,25,8,0)&&
        onscreen(w,9,12,WHITE);
    lasso_test_at(w,WM_RBUTTONDOWN,MK_RBUTTON|MK_LBUTTON,9,19);
    lasso_test_at(w,WM_LBUTTONUP,0,9,19);
    out[1]=!drag&&!selState&&!lasso.n&&onscreen(w,25,8,WHITE)&&at(&drawing,69,23)==blue;
    lasso_test_command(w,M_UNDO);
    out[1]=out[1]&&at(&drawing,69,23)==WHITE&&at(&drawing,52,10)==blue;
    lasso_test_command(w,M_PEN);testdrag(w,69,23,69,23);
    lasso_test_command(w,M_SCISSORS);lasso_trace(w,1);
    out[2]=!drag&&selState==SEL_BOX&&selection.left==9&&selection.bottom==29&&
           inside_lasso(13,23)&&!inside_lasso(26,23)&&inside_lasso(9,12)&&
           at(&drawing,25,8)==WHITE;
    delete_path("BBMASK.BMP");smoke_path="BBMASK.BMP";
    lasso_test_command(w,M_COPY_TO);smoke_path=0;
    out[3]=smoke_transfer==BB_OK&&load_path(&spare,"BBMASK.BMP")==BB_OK&&
        spare.w==23&&spare.h==21&&at(&spare,4,15)==0&&at(&spare,17,15)==WHITE&&
        at(&drawing,26,23)==red&&at(&drawing,13,23)==0;
    lasso_test_command(w,M_COPY);
    out[3]=out[3]&&bb_clip_available()&&bb_paste_dib(w,&spare)==BB_OK&&
        at(&spare,4,15)==0&&at(&spare,17,15)==WHITE;
    /* Left drag is transparent. Cancel the floated edit; no Undo consumed. */
    testdrag(w,13,23,56,23);
    out[4]=selState==SEL_FLOAT&&at(&drawing,13,23)==0&&at(&drawing,56,23)==WHITE&&
           onscreen(w,56,23,0)&&onscreen(w,13,23,WHITE)&&at(&drawing,69,23)==blue;
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
    out[4]=out[4]&&!selState&&at(&drawing,13,23)==0&&onscreen(w,13,23,0)&&
           at(&drawing,56,23)==WHITE;
    lasso_trace(w,1);
    lasso_test_at(w,WM_RBUTTONDOWN,MK_RBUTTON,13,23);
    lasso_test_at(w,WM_MOUSEMOVE,MK_RBUTTON,56,23);
    lasso_test_at(w,WM_RBUTTONUP,0,56,23);
    testdrag(w,80,32,80,32);
    out[5]=!selState&&at(&drawing,13,23)==WHITE&&at(&drawing,26,23)==red&&
           at(&drawing,56,23)==0&&at(&drawing,69,23)==blue&&
           at(&drawing,52,10)==WHITE&&at(&drawing,8,10)==red;
    delete_path("BBLASSO.BMP");smoke_path="BBLASSO.BMP";
    lasso_test_command(w,M_SAVE);smoke_path=0;
    out[6]=load_path(&spare,"BBLASSO.BMP")==BB_OK&&bb_same(&drawing,&spare);
    lasso_test_command(w,M_UNDO);
    out[6]=out[6]&&at(&drawing,13,23)==0&&at(&drawing,56,23)==WHITE&&
        at(&drawing,52,10)==blue&&at(&drawing,69,23)==blue&&at(&drawing,26,23)==red;
    lasso_trace(w,1);
    lasso_test_at(w,WM_LBUTTONDOWN,MK_LBUTTON,13,23);
    lasso_test_at(w,WM_MOUSEMOVE,MK_LBUTTON|MK_SHIFT,56,23);
    lasso_test_at(w,WM_LBUTTONUP,0,56,23);testdrag(w,80,32,80,32);
    out[7]=at(&drawing,13,23)==0&&at(&drawing,56,23)==0&&
        at(&drawing,52,10)==blue&&at(&drawing,69,23)==blue;
    lasso_test_command(w,M_UNDO);
    lasso_trace(w,1);lasso_test_command(w,M_CUT);
    out[8]=!selState&&at(&drawing,13,23)==WHITE&&at(&drawing,26,23)==red;
    lasso_test_command(w,M_UNDO);
    out[8]=out[8]&&at(&drawing,13,23)==0;
    lasso_test_command(w,M_SELECT);
    testdrag(w,24,21,30,25);
    testdrag(w,27,23,70,34);testdrag(w,80,42,80,42);
    out[8]=out[8]&&!selState&&!lasso.n&&at(&drawing,26,23)==WHITE&&
        at(&drawing,69,34)==red&&at(&drawing,13,23)==0;
}
#endif
#if TEST_TEXT||TEST_STYLE||TEST_SIZE
static void text_cmd(HWND w,int m){SendMessage(w,WM_COMMAND,m,0);}
static void text_chars(HWND w,const char *p)
{
    while(*p)SendMessage(w,WM_CHAR,(unsigned char)*p++,0);
}
static unsigned text_count(Image *im,U32 color,int l,int t,int r,int b)
{
    int x,y;unsigned n=0;
    for(y=t;y<b;y++)for(x=l;x<r;x++)if(at(im,x,y)==color)++n;
    return n;
}
static int text_preview(HWND w)
{
    BBGlyphs *m=words.mask;
    const U8 FAR *p;
    int x,y,ok=0;
    if(!m->bits)return 0;
    p=GlobalLock(m->bits);
    if(p){
        for(y=0;y<m->h&&!ok;y++)for(x=0;x<m->w;x++)if(bb_text_ink(p+y*m->stride,x)){
            ok=onscreen(w,words.x+x,words.y+y,0)&&at(&drawing,words.x+x,words.y+y)==WHITE;
            break;
        }
        GlobalUnlock(m->bits);
    }
    return ok;
}
#endif
#if TEST_TEXT
static void text_checks(HWND w,int *out)
{
    unsigned i,red=0xffU,n,nleft;
    U32 blue=0xff0000UL;
    char label[16];
    for(i=0;i<8;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=8;
    resize(w);text_cmd(w,M_TEXT);testdrag(w,10,12,10,12);
    out[0]=words.active&&words.height>0&&tool==M_TEXT&&
        GetMenuString(GetMenu(w),M_TEXT,label,sizeof label,MF_BYCOMMAND)>0&&!lstrcmp(label,"&Text")&&
        !lstrcmpi(bb_font_name(0),"System")&&bb_font_count()>0;
    smoke_font=bb_font_count()-1;smoke_font_ok=0;
    text_cmd(w,M_TEXT_FONT);out[1]=words.face==0&&smoke_fonts==bb_font_count();
    smoke_font_ok=1;text_cmd(w,M_TEXT_FONT);
    out[1]=out[1]&&words.face==smoke_font&&words.active&&
         (smoke_font==0||!lstrcmpi(bb_font_name(smoke_font),"Terminal"));
    smoke_font=0;text_cmd(w,M_TEXT_FONT);smoke_font=-1;
    text_chars(w,"AxZ");n=words.mask[0].w;text_chars(w,"\b");
    out[2]=words.mask[0].w>0&&words.mask[0].w<n&&!lstrcmp(words.line[0],"Ax")&&
        text_preview(w)&&!dirty&&!canUndo;
    text_chars(w,"\rm");
    out[3]=words.row==1&&words.mask[1].w>0&&!lstrcmp(words.line[1],"m")&&
        text_count(&drawing,0,0,0,96,64)==0;
    text_cmd(w,M_RED);testdrag(w,60,39,60,39);
    out[3]=out[3]&&words.active&&!words.line[0][0]&&dirty&&canUndo;
    n=text_count(&drawing,red,0,0,96,64);
    nleft=text_count(&drawing,red,10,12,40,12+words.height);
    out[4]=n>16&&nleft>12&&n>nleft&&n==text_count(&drawing,red,10,12,40,12+2*words.height);
    text_chars(w,"Extra");
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
    out[5]=!words.active&&text_count(&drawing,red,0,0,96,64)==n&&
        at(&drawing,60,39)==WHITE&&canUndo;
    text_cmd(w,M_PEN);text_cmd(w,M_BLUE);testdrag(w,3,51,12,51);
    delete_path("BBTEXT.BMP");smoke_path="BBTEXT.BMP";text_cmd(w,M_SAVE);smoke_path=0;
    out[6]=load_path(&spare,"BBTEXT.BMP")==BB_OK&&bb_same(&drawing,&spare)&&
        text_count(&spare,red,0,0,96,64)==n&&at(&spare,7,51)==blue;
    text_cmd(w,M_UNDO);out[6]=out[6]&&at(&drawing,7,51)==WHITE;
    testdrag(w,3,51,12,51);
    text_cmd(w,M_TEXT);testdrag(w,95,4,95,4);text_chars(w,"AB");
    out[7]=words.active&&!words.mask[0].bits&&words.line[0][0]==0&&canUndo;
    text_cmd(w,M_UNDO);
    out[7]=out[7]&&!words.active&&at(&drawing,7,51)==WHITE&&
        text_count(&drawing,red,0,0,96,64)==n;
}
#endif
#if TEST_STYLE
static void style_checks(HWND w,int *out)
{
    int x,y,diffs=0,row=-1,ok=1,width,height,plain;
    U32 red=0xffUL;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=4;
    resize(w);text_cmd(w,M_TEXT);text_cmd(w,M_TEXT_NORMAL);testdrag(w,7,7,7,7);
    text_chars(w,"ab");width=words.mask[0].w;height=words.height;
    out[0]=width>0&&width<32&&height>1&&height<=32&&!words.underline&&
        (GetMenuState(GetMenu(w),M_TEXT_NORMAL,MF_BYCOMMAND)&MF_CHECKED);
    testdrag(w,43,7,43,7);text_chars(w,"ab");
    plain=text_count(&drawing,0,7,7,7+width,7+height);
    text_cmd(w,M_RED);text_cmd(w,M_TEXT_UNDERLINE);
    out[1]=words.active&&words.underline&&words.height==height&&words.mask[0].w==width&&
        !lstrcmp(words.line[0],"ab")&&
        text_count(&drawing,red,43,7,43+width,7+height)==0&&
        (GetMenuState(GetMenu(w),M_TEXT_UNDERLINE,MF_BYCOMMAND)&MF_CHECKED);
    text_cmd(w,M_TEXT_NORMAL);
    out[2]=words.active&&!words.underline&&!lstrcmp(words.line[0],"ab")&&words.mask[0].w==width;
    text_cmd(w,M_TEXT_UNDERLINE);text_cmd(w,M_PEN);
    for(y=0;y<height;y++)for(x=0;x<width;x++){
        int a=at(&drawing,7+x,7+y)==0,b=at(&drawing,43+x,7+y)==red;
        if(a&&!b)ok=0;
        if(!a&&b){if(row>=0&&row!=y)ok=0;row=y;++diffs;}
    }
    out[3]=!words.active&&dirty&&canUndo&&plain>16&&ok&&diffs==width&&row>0;
    delete_path("BBSTYLE.BMP");smoke_path="BBSTYLE.BMP";text_cmd(w,M_SAVE);smoke_path=0;
    out[4]=load_path(&spare,"BBSTYLE.BMP")==BB_OK&&spare.fileDepth==4&&
        spare.w==drawing.w&&spare.h==drawing.h;
    for(y=0;out[4]&&y<drawing.h;y++){
        U8 *a=bb_row(&drawing,y,0),*b=bb_row(&spare,y,0);
        if(!a||!b){out[4]=0;break;}
        for(x=0;x<drawing.w;x++)if(drawing.rgb[a[x]]!=spare.rgb[b[x]]){out[4]=0;break;}
    }
    text_cmd(w,M_UNDO);
    out[5]=text_count(&drawing,red,43,7,43+width,7+height)==0&&
        text_count(&drawing,0,7,7,7+width,7+height)==plain;
    text_cmd(w,M_TEXT);testdrag(w,43,7,43,7);text_chars(w,"ab");
    out[6]=words.active&&words.underline&&words.mask[0].w==width;
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
    out[6]=out[6]&&!words.active&&!canUndo&&text_count(&drawing,red,43,7,43+width,7+height)==0&&
         text_count(&drawing,0,7,7,7+width,7+height)==plain;
}
#endif
#if TEST_COLOR_ERASE
static void erase_cmd(HWND w,int m){SendMessage(w,WM_COMMAND,m,0);}
static void erase_at(HWND w,int m,int flags,int x,int y)
{
    SendMessage(w,m,flags,where(x,y));
}
static void set_test_pixel(int x,int y,U8 v)
{
    U8 *p=bb_row(&drawing,y,1);if(p)p[x]=v;
}
static void color_checks(HWND w,int *out)
{
    U32 red=0xffUL,green=0xff00UL,blue=0xff0000UL;
    unsigned i;
    int redIndex,blueIndex;
    unsigned state;
    for(i=0;i<9;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=8;
    resize(w);erase_cmd(w,M_PEN);erase_cmd(w,M_RED);
    testdrag(w,8,12,72,12);testdrag(w,8,14,72,14);
    erase_cmd(w,M_BLUE);testdrag(w,8,13,72,13);
    erase_cmd(w,M_BLACK);testdrag(w,4,4,4,4);
    erase_cmd(w,M_RED);erase_cmd(w,M_BG_GREEN);erase_cmd(w,M_COLOR_ERASE);erase_cmd(w,M_WIDTH_3);
    erase_at(w,WM_RBUTTONDOWN,MK_RBUTTON,50,9);
    erase_at(w,WM_MOUSEMOVE,MK_RBUTTON,50,16);
    erase_at(w,WM_RBUTTONUP,0,50,16);
    out[0]=!drag&&at(&drawing,50,12)==red&&at(&drawing,50,13)==blue&&at(&drawing,50,14)==red;
    erase_cmd(w,M_UNDO);out[0]=out[0]&&at(&drawing,4,4)==WHITE;
    erase_cmd(w,M_PEN);erase_cmd(w,M_BLACK);testdrag(w,4,4,4,4);
    erase_cmd(w,M_COLOR_ERASE);erase_cmd(w,M_RED);
    testdrag(w,4,6,12,6); /* A complete miss must not consume prior Undo. */
    out[1]=at(&drawing,4,4)==0&&at(&drawing,10,6)==WHITE&&canUndo;
    erase_cmd(w,M_UNDO);
    out[1]=out[1]&&at(&drawing,4,4)==WHITE;
    erase_cmd(w,M_PEN);erase_cmd(w,M_BLACK);testdrag(w,4,4,4,4);
    erase_cmd(w,M_COLOR_ERASE);erase_cmd(w,M_RED);
    state=GetMenuState(GetMenu(w),M_COLOR_ERASE,MF_BYCOMMAND);
    testdrag(w,30,9,30,16);
    out[2]=tool==M_COLOR_ERASE&&(state&MF_CHECKED)&&at(&drawing,29,12)==green&&
         at(&drawing,31,14)==green&&at(&drawing,28,14)==red&&at(&drawing,32,12)==red&&
         at(&drawing,30,13)==blue&&at(&drawing,30,11)==WHITE;
    erase_at(w,WM_LBUTTONDOWN,MK_LBUTTON|MK_SHIFT,52,14);
    erase_at(w,WM_MOUSEMOVE,MK_LBUTTON|MK_SHIFT,60,18);
    erase_at(w,WM_LBUTTONUP,MK_SHIFT,60,18);
    out[3]=at(&drawing,51,14)==green&&at(&drawing,61,14)==green&&
         at(&drawing,50,14)==red&&at(&drawing,62,14)==red&&at(&drawing,55,13)==blue&&
         at(&drawing,55,12)==red;
    delete_path("BBCOLOR.BMP");smoke_path="BBCOLOR.BMP";erase_cmd(w,M_SAVE);smoke_path=0;
    out[4]=load_path(&spare,"BBCOLOR.BMP")==BB_OK&&bb_same(&drawing,&spare);
    erase_cmd(w,M_UNDO);
    out[4]=out[4]&&at(&drawing,55,14)==red&&at(&drawing,30,14)==green&&at(&drawing,4,4)==0;
    erase_cmd(w,M_ERASE);erase_cmd(w,M_BG_WHITE);testdrag(w,30,9,30,16);
    out[5]=at(&drawing,30,12)==WHITE&&at(&drawing,30,13)==WHITE&&
         at(&drawing,30,14)==WHITE&&at(&drawing,28,13)==blue;
    erase_cmd(w,M_UNDO);
    out[5]=out[5]&&at(&drawing,30,12)==green&&at(&drawing,30,13)==blue;
    erase_cmd(w,M_COLOR_ERASE);erase_cmd(w,M_WHITE);erase_cmd(w,M_BG_BLACK);erase_cmd(w,M_WIDTH_1);
    testdrag(w,28,10,31,10);
    out[6]=at(&drawing,28,10)==0&&at(&drawing,31,10)==0&&
         at(&drawing,30,11)==WHITE&&at(&drawing,30,13)==blue;
    bb_new(&drawing);bb_size(&drawing,640,480);drawing.n=2;
    dirty=canUndo=viewX=viewY=0;*current=0;resize(w);
    redIndex=bb_color(&drawing,red,0);blueIndex=bb_color(&drawing,blue,0);
    set_test_pixel(8,8,(U8)redIndex);set_test_pixel(9,8,(U8)blueIndex);
    set_test_pixel(638,478,(U8)redIndex);set_test_pixel(639,478,(U8)blueIndex);
    erase_cmd(w,M_RED);erase_cmd(w,M_BG_GREEN);erase_cmd(w,M_COLOR_REPLACE);
    out[7]=at(&drawing,8,8)==green&&at(&drawing,9,8)==blue&&
           at(&drawing,638,478)==red&&at(&drawing,639,478)==blue;
    SendMessage(w,WM_HSCROLL,SB_BOTTOM,0);SendMessage(w,WM_VSCROLL,SB_BOTTOM,0);
    erase_cmd(w,M_COLOR_REPLACE);
    out[8]=at(&drawing,8,8)==green&&at(&drawing,638,478)==green&&at(&drawing,639,478)==blue;
    erase_cmd(w,M_UNDO);
    out[8]=out[8]&&at(&drawing,8,8)==green&&at(&drawing,638,478)==red&&at(&drawing,639,478)==blue;
}
#endif
#if TEST_KEY_PEN
static void keyboard_test_cmd(HWND w,int m){SendMessage(w,WM_COMMAND,m,0);}
static void keyboard_test_key(HWND w,int key,int repeat)
{
    while(repeat--)SendMessage(w,WM_KEYDOWN,key,0x004a0001UL);
}
static void keyboard_test_place(HWND w,int x,int y)
{
    keyKnown=1;keyX=x;keyY=y;keyboard_cursor(w);
}
static void keyboard_checks(HWND w,int *out)
{
    POINT p;
    int i;
    for(i=0;i<8;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=8;
    resize(w);keyboard_test_cmd(w,M_PEN);keyboard_test_cmd(w,M_BLACK);
    testdrag(w,3,3,3,3);
    keyboard_test_place(w,10,11);keyboard_test_key(w,VK_RIGHT,1);
    GetCursorPos(&p);ScreenToClient(w,&p);
    out[0]=!keyPen&&keyX==11&&keyY==11&&p.x==LX+11*scale&&p.y==LY+11*scale&&
        at(&drawing,11,11)==WHITE&&canUndo;
    keyboard_test_cmd(w,M_UNDO);out[0]=out[0]&&at(&drawing,3,3)==WHITE;
    keyboard_test_place(w,11,11);keyboard_test_key(w,'K',1);
    SendMessage(w,WM_KEYUP,'K',0xc0250001UL);
    keyboard_test_key(w,VK_RIGHT,8);keyboard_test_key(w,VK_DOWN,3);
    out[1]=keyPen==KEY_PEN_LATCH&&keyX==19&&keyY==14&&at(&drawing,11,11)==0&&
        at(&drawing,15,11)==0&&at(&drawing,19,13)==0&&at(&drawing,19,14)==0&&
        at(&drawing,15,12)==WHITE&&onscreen(w,15,11,0);
    keyboard_test_key(w,'K',1);keyboard_test_key(w,VK_RIGHT,2);
    out[2]=!keyPen&&keyX==21&&at(&drawing,20,14)==WHITE&&at(&drawing,19,14)==0;
    delete_path("BBKEYS.BMP");smoke_path="BBKEYS.BMP";keyboard_test_cmd(w,M_SAVE);smoke_path=0;
    out[3]=load_path(&spare,"BBKEYS.BMP")==BB_OK&&bb_same(&drawing,&spare);
    keyboard_test_cmd(w,M_UNDO);
    out[3]=out[3]&&at(&drawing,11,11)==WHITE&&at(&drawing,19,14)==WHITE;
    keyboard_test_place(w,32,25);keyboard_test_key(w,VK_INSERT,1);
    keyboard_test_key(w,VK_LEFT,4);
    SendMessage(w,WM_KEYUP,VK_INSERT,0xc0520001UL);
    keyboard_test_key(w,VK_LEFT,2);
    out[4]=!keyPen&&at(&drawing,32,25)==0&&at(&drawing,28,25)==0&&
        at(&drawing,27,25)==WHITE&&keyX==26;
    keyboard_test_cmd(w,M_UNDO);
    out[4]=out[4]&&at(&drawing,32,25)==WHITE;
    keyboard_test_place(w,39,22);keyboard_test_cmd(w,M_KEY_PEN);
    keyboard_test_key(w,VK_DOWN,2);
    SendMessage(w,WM_KILLFOCUS,0,0);
    keyboard_test_place(w,39,24);keyboard_test_key(w,VK_DOWN,1);
    out[5]=!keyPen&&at(&drawing,39,24)==0&&at(&drawing,39,25)==WHITE;
    keyboard_test_cmd(w,M_RED);testdrag(w,5,37,9,37);
    out[6]=at(&drawing,7,37)==0xffUL&&at(&drawing,39,24)==0;
    keyboard_test_cmd(w,M_UNDO);
    out[6]=out[6]&&at(&drawing,7,37)==WHITE&&at(&drawing,39,24)==0;
    bb_new(&drawing);bb_size(&drawing,640,480);drawing.n=2;
    dirty=canUndo=viewX=viewY=0;*current=0;resize(w);
    keyboard_test_place(w,viewW-1,12);keyboard_test_key(w,VK_RIGHT,2);
    out[7]=viewX==2&&keyX==viewW+1&&at(&drawing,keyX,12)==WHITE;
    keyboard_test_key(w,VK_END,1);out[7]=out[7]&&viewY+viewH==480;
    keyboard_test_key(w,VK_HOME,1);out[7]=out[7]&&viewY==0&&!dirty&&!canUndo;
}
#endif
#if TEST_RGB||TEST_PATTERN
static int test_color_dialog(HWND w,int scenario,U32 target)
{
    rgbSmoke=scenario;rgbSmokeTarget=target;rgbSmokePass=0;
    SendMessage(w,WM_COMMAND,M_EDIT_COLORS,0L);
    rgbSmoke=0;return rgbSmokePass;
}
#endif
#if TEST_RGB
static void palette_checks(HWND w,int *out)
{
    U32 red=0xffUL,custom=0xcb6911UL;
    unsigned i,n;
    char label[32];
    for(i=0;i<7;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=8;
    resize(w);
    SendMessage(w,WM_COMMAND,M_PEN,0L);SendMessage(w,WM_COMMAND,M_RED,0L);
    SendMessage(w,WM_COMMAND,M_BG_RED,0L);testdrag(w,10,10,19,10);
    n=drawing.n;
    out[0]=test_color_dialog(w,1,custom)&&inks[2]==red&&activeInk==red&&activeBack==red&&at(&drawing,15,10)==red&&drawing.n==n&&canUndo;
    SendMessage(w,WM_COMMAND,M_UNDO,0L);
    out[0]=out[0]&&at(&drawing,15,10)==WHITE;
    testdrag(w,10,10,19,10);
    n=drawing.n;
    out[1]=test_color_dialog(w,4,custom)&&inks[2]==red&&activeInk==red&&drawing.n==n&&canUndo;
    out[2]=test_color_dialog(w,2,custom)&&inks[2]==custom&&activeInk==custom&&activeBack==custom&&
        drawing.n==n&&at(&drawing,15,10)==red&&canUndo&&
        GetMenuString(GetMenu(w),M_RED,label,sizeof label,MF_BYCOMMAND)>0&&
        !lstrcmp(label,"RGB 17,105,203");
    testdrag(w,10,20,19,20);
    out[3]=at(&drawing,15,20)==custom&&at(&drawing,15,10)==red&&drawing.n==n+1;
    out[4]=test_color_dialog(w,3,0x147e22UL)&&activeInk==custom&&activeBack==custom&&
        inks[2]==custom&&at(&drawing,15,20)==custom&&canUndo;
    out[5]=test_color_dialog(w,2,red)&&inks[2]==red&&activeBack==red&&
        at(&drawing,15,20)==custom&&at(&drawing,15,10)==red&&canUndo&&
        GetMenuString(GetMenu(w),M_RED,label,sizeof label,MF_BYCOMMAND)>0&&!lstrcmp(label,"&Red");
    testdrag(w,10,30,19,30);
    delete_path("BBRGB.BMP");smoke_path="BBRGB.BMP";
    SendMessage(w,WM_COMMAND,M_SAVE,0L);smoke_path=0;
    out[6]=load_path(&spare,"BBRGB.BMP")==BB_OK&&bb_same(&drawing,&spare)&&
        at(&spare,15,10)==red&&at(&spare,15,20)==custom&&at(&spare,15,30)==red;
    SendMessage(w,WM_COMMAND,M_UNDO,0L);
    out[6]=out[6]&&at(&drawing,15,30)==WHITE&&at(&drawing,15,20)==custom&&
        at(&drawing,15,10)==red&&activeInk==red;
}
#endif
#if TEST_PAL||TEST_PATTERN
static int test_pal(HWND w,int menu,const char *file,int cancel)
{
    smoke_path=file;palSmokeCancel=cancel;palSmokeError=-1;
    SendMessage(w,WM_COMMAND,menu,0L);
    smoke_path=0;palSmokeCancel=0;return palSmokeError;
}
#endif
#if TEST_PAL
static void pal_file_checks(HWND w,int *out)
{
    U32 red=0xffUL,custom=0xcb6911UL;
    U8 first[PAL_BYTES],second[PAL_BYTES];
    unsigned n;
    HFILE f;
    int i;
    for(i=0;i<9;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=8;
    resize(w);
    SendMessage(w,WM_COMMAND,M_PEN,0L);SendMessage(w,WM_COMMAND,M_RED,0L);
    SendMessage(w,WM_COMMAND,M_BG_RED,0L);testdrag(w,10,10,19,10);testdrag(w,10,11,19,11);
    n=drawing.n;
    out[0]=test_pal(w,M_SAVE_COLORS,"PBBEFORE",0)==BB_OK&&
        read_palette("PBBEFORE.PAL",first)==BB_OK&&!memcmp(first,palData,PAL_BYTES)&&canUndo;
    out[1]=test_pal(w,M_GET_COLORS,"BBPAL",1)==-1&&activeInk==red&&activeBack==red&&
        drawing.n==n&&at(&drawing,15,11)==red&&canUndo;
    out[2]=test_pal(w,M_GET_COLORS,"BBPAL.PAL",0)==BB_OK&&activeInk==custom&&activeBack==custom&&
        drawing.n==n&&at(&drawing,15,10)==red&&at(&drawing,15,11)==red&&canUndo;
    out[3]=test_pal(w,M_SAVE_COLORS,"PBAFTER.PAL",0)==BB_OK&&
        read_palette("PBAFTER.PAL",first)==BB_OK&&read_palette("BBPAL.PAL",second)==BB_OK&&
        !memcmp(first,second,PAL_BYTES)&&first[70]==91&&first[71]==23&&first[72]==12;
    out[4]=test_pal(w,M_SAVE_COLORS,"PBBEFORE.PAL",0)==BB_EXISTS&&
        read_palette("PBBEFORE.PAL",first)==BB_OK&&first[66]==255&&first[67]==0&&first[68]==0;
    out[5]=test_pal(w,M_SAVE_COLORS,"PBCANCEL.PAL",1)==-1&&check_new_path("PBCANCEL.PAL")==BB_OK&&
        test_pal(w,M_SAVE_COLORS,"PBBAD.BMP",0)==BB_UNSUPPORTED&&check_new_path("PBBAD.BMP")==BB_OK;
    f=_lcreat("PBTINY.PAL",0);
    if(f!=HFILE_ERROR){
        _lwrite(f,"C",1);_lclose(f);
        out[6]=test_pal(w,M_GET_COLORS,"PBTINY.PAL",0)==BB_BAD&&activeInk==custom&&
            activeBack==custom&&drawing.n==n&&at(&drawing,15,10)==red&&at(&drawing,15,11)==red&&canUndo;
    }
    SendMessage(w,WM_COMMAND,M_UNDO,0L);
    out[7]=at(&drawing,15,11)==WHITE&&at(&drawing,15,10)==red&&activeInk==custom&&activeBack==custom;
    testdrag(w,10,20,19,20);
    delete_path("BBPALS.BMP");smoke_path="BBPALS.BMP";
    SendMessage(w,WM_COMMAND,M_SAVE,0L);smoke_path=0;
    out[8]=load_path(&spare,"BBPALS.BMP")==BB_OK&&bb_same(&drawing,&spare)&&
        at(&spare,15,10)==red&&at(&spare,15,20)==custom;
    SendMessage(w,WM_COMMAND,M_UNDO,0L);
    out[8]=out[8]&&at(&drawing,15,20)==WHITE&&at(&drawing,15,10)==red;
}
#endif
#if TEST_PATTERN
static void select_cell(HWND w,int slot,int background)
{
    int x=SWATCH_X+(slot%SWATCH_COLS)*SWATCH_STEP+4;
    int y=(slot<SWATCH_COLS?SWATCH_TOP:SWATCH_BOTTOM)+4;
    SendMessage(w,background?WM_RBUTTONDOWN:WM_LBUTTONDOWN,
                background?MK_RBUTTON:MK_LBUTTON,MAKELONG(x,y));
}
static int pattern_area(Image *doc,int slot,int l,int t,int r,int b)
{
    const U8 *tile=defaultTile[slot-SOLID_SLOTS];
    int x,y;
    for(y=t;y<b;y++)for(x=l;x<r;x++)
        if(at(doc,x,y)!=defaultInks[tile[((y&1)<<1)|(x&1)]])return 0;
    return 1;
}
static int pattern_same_rgb(Image *a,Image *b)
{
    int x,y;
    if(a->w!=b->w||a->h!=b->h)return 0;
    for(y=0;y<a->h;y++){
        U8 *ar=bb_row(a,y,0),*br=bb_row(b,y,0);
        if(!ar||!br)return 0;
        for(x=0;x<a->w;x++)if(a->rgb[ar[x]]!=b->rgb[br[x]])return 0;
    }
    return 1;
}
static void pattern_checks(HWND w,int *out)
{
    const unsigned orange=26,pale=16;
    const U32 custom=0x733211UL;
    int i,x,y;
    U8 data[PAL_BYTES];
    U32 a,b,c,d;
    HDC h;
    for(i=0;i<9;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=4;
    resize(w);
    SendMessage(w,WM_COMMAND,M_PEN,0L);
    out[0]=1;
    for(i=0;i<PAL_SLOTS;i++){
        select_cell(w,i,0);select_cell(w,i,1);
        out[0]=out[0]&&ink==i&&backgroundInk==i&&activeInk==inks[i]&&activeBack==inks[i];
    }
    SendMessage(w,WM_COMMAND,M_BG_WHITE,0L);
    h=GetDC(w); x=SWATCH_X+SWATCH_STEP*(pale%SWATCH_COLS)+2; y=SWATCH_BOTTOM+2;
    if(h){
        a=GetPixel(h,x,y);b=GetPixel(h,x+1,y);c=GetPixel(h,x,y+1);d=GetPixel(h,x+1,y+1);
        ReleaseDC(w,h);
        out[1]=a==d&&b==c&&a!=b&&a!=0xffffffffUL&&b!=0xffffffffUL;
    }
    SendMessage(w,WM_COMMAND,M_BOX_SOLID,0L);
    out[2]=1;
    for(i=0;i<PAL_SLOTS-SOLID_SLOTS;i++){
        x=4+(i%4)*22;y=4+(i/4)*13;
        select_cell(w,SOLID_SLOTS+i,0);
        testdrag(w,x,y,x+15,y+10);
        out[2]=out[2]&&pattern_area(&drawing,SOLID_SLOTS+i,x+1,y+1,x+15,y+10)&&
            at(&drawing,x,y)==WHITE&&at(&drawing,x+16,y+1)==WHITE;
    }
    select_cell(w,orange,0);SendMessage(w,WM_COMMAND,M_LINE,0L);
    testdrag(w,4,46,35,46);
    out[3]=pattern_area(&drawing,orange,4,46,36,47)&&at(&drawing,4,45)==WHITE&&canUndo;
    SendMessage(w,WM_COMMAND,M_UNDO,0L);
    out[3]=out[3]&&at(&drawing,4,46)==WHITE&&pattern_area(&drawing,pale,5,5,19,14);
    testdrag(w,4,46,35,46);
    SendMessage(w,WM_COMMAND,M_BRUSH,0L);
    SendMessage(w,WM_COMMAND,M_WIDTH_3,0L);
    testdrag(w,40,47,76,47);
    out[4]=pattern_area(&drawing,orange,42,46,74,49)&&at(&drawing,42,45)==WHITE&&at(&drawing,42,49)==WHITE;
    SendMessage(w,WM_COMMAND,M_WIDTH_1,0L);
    SendMessage(w,WM_COMMAND,M_PEN,0L);
    select_cell(w,pale,1);SendMessage(w,WM_COMMAND,M_ERASE,0L);
    testdrag(w,42,47,58,47);
    out[5]=pattern_area(&drawing,pale,42,47,59,48)&&pattern_area(&drawing,orange,42,46,59,47);
    SendMessage(w,WM_COMMAND,M_UNDO,0L);
    out[5]=out[5]&&pattern_area(&drawing,orange,42,46,59,49);
    SendMessage(w,WM_COMMAND,M_BG_WHITE,0L);
    delete_path("BBPATT.BMP");smoke_path="BBPATT.BMP";
    SendMessage(w,WM_COMMAND,M_SAVE,0L);smoke_path=0;
    out[6]=load_path(&spare,"BBPATT.BMP")==BB_OK&&spare.fileDepth==4&&pattern_same_rgb(&drawing,&spare)&&
        pattern_area(&spare,orange,42,46,59,49)&&pattern_area(&spare,pale,5,5,19,14);
    select_cell(w,orange,0);
    i=test_pal(w,M_SAVE_COLORS,"BBPTDEF.PAL",0)==BB_OK;
    out[7]=test_color_dialog(w,2,custom)&&!pattern_tile(orange)&&activeInk==custom&&
        pattern_area(&drawing,orange,42,46,59,49);
    SendMessage(w,WM_COMMAND,M_PEN,0L);testdrag(w,4,55,17,55);
    out[7]=out[7]&&at(&drawing,4,55)==custom&&at(&drawing,5,55)==custom;
    out[8]=i&&test_pal(w,M_SAVE_COLORS,"BBPTUNE.PAL",0)==BB_OK&&
        read_palette("BBPTUNE.PAL",data)==BB_OK&&data[PAL_HEAD+4*orange]==0x11&&
        data[PAL_HEAD+4*orange+1]==0x32&&data[PAL_HEAD+4*orange+2]==0x73&&
        test_pal(w,M_GET_COLORS,"BBPTDEF.PAL",0)==BB_OK&&pattern_tile(orange)&&activeInk==defaultInks[orange]&&
        at(&drawing,5,55)==custom&&pattern_area(&drawing,orange,42,46,59,49);
}
#endif
#if TEST_ROLL_PATTERN
static int roll_sample(Image *doc,int left,int right,int pattern,int spot)
{
    int x,y;
    static const U32 orange[4]={0xffUL,WHITE,0xffffUL,0xffUL};
    for(y=8;y<=35;y++)for(x=left;x<=right;x++){
        U32 v;
        if(y==8||y==35||x==left||x==right)v=0;
        else if(spot&&x==15&&y==16)v=0xff0000UL;
        else v=pattern?orange[((y&1)<<1)|(x&1)]:WHITE;
        if(at(doc,x,y)!=v)return 0;
    }
    return 1;
}
static int roll_gap(Image *doc)
{
    int x,y;
    for(y=6;y<=37;y++)for(x=44;x<=46;x++)if(at(doc,x,y)!=WHITE)return 0;
    return 1;
}
static void roll_pattern_checks(HWND w,int *out)
{
    int i,n;
    const unsigned orange=26;
    for(i=0;i<7;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=4;
    resize(w);
    SendMessage(w,WM_COMMAND,M_BOX,0L);SendMessage(w,WM_COMMAND,M_BLACK,0L);
    testdrag(w,8,8,43,35);testdrag(w,47,8,80,35);
    SendMessage(w,WM_COMMAND,M_PAL_MORE+orange-8,0L);
    SendMessage(w,WM_COMMAND,M_BUCKET,0L);testdrag(w,14,17,14,17);
    out[0]=roll_sample(&drawing,8,43,1,0)&&roll_sample(&drawing,47,80,0,0)&&roll_gap(&drawing);
    testdrag(w,55,18,55,18);
    out[1]=roll_sample(&drawing,8,43,1,0)&&roll_sample(&drawing,47,80,1,0)&&roll_gap(&drawing);
    testdrag(w,55,18,55,18); /* same orange phase, isolated white */
    SendMessage(w,WM_COMMAND,M_UNDO,0L);
    out[2]=roll_sample(&drawing,8,43,1,0)&&roll_sample(&drawing,47,80,0,0)&&roll_gap(&drawing);
    testdrag(w,55,18,55,18);
    smoke_path="BBROL0.BMP";SendMessage(w,WM_COMMAND,M_SAVE,0L);smoke_path=0;
    SendMessage(w,WM_COMMAND,M_BLUE,0L);testdrag(w,15,16,15,16);
    out[3]=roll_sample(&drawing,8,43,1,1)&&roll_sample(&drawing,47,80,1,0)&&roll_gap(&drawing);
    smoke_path="BBROLL.BMP";SendMessage(w,WM_COMMAND,M_SAVE,0L);smoke_path=0;
    out[4]=load_path(&spare,"BBROLL.BMP")==BB_OK&&spare.fileDepth==4&&
        roll_sample(&spare,8,43,1,1)&&roll_sample(&spare,47,80,1,0)&&roll_gap(&spare);
    SendMessage(w,WM_COMMAND,M_UNDO,0L);
    out[5]=roll_sample(&drawing,8,43,1,0)&&roll_sample(&drawing,47,80,1,0)&&roll_gap(&drawing);
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;resize(w);
    SendMessage(w,WM_COMMAND,M_PEN,0L);SendMessage(w,WM_COMMAND,M_BLACK,0L);
    testdrag(w,10,10,10,10);n=drawing.n;
    for(i=n;i<255;i++)drawing.rgb[i]=(U32)i<<8;
    drawing.n=255;
    watchRollRefusal=1;rollRefused=0;
    SendMessage(w,WM_COMMAND,M_PAL_MORE+orange-8,0L);
    SendMessage(w,WM_COMMAND,M_BUCKET,0L);testdrag(w,11,11,11,11);
    watchRollRefusal=0;
    out[6]=rollRefused&&drawing.n==255&&at(&drawing,11,11)==WHITE&&at(&drawing,10,10)==0&&canUndo;
    SendMessage(w,WM_COMMAND,M_UNDO,0L);
    out[6]=out[6]&&drawing.n==n&&at(&drawing,10,10)==WHITE;
}
#endif
#if TEST_CLIP_DESKTOP
static int offer_clip_pair(HWND w,int packed)
{
    HDC dc=GetDC(w),mem=0;
    HBITMAP bitmap=0,old;
    HGLOBAL dib=0;
    U8 FAR *p;
    int i,ok=0,memOK=0;
    if(!dc)return 0;
    bitmap=CreateCompatibleBitmap(dc,3,3);mem=CreateCompatibleDC(dc);
    ReleaseDC(w,dc);
    if(bitmap&&mem&&(old=SelectObject(mem,bitmap))!=0){
        HBRUSH prior=SelectObject(mem,GetStockObject(WHITE_BRUSH));
        memOK=PatBlt(mem,0,0,3,3,PATCOPY);
        SelectObject(mem,prior);SetPixel(mem,1,2,0);
        SelectObject(mem,old);
    }
    if(mem)DeleteDC(mem);
    if(memOK&&(dib=GlobalAlloc(GMEM_MOVEABLE|GMEM_DDESHARE,packed?60:30))!=0){
        p=(U8 FAR*)GlobalLock(dib);
        if(p){
            for(i=0;i<(packed?60:30);i++)p[i]=0;
            /* Unsupported core header offered by some old programs, or
             * a supported BITMAPINFOHEADER with different visible ink. */
            p[0]=packed?40:12;p[4]=3;
            if(packed){
                p[8]=3;p[12]=1;p[14]=8;p[20]=12;p[32]=2;
                p[40]=p[41]=p[42]=255;p[53]=1;
            }else{
                p[6]=3;p[8]=1;p[10]=1;
                p[12]=p[13]=p[14]=255;p[22]=0x40;
            }
            GlobalUnlock(dib);
            if(OpenClipboard(w)){
                if(EmptyClipboard()&&SetClipboardData(CF_DIB,dib)){
                    dib=0;
                    if(SetClipboardData(CF_BITMAP,bitmap)){bitmap=0;ok=1;}
                }
                CloseClipboard();
            }
        }
    }
    if(dib)GlobalFree(dib);
    if(bitmap)DeleteObject(bitmap);
    return ok;
}
static void desktop_clip_checks(HWND w,int *out)
{
    HBITMAP bitmap;
    HGLOBAL dib;
    BITMAP info;
    int i;
    for(i=0;i<6;i++)out[i]=0;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=4;
    resize(w);
    SendMessage(w,WM_COMMAND,M_BLACK,0L);SendMessage(w,WM_COMMAND,M_PEN,0L);
    testdrag(w,6,6,6,6);testdrag(w,8,9,8,9);
    SendMessage(w,WM_COMMAND,M_SELECT,0L);testdrag(w,4,4,10,10);
    SendMessage(w,WM_COMMAND,M_COPY,0L);
    if(OpenClipboard(w)){
        bitmap=GetClipboardData(CF_BITMAP);dib=GetClipboardData(CF_DIB);
        out[0]=bitmap&&dib&&GetClipboardOwner()==w&&GlobalSize(dib)>=104UL&&
               GetObject(bitmap,sizeof info,&info)&&info.bmWidth==7&&info.bmHeight==7;
        CloseClipboard();
    }
    SendMessage(w,WM_COMMAND,M_CUT,0L);
    out[1]=selState==SEL_NONE&&at(&drawing,6,6)==WHITE&&at(&drawing,8,9)==WHITE&&canUndo;
    SendMessage(w,WM_COMMAND,M_UNDO,0L);
    out[1]=out[1]&&at(&drawing,6,6)==0&&at(&drawing,8,9)==0;
    if(offer_clip_pair(w,1)){
        SendMessage(w,WM_COMMAND,M_PASTE,0L);
        out[2]=selState==SEL_FLOAT&&floatX==0&&floatY==0&&at(&spare,1,1)==0&&at(&spare,1,2)==WHITE;
        SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0L);
    }
    if(offer_clip_pair(w,0)){
        SendMessage(w,WM_COMMAND,M_PASTE,0L);
        out[3]=selState==SEL_FLOAT&&floatX==0&&floatY==0&&
            at(&spare,1,1)==WHITE&&at(&spare,1,2)==0&&onscreen(w,1,2,0);
        out[4]=at(&drawing,1,2)==WHITE&&at(&drawing,6,6)==0;
        SendMessage(w,WM_COMMAND,M_UNDO,0L);
        out[4]=out[4]&&selState==SEL_NONE&&at(&drawing,1,2)==WHITE&&at(&drawing,8,9)==0;
        SendMessage(w,WM_COMMAND,M_PASTE,0L);
        testdrag(w,1,2,22,17);
        testdrag(w,35,25,35,25);
        smoke_path="BBCLIP.BMP";SendMessage(w,WM_COMMAND,M_SAVE,0L);smoke_path=0;
        out[5]=load_path(&spare,"BBCLIP.BMP")==BB_OK&&spare.fileDepth==4&&
            at(&spare,6,6)==0&&at(&spare,8,9)==0&&at(&spare,22,17)==0&&at(&spare,1,2)==WHITE;
        SendMessage(w,WM_COMMAND,M_UNDO,0L);
        out[5]=out[5]&&at(&drawing,22,17)==WHITE&&at(&drawing,6,6)==0&&at(&drawing,8,9)==0;
    }
}
#endif
#if TEST_SIZE
static void size_checks(HWND w,int *out)
{
    int cap,x,y,step,width,height,base,match=1;
    UINT state;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;currentDepth=4;
    resize(w);text_cmd(w,M_TEXT);text_cmd(w,M_TEXT_SIZE_NATIVE);testdrag(w,8,4,8,4);
    text_chars(w,"ab");width=words.mask[0].w;height=words.height;
    cap=bb_font_double(w,0);step=cap?2:1;
    state=GetMenuState(GetMenu(w),M_TEXT_SIZE_DOUBLE,MF_BYCOMMAND);
    out[0]=width>2&&width<24&&height>1&&height<=16&&state!=0xffffU&&
           ((state&(MF_GRAYED|MF_DISABLED))!=0)==!cap&&
           (GetMenuState(GetMenu(w),M_TEXT_SIZE_NATIVE,MF_BYCOMMAND)&MF_CHECKED)!=0;
    testdrag(w,42,4,42,4);text_chars(w,"ab");
    base=text_count(&drawing,0,8,4,8+width,4+height);
    text_cmd(w,M_RED);text_cmd(w,M_TEXT_SIZE_DOUBLE);
    out[1]=words.active&&words.doubleSize==cap&&words.height==height*step&&
           words.mask[0].w==width&&!lstrcmp(words.line[0],"ab")&&
           text_count(&drawing,0xffUL,42,4,42+width*step,4+height*step)==0&&
           ((GetMenuState(GetMenu(w),M_TEXT_SIZE_DOUBLE,MF_BYCOMMAND)&MF_CHECKED)!=0)==cap;
    text_cmd(w,M_TEXT_SIZE_NATIVE);out[2]=words.active&&!words.doubleSize&&words.height==height&&
        !lstrcmp(words.line[0],"ab");
    text_cmd(w,M_TEXT_SIZE_DOUBLE);text_cmd(w,M_PEN);
    for(y=0;y<height*step;y++)for(x=0;x<width*step;x++){
        U32 wanted=at(&drawing,8+x/step,4+y/step)==0?0xffUL:WHITE;
        if(at(&drawing,42+x,4+y)!=wanted)match=0;
    }
    out[3]=base>16&&match&&dirty&&canUndo&&!words.active;
    smoke_path="BBSIZE.BMP";text_cmd(w,M_SAVE);smoke_path=0;
    out[4]=load_path(&spare,"BBSIZE.BMP")==BB_OK&&spare.fileDepth==4&&
        text_count(&spare,0,0,0,96,64)==base&&text_count(&spare,0xffUL,0,0,96,64)==base*step*step;
    text_cmd(w,M_UNDO);
    out[5]=text_count(&drawing,0xffUL,0,0,96,64)==0&&text_count(&drawing,0,0,0,96,64)==base;
    text_cmd(w,M_TEXT_SIZE_NATIVE);text_cmd(w,M_TEXT);
    testdrag(w,87,28,87,28);text_chars(w,"a");width=words.mask[0].w;
    text_cmd(w,M_TEXT_SIZE_DOUBLE);
    out[6]=words.active&&!words.doubleSize&&words.height==height&&width>0&&width<=9&&
           words.mask[0].w==width&&!lstrcmp(words.line[0],"a");
    SendMessage(w,WM_KEYDOWN,VK_ESCAPE,0);
    out[6]=out[6]&&!words.active&&text_count(&drawing,0xffUL,0,0,96,64)==0;
}
#endif
#if TEST_PAGE
static int page_signature(void)
{
    return page.landscape&&page.margin[BB_TOP]==75&&page.margin[BB_BOTTOM]==125&&
           page.margin[BB_LEFT]==90&&page.margin[BB_RIGHT]==60&&
           !lstrcmp(page.header,"HEAD (<) %")&&!lstrcmp(page.footer,"FOOT >");
}
static long page_file_size(const char *file)
{
    long size;
    HFILE f=_lopen(file,OF_READ);
    if(f==HFILE_ERROR)return -1;
    size=_llseek(f,0L,2);_lclose(f);return size;
}
static void page_checks(HWND w,int *out)
{
    char s[BB_PAGE_STORE],file[14];
    BBPage saved;
    long first;
    U32 red=0xffUL,blue=0xff0000UL;
    bb_new(&drawing);dirty=canUndo=viewX=viewY=0;*current=0;
    resize(w);
    page_read();out[0]=!page.landscape&&page.margin[BB_TOP]==50&&page.margin[BB_BOTTOM]==50&&
         page.margin[BB_LEFT]==50&&page.margin[BB_RIGHT]==50&&!page.header[0]&&!page.footer[0];
    out[0]=out[0]&&bb_page_number(".5")==50&&bb_page_number(" 0.75 ")==75&&bb_page_number("0.999")==-1;
    SendMessage(w,WM_COMMAND,M_PEN,0L);SendMessage(w,WM_COMMAND,M_RED,0L);testdrag(w,2,2,4,2);
    SendMessage(w,WM_COMMAND,M_BLUE,0L);testdrag(w,89,60,89,60);
    pageSmoke=1;SendMessage(w,WM_COMMAND,M_PAGE_SETUP,0L);pageSmoke=0;
    out[1]=page_signature()&&dirty&&canUndo;
    page_read();out[2]=page_signature();
    pageSmoke=2;SendMessage(w,WM_COMMAND,M_PAGE_SETUP,0L);pageSmoke=0;
    page_read();out[3]=page_signature();
    pageSmoke=3;SendMessage(w,WM_COMMAND,M_PAGE_SETUP,0L);pageSmoke=0;
    page_read();out[4]=pageSmokeInvalid==1&&page_signature();
    bb_page_record(&page,s);
    out[4]=out[4]&&bb_page_read(s,&saved)&&saved.landscape==1;
    s[1]='2';out[4]=out[4]&&!bb_page_read(s,&saved)&&saved.landscape==1;
    smoke_path="PAGE.PS";SendMessage(w,WM_COMMAND,M_PAGE_FILE,0L);smoke_path=0;
    first=page_file_size("PAGE.PS");
    out[5]=pageSmokeError==BB_OK&&first>36864L&&*current==0&&dirty&&canUndo&&
        at(&drawing,3,2)==red&&at(&drawing,89,60)==blue;
    smoke_path="PAGE.PS";SendMessage(w,WM_COMMAND,M_PAGE_FILE,0L);smoke_path=0;
    out[6]=pageSmokeError==BB_EXISTS&&page_file_size("PAGE.PS")==first;
    lstrcpy(file,"PRN.PS");out[6]=out[6]&&!bb_page_name(file);
    lstrcpy(file,"C:\\A.PS");out[6]=out[6]&&!bb_page_name(file);
    pageSmokeCancel=1;smoke_path="CANCEL.PS";SendMessage(w,WM_COMMAND,M_PAGE_FILE,0L);smoke_path=0;pageSmokeCancel=0;
    out[7]=page_file_size("CANCEL.PS")==-1L&&canUndo;
    SendMessage(w,WM_COMMAND,M_UNDO,0L);
    out[7]=out[7]&&!canUndo&&at(&drawing,3,2)==red&&at(&drawing,89,60)==WHITE;
}
#endif
static void smoke(HWND w)
{
    HFILE h;
    int i,pass=1;
#if TEST_BASE
    int ok=1;
    static char *files[]={"BBTEST.BMP","BBTEST.PCX","BBTEST.TGA"};
    HDC dc;
#endif
#if TEST_SIZE
    static char *lognames[]={"SIZE_MENU","SIZE_STAGED","SIZE_DEFAULT","SIZE_EXACT_PIXELS",
        "SIZE_SAVE","SIZE_UNDO","SIZE_EDGE"};
#elif TEST_PAGE
    static char *lognames[]={"PAGE_DEFAULT","PAGE_ACCEPT","PAGE_READ","PAGE_CANCEL","PAGE_INVALID",
        "PAGE_POSTSCRIPT","PAGE_REFUSE_REPLACE","PAGE_EXPORT_CANCEL_UNDO"};
#elif TEST_CLIP_DESKTOP
    static char *lognames[]={"CLIP_EXPORT_DIB_BITMAP","CLIP_CUT_UNDO","CLIP_DIB_PRIORITY",
        "CLIP_BITMAP_FALLBACK","CLIP_FLOAT_UNDO","CLIP_SAVE_UNDO"};
#elif TEST_ROLL_PATTERN
    static char *lognames[]={"ROLL_PATTERN_BOUNDED","ROLL_NEIGHBOR","ROLL_REPEAT_UNDO","ROLL_ONE_PIXEL",
        "ROLL_SAVE_BMP","ROLL_RECOLOR_UNDO","ROLL_CAPACITY"};
#elif TEST_PATTERN
    static char *lognames[]={"PAT_28_MOUSE_WELLS","PAT_VISIBLE_TILE","PAT_12_IN_BITMAP","PAT_LINE_UNDO","PAT_BRUSH",
        "PAT_BACKGROUND_ERASE","PAT_4BIT_ROUNDTRIP","PAT_EDIT_EXACT","PAT_PALETTE_RESTORE"};
#elif TEST_RGB
    static char *lognames[]={"RGB_CANCEL_PRIOR_UNDO","RGB_RANGE_REJECT","RGB_SWATCH_NOT_BITMAP","RGB_FUTURE_INK",
         "RGB_SLIDER_AND_RESET","RGB_RESTORE_SLOT","RGB_SAVE_UNDO",
#if TEST_PAL||TEST_PATTERN
         "PAL_SAVE_DEFAULT","PAL_CANCEL_GET","PAL_CHANGE_FUTURE","PAL_PASS_OTHER_CELLS","PAL_REPLACE_REFUSED",
         "PAL_CANCEL_SAVE","PAL_SHORT_REFUSED","PAL_OLD_UNDO","PAL_FUTURE_BMP",
#endif
    };
#elif TEST_KEY_PEN
    static char *lognames[]={"KEY_CURSOR_NO_INK","KEY_K_DRAW","KEY_K_STOPS","KEY_SAVE_UNDO","KEY_INSERT_PATH",
         "KEY_FOCUS_RELEASE","KEY_MOUSE_REGRESSION","KEY_LARGE_PAN"};
#elif TEST_COLOR_ERASE
    static char *lognames[]={"COLOR_RIGHT_INERT","COLOR_MISS_UNDO","COLOR_MATCH_NEIGHBOR","COLOR_SHIFT_LOCK",
         "COLOR_SAVE_UNDO","COLOR_ORDINARY_ERASER","COLOR_SWAPPED_ROLES","COLOR_VISIBLE_ONLY","COLOR_PAGED_UNDO"};
#elif TEST_STYLE
    static char *lognames[]={"STYLE_NORMAL","STYLE_PENDING","STYLE_RESET","STYLE_PIXELS",
        "STYLE_SAVE","STYLE_UNDO","STYLE_ESCAPE"};
#elif TEST_TEXT
    static char *lognames[]={"TEXT_ANCHOR","TEXT_REAL_FONT_PICKER","TEXT_STAGED_BACKSPACE","TEXT_ENTER_ANCHOR",
        "TEXT_COLOR_COMMIT","TEXT_CANCEL_PRIOR","TEXT_SAVE_UNDO","TEXT_RIGHT_EDGE"};
#elif TEST_LASSO
    static char *lognames[]={"LASSO_OPEN_PREVIEW","LASSO_RIGHT_CANCEL","LASSO_CLOSE_MASK","LASSO_COPY",
        "LASSO_ESCAPE_FLOAT","LASSO_OPAQUE_COMMIT","LASSO_SAVE_UNDO","LASSO_SHIFT_COPY","LASSO_CUT_PICK"};
#else
    static char *lognames[]={"BMP","PCX","TGA","PEN","UNDO","LINE","ERASE","EXPORT",
                             "PREVIEW","BOX","BOX_SOLID","OVAL","OVAL_SOLID","CANCEL","PICK","PAGE_VIEW","PAGE_UNDO","PAGE_SAVE","DIALOG_SAVE","PCX_REOPEN","ROLLER",
                             "SELECT","DIB_COPY","DIB_CUT_UNDO","DIB_FLOAT_ESCAPE","DIB_MODES","PICK_MOVE",
                             "FILE_COPY_SIZE","FILE_REFUSAL","FILE_CUT_UNDO","FILE_PASTE_REFUSAL","FILE_PASTE_FLOAT","BITMAP_COPY","BITMAP_PASTE",
                             "PICK_MENU","PICK_FLIP_H","PICK_FLIP_V","PICK_INVERSE_ESC",
                             "PICK_TRANSFORM_SAVE","PICK_CLEAR_OPTION","PICK_SCALE_CLEAR","PICK_SCALE_ASPECT_KEEP",
                             "ZOOM_TARGET","ZOOM_GRID8","ZOOM_MINI","ZOOM_RIGHT_UNDO","ZOOM_NORMAL_SAVE",
                             "PICTURE_CHROME_FREE","PICTURE_PIXELS","PICTURE_UNSAVED","PICTURE_FLOAT",
                             "FIT_WHOLE_CANVAS","FIT_NO_DRAW","FIT_CUT_UNDO","FIT_EXIT_SAVE",
                             "BG_SWATCH","BG_ZOOM","BG_ERASER","BG_TRANSPARENT",
                             "TILT_KEEP","TILT_OUTLINE","TILT_REPEAT_ESC","TILT_CLEAR","TILT_SAVE_UNDO","FILE_NEW_LARGE","FILE_SAVE_SHORTCUT","BRUSH_DIALOG","BRUSH_TIPS",
                             "BRUSH_CLIP","LINE_WIDTH","SHAPE_STROKE_FILL","BRUSH_SAVE",
                             "MSP_RAW","MSP_CANCEL","MSP_INVALID","MSP_RLE","MSP_CONVERT","MSP_NO_OVERWRITE","MSP_BLANK_ROW",
                             "BMP_SAVE1","BMP_SAVE4","BMP_SAVE8","BMP_SAVE24","BMP_REFUSAL","BMP_CANCEL","BMP_SAVE_DEPTH",
                             "AIR_MENU_COLOR","AIR_HELD_DENSITY","AIR_MOVE_CLIP","AIR_RELEASE","AIR_SAVE_UNDO","AIR_ESCAPE",
                             "POLY_PREVIEW","POLY_CANCEL_PRIOR_UNDO","POLY_SHIFT","POLY_DBL_CLOSE","POLY_CONCAVE","POLY_SAVE_UNDO",
                             "CURVE_ENDPOINT","CURVE_FIRST_STAGED","CURVE_CANCEL","CURVE_S_COMMIT","CURVE_ONE_COMMIT","CURVE_SAVE_UNDO",
                             "ROUND_PREVIEW","ROUND_CANCEL_PRIOR","ROUND_SHIFT","ROUND_OUTLINE","ROUND_FILL_BORDER","ROUND_SAVE_UNDO"};
#endif
    int result[sizeof(lognames)/sizeof(lognames[0])];
    U32 seen=0xffffffffUL,penStart=0xffffffffUL,penEnd=0xffffffffUL;
    char buf[120];
    for(i=0;i<sizeof(result)/sizeof(result[0]);i++)result[i]=-1;
#if TEST_BASE
    smoke_path="BBIGOUT.PCX";
    result[18]=pathdialog(w,PATH_SAVE)&&!lstrcmpi(path,smoke_path);
    smoke_path=0;
    for(i=0;i<3;i++){
        ok=load_path(&spare,files[i])==BB_OK&&spare.w==7&&spare.h==5&&
           at(&spare,0,0)==0xffUL&&at(&spare,0,4)==0xff0000UL;
        result[i]=ok;pass=pass&&ok;
        if(ok)adopt();
    }
    resize(w);UpdateWindow(w);
    SendMessage(w,WM_COMMAND,M_BLACK,0);
    testdrag(w,1,1,4,1);
    dc=GetDC(w);
    penStart=at(&drawing,1,1);penEnd=at(&drawing,4,1);
    if(dc)seen=GetPixel(dc,LX+4*scale,LY+scale);
    result[3]=(penStart==0&&penEnd==0&&seen==0);
    if(dc)ReleaseDC(w,dc);
    SendMessage(w,WM_COMMAND,M_UNDO,0);UpdateWindow(w);
    result[4]=load_path(&spare,"BBTEST.TGA")==BB_OK&&bb_same(&spare,&drawing);
    SendMessage(w,WM_COMMAND,M_LINE,0);
    testdrag(w,1,3,4,3);
    result[5]=at(&drawing,1,3)==0&&at(&drawing,4,3)==0;
    SendMessage(w,WM_COMMAND,M_ERASE,0);
    testdrag(w,2,3,2,3);
    result[6]=at(&drawing,2,3)==0xffffffUL&&at(&drawing,4,3)==0;
    result[7]=save_path("BBOUT.BMP")==BB_OK&&load_path(&spare,"BBOUT.BMP")==BB_OK&&
              at(&spare,2,3)==0xffffffUL&&at(&spare,4,3)==0;
    shape_checks(w,result+8);
    result[20]=roller_check(w);
    large_checks(w,result+15);
    smoke_path="BBIGOUT.PCX";
    result[18]=result[18]&&save_path(smoke_path)==BB_OK;
    result[19]=pathdialog(w,PATH_OPEN)&&!lstrcmpi(path,smoke_path)&&load_path(&spare,path)==BB_OK&&
               spare.w==640&&spare.h==480&&at(&spare,631,478)==0&&at(&spare,636,476)==0&&
               at(&spare,630,478)==0xffffffUL;
    smoke_path=0;
    file_command_checks(w,result+64);
    brush_checks(w,result+66);
#endif
#if TEST_FORMAT
    msp_checks(w,result+72);
    depth_checks(w,result+79);
#endif
#if TEST_ART
    air_checks(w,result+86);
    polygon_checks(w,result+92);
#endif
#if TEST_CURVE
    curve_checks(w,result+98);
#endif
#if TEST_ROUND
    rounded_checks(w,result+104);
#endif
#if TEST_LASSO
    lasso_checks(w,result);
#endif
#if TEST_TEXT
    text_checks(w,result);
#endif
#if TEST_STYLE
    style_checks(w,result);
#endif
#if TEST_PAGE
    page_checks(w,result);
#endif
#if TEST_SIZE
    size_checks(w,result);
#endif
#if TEST_COLOR_ERASE
    color_checks(w,result);
#endif
#if TEST_KEY_PEN
    keyboard_checks(w,result);
#endif
#if TEST_RGB
    palette_checks(w,result);
#endif
#if TEST_PAL
    pal_file_checks(w,result+7);
#endif
#if TEST_PATTERN
    pattern_checks(w,result);
#endif
#if TEST_ROLL_PATTERN
    roll_pattern_checks(w,result);
#endif
#if TEST_CLIP_DESKTOP
    desktop_clip_checks(w,result);
#endif
#if TEST_PICK
    select_checks(w,result+21);
    file_edit_checks(w,result+27);
    bitmap_clip_checks(w,result+32);
    transform_checks(w,result+34);
#endif
#if TEST_VIEW
    zoom_checks(w,result+42);
    picture_checks(w,result+47);
    fit_checks(w,result+51);
    background_checks(w,result+55);
#endif
#if TEST_PICK
    tilt_checks(w,result+59);
#endif
    h=_lcreat("BB.LOG",0);
    if(h!=HFILE_ERROR){
        for(i=0;i<sizeof(result)/sizeof(result[0]);i++)if(result[i]>=0){
            pass=pass&&result[i];wsprintf(buf,"%s=%d\r\n",(LPSTR)lognames[i],result[i]);
            _lwrite(h,buf,lstrlen(buf));
        }
        wsprintf(buf,"SCREEN PEN=%08lx MODEL=%08lx/%08lx VISIBLE=%d SCALE=%d\r\n",
                 seen,penStart,penEnd,IsWindowVisible(w),scale);
        _lwrite(h,buf,lstrlen(buf));
#if TEST_SIZE
        wsprintf(buf,"RASTER SIZE2X=%d\r\n",bb_font_double(w,0));
        _lwrite(h,buf,lstrlen(buf));
#endif
        wsprintf(buf,"PASS=%d\r\n",pass);_lwrite(h,buf,lstrlen(buf));_lclose(h);
    }
    dirty=0;
    DestroyWindow(w);
}
#endif
int PASCAL WinMain(HINSTANCE h,HINSTANCE prev,LPSTR cmd,int show)
{
    WNDCLASS cl;
    MSG m;
    HWND w;
#if BB_SMOKE
    HFILE marker;
#endif
    HACCEL accelerators;
    int winW,winH;
    instance=h;
    /* Win3 registers the classes once per loaded module. Each instance
     * still gets its own automatic data, canvas stores and Undo. */
    if(!prev){
        memset(&cl,0,sizeof cl);
        cl.lpfnWndProc=BrushWnd;cl.hInstance=h;cl.style=CS_DBLCLKS;
        cl.hCursor=LoadCursor(0,IDC_ARROW);
        cl.hbrBackground=GetStockObject(LTGRAY_BRUSH);
        cl.lpszClassName=WIN_TITLE;cl.lpszMenuName=MAKEINTRESOURCE(ID_MENU);
        if(!RegisterClass(&cl))return 2;
        cl.lpfnWndProc=PictureWnd;cl.hbrBackground=GetStockObject(WHITE_BRUSH);
        cl.lpszClassName=PICTURE_CLASS;cl.lpszMenuName=0;cl.style=0;
        if(!RegisterClass(&cl))return 2;
    }
    if(!open_stores()){MessageBox(0,"Could not reserve temporary canvas files.",WIN_TITLE,MB_OK);return 5;}
    picture_attributes_read();
    bb_blank(&drawing,newWidth,newHeight);
    if(*cmd&&lstrcmpi(cmd,"/SMOKE")&&load_path(&spare,cmd)==BB_OK){
        adopt();
        if(lstrlen(cmd)<sizeof current)lstrcpy(current,cmd);
    }
    winW=GetSystemMetrics(SM_CXSCREEN);winH=GetSystemMetrics(SM_CYSCREEN);
    if(winW>337)winW=337;if(winH>272)winH=272;
    w=CreateWindow(WIN_TITLE,WIN_TITLE,WS_OVERLAPPEDWINDOW|WS_HSCROLL|WS_VSCROLL,8,4,
                   winW-16,winH-16,0,0,h,0);
    if(!w){close_stores();return 3;}
    CheckMenuItem(GetMenu(w),tool,MF_CHECKED);
    CheckMenuItem(GetMenu(w),M_FIRST+ink,MF_CHECKED);
    CheckMenuItem(GetMenu(w),M_BG_FIRST+backgroundInk,MF_CHECKED);
    CheckMenuItem(GetMenu(w),M_WIDTH_FIRST+lineWidth-1,MF_CHECKED);
    edit_menu(w);title(w);ShowWindow(w,show);refresh(w,0,TRUE);
#if BB_SMOKE
    marker=_lopen("BBMARK.TAG",OF_READ);
    if(marker!=HFILE_ERROR)_lclose(marker);
    if(marker!=HFILE_ERROR||!lstrcmpi(cmd,"/SMOKE")){if(!SetTimer(w,77,256,0)){close_stores();return 4;}}
#endif
    accelerators=LoadAccelerators(h,MAKEINTRESOURCE(ID_ACCEL));
    while(GetMessage(&m,0,0,0)){
        if(picture||!accelerators||!TranslateAccelerator(w,accelerators,&m)){
            TranslateMessage(&m);DispatchMessage(&m);
        }
    }
    bb_fonts_close();close_stores();
    return m.wParam;
}
