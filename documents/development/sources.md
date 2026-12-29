# Sources

**No code was copied from any source in the first table** : they were read for facts, or run to compare with.

| Source | What was taken from it |
| --- | --- |
| The comp.sys.sinclair FAQ | Timing, ports, contention |
| MAME 0.289 | It was run with the same ROMs, and compared |
| Fuse 1.6.0 (GPL v2) | The ROMs, below. Its Z80 tests were run here, but aren't in the repository |
| `z80test` 1.2a, by Patrik Rak (MIT) : https://github.com/raxoft/z80test | Run here |
| ZEXDOC and ZEXALL, by Frank Cringle (GPL) | Run here |

## The ROMs

`roms/*.rom` belong to Amstrad. Cliff Lawson of Amstrad gave permission for emulators in "Amstrad ROM permissions", in comp.sys.sinclair and comp.sys.amstrad.8bit, on 31st August 1999 :

> Amstrad are happy for emulator writers to include images of our copyrighted code as long as the (c)opyright messages are not altered and we appreciate it if the program/manual includes a note to the effect that "Amstrad have kindly given their permission for the redistribution of their copyrighted material but retain that copyright".

He also said that nobody should charge for the ROMs. It can be read at :

- https://raw.githubusercontent.com/maziac/DeZog/main/documentation/amstrad-rom-permissions.txt
- https://tracker.debian.org/media/packages/s/spectrum-roms/copyright-20081224-5 , which is Debian's
- The message is `37cbc4f5.0@nnrp1.news.uk.psi.net`. Fuse gives http://groups.google.com/group/comp.sys.amstrad.8bit/msg/c092cc4d4943131e

**A thing to be careful of** : Fuse's `README.copyright` adds that the ROMs may not be sold or embedded in hardware, and Debian's file has Andrew Owen saying that they are for emulators, not hardware. Cliff Lawson's own message doesn't say so. Here they are in an emulator that people put on a board themselves, for nothing. Selling a board with it already on would need asking about.

Which files they are, and their sums, are in `../roms.md`.

## Code from the owner's other projects

| | From | |
| --- | --- | --- |
| `common` `display` `usb` `hid` `keyboard` `sound` `storage` `roms` `network`, `control.py` | `/aux/systems/components`, by way of `microbee` | As it is, but `roms` can list more that are missing |
| `runtime`, `environment`, `testdisplay`, the menu, settings, `control` and `spectrum_run.c` | `microbee` | The names, commands and items are the Spectrum's |
| `z80` | `spectrum-next`, with `microbee`'s debugger | Made again : `../components/z80.md` |
| `upd765`, and `z80/test` | `amstrad-cpc` | `upd765` can now go without waiting (`isQuick`), has weak sectors, and has drives 2 and 3 the same as 0 and 1. `amstrad-cpc` could use all three. That project is GPL v3, but this is the owner's own code |
| `archive` | `nes` | As it is |
| `spectrum_tape.c` `spectrum_sound.c` and `spectrum_snapshot.c` | `spectrum-next` | Without the Next's parts, and with `.csw`, `.wav`, `.szx` and recording |

## Code by others

| | |
| --- | --- |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | The font, from the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is MIT** (`LICENSE`), with the parts by others in `NOTICE`.

## Games that it was tried with

The owner's own collection was used as well, for `../validation.md`. None of it is in the repository. The others are free from their authors' own pages, and aren't in the repository :

| | |
| --- | --- |
| GLAZX, by EugenyN, MIT | https://github.com/EugenyN/GLAZX |
| Misifu Remeow, by JSM Soft, Apache 2.0 | https://github.com/jsmolina/speccy-misifu |
| Znake, by Chris Wyatt, Apache 2.0 | https://github.com/chriswyatt/znake |
| Desolate, by nzeemin, MIT | https://github.com/nzeemin/spectrum-desolate |
| Falling Blocks, by Peter McQuillan | https://github.com/soiaf/FallingBlocks |
| The Lighthouse of Doom, by Steve Kemp, GPL v2 | https://github.com/skx/lighthouse-of-doom |
