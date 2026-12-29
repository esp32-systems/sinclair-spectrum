# The plan

The Sinclair and Amstrad ZX Spectrums, for the Olimex ESP32-P4-PC, Linux and Windows, from `spectrum-next`, by `/aux/systems/common/reference.md`. The owner's words : "create sinclair-spectrum based on spectrum-next sources. Various machines up to Spectrum +3".

**Started on 28th December 2026.** A box is ticked the moment that part is done.

## Decisions

- The ROMs are built in, as Amstrad allow it. The owner said so on 29th December. A file on the card replaces one.
- A Spectrum+ isn't a model of its own : it is a 48K in another case.
- The Z80 is `spectrum-next`'s, made again without the Next's instructions, and with each memory access at its own T-state.
- The licence is MIT, as `spectrum-next`'s is.
- The model is changed for a tape, snapshot or disk only if this one can't use it.

## The parts

- [x] The framework, from `microbee`.
- [x] The Z80, tested by itself. **Done when** ZEXALL passes.
- [x] Six models, each starting BASIC. **Done when** `PRINT 6*7` is 42 on each.
- [x] Contention, the floating bus, the border and the picture. **Done when** they are as MAME's, or it is known why not.
- [x] Tapes : `.tap`, `.tzx`, `.csw`, `.wav`, and saving.
- [x] Snapshots : `.sna`, `.z80`, `.szx`. And `.zip`.
- [x] The +3's disks. **Done when** its own BASIC formats, saves, copies and loads, and one starts by itself.
- [x] Sound, joysticks, the mouse, the printer.
- [x] The menu, settings, turbo, the debugger, `control.py`.
- [x] Real programs. **Done when** some are played, and looked at.
- [x] Windows.
- [x] Tapes and disks that don't wait, for the board's sake. **Done when** they load as they do at the real speed.
- [x] It compiles for the board.
- [x] The documents.
- [x] On the board, at full speed.
- [ ] GitHub. The owner asked for it on 29th December 2026.

## Taken out of `spectrum-next`

Layer 2, the tilemap, sprites, copper, blitter, DMA, the Next's registers, the Z80N's instructions (they do nothing now), its speeds, its SD card and system, the second and third sound chips, the DACs, the divMMC, `.nex` files, and the Pentagon.

## Put off till later

| | |
| --- | --- |
| Interface 1, Multiface, ULAplus, Timex | Not wanted now : ideas in `../todo.md` |
| Snow | It isn't cheap : every fetch of an instruction would have to look for it |
| If ROMs may be in a board that is sold | For the owner : `sources.md` |
