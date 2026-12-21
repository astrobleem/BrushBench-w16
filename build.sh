#!/bin/sh
set -eu
: "${WATCOM:?point WATCOM at the extracted Open Watcom 1.9 toolchain}"
export WATCOM
export PATH="$WATCOM/binl:$PATH"
export INCLUDE="$WATCOM/h:$WATCOM/h/win"
export EDPATH="$WATCOM/eddat"
run() {
    command="$1"; shift
    if [ -n "${WATCOM_EMULATOR:-}" ]; then
        "$WATCOM_EMULATOR" "$WATCOM/binl/$command" "$@"
    else
        "$command" "$@"
    fi
}
case "${BRUSH_SMOKE:-0}" in
    0|1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16|17|18|19) ;;
    *) echo "BRUSH_SMOKE must be 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18 or 19" >&2; exit 2 ;;
esac
for c in brush codec shapes canvas bucket selection clipboard spray polygon curve textedit page imageunits monochrome; do
    run wcc -q -0 -mm -bt=windows -zW -os -we "-dBB_SMOKE=${BRUSH_SMOKE:-0}" -fo="$c.obj" "$c.c"
done
run wlink system windows libpath "$WATCOM/lib286:$WATCOM/lib286/win" option "packcode=${BRUSH_PACKCODE:-22000},quiet,stack=2048,heapsize=1024,map=brush.map" \
  name brush.exe file textedit.obj,page.obj,brush.obj,codec.obj,shapes.obj,canvas.obj,bucket.obj,selection.obj,clipboard.obj,spray.obj,polygon.obj,curve.obj,imageunits.obj,monochrome.obj export BrushWnd.1,PathDlg.2,PictureWnd.3,BrushDlg.4,BBFontProc.5,FontDlg.6,ColorDlg.7,PageDlg.8,AttributesDlg.9
[ -s brush.exe ]
run wrc -q -30 -bt=windows brush.rc brush.exe
if [ "${BRUSH_BUILD_PEER:-0}" = 1 ]; then
    run wcc -q -0 -mm -bt=windows -zW -os -we -fo=clip-peer.obj clip-peer.c
    run wlink system windows libpath "$WATCOM/lib286:$WATCOM/lib286/win" \
        option packcode=24576,quiet,stack=2048,heapsize=1024 name bbpeer.exe file clip-peer.obj
fi
