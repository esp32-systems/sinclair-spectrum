# The rest

From `/aux/systems/components`, unchanged : `display`, `keyboard`, `hid`, `usb`, `storage`, `sound`, `network`, `roms` and `common`. `upd765` is the disk controller, from `amstrad-cpc` but for `isQuick`, weak sectors and drives 2 and 3, and has a `test` directory. `archive` reads `.zip` files. `source/runtime` is what stands in for the board on the PC, with SDL3.

- `source/spectrum/main.c` has the options and the main loop, `input.c` the special keys, and starting tapes, snapshots and disks, `menu.c` the menu, and `settings.c` what is kept.
- `control` answers `scripts/control.py`, by USB or by TCP.
- A new library part goes in both `source/components/CMakeLists.txt` and `source/runtime/CMakeLists.txt`.
