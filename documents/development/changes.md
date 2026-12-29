# Changes

Nothing has been released yet.

## 29th December 2026

The first that works : the 16K, 48K, 128K, +2, +2A and +3, each with its own timing, with tapes, snapshots, disks, sound, joysticks, the mouse and the printer. The ROMs are built in.

- With "Fast", tapes and disks don't wait. The ROM's own blocks go straight into the memory, and any other loader that counts, protected or not, has its waiting passed over, with the time it would have taken kept. "Real" is as it was.
- The last half wave of a tape now ends, and the level after silence is low. About 14 Speedlock tapes, and Dark Star, didn't load without this.
- A disk's weak sector, which should never read the same twice, doesn't, though its file has only one copy of it. The +3 disks with Speedlock needed this : Batman, Robocop, Typhoon, Mercenary and others.
- The tape goes on through a silence if the program is busy, and not looking at the keyboard.
