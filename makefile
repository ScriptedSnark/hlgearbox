# _____     ___ ____     ___ ____
#  ____|   |    ____|   |        | |____|
# |     ___|   |____ ___|    ____| |    \    PS2DEV Open Source Project.
#-----------------------------------------------------------------------
# Copyright 2001-2022, ps2dev - http://www.ps2dev.org
# Licenced under Academic Free License version 2.0
# Review ps2sdk README & LICENSE files for further details.
#
#                   0000000000000000000000
#               000000000000000000000000000000
#            0000000000000000    0000000000000000
#         00000000000                    00000000000
#       0000000000     000000000            0000000000
#      00000000        0000000000              00000000
#     00000000         0000000000               00000000
#    0000000               0000000                0000000
#   0000000                 0000000                0000000
#  0000000                0000000000                0000000
#  000000                000000000000                000000
#  000000               00000000000000               000000
#  000000             00000000  0000000              000000
#  000000            00000000    0000000             000000
#  0000000         00000000      00000000 00        0000000
#   0000000       00000000       000000000000      0000000
#    0000000     00000000          00000000000    0000000
#     00000000                                  00000000
#      000000000                             000000000
#        0000000000                       0000000000
#           0000000000000000    0000000000000000
#               000000000000000000000000000000
#                   0000000000000000000000
#
# Half-Life PS2 port reverse-engineering project
# SLUS_200.66

# Target
EE_BIN = SLUS_200.66

# PS2 SDK stuff
KERNEL_NOPATCH = 0
NEWLIB_NANO = 0

# Source files (CAH9, nepeBogu)
EE_OBJS = Launcher/HalfLife.o

# Compiler, linker flags, libraries
EE_CFLAGS   := -I$(PS2SDK)/ports/include -Iengine/ -IGbx/ -ILauncher/ $(EE_CFLAGS)
EE_CXXFLAGS := -I$(PS2SDK)/ports/include -Iengine/ -IGbx/ -ILauncher/ $(EE_CXXFLAGS)
EE_LDFLAGS  += -L$(PS2SDK)/ports/lib
EE_LIBS      = -lps2gl -lps2stuff -lpad -ldma -lstdc++ -lm

ifeq ($(KERNEL_NOPATCH), 1)
   EE_CFLAGS += -DKERNEL_NOPATCH
endif

ifeq ($(DEBUG), 1)
  EE_CFLAGS += -DDEBUG -O0 -g
  EE_CXXFLAGS += -DDEBUG -O0 -g
else 
  EE_CFLAGS += -Os
  EE_CXXFLAGS += -Os
  EE_LDFLAGS += -s
endif

# BUILD
all: $(EE_BIN)

# CLEAN UP
clean:
	rm -rf $(EE_OBJS) $(EE_BIN)

# Include makefiles
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal