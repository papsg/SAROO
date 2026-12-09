#
# Sega Saturn USB flash cart ROM
# by Anders Montonen, 2012
# Creative Commons Attribution-ShareAlike 3.0 Unported (CC BY-SA 3.0)
#

CC	=	sh-elf-gcc
AS	=	sh-elf-as
OBJDUMP = sh-elf-objdump
OBJCOPY = sh-elf-objcopy
#LDFLAGS	=	-nostartfiles -nostdlib -T ldscript
LDFLAGS	=	-nostartfiles -T ldscript
FLAGS	=	-Wall -m2 -Os -fomit-frame-pointer -std=c99

LIBS	=	-lgcc

EXE	=	ssfirm.elf

OBJ	=	obj/crt0.o  \
		obj/main.o  \
		obj/launch_choice.o  \
		obj/sysid.o \
		obj/conio.o \
		obj/sci_shell.o  \
		obj/ubr_debug.o  \
		obj/cdblock.o  \
		obj/game_load.o  \
		obj/sector_overlay.o  \
		obj/game_patch.o  \
		obj/game_save.o  \
		obj/language.o  \
		obj/crc32.o  \
		obj/string.o \
		obj/printk.o \
		obj/tiny_xm.o \
		obj/version.o

# Keep the previous menu available for a controlled paired-build comparison.
# Standard firmware includes the owned save-generation recovery path.
SAROO_SAVE_GENERATION ?= 1
ifeq ($(SAROO_SAVE_GENERATION),1)
FLAGS += -DSAROO_SAVE_GENERATION -DSAROO_MENU_SAVE_LAUNCH
OBJ += obj/save_journal.o
endif

# Native internal geometry is staged until an explicit archive conversion is
# available. The standard image still reads the existing expanded save format.
SAROO_NATIVE_INTERNAL_BACKUP ?= 1
ifeq ($(SAROO_NATIVE_INTERNAL_BACKUP),1)
FLAGS += -DSAROO_NATIVE_INTERNAL_BACKUP
endif

define ECHO_CMD
	$(if $(V), , @echo "    "$(1)" " $(2))
	$(if $(V), $(3), @$(3))
endef

all	: obj BUILD_VER $(EXE)

# The isolated Rust builder checks the authored assets before staging this
# directory and passes SAROO_MENU_ASSETS_VERIFIED=1 into its offline container.
SAROO_MENU_ASSETS_VERIFIED ?= 0
.PHONY: check-menu-assets
check-menu-assets:
ifeq ($(SAROO_MENU_ASSETS_VERIFIED),1)
	@:
else
	$(MAKE) -C ../tests check-menu-build-assets
endif

obj:
	$(call ECHO_CMD, "MKDIR  ", obj,      mkdir obj)

BUILD_VER:
	$(call ECHO_CMD, "TOUCH  ", version.c, touch version.c)

$(EXE)	: $(OBJ) | check-menu-assets
	$(call ECHO_CMD, "LD     ", $@,       $(CC) $(LDFLAGS) $(OBJ) $(LIBS) -o $(EXE))
	$(call ECHO_CMD, "OBJDUMP", dump.txt, $(OBJDUMP) -xd $(EXE) > dump.txt)
	$(call ECHO_CMD, "OBJCOPY", tmp.bin,  $(OBJCOPY) -O binary $(EXE) tmp.bin)
	$(call ECHO_CMD, "CAT    ", ssfirm.bin, cat tmp.bin font_cjk.bin >ssfirm.bin)
	$(call ECHO_CMD, "RM     ", tmp.bin,  rm -f tmp.bin)

$(OBJ): main.h smpc.h vdp2.h font_latin.h
obj/conio.o: vdp2_display.h
obj/main.o obj/launch_choice.o: launch_choice.h

# This custom formatter has different capacity/return semantics from libc.
obj/printk.o: FLAGS += -fno-builtin


obj/%.o :	%.c
	$(call ECHO_CMD, "CC     ", $@, $(CC) -c $< -o $@ $(FLAGS))

obj/%.o :	%.S
	$(call ECHO_CMD, "AS     ", $@, $(AS) $< -o $@)

clean	:
		rm -f obj/*.o
		rm -f $(EXE) ssfirm.bin dump.txt


#
# end of makefile
#
