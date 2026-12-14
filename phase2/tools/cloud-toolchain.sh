#!/bin/bash
# Cloud toolchain for the JK 3DS port (M5B34). Builds devkitARM, the
# 3DS libraries and makerom/ctrtool from devkitPro's and the upstream
# projects' own GitHub sources, for machines where pkg.devkitpro.org
# and Docker Hub are out of reach. Pinned to the commits the M5B34
# cloud build used. Every step was run by hand in that session; this
# file collects them in order (not yet re-run end to end as a whole).
#
# Needs: git, gcc/g++, make, cmake, bison, flex, texinfo,
#   libgmp-dev libmpfr-dev libmpc-dev libzstd-dev, python3 + Pillow.
# Result: /opt/devkitpro/{devkitARM,libctru,portlibs/3ds,tools/bin},
#   ~/workspace/Project_CTR/{makerom,ctrtool}/bin, and the smdh icon
#   build-m5-34.sh expects. Then:
#   MAKEROM=~/workspace/Project_CTR/makerom/bin/makerom bash phase2/build-m5-34.sh
set -e
SRC=$HOME/dkp-src; B=$HOME/dkp-build; J=${J:-8}
export DEVKITPRO=/opt/devkitpro DEVKITARM=/opt/devkitpro/devkitARM
prefix=$DEVKITARM; target=arm-none-eabi
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
mkdir -p $SRC $B/binutils $B/gcc $B/newlib $SRC/portlibs

clone() { # url dir commit-ish
  [ -d "$2/.git" ] || git clone -q "$1" "$2"
  git -C "$2" fetch -q --depth 1 origin "$3" 2>/dev/null || true
  git -C "$2" checkout -q "$3" || git -C "$2" checkout -q FETCH_HEAD
}
clone https://github.com/devkitPro/binutils-gdb.git $SRC/binutils devkitPro-binutils-2.46   # f425a81c
clone https://github.com/devkitPro/gcc.git          $SRC/gcc      devkitPro-gcc-16.1.0      # 266aecc9f
clone https://github.com/devkitPro/newlib.git       $SRC/newlib   devkitPro                 # 57bd8e1
for r in libctru:0347d0d citro3d:9f21cf7 devkitarm-rules:51d6f3a devkitarm-crtls:1c0c102 \
         general-tools:4608660 3dstools:718d6f2 picasso:d522455; do
  clone https://github.com/devkitPro/${r%%:*}.git $SRC/${r%%:*} ${r##*:}
done

# --- devkitARM: binutils, gcc stage 1, newlib, gcc stage 2 ---
cd $B/binutils
[ -f done ] || { $SRC/binutils/configure --prefix=$prefix --target=$target --disable-nls --disable-werror --disable-shared --disable-debug --enable-lto --enable-plugins --enable-poison-system-directories --disable-gdb --disable-gdbserver --disable-sim --disable-gprofng && make -j$J && make install && touch done; }
cd $B/gcc
[ -f s1 ] || { CFLAGS_FOR_TARGET="-O2 -ffunction-sections -fdata-sections" CXXFLAGS_FOR_TARGET="-O2 -ffunction-sections -fdata-sections" \
 $SRC/gcc/configure --target=$target --prefix=$prefix --enable-languages=c,c++,lto --with-gnu-as --with-gnu-ld --with-gcc \
 --enable-cxx-flags='-ffunction-sections' --disable-libstdcxx-verbose --enable-poison-system-directories --enable-threads=posix \
 --disable-win32-registry --disable-nls --disable-debug --disable-libmudflap --disable-libssp --disable-libgomp --disable-libstdcxx-pch \
 --enable-libstdcxx-time=yes --enable-libstdcxx-filesystem-ts --with-newlib=yes --with-native-system-header-dir=/include \
 --with-sysroot=$prefix/$target --enable-lto --disable-tm-clone-registry --disable-__cxa_atexit --with-bugurl="https://devkitpro.org" \
 --with-arch=armv4t --enable-interwork --enable-multilib --with-pkgversion="devkitARM" --disable-bootstrap && make -j$J all-gcc && make install-gcc && touch s1; }
cd $B/newlib
[ -f done ] || { CFLAGS_FOR_TARGET="-O2 -ffunction-sections -fdata-sections" $SRC/newlib/configure --disable-newlib-supplied-syscalls --enable-newlib-mb --disable-newlib-wide-orient --enable-newlib-register-fini --target=$target --prefix=$prefix && make -j$J && make install -j1 && touch done; }
cd $B/gcc
[ -f s2 ] || { make -j$J && make install-strip && touch s2; }
# gcc's fixed limits.h was generated before newlib's headers existed, so it
# never chains to newlib's (libctru then dies on PATH_MAX). Rebuild it the
# way gcc does when the target limits.h is present.
G=$prefix/lib/gcc/$target/16.1.0/include
grep -q include_next $G/limits.h || cat $SRC/gcc/gcc/limitx.h $SRC/gcc/gcc/glimits.h $SRC/gcc/gcc/limity.h > $G/limits.h

# --- rules, crt0/specs, host tools ---
make -C $SRC/devkitarm-rules install
make -C $SRC/devkitarm-crtls install
for t in general-tools 3dstools picasso; do
  (cd $SRC/$t && { [ -f configure ] || ./autogen.sh; } && ./configure --prefix=$DEVKITPRO/tools && make -j$J && make install)
done

# --- libctru, citro3d ---
make -C $SRC/libctru/libctru -j$J install
make -C $SRC/citro3d -j$J install

# --- portlibs: zlib, libpng, libjpeg-turbo (toolchain default enum ABI) ---
P=$DEVKITPRO/portlibs/3ds; mkdir -p $P
AF="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -O2 -mword-relocations -ffunction-sections -fdata-sections"
clone https://github.com/madler/zlib.git $SRC/portlibs/zlib v1.3.1
(cd $SRC/portlibs/zlib && CFLAGS="$AF" CC=$target-gcc AR=$target-ar RANLIB=$target-ranlib CHOST=$target ./configure --static --prefix=$P && make -j$J libz.a && make install)
clone https://github.com/pnggroup/libpng.git $SRC/portlibs/libpng v1.6.47
(cd $SRC/portlibs/libpng && CFLAGS="$AF" ./configure --host=$target --prefix=$P --disable-shared --enable-static \
   CPPFLAGS="-I$P/include -I$DEVKITPRO/libctru/include" LDFLAGS="-L$P/lib -L$DEVKITPRO/libctru/lib -specs=3dsx.specs" LIBS="-lctru" \
 && make -j$J libpng16.la && make install-libLTLIBRARIES install-pkgincludeHEADERS install-nodist_pkgincludeHEADERS install-header-links install-library-links)
clone https://github.com/libjpeg-turbo/libjpeg-turbo.git $SRC/portlibs/libjpeg-turbo 3.1.0
(cd $SRC/portlibs/libjpeg-turbo && rm -rf b && mkdir b && cd b && cmake .. -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_SYSTEM_PROCESSOR=arm \
   -DCMAKE_C_COMPILER=$target-gcc -DCMAKE_C_FLAGS="$AF" -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_INSTALL_PREFIX=$P \
   -DENABLE_SHARED=0 -DENABLE_STATIC=1 -DWITH_SIMD=0 -DWITH_TURBOJPEG=0 -DWITH_TOOLS=0 -DWITH_TESTS=0 -DCMAKE_BUILD_TYPE=Release \
 && make -j$J && make install)

# --- makerom / ctrtool ---
clone https://github.com/3DSGuy/Project_CTR.git $HOME/workspace/Project_CTR d52c2b0
make -C $HOME/workspace/Project_CTR/makerom -j$J
make -C $HOME/workspace/Project_CTR/ctrtool -j$J

# --- OpenJK at the pinned HEAD the port is built against ---
OJ=$HOME/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK
clone https://github.com/JACoders/OpenJK.git $OJ e0d2d8ed

# --- placeholder smdh icon (Ghost's jk.icn lives on his machine) ---
I=$HOME/workspace/programme-support/icons/smdh; mkdir -p $I
[ -f $I/jk.icn ] || { python3 - "$I/jk.png" <<'PY'
import sys
from PIL import Image, ImageDraw
im=Image.new('RGBA',(48,48),(10,12,24,255)); d=ImageDraw.Draw(im)
d.rectangle([22,6,25,32],fill=(120,200,255,255)); d.rectangle([23,6,24,32],fill=(235,250,255,255))
d.rectangle([20,32,27,42],fill=(150,150,160,255)); d.rectangle([20,35,27,36],fill=(60,60,70,255))
im.save(sys.argv[1])
PY
  smdhtool --create "Jedi Academy 3DS" "OpenJK port (BYO data)" "unowncollectables" $I/jk.png $I/jk.icn; }
echo TOOLCHAIN READY
