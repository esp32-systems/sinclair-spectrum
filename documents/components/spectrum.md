# The machine : `components/spectrum`

| | |
| --- | --- |
| `spectrum_module.h` | All that the rest of the program can use. `spectrum_local.h` is for in here |
| `spectrum_roms.c` | The ROMs, and a table of the models : memory, clock, lines, contention |
| `spectrum_machine.c` | Memory, paging, ports, contention, the Z80, and a frame |
| `spectrum_turbo.c` | The Z80 again, with no contention, for turbo and for loading |
| `spectrum_run.c` | Frames at the right speed, and pausing |
| `spectrum_video.c` | What the ULA fetches and when, and drawing it on the other core |
| `spectrum_sound.c` | The speaker, the tape and the AY |
| `spectrum_keyboard.c` `spectrum_joystick.c` | Keys, typing by itself, joysticks and the mouse |
| `spectrum_tape.c` | Tapes, and recording |
| `spectrum_quick.c` | Passing over a loader's waiting |
| `spectrum_disk.c` | The +3's two drives : their files |
| `spectrum_snapshot.c` `spectrum_file.c` `spectrum_printer.c` | Snapshots, reading files and `.zip`s, and the printer |

## Time

A frame begins with the interrupt. `ZXTime()` is the T-state in it. Nothing is done for each T-state : when the Z80 writes to the screen that is showing, or changes the border or the paging, what the ULA would have fetched up to then is copied first (`VIDScreenTo()`, `VIDBorderTo()`). The sound is the same : a change fills in the samples up to when it happened.

So the picture is right to the T-state, however it is changed, and costs little when it isn't.

## Drawing

`spectrum_video.c` keeps what was fetched for a frame, and gives it to core 1. That draws only the lines that are different, 3 dots wide and high for each. If it is behind, a frame isn't drawn : the machine never waits.

## Tapes

Each kind of file is made into a `.tzx`, whose blocks say how long each half wave is. The level is worked out when port `FE` is read. The tape moves while a program listens : it reads the port again and again, counting. With "Fast", everything runs flat out while it moves, and `spectrum_quick.c` does more. The Z80 stops just after it reads the level. If it is in the 48K ROM's `LD-BYTES`, the leader is skipped and the bytes are put straight in the memory. If it is in any other loop that counts, the loop is followed once, and the time and the count are moved on to the next change. The +3's disk controller is ready as soon as it is asked.

After silence the level is low, and so is the first half wave. The last one ends, though nothing comes after it. Some loaders need both.
