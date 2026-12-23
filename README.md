# BrushBench for Windows 3.0

BrushBench is an original 8086 Win16 paint program and a practical compatibility app for ELKS W16. It isn't Microsoft's Paintbrush and doesn't require a copy of Paintbrush to run.

**[Download BRUSH.EXE](downloads/BRUSH.EXE)** · **[Download the 16-color beach painting](demo/BEACH.BMP)**

Open `BRUSH.EXE` in Windows 3.0. Choose **File → Open** and select `BEACH.BMP` to try the sample. To save a drawing, choose a new `.BMP` or `.PCX` filename. This build deliberately refuses to overwrite existing images.

## Run on ELKS W16

The source and executable above can also run on the separate
[ELKS W16 runtime](https://github.com/astrobleem/elks-w16). The compact EPT
package bundles the original BrushBench executable with `w16`; there is no
separate app package. The proposed package installs `/bin/brush` and
`/lib/w16/brush.exe` alongside the W16 runtime. Once the W16 recipe is available
in the official EPT nightly:

```sh
ept install -n w16
w16
```

Choose **B) BrushBench** in the W16 menu, or run `brush` directly.
`brush --help` describes the launcher. This is proposed packaging, not yet
an official hosted download. Run from a writable working
directory for the app's temporary canvas files.

**Native real-mode CGA in QEMU (emulated 486):** the unmodified 82,646-byte application
opened normally, drew a pen stroke, restored the exact previous canvas
with Undo, saved and reopened an 8-bit BMP in a separate test, refused to overwrite
existing files and exited cleanly. This required sufficient conventional
memory: the tested emulated system worked with an 8 KiB conventional disk
buffer cache, or a 64 KiB XMS-backed cache. The
ordinary launcher ran out of memory with the stock 64 KiB or 16 KiB
conventional cache. This is not a recommendation to change a physical
machine's boot settings without testing it. The [W16 setup instructions](https://github.com/astrobleem/elks-w16#free-enough-conventional-memory-for-brushbench) show how to change the disk cache, if needed, and check memory.

![BrushBench after a keyboard pen stroke in native ELKS CGA](screenshots/brush-cga.png)

The existing VGA example below is a separate experimental display build.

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
