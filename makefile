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
OBJ_DIR := obj

# PS2 SDK stuff
KERNEL_NOPATCH = 0
NEWLIB_NANO = 0

# Source files (CAH9, nepeBogu)
SDK_CLIENT_OBJS := $(patsubst %.cpp,%.o,$(wildcard cl_dll/*.cpp)) Gbx/KeyStateManager.o
SDK_CLIENT_OBJS += engine/Cl_main.o engine/gl_rmain.o engine/gl_rlight.o
SDK_GAME_OBJS := $(patsubst %.cpp,%.o,$(wildcard dlls/*.cpp)) Gbx/MethodPointerTable.o engine/Host.o
SDK_ENGINE_OBJS := engine/Host_cmd.o engine/sys_ps2.o engine/Sys_dll.o engine/cdll_int.o engine/cdll_exp.o
SDK_ENGINE_OBJS += engine/Common.o engine/info.o engine/Cvar.o engine/Cmd.o engine/Zone.o engine/crc.o engine/buildnum.o engine/HlCdFileIO.o engine/HlFileIO.o engine/LocalClients.o
SDK_ENGINE_OBJS += engine/Console.o engine/keys.o engine/net_ws.o engine/net_chan.o engine/protocol.o engine/mathlib.o
SDK_ENGINE_OBJS += engine/Sv_main.o engine/Sv_user.o engine/pmove.o engine/pmovetst.o engine/Sv_log.o engine/sv_upld.o
SDK_ENGINE_OBJS += engine/world.o engine/cmodel.o engine/Sv_phys.o engine/Sv_move.o engine/Pr_cmds.o engine/Pr_edict.o
SDK_ENGINE_OBJS += engine/Cl_parse.o engine/cl_ents.o engine/cl_pred.o engine/Cl_input.o engine/Cl_cam.o engine/Cl_tent.o engine/chase.o engine/View.o engine/wad.o
SDK_ENGINE_OBJS += engine/cl_draw.o engine/tmessage.o engine/ui.o engine/gl_draw.o engine/gl_screen.o engine/gl_vidps2.o engine/DecalsWad.o engine/decals.o
SDK_ENGINE_OBJS += engine/Gl_model.o engine/qgl.o engine/R_studio.o engine/Gl_rsurf.o engine/gl_rmisc.o engine/gl_warp.o
SDK_ENGINE_OBJS += engine/r_part.o engine/r_trans.o engine/r_triangle.o engine/gl_refrag.o
SDK_ENGINE_OBJS += engine/snd_dma_gbx.o engine/snd_mix_gbx.o engine/Snd_mem.o engine/snd_win_gbx.o
SDK_ENGINE_OBJS += Gbx/Kernel.o Gbx/Pad.o Gbx/CDRead.o
SDK_LIBS := libhl_client.a libhl_game.a

GBX_OBJS := Gbx/CDRead.o Gbx/GlobalPak.o Gbx/HLPak.o Gbx/Jade/Buffer.o
GBX_OBJS += Gbx/Kernel.o Gbx/KeyStateManager.o Gbx/MemFileSystem.o Gbx/MemoryCard.o
GBX_OBJS += Gbx/MethodPointerTable.o Gbx/Pad.o Gbx/SPUMemory.o Gbx/StreamZip.o Gbx/Zutil.o
GBX_OBJS += Gbx/GameSave.o Gbx/SystemSaveInitialize.o Gbx/HL1Compress.o Gbx/HL1Decompress.o
GBX_OBJS += Gbx/HL1Read.o Gbx/ExtraPrecache.o Gbx/Texture.o Gbx/GsVideo.o
GBX_OBJS += Gbx/PauseMenu.o Gbx/FrontendSound.o Gbx/USBKeyboard.o Gbx/USBMouse.o
GBX_OBJS += Gbx/CDSound.o Gbx/Jade/Character.o Gbx/Jade/String.o Gbx/Logger.o
LAUNCHER_OBJS := Launcher/HalfLife.o Launcher/DiscFailure.o Launcher/GUI.o Launcher/GUIScreen.o
LAUNCHER_OBJS += Launcher/GUIParser.o Launcher/GUICommand.o Launcher/GUIVariableManager.o
LAUNCHER_OBJS += Launcher/GUIActionTable.o Launcher/GUIActionUserDefined.o Launcher/GUIActionBuiltins.o
LAUNCHER_OBJS += Launcher/GUIActionAddOnDisc.o Launcher/GUIActionBindHelper.o Launcher/GUIActionDevice.o
LAUNCHER_OBJS += Launcher/GUIActionDisplay.o Launcher/GUIActionDisplayMode.o Launcher/GUIActionFrontend.o
LAUNCHER_OBJS += Launcher/GUIActionSave.o Launcher/GUIActionSetGame.o Launcher/GUIActionSound.o
LAUNCHER_OBJS += Launcher/GUIActionVariables.o
LAUNCHER_OBJS += Launcher/GUIElementInput.o Launcher/GUIElementDependency.o Launcher/GUIElementCaption.o

SDK_CLIENT_OBJS := $(addprefix $(OBJ_DIR)/,$(SDK_CLIENT_OBJS))
SDK_GAME_OBJS := $(addprefix $(OBJ_DIR)/,$(SDK_GAME_OBJS))
SDK_ENGINE_OBJS := $(addprefix $(OBJ_DIR)/,$(SDK_ENGINE_OBJS))
PLATFORM_OBJS := $(addprefix $(OBJ_DIR)/,$(GBX_OBJS) $(LAUNCHER_OBJS))
SDK_OBJS := $(SDK_CLIENT_OBJS) $(SDK_GAME_OBJS)
EE_OBJS := $(filter-out $(SDK_OBJS),$(sort $(SDK_ENGINE_OBJS) $(PLATFORM_OBJS)))

# Compiler, linker flags, libraries
EE_CFLAGS   := -I$(PS2SDK)/ports/include -Iengine/ -IGbx/ -ILauncher/ $(EE_CFLAGS)
EE_CXXFLAGS := -I$(PS2SDK)/ports/include -Iengine/ -IGbx/ -ILauncher/ $(EE_CXXFLAGS)
EE_CFLAGS   += -fsingle-precision-constant
EE_CXXFLAGS += -fsingle-precision-constant
EE_CFLAGS   += -fno-toplevel-reorder
EE_CXXFLAGS += -fno-toplevel-reorder
EE_LDFLAGS  += -L$(PS2SDK)/ports/lib

# Use PS2GL
HLGBX_PS2GL ?= 0
ifeq ($(HLGBX_PS2GL),1)
  EE_CFLAGS += -DHLGBX_PS2GL=1
  EE_CXXFLAGS += -DHLGBX_PS2GL=1
  HLGBX_GL_LIBS := -lps2gl -lps2stuff
else
  EE_CFLAGS := -IGbx/include $(EE_CFLAGS)
  EE_CXXFLAGS := -IGbx/include $(EE_CXXFLAGS)
  HLGBX_GL_LIBS :=
  EE_OBJS += $(addprefix $(OBJ_DIR)/Gbx/Jade/,Memory.o MiscMemory.o SystemMemory.o)
  EE_OBJS += $(addprefix $(OBJ_DIR)/Gbx/,OpenGL.o vu1/draw.o vu1/world.o vu1/batch.o vu1/fog.o vu1/culled.o)
endif

EE_LIBS      = -Wl,--whole-archive libhl_game.a -Wl,--no-whole-archive -Wl,--start-group $(SDK_LIBS) $(HLGBX_GL_LIBS) -lpad -lcdvd -lmc -lgraph -ldma -lstdc++ -lm -lz -Wl,--end-group

HLGBX_PS2SDK_OSS ?= 1
ifeq ($(HLGBX_PS2SDK_OSS),1)
  EE_CFLAGS += -DHLGBX_PS2SDK_OSS=1
  EE_CXXFLAGS += -DHLGBX_PS2SDK_OSS=1
  # Round float constants to nearest
  EE_FLOAT_PLUGIN := $(wildcard $(shell mips64r5900el-ps2-elf-gcc -print-file-name=plugin)/ee_float.so)
  ifneq ($(EE_FLOAT_PLUGIN),)
    EE_CFLAGS += -fplugin=$(EE_FLOAT_PLUGIN)
    EE_CXXFLAGS += -fplugin=$(EE_FLOAT_PLUGIN)
  else
    $(error Run setup script to build ee_float.so)
  endif
endif

HLGBX_DEBUG ?= 1
ifeq ($(HLGBX_DEBUG),1)
  EE_CFLAGS += -DHLGBX_DEBUG=1
  EE_CXXFLAGS += -DHLGBX_DEBUG=1
endif

HLGBX_FIXES ?= 1
ifeq ($(HLGBX_FIXES),1)
  EE_CFLAGS += -DHLGBX_FIXES=1
  EE_CXXFLAGS += -DHLGBX_FIXES=1
endif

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
EE_DEP_OBJS := $(SDK_OBJS) $(EE_OBJS)

.PHONY: all sdk platform clean
all: $(EE_BIN)

sdk: $(SDK_LIBS) $(SDK_ENGINE_OBJS)

platform: $(PLATFORM_OBJS)

$(EE_BIN): $(SDK_LIBS)

$(OBJ_DIR)/%.o: %.c
	$(DIR_GUARD)
	$(EE_C_COMPILE) -std=gnu89 -MMD -MP -c $< -o $@

$(OBJ_DIR)/%.o: %.cpp
	$(DIR_GUARD)
	$(EE_CXX_COMPILE) -MMD -MP -c $< -o $@

$(OBJ_DIR)/%.o: %.vsm
	$(DIR_GUARD)
	dvp-as $< -o $@

libhl_client.a: $(SDK_CLIENT_OBJS)
	rm -f $@
	$(EE_AR) rcs $@ $^

libhl_game.a: $(SDK_GAME_OBJS)
	rm -f $@
	$(EE_AR) rcs $@ $^

# CLEAN UP
clean:
	rm -f $(EE_BIN) $(EE_DEP_OBJS) $(EE_DEP_OBJS:.o=.d) $(SDK_LIBS)

# Include makefiles
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal

-include $(EE_DEP_OBJS:.o=.d)
