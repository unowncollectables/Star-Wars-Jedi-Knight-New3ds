#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif
TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

# M4: the real OpenJK SP engine (code/client + qcommon + server + ui +
# game/genericparser2 + mp3code, per-file symlinks into the upstream
# tree, with common.cpp and cl_main.cpp as patched vendored copies)
# + shared/sys's portable sys_event/con_log + shared qcommon C files
# + safe/ + bundled minizip + rd-vanilla/rd-common (M2 vendored,
# patched) on the clean-room GL layer + platform3ds/ (the 11 seams).
OJ		:=	$(HOME)/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK
GLDIR		:=	$(TOPDIR)/../gl-layer
TARGET		:=	jka3ds_m4boot5
BUILD		:=	build
SOURCES		:=	source platform3ds code/client code/qcommon code/server code/ui code/game code/mp3code sharedsys sharedq safeq minizip rd-vanilla rd-common
INCLUDES	:=	$(TOPDIR)/platform3ds/include $(GLDIR)/include $(TOPDIR)/rd-vanilla $(TOPDIR) $(TOPDIR)/code $(TOPDIR)/code/game $(TOPDIR)/code/cgame $(TOPDIR)/code/icarus $(TOPDIR)/code/Ratl $(TOPDIR)/code/Ravl $(TOPDIR)/code/Rufl $(TOPDIR)/generated $(OJ)/shared $(OJ)/shared/sys $(OJ)/code $(OJ)/code/qcommon $(OJ)/shared/qcommon $(OJ)/code/rd-common $(OJ)/lib/gsl-lite/include $(OJ)/lib/minizip/include $(OJ)/lib/minizip/include/minizip $(OJ)/lib
APP_TITLE	:= Jedi Knight 3DS M4BOOT5
APP_DESCRIPTION	:= M4-5: demote-rebuild conviction build - retire-list fix, DEMOTECHK destination readbacks, DEMOTE-OFF A/B arm, new JK icon
APP_AUTHOR	:= Ghost (for Nate)

ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
# -fpermissive: pre-existing MSVC-isms in upstream (see m2/Makefile).
# M4-2: JKA_GL_FLIP_UPLOAD_ROWS=1 is defined ONLY by this M4 build
# (build-m4-2.sh passes the same define to the gl-layer make, which
# is where the macro is consumed). Harness builds never define it,
# so the layer's default (0) keeps them bit-unaffected.
M4DEFS	:=	-D__3DS__ -DFINAL_BUILD -DRENDERER -D_JK2EXE -DJKA_GL_FLIP_UPLOAD_ROWS=1 -include $(TOPDIR)/source/m4_prefix.h
CFLAGS	:=	-g -Wall -O2 -mword-relocations -ffunction-sections -fno-short-enums $(ARCH) $(INCLUDE) $(M4DEFS)
# Engine TUs build WITH exceptions (stock Com_Error throws int through
# Com_Init/Com_Frame). Renderer TUs (rd-vanilla/rd-common) and the
# error bridge's renderer side build -fno-exceptions -fno-rtti via
# the target-specific overrides in the build section below — that
# flag boundary is exactly what the error bridge exists for (R1).
CXXFLAGS	:= $(CFLAGS) -std=gnu++11 -fpermissive -Wno-write-strings -Wno-invalid-offsetof
ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS	:=	-ljkagl -lcitro3d -lctru -lpng -ljpeg -lz -lm
LIBDIRS	:=	$(GLDIR) $(CTRULIB) $(PORTLIBS)

ifneq ($(BUILD),$(notdir $(CURDIR)))
export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(TOPDIR)
export VPATH	:=	$(foreach dir,$(SOURCES),$(TOPDIR)/$(dir))
export DEPSDIR	:=	$(CURDIR)/$(BUILD)
CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(TOPDIR)/$(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(TOPDIR)/$(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(TOPDIR)/$(dir)/*.s)))
BINFILES	:=
ifeq ($(strip $(CPPFILES)),)
export LD	:=	$(CC)
else
export LD	:=	$(CXX)
endif
export OFILES	:=	$(addsuffix .o,$(BINFILES)) $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I$(dir)) \
			$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
			-I$(CURDIR)/$(BUILD)
export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib) -L$(GLDIR)/build
.PHONY: $(BUILD) clean
all: $(BUILD)
$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).3dsx $(OUTPUT).smdh $(TARGET).elf
else
DEPENDS	:=	$(OFILES:.o=.d)
# Renderer-side objects: no exceptions, no RTTI (the R1 boundary).
REN_CPPFILES	:=	$(notdir $(wildcard $(TOPDIR)/rd-vanilla/*.cpp)) $(notdir $(wildcard $(TOPDIR)/rd-common/*.cpp))
REN_OFILES	:=	$(REN_CPPFILES:.cpp=.o) error_bridge.o
$(REN_OFILES): CXXFLAGS += -fno-exceptions -fno-rtti
# R7 monolith renames (renderer side only): in the DLL world these were
# the renderer's private copies — tr_subs' Com_Error/Com_Printf/
# Com_DPrintf funnel to ri.Error/ri.Printf (the bridge depends on the
# funnel staying renderer-local), and tr_init's com_buildScript/
# se_language/sv_mapname/sv_mapChecksum/window were private globals.
# Renaming them for renderer TUs ONLY preserves DLL semantics exactly;
# engine TUs keep the real qcommon/server symbols.
RENAMES	:=	-DCom_Error=R_Com_Error -DCom_Printf=R_Com_Printf -DCom_DPrintf=R_Com_DPrintf -Dcom_buildScript=r_com_buildScript -Dse_language=r_se_language -Dsv_mapname=r_sv_mapname -Dsv_mapChecksum=r_sv_mapChecksum -Dwindow=jk_window
$(REN_OFILES): CXXFLAGS += $(RENAMES)
$(REN_OFILES): CFLAGS += $(RENAMES)
# M5 rung 1 — jagame objects (m5-plan.md §6.2 B5/D10): the SP game
# module set (code/game + code/cgame + code/icarus + code/Ratl +
# code/Ravl + code/Rufl) builds with upstream's SPGameDefines
# (SharedDefines + SP_GAME) applied to THESE OBJECTS ONLY — engine
# TUs never see SP_GAME. Exceptions stay ON for this set (game code
# shares Com_Error-throws semantics through its import table), so
# this block must not join the -fno-exceptions renderer set above.
# GAME_RENAMES resolves monolith symbol collisions the same way
# RENAMES did for the renderer: renames apply to jagame TUs only,
# engine symbols are never renamed; every entry names the collision
# it resolves (the full list is a deliverable in m5-1-impl.md).
GAME_CPPFILES	:=	$(notdir $(wildcard $(TOPDIR)/code/game/*.cpp)) $(notdir $(wildcard $(TOPDIR)/code/cgame/*.cpp)) $(notdir $(wildcard $(TOPDIR)/code/icarus/*.cpp)) $(notdir $(wildcard $(TOPDIR)/code/Ratl/*.cpp)) $(notdir $(wildcard $(TOPDIR)/code/Ravl/*.cpp)) $(notdir $(wildcard $(TOPDIR)/code/Rufl/*.cpp))
GAME_OFILES	:=	$(GAME_CPPFILES:.cpp=.o)
GAME_RENAMES	:=
$(GAME_OFILES): CXXFLAGS += -DSP_GAME $(GAME_RENAMES)
# M5 rung 1 Gate 1B variant knob: build-m5-1b.sh passes
# M5BOOTDEF=-DM5_BADMAP_PROBE so only client_boot.o rebuilds with
# the bad-map baked command line (failure-path probe; gate-only
# artifact, never shipped). Empty for every normal build.
client_boot.o: CXXFLAGS += $(M5BOOTDEF)
ioapi.o unzip.o: CFLAGS += -DUSE_FILE32API
all: $(OUTPUT).3dsx
$(OUTPUT).3dsx: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES) $(GLDIR)/build/libjkagl.a
	$(LD) $(LDFLAGS) $(LIBPATHS) $(OFILES) $(LIBS) -o $@
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@
-include $(DEPENDS)
endif
