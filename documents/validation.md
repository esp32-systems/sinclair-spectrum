# What it was checked with

All on the PC, on 29th December 2026. **Nothing has been tried on the board yet.** Pictures were looked at.

## The models

| | |
| --- | --- |
| All six | `PRINT 6*7`, typed : from the menu to BASIC on those that have one |
| 48K | `BEEP 2,9` is 440Hz. All 40 keys, and the Kempston joystick |
| 128K, +2, +2A, +3 | `BEEP 2,9` is 446Hz : their clock is quicker, and the ROM is the same. `PLAY` an A is 440Hz on the 128K and +3, in mono and stereo |
| +3 | `LPRINT`. Its BASIC formats a disk, saves a program and a screen, copies to B: and to M:, and loads again, with standard and extended `.dsk` files, and with "Real" and "Fast". A disk that was made here starts by itself, and finds the right banks in all four RAM modes |

## The Z80

| | |
| --- | --- |
| ZEXALL, ZEXDOC | All 67 of each |
| `z80full`, `z80ccf`, `z80memptr`, `z80docflags`, by Patrik Rak, loaded as tapes on the 48K | "All tests passed" |

## Timing

A test of our own was run here and in MAME 0.289, for the 48K, 128K, +2 and +3 : 24 instructions, or more with the later ones' banks, each begun at 24 different T-states.

| | |
| --- | --- |
| 48K | All the same, and so is the floating bus |
| 128K, +2 | MAME's begins 2 T-states later than the FAQ says, so all are different. With MAME's number put here for a moment, all were the same but the last of the 24 when a bank had just been chosen |
| +3 | All the same but for ports, which MAME holds up and the FAQ says it shouldn't, and the floating bus, which MAME hasn't got |

A picture with stripes in the border, and with attributes changed on every line, is the same as MAME's on the 48K, 128K and +2, but for a character here and there in the border. On the +3 more is different, as it writes to the border's port.

## Tapes and snapshots

- `.tap`, `.csw` (both versions, and packed), `.wav` (8 bit, and 16 bit stereo), and `.tzx` blocks `$10` to `$15`, `$18`, `$19`, silence, loops, jumps, calls and texts, all made here : on the 48K, 128K and +3, and at the real speed on the 48K. So did a loader of a tape's own, at two speeds.
- `SAVE` on the 48K, 128K and +3, then loaded on a 48K.
- `.sna`, `.z80` versions 1 to 3, `.szx`, and two in a `.zip`, all made here : every register, the banks, the ports and the sound chip.
- **No tape with real protection, no commercial game, and no disk by others has been tried.** There were none here.

## Games

| | |
| --- | --- |
| GLAZX | Played on the 48K, on the 128K with a Kempston and on the +2A with a Sinclair joystick |
| Misifu Remeow | Its menu, music and first screen on the 128K, and played with the keys. It is for the 128K : on a 48K it stays at its title picture |
| Falling Blocks | Played on the 48K and +3 |
| Desolate | From its `.zip`, on the 48K : its menu, the story, and into the first room |
| Znake | Played on the 16K with a Kempston |
| The Lighthouse of Doom | On the +2 : it answers what is typed |

## The rest

- The menu : choosing a tape, changing the model and the circuit board, and the settings file.
- The debugger : the code, registers, single steps, and stopping.
- Windows, with Wine : `PRINT 6*7` on the +3, and GLAZX's menu on the 128K, whose picture was the same to the last dot.
- The mouse hasn't been tried with a program. Joystick 2 and the Cursor kind haven't either.
