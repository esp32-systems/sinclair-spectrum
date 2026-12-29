# What it doesn't do

## What it hasn't got

- The Interface 1 and microdrives, the Multiface, the ZX Printer, ULAplus, and the Timex and Russian machines. `todo.md` has some as ideas.
- The 128K's keypad, and the serial (RS232 and MIDI) port on the later ones.
- Saving a snapshot.
- In a `.szx` : what it says of things that aren't here, such as an Interface 1, is left out.
- Snow : what a real ULA draws when the I register points at its memory.
- In a `.tzx` : a choice block isn't followed, and goes on with what is next. In `$18`, data that is packed with zlib isn't read. (In a `.csw` file it is.)

## What differs

- **The +3's floating bus is only read at a port like `0FFD`**, while the ULA is fetching, and when the paging isn't locked. At other times it is `FF`.
- **The +2A's and +3's printer** : the ROM is told that there is one, and that it is ready. A program in RAM isn't, so that what it looks for in the floating bus is right.
- **Reading a port like `7FFD` on a 128K or +2 writes to it**, as it did on the real ones. What is written is what was on the bus.
- When exactly the border changes was only known to 4 T-states. MAME changes it one T-state differently, so in it one change in four is a character away.
- MAME's 128K begins to draw 2 T-states later than this one, which uses the time that is documented, 14361. MAME's +3 holds up ports as well, and this one, as documented, doesn't.
- **A tape is 1.3% quick on a 128K, +2, +2A and +3.** Its lengths are in the 48K's T-states, and aren't made longer for the quicker clock. It was tried the right way : of 233 tapes none was better for it, and Ace of Aces then fails about one time in three, as its waves are only just short enough.
- The disk drives make no noise.
- **On the board at 60Hz, one refresh in six shows the frame before again**, as a Spectrum makes 50 frames a second. So scrolling isn't quite smooth. "Display" in the menu makes it 50Hz, if the monitor can show that. 50Hz hasn't been tried yet with this emulator.
- `BEEP` is 1.3% higher on a 128K, +2, +2A and +3 than on a 48K. That is so of the real ones : the clock is quicker, and the ROM wasn't changed.
- 24 of the border's lines are shown above and below, and 48 dots on each side.
