# How it works

Where each fact is from : **F** is the comp.sys.sinclair FAQ (https://worldofspectrum.org/faq/reference/128kreference.htm and its 48K page), **M** is MAME 0.289, which was run to compare with, **R** is the ROMs, by what they do, **N** is `spectrum-next`'s `hardware.md`, which is from the Next's FPGA source, and **Z** is a Z80 test that passes.

## The models

| | 16K, 48K | 128K, +2 | +2A, +3 | |
| --- | --- | --- | --- | --- |
| Clock | 3.5MHz | 3.5469MHz | 3.5469MHz | F |
| T-states in a line, and lines | 224 x 312 | 228 x 311 | 228 x 311 | F |
| In a frame | 69888 | 70908 | 70908 | F |
| The interrupt lasts | 32 | 36 | 32 | Not checked here |
| The first contended T-state | 14335 | 14361 | 14365 | F, but the last is M. M has the first too |
| The waits from there | 6 5 4 3 2 1 0 0 | The same | 1 0 7 6 5 4 3 2 | F, M. The last is M |
| What is contended | `4000`-`7FFF` | Banks 1, 3, 5, 7 | Banks 4 to 7 | F, M |
| Ports are too | Yes | Yes | No | F |

They are for 128 T-states of each of the 192 lines.

- **MAME differs in two.** Its 128K and +2 begin at 14363, but are otherwise the same : with that number put here, all but one of the tests agreed. The one was a write to `7FFD` as the picture begins. Its +3 holds up the ULA's ports, which the FAQ says a real one doesn't.
- **Contention of ports**, but on a +2A or +3 : if the address is in contended memory, there is a wait before the first T-state. Then an even port waits once, and an odd one like that waits before each of the last three. (F, M)

## The ULA

- It fetches 16 T-states at a time, a byte of pixels then its attribute, twice, then nothing for 4. (F)
- **The floating bus** : an odd port that nothing answers gives what is being fetched, or `FF`. On a +2A or +3 only ports `0FFD`, `1FFD` and so on do, with bit 0 set, and not if the paging is locked. (F, and M for the 48K)
- Port `FE` : bits 0 to 2 the border, 3 MIC, 4 the speaker. Read : bits 0 to 4 the keys, 6 the tape. With no tape, bit 6 is what was last sent to the speaker, and on an issue 2 to MIC as well. (F)

## Paging

| | |
| --- | --- |
| `7FFD` | Bits 0 to 2 the bank at `C000`, 3 the second screen, 4 the ROM, 5 locks it all. Any address with bits 15 and 1 clear, and on a +2A or +3 bit 14 set too |
| `1FFD` | +2A and +3. Bit 0 : all RAM, and bits 1 and 2 say how : `0123`, `4567`, `4563`, `4763`. If not, bit 2 is the ROM's other bit. Bit 3 the disk's motor, 4 the printer's strobe |

- On a 128K or +2, **reading** such a port writes what is on the bus to it. (F)
- A +3 loads the first sector of a disk at `FE00`, with banks 4, 7, 6 and 3, if its bytes add up to 3, and jumps to `FE10`. (R : `modes.dsk` starts)

## Other ports

| | |
| --- | --- |
| `FFFD` `BFFD` | The AY-3-8912 : which register, and its data. It has half the Z80's clock |
| `2FFD` `3FFD` | The +3's uPD765A : its status and its data |
| `0FFD` | The +2A's and +3's printer |
| `1F` | A Kempston joystick : right, left, down, up, fire. Any port with bits 5 to 7 clear |
| `FBDF` `FFDF` `FADF` | A Kempston mouse : across, up, and its buttons |

## The Z80

Its undocumented flags, MEMPTR and Q are as Patrik Rak's `z80full` and `z80memptr` want. When `LDIR` and its like repeat, X and Y are from the high byte of PC, and `INIR` and `OTIR` change H and P as well. (Z)
