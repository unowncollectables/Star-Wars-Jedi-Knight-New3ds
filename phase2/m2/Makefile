#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif
TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

# M2: rd-vanilla (vendored, qgl.h retargeted to our GL layer) + rd-common
# (symlink to upstream) + qdeps (q_shared/matcomp/q_math, refreshed from
# upstream by build-build7.sh) + the harness in source/.
OJ		:=	$(HOME)/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK
GLDIR		:=	$(TOPDIR)/../gl-layer
TARGET		:=	jka3ds_build16
BUILD		:=	build
SOURCES		:=	source rd-vanilla rd-common qdeps
INCLUDES	:=	include $(GLDIR)/include $(TOPDIR)/rd-vanilla $(TOPDIR) $(OJ)/shared $(OJ)/code $(OJ)/code/qcommon $(OJ)/shared/qcommon $(OJ)/code/rd-common $(OJ)/lib/gsl-lite/include $(OJ)/lib/minizip/include $(OJ)/lib
APP_TITLE	:= Jedi Knight 3DS Build 11
APP_DESCRIPTION	:= M3: Ghoul2 characters in the world (rd-vanilla + clean-room GL)
APP_AUTHOR	:= Ghost (for Nate)

ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
# -fpermissive: two pre-existing MSVC-isms in upstream (qhandle_t int/long
# mismatch in tr_init's Ghoul2 table, tr_font's GetLetter call) — warnings
# on the toolchain this code was written for; documented in the work log.
M2DEFS	:=	-D__3DS__ -DFINAL_BUILD -DRENDERER -D_JK2EXE -include $(TOPDIR)/source/m2_prefix.h
CFLAGS	:=	-g -Wall -O2 -mword-relocations -ffunction-sections -fno-short-enums $(ARCH) $(INCLUDE) $(M2DEFS)
CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++11 -fpermissive -Wno-write-strings -Wno-invalid-offsetof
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
all: $(OUTPUT).3dsx
$(OUTPUT).3dsx: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)
	$(LD) $(LDFLAGS) $(LIBPATHS) $(OFILES) $(LIBS) -o $@
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@
-include $(DEPENDS)
endif
