# libjkagl.a — Jedi Knight 3DS clean-room GL-subset layer (static lib).
#
# Builds the layer for ARM11 (devkitARM, armv6k hard-float, matching the
# JK probe Makefiles) and assembles the picasso vertex shader into the
# library. The host's smoke Makefile links this .a plus -lcitro3d -lctru.
#
#   make            -> build/libjkagl.a
#   make hostcheck  -> host gcc syntax+symbol check (no citro3d backend)
#   make clean

DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM

CC      := $(DEVKITARM)/bin/arm-none-eabi-gcc
AR      := $(DEVKITARM)/bin/arm-none-eabi-ar
PICASSO := $(DEVKITPRO)/tools/bin/picasso
BIN2S   := $(DEVKITPRO)/tools/bin/bin2s

ARCH    := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
# JKA_GL_EXTRA_CFLAGS: opt-in defines from the consuming build
# (e.g. build-m4-2.sh passes -DJKA_GL_FLIP_UPLOAD_ROWS=1). Empty by
# default — harness builds are bit-unaffected.
CFLAGS  := -O3 -fno-math-errno -Wall -Wextra -mword-relocations -ffunction-sections \
           $(ARCH) -D__3DS__ $(JKA_GL_EXTRA_CFLAGS) \
           -Iinclude -Isrc -Ibuild -I$(DEVKITPRO)/libctru/include

BUILD   := build
SRCS    := src/gl_core.c src/gl_state.c src/gl_matrix.c \
           src/gl_texture.c src/gl_draw.c src/gl_stubs.c \
           src/etc1_codec.c
OBJS    := $(SRCS:src/%.c=$(BUILD)/%.o) $(BUILD)/vshader_shbin.o
LIB     := $(BUILD)/libjkagl.a

all: $(LIB)

$(BUILD):
	mkdir -p $(BUILD)

# Vertex shader: picasso -> .shbin -> bin2s (header + asm) -> object.
$(BUILD)/vshader.shbin: shader/vshader.pica | $(BUILD)
	$(PICASSO) -o $@ $<

$(BUILD)/vshader_shbin.h $(BUILD)/vshader_shbin.s: $(BUILD)/vshader.shbin
	$(BIN2S) -H $(BUILD)/vshader_shbin.h $< > $(BUILD)/vshader_shbin.s

$(BUILD)/vshader_shbin.o: $(BUILD)/vshader_shbin.s
	$(CC) $(ARCH) -c $< -o $@

$(BUILD)/gl_core.o: src/gl_core.c $(BUILD)/vshader_shbin.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(LIB): $(OBJS)
	$(AR) rcs $@ $(OBJS)
	@echo "built $@"

hostcheck:
	@mkdir -p /tmp/jkagl-host
	gcc -DJKA_GL_NO_BACKEND -Wall -Wextra -Iinclude -Isrc -c src/gl_core.c    -o /tmp/jkagl-host/gl_core.o
	gcc -DJKA_GL_NO_BACKEND -Wall -Wextra -Iinclude -Isrc -c src/gl_state.c   -o /tmp/jkagl-host/gl_state.o
	gcc -DJKA_GL_NO_BACKEND -Wall -Wextra -Iinclude -Isrc -c src/gl_matrix.c  -o /tmp/jkagl-host/gl_matrix.o
	gcc -DJKA_GL_NO_BACKEND -Wall -Wextra -Iinclude -Isrc -c src/gl_texture.c -o /tmp/jkagl-host/gl_texture.o
	gcc -DJKA_GL_NO_BACKEND -Wall -Wextra -Iinclude -Isrc -c src/gl_draw.c    -o /tmp/jkagl-host/gl_draw.o
	gcc -DJKA_GL_NO_BACKEND -Wall -Wextra -Iinclude -Isrc -c src/gl_stubs.c   -o /tmp/jkagl-host/gl_stubs.o
	gcc -Wall -Wextra -Iinclude -Isrc -c src/etc1_codec.c -o /tmp/jkagl-host/etc1_codec.o
	ar rcs /tmp/jkagl-host/libjkagl-host.a /tmp/jkagl-host/*.o
	@echo "host check OK: /tmp/jkagl-host/libjkagl-host.a"

clean:
	rm -rf $(BUILD)

.PHONY: all clean hostcheck
