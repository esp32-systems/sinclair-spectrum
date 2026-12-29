# Installing the Spectrum emulator

The emulator runs on the Olimex ESP32-P4-PC board, or on a Windows or Linux PC. The Spectrum's ROMs are in it, so there is nothing else that you need.

## Installing it on the board

You need the file `spectrum-board.bin`. You copy it to the board over USB with a program called esptool.

1. Go to https://github.com/espressif/esptool/releases and download the file for your computer. Its name includes `windows`, `linux` or `macos`.
2. Unpack it into a folder, and copy `spectrum-board.bin` into the folder that contains the esptool program.
3. Plug a USB cable into your PC and the board's USB-C socket.
4. Open a terminal in that folder. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
5. On Windows, type:

   ```
   esptool.exe write-flash 0 spectrum-board.bin
   ```

   On Linux or a Mac, type:

   ```
   ./esptool write-flash 0 spectrum-board.bin
   ```

When it has finished, the board restarts, and a Spectrum starts.

If you build it yourself, the file is `source/spectrum/build/board/p4/firmware.factory.bin`.

### Adding games

Put the board's SD card in your PC. Create a folder on it called `sinclair-spectrum`, and copy your tapes (`.tap`, `.tzx`, `.csw`, `.wav`), snapshots (`.sna`, `.z80`, `.szx`), +3 disks (`.dsk`), or `.zip` files of them into it. Put the card back in the board and restart it. Press Print Screen, and choose "Start a tape, snapshot or disk".

### If it doesn't work

**esptool can't find the board.** Check that the cable is in the USB-C socket, and that it isn't a cable that only charges. If it still fails, tell esptool which port to use, by putting `--port COM3` (or whichever it is) before `write-flash`. On Windows, Device Manager shows this under "Ports".

**Linux says "Permission denied".** Type the command below, then log out and log in again:

```
sudo usermod -aG dialout $USER
```

**The port is busy.** Close any other program that is using the board, such as a serial terminal.

## Installing it on Windows

There is nothing to install: the emulator runs from its own folder.

1. Unpack the Windows download into a folder, such as `C:\spectrum`. Keep `spectrum.exe` and `SDL3.dll` together.
2. Double-click `spectrum.exe`. A Spectrum starts.
3. Copy your games into the same folder. Press Print Screen to open the menu, choose "Start a tape, snapshot or disk", then choose one.

If a game was made for the 128K, choose that first, with "Model" in the menu, then "Restart".

## Installing it on Linux

1. Unpack the Linux download, and open a terminal in the folder that it makes.
2. Type `./spectrum`, or `./spectrum -load game.tap`.
