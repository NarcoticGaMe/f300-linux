#!/bin/bash
# Compila MPP, libdrm e FFmpeg (rkmpp) statici per il proiettore. Gira in una sandbox senza rete: vedi sandbox.sh
set -e; W=/w; T=$W/tc-musl; V=$W/video; O=$V/out; export PATH=$T/bin:/usr/bin; C=aarch64-buildroot-linux-musl
cat > $V/cross.ini <<I
[binaries]
c='$T/bin/$C-gcc'
cpp='$T/bin/$C-g++'
ar='$T/bin/$C-ar'
strip='$T/bin/$C-strip'
[host_machine]
system='linux'
cpu_family='aarch64'
cpu='cortex-a35'
endian='little'
I
[ -e $O/lib/libdrm.a ] || { cd $V/libdrm; rm -rf b; meson setup b --cross-file ../cross.ini --prefix=$O --libdir=lib --default-library=static --buildtype=release -Dintel=disabled -Dradeon=disabled -Damdgpu=disabled -Dnouveau=disabled -Dvmwgfx=disabled -Dtests=false -Dman-pages=disabled -Dcairo-tests=disabled -Dvalgrind=disabled -Dudev=false; ninja -C b install; }
[ -e $O/lib/librockchip_mpp.a ] || { mkdir -p $V/mpp/b; cd $V/mpp/b; cmake .. -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 -DCMAKE_C_COMPILER=$T/bin/$C-gcc -DCMAKE_CXX_COMPILER=$T/bin/$C-g++ -DCMAKE_INSTALL_PREFIX=$O -DCMAKE_INSTALL_LIBDIR=lib -DBUILD_SHARED_LIBS=OFF -DBUILD_TEST=OFF -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXE_LINKER_FLAGS=-static -DCMAKE_POLICY_VERSION_MINIMUM=3.5; make -j8 rockchip_mpp_static; find . -name 'librockchip_mpp*.a' | xargs -I{} cp {} $O/lib/librockchip_mpp.a; mkdir -p $O/include/rockchip; cp ../inc/*.h $O/include/rockchip/; cp $(find . -name rockchip_mpp.pc | head -1) $O/lib/pkgconfig/; sed -i "s/ -lmvec//" $O/lib/pkgconfig/rockchip_mpp.pc; }
cd $V/ffmpeg; export PKG_CONFIG_LIBDIR=$O/lib/pkgconfig PKG_CONFIG_PATH=
[ -e ffbuild/config.mak ] || ./configure --prefix=$O --enable-cross-compile --cross-prefix=$C- --arch=aarch64 --cpu=cortex-a35 --target-os=linux --pkg-config=pkg-config --pkg-config-flags=--static --enable-gpl --enable-version3 --enable-static --disable-shared --disable-doc --disable-debug --disable-network --disable-avdevice --disable-ffplay --enable-libdrm --enable-rkmpp --disable-encoders --enable-encoder=rawvideo,pcm_s16le,wrapped_avframe --disable-hwaccels --extra-ldflags=-static --extra-libs="-lstdc++ -lm -lpthread"
make -j8; make install
