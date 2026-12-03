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
SDK_CLIENT_OBJS := $(patsubst %.cpp,%.o,$(wildcard cl_dll/*.cpp)) Gbx/KeyStateManager.o
SDK_CLIENT_OBJS += engine/Cl_main.o engine/gl_rmain.o engine/gl_rlight.o
SDK_GAME_OBJS := $(patsubst %.cpp,%.o,$(wildcard dlls/*.cpp)) Gbx/MethodPointerTable.o engine/Host.o
SDK_OBJS := $(SDK_CLIENT_OBJS) $(SDK_GAME_OBJS)
SDK_C_OBJS := engine/Host.o engine/Cl_main.o engine/gl_rmain.o engine/gl_rlight.o
SDK_LIBS := libhl_client.a libhl_game.a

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
.PHONY: all sdk clean
all: $(EE_BIN)

sdk: $(SDK_LIBS)

$(filter-out $(SDK_C_OBJS),$(SDK_OBJS)): EE_CXXFLAGS += -MMD -MP
$(SDK_C_OBJS): EE_CFLAGS += -std=gnu89 -MMD -MP

libhl_client.a: $(SDK_CLIENT_OBJS)
	rm -f $@
	$(EE_AR) rcs $@ $^

libhl_game.a: $(SDK_GAME_OBJS)
	rm -f $@
	$(EE_AR) rcs $@ $^

# CLEAN UP
clean:
	rm -f $(EE_OBJS) $(EE_BIN) $(SDK_OBJS) $(SDK_OBJS:.o=.d) $(SDK_LIBS)

# Include makefiles
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal

-include $(SDK_OBJS:.o=.d)
