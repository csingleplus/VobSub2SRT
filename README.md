# VobSub2SRT

VobSub2SRT is a command line tool that converts DVD bitmap subtitles into SubRip `.srt` text using OCR, and optionally dumps them to PNG or PGM files.
It reads VobSub `.idx`/`.sub` pairs, subtitle streams in media files, and DVDs directly (discs, ISO images, or `VIDEO_TS` folders) with title selection and IFO palette support.
Subtitle decoding uses the [FFmpeg](https://ffmpeg.org/) libraries, and text recognition uses [Tesseract](https://github.com/tesseract-ocr/tesseract) OCR.

VobSub2SRT is released under the GPL3+ license.

The quality of the OCR depends on the text in the subtitles and the type of Tesseract data you have.
You can correct mistakes in the `.srt` files with a text editor or a subtitle editor, or by using the `--blacklist` flag.
See below, or check Tesseract's GitHub above to download more accurate Tesseract data than your distro may provide in its packaging.

## Recent Updates


### December 2026
- Automatic luma-aware palette classification of text vs background. Titles that previously returned garbage without an IFO file should now decode correctly, and `--ifo` is no longer required for them.
- Short names added to most flags/arguments (e.g. -b, -d, -f, etc). Check `vobsub2srt --help`, or with `-h`.
- Bash completions fixed and updated.
- Adjustable probesize for DVDs that may have subtitles that start late, using the `--probesize <MB>` or `-p`.
- Attempts to filter musical notes into dashes with a regex. Can be toggled using `--no-regex`.
- `--dpi` argument removed, as it seems as though it has no noticeable effect.
- `--env` flag removed. Use `--verbose --version` instead, reporting Tesseract version, data directory and FFmpeg info.
- ISO-639-2/B language code metadata now properly supported.
- Support for converting subtitles directly from DVDs using the `dvdvideo` demuxer via the `--dvd` flag.
  You may need to choose the correct title with `--title <N>`, as title 1 isn't necessarily the main feature.
- Raw SRT output to allow piping to stdout via the `--raw-output` flag. Status messages go to stderr.


### November
- Simplified extension handling by not handling it at all. See the "Usage" section of this file.
- Fixed behavior when invoking without an extension for `.idx/.sub` files.
- Beginning to separate code out of main entrypoint.

### October
- Preprocessing added with `libavfilter` making use of the pad, super2xsai and unsharp filters, improving accuracy.
- All MPlayer dependencies (vobsub.c, spudec.c, mp_msg.c and headers) have been replaced with FFmpeg components
- Now uses `avformat_open_input()`, `avcodec_decode_subtitle2()`, and `AVSubtitle` handling
- Implemented pre-processing with Super2xSaI and unsharp (rc4).
- Improved Tesseract integration
- New `--env` flag to show Tesseract's data path if TESSDATA_PREFIX is set.
- Use the `--output`, or `-o` flag to set your own filename. NOTE: I forgot to run git add on rc3 and broke options. This is now fixed in rc4.
- `--ifo` flag fixed (rc4).
- Segfault when using `--lang` and an undefined langcode in an .idx fixed (rc4).


## Building

You need FFmpeg libraries, libPNG, Tesseract (minimum version 4), CMake and GCC/G++ to build `vobsub2srt`.

With a Debian-based distribution, you can install the dependencies with:

```bash
sudo apt-get install libpng-dev libtesseract-dev build-essential cmake pkg-config libavfilter-dev libavformat-dev libavcodec-dev libavutil-dev
```

You also need to install the Tesseract data for the languages you want to use:

```bash
apt search tesseract-ocr	// Find the language(s) you need
```
Then, for example:

```bash
sudo apt-get install tesseract-ocr-eng
```

Note: Tests with Debian, Ubuntu, and Fedora all ship tessdata_fast, which is optimized for speed instead of accuracy, so you may wish to download [tessdata_best](https://github.com/tesseract-ocr/tessdata_best) and either point `--tesseract-data` to its directory or set the TESSDATA_PREFIX variable for the most accurate results. Info [here (Tesseract docs)](https://tesseract-ocr.github.io/tessdoc/Data-Files.html).

Arch Linux ships standard tessdata, which is `tessdata_best` with the legacy engine added.


Then build with either:

```bash
./configure
make
sudo make install
```

Or:

```bash
cmake -B build
cmake --build build
sudo cmake --install build
```

Tesseract 4.0 or newer is required. For systems that only have Tesseract 3, the legacy branch (`git checkout legacy`) still builds, but it is unmaintained apart from fixes needed to keep it compiling. Bug reports and feature requests are only accepted for the main branch, except in the case legacy stops building and/or producing output.


### Building from NixOS (Tested with 26.05)
**NOTE: Version 2.0.0 currently not tested.**

```bash
nix-env -iA nixos.git nixos.gcc nixos.cmake nixos.tesseract nixos.libtiff nixos.libpng nixos.zlib nixos.ffmpeg
```

Then:

```bash
git clone https://github.com/csingleplus/VobSub2SRT && cd VobSub2SRT
cmake -B build
cmake --build build
sudo cmake --install build
```

This should install the program `vobsub2srt` to `/usr/local/bin`. Run configure with `-DCMAKE_INSTALL_PREFIX=<path>` for elsewhere. You can uninstall vobsub2srt with `sudo make uninstall`.


## Usage

VobSub2SRT converts DVD bitmap subtitles in either VobSub (`.idx` / `.sub`) format, or directly from VOB, MP4, MKV, etc files and DVDs into subtitles in `.srt` format. VobSub subtitles consist of two files called `filename.idx` and `filename.sub`. To convert subtitles simply call:

```bash
vobsub2srt <filename.extension> <options>
```

with `filename` being the file name of the subtitle files (specify the `.idx` file if converting `.idx/.sub` files), or point to the media container your subtitles are in (e.g. a VOB, MP4, MKV, path to a DVD). VobSub2SRT writes the subtitles to a file called `filename.langcode.srt`, or if using the `--output` argument, a specified filename. You can see the subtitles as they are decoded with `--show`.

Note that when using `--raw-output` all decoding is done before output, so be patient!

If text still looks garbled or quasi-coherent, try passing the title's IFO file with `--ifo` to supply its subtitle palette. For light gray or light-colored subtitles where image dumps look like thick blobs instead of fine lines, force manual luma-threshold binarization with `--y-threshold <1-255>` (start around 128 and increase), which overrides the automatic classification when it misbehaves on a particular title. If that still doesn't work, and you are using an .idx/sub pair, check the .idx for a properly formatted VobSub header. For example, it should look similar to this:

```bash
$ head -n20 title.idx
# VobSub index file, v7 (do not modify this line!)
size: 720x480
org: 0, 0
scale: 100%, 100%
alpha: 100%
smooth: OFF
fadein/out: 50, 50
align: OFF at LEFT TOP
time offset: 0
forced subs: OFF
palette: 000000, cbcbcb, 000000, 000000, 000000, cbcbcb, 000000, 000000, 000000, cbcbcb, 000000, 000000, 000000, cbcbcb, 000000, 000000
custom colors: OFF, tridx: 0000, colors: 000000, 000000, 000000, 000000
langidx: 0

id: en, index: 0
```

If it looks like below, there is no palette data to work with, so it is guessed by the decoder and likely will not OCR correctly:

```bash
# VobSub index file, v7 (do not modify this line!)
langidx: 0

id: en, index: 0
timestamp: 00:01:58:318, filepos: 000000000
timestamp: 00:02:21:108, filepos: 000000800
```

If a subtitle file contains more than one language you can use the `--lang` parameter to set the correct language (Use `--langlist` to find the languages in the file). For some languages you might need to set the Tesseract language yourself (e.g., chi_tra/chi_sim for traditional or simplified Chinese characters). Subtitles without a language code in their metadata default to the `eng` language code, otherwise it is automatically detected. You can use `--tesseract-lang` to override this. Multilingual subtitles may be decoded by combining langcodes as such: `--tesseract-lang eng+fra`.

When converting directly from a DVD, note that some discs contain multiple titles (the main feature could be hidden, or title 1 is the menu, etc) and the subtitles you want may live on a non-default title. To discover which title carries subtitles if none are found, run `vobsub2srt --dvd /dev/sr0 --title <N> --langlist`, incrementing `N` from 1 until a list is printed, then run again with that title number. Also note the first title with subtitles may not be the main feature as well. Next commit should include a title scan, but in the meantime, if you have HandBrake installed, you can check the titles with that.

If you want to dump the subtitles as images (e.g. to check for correct OCR) you can use the `--dump-png` or `--dump-pgm` flag. This writes sequentially-named images such as `<subname>-0001.eng.png` into the input file's directory, with the number incrementing by subtitle count.

Use `--help` or read the manpage to get more information about the options of vobsub2srt.


## Bug Reports

Please submit bug reports or feature requests to the [issue tracker on GitHub](https://github.com/csingleplus/VobSub2SRT/issues).

If you have problems with a specific subtitle file then please check if it works in a media player (I recommend VLC for DVDs, or mpv for other media containers) first.


For bug reports please run `vobsub2srt` with the `--verbose` option (you may want to use --show as well to see the subtitle text) and copy and paste the `[DEBUG]` lines where the error occurs to the report, and describe the issue surrounding it. Please include the version used with the problem as well.
