# What it was checked with

On 29th December 2026, on the PC but for what is under "The board". Pictures were looked at.

## The board

All six models ran at 50 frames a second. Athena, Parabola, Arkanoid, Astroclone and Misifu Remeow got to their menus. Robocop 2's disk loaded in 7 seconds, and the tape of Turrican II in 13. The Addams Family and Dark Star were still loading after a minute or so, and weren't waited for.

Phantis, from the tape that used to reset, loaded with "Fast" on the 48K. "Phantis seems fine" : the owner's own check, on 29th December 2026.

## The models

| | |
| --- | --- |
| All six | `PRINT 6*7`, typed : from the menu to BASIC on those that have one |
| 48K | `BEEP 2,9` is 440Hz. All 40 keys, and each kind of joystick |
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

- `.tap`, `.csw` (both versions, and packed), `.wav` (8 bit, and 16 bit stereo), and `.tzx` blocks `$10` to `$15`, `$18`, `$19`, silence, loops, jumps, calls and texts, all made here : on the 48K, 128K and +3, and at the real speed on the 48K. So did a loader of a tape's own, at two speeds, and tapes that end with their last bit.
- After a block, the next interrupt comes at the same place with "Fast" as with "Real", to about 25 T-states, on the 48K, 128K and +3.
- 10 seconds of silence are 500 frames on the 48K, and 494 on the later ones, as `limits.md` says. The level is the right way up.
- `SAVE` on the 48K, 128K and +3, then loaded on a 48K.
- `.sna`, `.z80` versions 1 to 3, `.szx`, and two in a `.zip`, all made here : every register, the banks, the ports and the sound chip.

## Commercial games

161 files were run by `games.py`, and their pictures looked at. **They were only loaded, not played.** The files aren't in the repository.

| | |
| --- | --- |
| 48 tapes labelled Speedlock, versions 1 to 7 | 45 get to a title, a menu, or a message such as "stop the tape". Platoon [6] and World Series Baseball [4] reset, and Enduro Racer [7] stops with a red border : all three do the same in MAME. The 48K Leviathans go black after "Loading landscape", as in MAME |
| 48 other tapes, 9 of them Bleepload | 46 get to a title, a menu, or ask for the other side of the tape. All 9 of the Bleeploads do. L.E.D. Storm (Go!) resets, and W.E.C. Le Mans [ZetaLoad] stays at its picture : both do in MAME, and another file of each works. As well as those 48, La Abadia del Crimen (128k)(es)[a] doesn't, and does in MAME. It hangs on how long the silence before its first long block is, as its loader starts part of the way through the leader : with 6 or 7ms more it goes on, and with 1 to 5 it doesn't. Its other two 128K files load |
| 30 disks, on the +3 | 23 start. 6 don't, and the +3 asks for a tape : they are second sides, and disks for making tapes from. One of those is International 5-a-Side's Side A, which asks for a file that is only on Side B. Side B starts |
| 35 snapshots and `.tap` files | All show a title, a menu or the game |

With the ROM's blocks loaded by its own loader, 48 Speedlock tapes were run "Fast" and "Real" : the memory was the same to the byte at two moments, but for one on the 128K. That one was put right, and looked at again at six moments. The way the level starts was changed after that, and this wasn't done again.

Phantis (Dinamic, Side A) is reset if an interrupt comes while its loader clears the attributes. That hangs on when in a frame the tape was started. With 0 to 18ms more silence put in, 2 at a time, 3 of the 10 reset on each of the 48K, 128K and +3, and the others loaded. As it is, it loads on the 48K, and resets on the 128K, +2 and +3, with "Fast" and "Real" alike. The Summit files of it load both ways on the 48K.

## Games

| | |
| --- | --- |
| GLAZX | Played on the 48K, on the 128K with a Kempston and on the +2A with a Sinclair joystick |
| Misifu Remeow | Played on the 128K with a Kempston, with its music. It is for the 128K : on a 48K it stays at its title picture |
| Falling Blocks | Played on the 48K, +2 and +3 |
| Desolate | From its `.zip`, on the 48K : its menu, the story, and into the first room |
| Znake | Played on the 16K with a Kempston |
| The Lighthouse of Doom | On the +2 : it answers what is typed |

## The rest

- The menu : choosing a tape, changing the model and the circuit board, and the settings file.
- The debugger : the code, registers, single steps, and stopping.
- Windows, with Wine : `PRINT 6*7` on the +3, and GLAZX's menu on the 128K, whose picture was the same to the last dot.
- The mouse hasn't been tried with a program. Nor has a second joystick, nor any USB gamepad.
- The audio works : the owner's own check, on 29th December 2026.
