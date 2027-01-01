# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Builds play, which gets into games by itself.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

ROOT = $(abspath ../../..)
C = $(ROOT)/source/components
PARTS = $(wildcard $(C)/spectrum/src/*.c) $(C)/../shared/parts/z80-spectrum/src/z80.c $(C)/../shared/parts/upd765/src/upd765.c $(C)/../shared/systems/archive/src/inflate.c $(ROOT)/source/spectrum/input.c

$(ROOT)/build/play: play.c $(PARTS) $(wildcard $(C)/*/include/*.h) $(wildcard $(C)/spectrum/src/*.h)
	mkdir -p $(ROOT)/build
	$(CC) -O2 -Wall -Werror -DRUNTIME -DROM_DIRECTORY='"$(ROOT)/roms"' $(addprefix -I,$(wildcard $(C)/*/include)) $(addprefix -I,$(wildcard $(C)/../shared/systems/*/include)) -I$(C)/../shared/parts/z80-spectrum/include -I$(C)/../shared/parts/upd765/include -I$(C)/include -I$(C)/spectrum/src -I$(ROOT)/source/spectrum -I$(ROOT)/source/shared/runtime/include -o $@ play.c $(PARTS) -lpthread -lm
