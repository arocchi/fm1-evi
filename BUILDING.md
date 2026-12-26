# Building

## The browser version and the tests

You need Python 3.9 or newer with Pillow and numpy, a C compiler, and clang with `wasm-ld` (or Emscripten). Node and
Chrome add the browser tests.

```
pip install -r requirements.txt numpy
tests/run_tests.sh               # everything that can run here; screenshots and audio in build/scenarios/
web/emu/build.sh                 # build/emu/EVI.html
web/site/build.sh                # build/site/: the project's page, with the browser version as play.html
host/build_host.sh               # the simulator alone: build/host/windsynth_host SCRIPT OUTDIR
```

## The firmware package

On Linux x86-64, with [pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm), an open clang and linker for the FM-1's CPU.
`tools/get_open_toolchain.sh` downloads it, the three JieLi SDK files the package needs and the update loader, and checks
each one's SHA-256:

```
. tools/get_open_toolchain.sh ~/fm1-toolchain        # sets PI32V2_LLVM, PI32V2_LOADER and AC79_SDK
python3 tools/build.py                               # build/windsynth.fwsc, a development build
python3 tools/build.py --release 0.9.0               # build/evi-fm1-0.9.0.fwsc
```

`PI32V2_LOADER` takes the update loader, the code that rewrites the flash, byte for byte from FM-1 Windsynth's 0.1.2
release instead of compiling it. Its source is this repository's, unchanged. Keep it so unless `firmware/loader`,
`firmware/hal`, `usb.c` or `ota.c` changes.

`python3 tools/check_fwsc.py build/windsynth.fwsc --app build/windsynth.bin --ref "$PI32V2_LOADER"` takes the package apart, checks every
CRC, and shows that all but the app matches that release. `tests/fm1emu_check.sh` plays the package in
[fm1-emu](https://github.com/joakimeriksson/fm1-emu).

The build with JieLi's own toolchain (`build.sh`, `tools/get_toolchain.sh`), as FM-1 Windsynth uses, is still in the tree but
is not tested for this project.

## Install

From the command line (with the `requirements.txt` packages):

```
python3 tools/fm1_install.py build/windsynth.fwsc
python3 tools/fm1_install.py --info          # identity of the connected FM-1
```

Installing firmware is at your own risk. Hold OCT− and OCT+ for 5 seconds for Felucca's update
mode. If the FM-1 no longer starts but reaches the chip's update mode (4C4A:8057 on USB),
`tools/fm1_rescue.sh` puts stock firmware (V15 or V16) back from a Mac or Linux; otherwise recovery needs
[FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter).

## Before installing

How the FM-1 is protected, from the outermost layer in:

1. **The chip's own update mode can't be overwritten.** The first 16 KiB of flash hold JieLi's boot
   code and its update mode ("UBOOT", USB 4C4A:8057). Felucca's update loader never writes there,
   and neither does `tools/fm1_rescue.py`.
2. **A firmware that crashes while starting falls back.** After two failed starts the FM-1 comes
   up in safe mode (no sound, USB on, the installer works). After four it enters the chip's update
   mode. This code is FoMni's, unchanged.
3. **The package is checked.** `tools/check_fwsc.py` takes a `.fwsc` apart and verifies every CRC.
   Given a reference with `--ref`, it shows that everything but the app is byte-identical to that
   package: the boot head, the update loader, the region table and the EQ table. The installer
   checks the package's identity again on the device before writing.

The check, against FoMni's own package built with the same toolchain:

```
git clone --depth 1 https://github.com/charlesvestal/fm1-fomni build/fomni-ref
(cd build/fomni-ref && ./build.sh)
python3 tools/check_fwsc.py build/windsynth.fwsc --app build/windsynth.bin --ref build/fomni-ref/build/omni.fwsc
```

`tests/run_tests.sh` runs it too, whenever `build/fomni-ref` is there.

Before the first install, get the way back ready:

- Download M-VAVE's stock firmware and keep both versions: V16 from m-vave.com/download ("PC
  Firmware") and V15, which M-VAVE no longer offers, from
  [the Internet Archive](https://web.archive.org/web/20261009203224id_/https://yms-file-store.oss-cn-hongkong.aliyuncs.com/software/firmware/FM-1.fwsc).
  `tools/fm1_rescue.py` accepts only those exact files (it checks their SHA-256) and writes the one
  whose bootloader the FM-1 already has, and it is what you'd need if the FM-1 ever ends up in a
  crash loop; `tools/fm1_rescue.sh` fetches both by itself. Newer FM-1s (UC25HQ80 flash, ID B36014)
  usually came with V16. The install page's stock restore writes V15 only, so it is for units
  that came with V15.
- `python3 tools/fm1_install.py --info` reads the identity of the connected FM-1 without writing
  anything: run it first to see that the installer finds the device.

## Publishing a release

Set `VERSION` to the new X.Y.Z, add its `## X.Y.Z` section to `CHANGELOG.md`, and push to `main`. The workflow builds and tests
it, tags the commit, and publishes the GitHub Release and the web page with that firmware in its installer. In the
repository's settings, Pages must have "GitHub Actions" as its source.
