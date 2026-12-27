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
TARGET		:=	jka3ds_m5b1
BUILD		:=	build
SOURCES		:=	source platform3ds code/client code/qcommon code/server code/ui code/game code/cgame code/icarus code/Ratl code/Ravl code/Rufl code/mp3code sharedsys sharedq safeq minizip rd-vanilla rd-common
INCLUDES	:=	$(TOPDIR)/platform3ds/include $(GLDIR)/include $(TOPDIR)/rd-vanilla $(TOPDIR) $(TOPDIR)/code $(TOPDIR)/code/game $(TOPDIR)/code/cgame $(TOPDIR)/code/icarus $(TOPDIR)/code/Ratl $(TOPDIR)/code/Ravl $(TOPDIR)/code/Rufl $(TOPDIR)/generated $(OJ)/shared $(OJ)/shared/sys $(OJ)/code $(OJ)/code/qcommon $(OJ)/shared/qcommon $(OJ)/code/rd-common $(OJ)/lib/gsl-lite/include $(OJ)/lib/minizip/include $(OJ)/lib/minizip/include/minizip $(OJ)/lib
APP_TITLE	:= Jedi Knight 3DS M5B1
APP_DESCRIPTION	:= M5 rung 1: jagame (game+cgame+icarus) statically linked; baked +map academy5 drives the real client load path
APP_AUTHOR	:= Ghost (for Nate)

ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
# -fpermissive: pre-existing MSVC-isms in upstream (see m2/Makefile).
# M4-2: JKA_GL_FLIP_UPLOAD_ROWS=1 is defined ONLY by this M4 build
# (build-m4-2.sh passes the same define to the gl-layer make, which
# is where the macro is consumed). Harness builds never define it,
# so the layer's default (0) keeps them bit-unaffected.
M4DEFS	:=	-D__3DS__ -DNDEBUG -DFINAL_BUILD -DRENDERER -D_JK2EXE -DJKA_GL_FLIP_UPLOAD_ROWS=1 -include $(TOPDIR)/source/m4_prefix.h
# M5B49: -DNDEBUG. The engine's 724 assert() checks were live in every
# build so far; a failed one calls abort(), which returns the console to
# HOME with no crash screen and no log line (the m5b48 yavin1b shape).
# Retail and OpenJK release builds compile them out; so does this one.
# M5B45: -fsigned-char. OpenJK is written and tested on x86, where plain
# char is signed; on ARM it is unsigned, so code like
# "char mBoltNum = -1; ... if (mBoltNum == -1)" silently never matches.
# M5B44 crashed (data abort) right after the yavin1 intro for exactly that
# reason in CFxScheduler::AddScheduledEffects.
CFLAGS	:=	-g -Wall -O2 -fno-math-errno -mword-relocations -ffunction-sections -fno-short-enums -fsigned-char $(ARCH) $(INCLUDE) $(M4DEFS)
# Engine TUs build WITH exceptions (stock Com_Error throws int through
# Com_Init/Com_Frame). Renderer TUs (rd-vanilla/rd-common) and the
# error bridge's renderer side build -fno-exceptions -fno-rtti via
# the target-specific overrides in the build section below — that
# flag boundary is exactly what the error bridge exists for (R1).
CXXFLAGS	:= $(CFLAGS) -std=gnu++11 -fpermissive -Wno-write-strings -Wno-invalid-offsetof
ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map) -Wl,--wrap=jpeg_get_small,--wrap=jpeg_free_small,--wrap=jpeg_get_large,--wrap=jpeg_free_large
LIBS	:=	-ljkagl -lcitro3d -lctru -lpng -ljpeg -lz -lm
LIBDIRS	:=	$(GLDIR) $(CTRULIB) $(PORTLIBS)

ifneq ($(BUILD),$(notdir $(CURDIR)))
export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(TOPDIR)
export VPATH	:=	$(foreach dir,$(SOURCES),$(TOPDIR)/$(dir))
export DEPSDIR	:=	$(CURDIR)/$(BUILD)
CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(TOPDIR)/$(dir)/*.c)))
# g_vehicleLoad.cpp filtered out: not in upstream's
# SPGameGameFiles (see the GAME block below for the full note).
CPPFILES	:=	$(filter-out g_vehicleLoad.cpp,$(foreach dir,$(SOURCES),$(notdir $(wildcard $(TOPDIR)/$(dir)/*.cpp))))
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
# M5 rung 1 follow-up — JPEG enum-ABI fix (m5-1-impl.md follow-up
# evidence): tr_image_jpg.o is the ONLY TU in the tree that includes
# <jpeglib.h> and reads/writes jpeg_decompress_struct /
# jpeg_compress_struct fields directly. The prebuilt portlibs
# libjpeg.a was compiled with the toolchain's default (short) enum
# ABI; this tree builds -fno-short-enums (the M4-3 flag-day, which
# the savegame ABI requires). In the -fno-short-enums layout,
# out_color_space sits at offset 44 — exactly scale_num's offset in
# the library's layout — so LoadJPG's `cinfo.out_color_space =
# JCS_RGB` write lands on the library's scale_num and sets it to 2,
# and jpeg_start_decompress then decodes every JPEG at 2x in both
# dimensions: a 1024x1024 image requests a 16 MiB
# TAG_TEMP_WORKSPACE, and the repeated 4x-oversized decode
# workspaces fragment the 96 MiB libc heap (mallinfo at failure:
# 36.0 MB free in 8,852 blocks, no contiguous 16 MiB) until
# Z_Malloc fails in the ingame.menu precache with only 18.6 MB of
# zone live. Compiling this one TU with the library's own enum ABI
# restores the layout agreement. No enum crosses this TU's
# boundary: LoadJPG / LoadJPGFromBuffer / RE_SaveJPG signatures
# are pointer/int only, and R_Malloc's memtag argument is a
# register-passed constant.
tr_image_jpg.o: CXXFLAGS += -fshort-enums
tr_image_jpg.o: CFLAGS += -fshort-enums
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
# g_vehicleLoad.cpp is NOT in upstream's SPGameGameFiles (113 game
# TUs; the snapshot's code/game dir carries it as a 114th, stale
# file whose vehFields table predates the current g_vehicles.h —
# it does not compile against its own tree's headers, and
# upstream's live vehicle loader is bg_vehicleLoad.cpp).
GAME_CPPFILES	:=	$(filter-out g_vehicleLoad.cpp,$(notdir $(wildcard $(TOPDIR)/code/game/*.cpp))) $(notdir $(wildcard $(TOPDIR)/code/cgame/*.cpp)) $(notdir $(wildcard $(TOPDIR)/code/icarus/*.cpp)) $(notdir $(wildcard $(TOPDIR)/code/Ratl/*.cpp)) $(notdir $(wildcard $(TOPDIR)/code/Ravl/*.cpp)) $(notdir $(wildcard $(TOPDIR)/code/Rufl/*.cpp))
GAME_OFILES	:=	$(GAME_CPPFILES:.cpp=.o)
# The complete monolith collision list from the first full link
# (9 multiple-definition errors, 0 undefined references; evidence
# scratch/m5b1/build7.log, analysis in m5-1-impl.md). Every entry
# is a DLL-world private copy: upstream linked jagame as its own
# module, so game/cgame carried their own trap forwarders, scratch
# buffers and entry points alongside the engine's/UI's. Renaming
# the jagame side preserves DLL semantics exactly — each module
# keeps calling its own copy, as it did across the DLL boundary.
#   TranslateSaberColor  game NPC_stats.cpp vs ui ui_saber.cpp
#                        (byte-identical helper, copied by Raven)
#   Com_Error/Com_Printf game g_main.cpp trap forwarders
#                        (gi.Error/gi.Printf) vs engine common.cpp
#   com_buildScript      game g_main.cpp's own cvar_t* vs
#                        engine common.cpp (renderer has its own
#                        third copy, already r_com_buildScript)
#   SaberParms           game wp_saberLoad.cpp 1 MiB parse buffer
#                        vs ui_saber.cpp's 512 KiB buffer
#   vmMain               cgame cg_main.cpp entry point vs the UI
#                        module's vmMain in ui_main.cpp — the
#                        dispatch in sys_3ds_dispatch.cpp declares
#                        cg_vmMain by that name (plan §2.1: exactly
#                        one vmMain may answer to the name, and it
#                        must not be cgame's)
#   animTable            cgame animtable.h header table vs the
#                        same header included by ui_shared.cpp
#   trap_CIN_PlayCinematic / trap_CIN_StopCinematic
#                        cgame cg_syscalls.cpp traps vs the UI
#                        module's traps in ui_syscalls.cpp
GAME_RENAMES	:=	-DTranslateSaberColor=G_TranslateSaberColor -DCom_Error=G_Com_Error -DCom_Printf=G_Com_Printf -Dcom_buildScript=g_com_buildScript -DSaberParms=G_SaberParms -DvmMain=cg_vmMain -DanimTable=cg_animTable -Dtrap_CIN_PlayCinematic=cg_trap_CIN_PlayCinematic -Dtrap_CIN_StopCinematic=cg_trap_CIN_StopCinematic
$(GAME_OFILES): CXXFLAGS += -DSP_GAME $(GAME_RENAMES)
# M5 rung 1 Gate 1B variant knob: build-m5-1b.sh passes
# M5BOOTDEF=-DM5_BADMAP_PROBE so only client_boot.o rebuilds with
# the bad-map baked command line (failure-path probe; gate-only
# artifact, never shipped). Empty for every normal build.
client_boot.o: CXXFLAGS += $(M5BOOTDEF)
# M5 rung 2 variant knobs (build-m5-2.sh): JKMAINDEF carries
# -DBUILD_TAG / -DJK_CTRU_LINEAR_HEAP_MB for source/main.cpp only
# (the shipping rung-2 build stamps its tag and declares the
# 64 MiB linear heap there; the gate twin keeps the proven 48);
# JKZDEF carries -DJK_PNG_ARENA_DISABLE for z_memman_pc.o in the
# diagnostic configuration only (pre-fix PNG routing, for the
# conviction soak). Empty for every other build.
main.o: CXXFLAGS += $(JKMAINDEF)
z_memman_pc.o: CXXFLAGS += $(JKZDEF)
# M5 rung 14 gate knob: build-m5-14.sh passes JKWITDEF=
# -DJK_GATE_WITNESS_ERRNO for jk_witness.o only in the
# witneserrtest gate variant (the synthetic errno-capture
# self-test inside JKWitnessInit). Empty for every other
# build, including the ship build.
jk_witness.o: CXXFLAGS += $(JKWITDEF)
# M5 rung 15 gate knob: build-m5-15.sh passes JKBTMDEF=
# -DJK_GATE_BTM_EVERYFRAME for jk_btm.o only in the btmframe
# gate variant (the F2 experiment: the bottom UI's dirty
# query always fires). Empty for every other build,
# including the ship build.
jk_btm.o: CXXFLAGS += $(JKBTMDEF)
# M5 rung 15 gate knob: build-m5-15.sh passes JKUIDEF=
# -DJK_GATE_UIPROBE for ui_main.o only in the uiprobe gate
# variant (the F4 discriminator prints in _UI_MouseEvent /
# _UI_KeyEvent). Empty for every other build, including
# the ship build.
ui_main.o: CXXFLAGS += $(JKUIDEF)
# JK M5B63 OPTFLAGS: the renderer and Ghoul2 at -O3 (measured; see build script)
tr_%.o G2_%.o: CXXFLAGS += -O3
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
