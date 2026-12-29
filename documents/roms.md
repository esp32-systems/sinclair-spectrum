# The ROMs

**They are in the emulator, so there is nothing to find.** They are in `roms` in the repository, and are built into the program.

They belong to Amstrad, who allow it : "Amstrad have kindly given their permission for the redistribution of their copyrighted material but retain that copyright". They are as they were made, copyright messages and all. `NOTICE` and `development/sources.md` have more. This is so for these only : no other ROM is here, such as the Interface 1's or a Multiface's, nor any game.

| File | Size | | SHA-256 |
| --- | --- | --- | --- |
| `48.rom` | 16K | The 16K and 48K | `d55daa439b673b0e3f5897f99ac37ecb45f974d1862b4dadb85dec34af99cb42` |
| `128-0.rom` | 16K | The 128K : the menu and editor | `3ba308f23b9471d13d9ba30c23030059a9ce5d4b317b85b86274b132651d1425` |
| `128-1.rom` | 16K | 48 BASIC | `8d93c3342321e9d1e51d60afcd7d15f6a7afd978c231b43435a7c0757c60b9a3` |
| `plus2-0.rom` | 16K | The +2 : the menu and editor | `51dc881d1d3e8242972390224e7cfd8650987d9a620e086aca9dfdf6988fcbf1` |
| `plus2-1.rom` | 16K | 48 BASIC | `ae6d95f1e6d16c3d1c947b77e6087952f3204b7930c6cadae3769289a1f5a1b9` |
| `plus3-0.rom` | 16K | The +2A and +3, version 4.0 : the menu and editor | `841d54545c743a7202fb9b068534ed906a08cc657a19955ae20a8de5af8ab185` |
| `plus3-1.rom` | 16K | 48 BASIC, and more | `6d6ccab28f255b01c8cd89ceab9e7b60247f4610471118092f290f6c7768b7e3` |
| `plus3-2.rom` | 16K | +3DOS | `c5590212a269117657ce611acbac582e41e9db87dc78db480da2615e413b2da6` |
| `plus3-3.rom` | 16K | 48 BASIC | `8ec5cb9fd7ec24a041800314bb5a2c99be02f7e50745194eb649ed6d9085bd1f` |

They came from Fuse 1.6.0's source, `fuse-1.6.0/roms`, at https://downloads.sourceforge.net/project/fuse-emulator/fuse/1.6.0/fuse-1.6.0.tar.gz, where they are `48.rom`, `128-0.rom`, `plus2-0.rom`, `plus3-0.rom` and so on. They were compared, on 29th December 2026, with the sums that MAME has for its `spectrum`, `spec128`, `specpls2` and `specpls3`, and are the same. (MAME has the +3's as two files of 32K.)

## Using another

A file of the same name in `/systems/roms/sinclair-spectrum` on the SD card is used instead of the one that is built in. On a PC that is `roms/sinclair-spectrum`, in the directory that the program is in, or `build/roms/sinclair-spectrum` if you built it yourself. It has to be 16K. So another language's ROM, or a later version of the +3's, can be tried.
