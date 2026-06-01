contrib_plugins = [
'bbv.c',
'cache.c',
'cflow.c',
'drcov.c',
'execlog.c',
'hotblocks.c',
'hotpages.c',
'howvec.c',
'hwprofile.c',
'ips.c',
'stoptrigger.c',
'traps.c',
'uftrace.c',
]

if host_os != 'windows'
  # lockstep uses socket.h
  contrib_plugins += 'lockstep.c'
endif

if host_os == 'emscripten'
  contrib_plugins += 'wasm64atomic.c'
  contrib_plugins += 'wasm64iconv.c'
  contrib_plugins += 'wasm64libc.c'
  contrib_plugins += 'wasm64misc.c'
  contrib_plugins += 'wasm64process.c'
  contrib_plugins += 'wasm64socket.c'
  contrib_plugins += 'wasm64stdio.c'
  contrib_plugins += 'wasm64load.c'
  contrib_plugins += 'wasm64probe.c'
  contrib_plugins += 'wasm64u128mem.c'
endif

if 'cpp' in all_languages
  contrib_plugins += 'cpp.cpp'
endif

t = []
if get_option('plugins')
  plugin_c_args = []
  plugin_link_args = []
  if host_os == 'emscripten'
    plugin_c_args += ['-fno-stack-protector']
    plugin_link_args += ['-sSIDE_MODULE=1', '-sASYNCIFY_STACK_SIZE=262144']
  endif
  foreach i : contrib_plugins
    plugin_dep = plugins_deps
    if host_os == 'emscripten' and i in ['wasm64atomic.c', 'wasm64iconv.c',
                                         'wasm64libc.c',
                                         'wasm64misc.c',
                                         'wasm64process.c',
                                         'wasm64socket.c',
                                         'wasm64stdio.c',
                                         'wasm64load.c', 'wasm64probe.c',
                                         'wasm64u128mem.c', 'hotblocks.c']
      plugin_dep = declare_dependency(
        include_directories: include_directories('../../include/plugins'),
        dependencies: glib.partial_dependency(compile_args: true,
                                              includes: true))
    endif
    t += shared_module(fs.stem(i), files(i),
                       c_args: plugin_c_args,
                       link_args: plugin_link_args,
                       dependencies: plugin_dep)
  endforeach
endif
if t.length() > 0
  alias_target('contrib-plugins', t)
else
  run_target('contrib-plugins', command: [python, '-c', ''])
endif

plugin_modules += t
