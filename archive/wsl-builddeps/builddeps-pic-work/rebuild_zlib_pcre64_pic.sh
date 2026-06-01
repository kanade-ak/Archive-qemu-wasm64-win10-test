set -euo pipefail
export PATH=/emsdk:/emsdk/upstream/emscripten:/emsdk/node/20.18.0_64bit/bin:$PATH
export PREFIX=/pic/target
export PKG_CONFIG_PATH=$PREFIX/lib/pkgconfig
export EM_PKG_CONFIG_PATH=$PREFIX/lib/pkgconfig
export CC="/emsdk/upstream/emscripten/emcc -m64 -sMEMORY64=1"
export CXX="/emsdk/upstream/emscripten/em++ -m64 -sMEMORY64=1"
export AR=/emsdk/upstream/emscripten/emar
export RANLIB=/emsdk/upstream/emscripten/emranlib
export CFLAGS="-O2 -pthread -fPIC -DWASM_BIGINT"
export CXXFLAGS="-O2 -pthread -fPIC -DWASM_BIGINT"
export LDFLAGS="-sWASM_BIGINT -sASYNCIFY=1 -L$PREFIX/lib"
rm -rf "$PREFIX/lib/libz.a" "$PREFIX/lib/libpcre2-8.a" "$PREFIX/lib/libpcre2-posix.a" "$PREFIX/lib/pkgconfig/zlib.pc" "$PREFIX/lib/pkgconfig/libpcre2-8.pc" "$PREFIX/lib/pkgconfig/libpcre2-posix.pc"
cd /work/zlib-1.3.1
emmake make distclean >/dev/null 2>&1 || true
emconfigure ./configure --static --prefix="$PREFIX"
emmake make -j2
emmake make install
cd /work/pcre2-10.44
emmake make distclean >/dev/null 2>&1 || true
emconfigure ./configure --host=wasm64-unknown-emscripten --prefix="$PREFIX" --disable-shared --enable-static --enable-pcre2-8 --disable-pcre2-16 --disable-pcre2-32
emmake make -j2
emmake make install