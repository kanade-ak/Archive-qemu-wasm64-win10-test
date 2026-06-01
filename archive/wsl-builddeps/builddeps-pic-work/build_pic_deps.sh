set -euo pipefail
export PATH=/emsdk:/emsdk/upstream/emscripten:/emsdk/node/20.18.0_64bit/bin:$PATH
export PREFIX=/pic/target
export PKG_CONFIG_PATH=$PREFIX/lib/pkgconfig
export EM_PKG_CONFIG_PATH=$PREFIX/lib/pkgconfig
export CFLAGS="-O2 -pthread -fPIC -DWASM_BIGINT"
export CXXFLAGS="-O2 -pthread -fPIC -DWASM_BIGINT"
export LDFLAGS="-sWASM_BIGINT -sASYNCIFY=1 -L$PREFIX/lib"
mkdir -p "$PREFIX" /work
cd /work
wget -q https://zlib.net/fossils/zlib-1.3.1.tar.gz
tar xf zlib-1.3.1.tar.gz
cd zlib-1.3.1
emconfigure ./configure --static --prefix="$PREFIX"
emmake make -j2
emmake make install
cd /work
wget -q https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.44/pcre2-10.44.tar.gz
tar xf pcre2-10.44.tar.gz
cd pcre2-10.44
emconfigure ./configure --host=wasm64-unknown-emscripten --prefix="$PREFIX" --disable-shared --enable-static --enable-pcre2-8 --disable-pcre2-16 --disable-pcre2-32 --disable-pcre2grep --disable-pcre2test
emmake make -j2
emmake make install
cd /work
wget -q https://download.gnome.org/sources/glib/2.84/glib-2.84.0.tar.xz
tar xf glib-2.84.0.tar.xz
cd glib-2.84.0
cat > /work/emscripten-glib.cross <<EOF
[binaries]
c = ["/emsdk/upstream/emscripten/emcc", "-m64", "-sMEMORY64=1"]
cpp = ["/emsdk/upstream/emscripten/em++", "-m64", "-sMEMORY64=1"]
ar = "/emsdk/upstream/emscripten/emar"
strip = "/emsdk/upstream/bin/llvm-strip"
pkgconfig = "pkg-config"
pkg-config = "pkg-config"

[host_machine]
system = "emscripten"
cpu_family = "wasm64"
cpu = "wasm64"
endian = "little"

[built-in options]
c_args = ["-O2", "-pthread", "-fPIC", "-DWASM_BIGINT"]
cpp_args = ["-O2", "-pthread", "-fPIC", "-DWASM_BIGINT"]
c_link_args = ["-O2", "-pthread", "-sWASM_BIGINT", "-sASYNCIFY=1", "-L$PREFIX/lib"]
cpp_link_args = ["-O2", "-pthread", "-sWASM_BIGINT", "-sASYNCIFY=1", "-L$PREFIX/lib"]
EOF
meson setup build --cross-file /work/emscripten-glib.cross --prefix="$PREFIX" --libdir=lib --default-library=static -Dtests=false -Dinstalled_tests=false -Dglib_debug=disabled -Dlibmount=disabled -Dnls=disabled -Dselinux=disabled -Dxattr=false -Dsysprof=disabled -Dman-pages=disabled -Dgtk_doc=false -Dintrospection=disabled -Dbsymbolic_functions=false
meson compile -C build -j2
meson install -C build