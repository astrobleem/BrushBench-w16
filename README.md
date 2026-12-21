# BrushBench for Windows 3.0

BrushBench is an original 8086 Win16 paint program and a practical compatibility app for ELKS W16. It isn't Microsoft's Paintbrush and doesn't require a copy of Paintbrush to run.

**[Download BRUSH.EXE](downloads/BRUSH.EXE)** · **[Download the 16-color beach painting](demo/BEACH.BMP)**

Open `BRUSH.EXE` in Windows 3.0. Choose **File → Open** and select `BEACH.BMP` to try the sample. To save a drawing, choose a new `.BMP` or `.PCX` filename. This build deliberately refuses to overwrite existing images.

## What's in this build

- Pencil, brushes, airbrush, erasers, patterned fills, polygons, curves, and Scissors
- Canvas zoom, selection transforms, clipboard tools, and undo
- Editable RGB and monochrome palettes, including `.PAL` files
- BMP and PCX import/export; TGA and Windows Paint MSP import
- Native text, plus Page Setup and PostScript file export

This is a recovered preview, not full Paintbrush parity.

## Beach painting

Fresh VGA capture from the editor running on ELKS W16 in QEMU (cropped to the app window). For this screen mode, open [VGABEACH.BMP](demo/VGABEACH.BMP).

![BrushBench displaying the beach on ELKS W16](screenshots/BrushBench-Beach-ELKS-W16.png)

![BrushBench beach painting timelapse on ELKS W16](demo/Beach-in-BrushBench.gif)

The timelapse uses actual VGA frames from a scripted demo run. See the [in-progress screen](screenshots/BrushBench-Beach-in-progress.png) or the [original palette version](demo/Beach-Painting.gif).

## Build

Use Open Watcom 1.9 with its 16-bit Windows headers and libraries. On Linux, run `WATCOM=/path/to/openwatcom ./build.sh` to produce `brush.exe`. If your host cannot execute the Linux 32-bit compiler directly, set `WATCOM_EMULATOR` to a compatible Linux user-mode emulator.

The source tree and executable don't include Windows, Paintbrush, or an ELKS runtime.
