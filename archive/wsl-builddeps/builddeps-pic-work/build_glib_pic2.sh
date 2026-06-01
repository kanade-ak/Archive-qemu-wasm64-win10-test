set -euo pipefail
export PATH=/emsdk:/emsdk/upstream/emscripten:/emsdk/node/20.18.0_64bit/bin:$PATH
export PREFIX=/pic/target
export PKG_CONFIG_PATH=$PREFIX/lib/pkgconfig:/builddeps/target/lib/pkgconfig
export EM_PKG_CONFIG_PATH=$PREFIX/lib/pkgconfig:/builddeps/target/lib/pkgconfig
export CFLAGS="-O2 -pthread -fPIC -DWASM_BIGINT"
export CXXFLAGS="-O2 -pthread -fPIC -DWASM_BIGINT"
export LDFLAGS="-sWASM_BIGINT -sASYNCIFY=1 -L$PREFIX/lib -L/builddeps/target/lib"
cd /work/glib-2.84.0
rm -rf build
cat > /work/emscripten-glib.cross <<EOF
[binaries]
c = ['/emsdk/upstream/emscripten/emcc', '-m64', '-sMEMORY64=1']
cpp = ['/emsdk/upstream/emscripten/em++', '-m64', '-sMEMORY64=1']
ar = '/emsdk/upstream/emscripten/emar'
strip = '/emsdk/upstream/bin/llvm-strip'
pkgconfig = 'pkg-config'
pkg-config = 'pkg-config'

[host_machine]
system = 'emscripten'
cpu_family = 'wasm64'
cpu = 'wasm64'
endian = 'little'

[built-in options]
c_args = ['-O2', '-pthread', '-fPIC', '-DWASM_BIGINT']
cpp_args = ['-O2', '-pthread', '-fPIC', '-DWASM_BIGINT']
c_link_args = ['-O2', '-pthread', '-sWASM_BIGINT', '-sASYNCIFY=1', '-L$PREFIX/lib', '-L/builddeps/target/lib']
cpp_link_args = ['-O2', '-pthread', '-sWASM_BIGINT', '-sASYNCIFY=1', '-L$PREFIX/lib', '-L/builddeps/target/lib']
EOF
meson setup build --cross-file /work/emscripten-glib.cross --prefix="$PREFIX" --libdir=lib --default-library=static -Dtests=false -Dinstalled_tests=false -Dglib_debug=disabled -Dlibmount=disabled -Dnls=disabled -Dselinux=disabled -Dxattr=false -Dsysprof=disabled -Dman-pages=disabled -Dgtk_doc=false -Dintrospection=disabled -Dbsymbolic_functions=false
meson compile -C build -j2
meson install -C build