
var Module = (() => {
  var _scriptName = import.meta.url;
  
  return (
function(moduleArg = {}) {
  var moduleRtn;

// include: shell.js
// The Module object: Our interface to the outside world. We import
// and export values on it. There are various ways Module can be used:
// 1. Not defined. We create it here
// 2. A function parameter, function(moduleArg) => Promise<Module>
// 3. pre-run appended it, var Module = {}; ..generated code..
// 4. External script tag defines var Module.
// We need to check if Module already exists (e.g. case 3 above).
// Substitution will be replaced with actual code on later stage of the build,
// this way Closure Compiler will not mangle it (e.g. case 4. above).
// Note that if you want to run closure, and also to use Module
// after the generated code, you will need to define   var Module = {};
// before the code. Then that object will be used in the code, and you
// can continue to use Module afterwards as well.
var Module = moduleArg;

// Set up the promise that indicates the Module is initialized
var readyPromiseResolve, readyPromiseReject;
var readyPromise = new Promise((resolve, reject) => {
  readyPromiseResolve = resolve;
  readyPromiseReject = reject;
});
["_memory","___indirect_function_table","_qemu_input_js_stats","_qemu_input_js_bool_env","_qemu_input_js_handler_stats","_browser_canvas_js_int_env","_browser_canvas_js_registration_stats","_browser_canvas_js_event_stats","_browser_canvas_js_pop_input","_browser_canvas_js_publish_input_stats","_browser_canvas_js_publish_drain_stats","_browser_canvas_js_update","_browser_tcg_exec_trace_stats","_browser_tcg_exec_trace_js_enabled","_browser_tcg_exec_trace_js_all_enabled","_browser_tcg_exec_js_int_env","_browser_tcg_exec_js_number_env","_browser_tcg_exec_js_string_env","_browser_tcg_short_pc_js_stats","_browser_tcg_interrupt_js_stats","_qemu_wasm64_trace_light_stats_flush","_qemu_wasm64_store_mmu_counter_flush","_wasm64_store_mmu_trace_js_enabled","_wasm64_store_mmu_trace_stq_only_js_enabled","_wasm64_store_mmu_counter_js_enabled","_wasm64_store_mmu_counter_js_flush","_wasm64_store_mmu_trace_js_record","_qemu_wasm64_browser_tcg_host_wake","_browser_tcg_js_int_env","_browser_tcg_js_post_input_host_yield_interval","_browser_tcg_js_post_input_int_env","_browser_tcg_js_post_input_active","_browser_tcg_js_hpet_delta_no_guest_timer_skip_active","_browser_tcg_js_hpet_delta_guest_timer_yield_active","_browser_tcg_js_hpet_delta_guest_timer_drain_slices","_browser_tcg_js_pc56867d0_exact_host_yield_active","_browser_tcg_js_post873_timer_handoff","___asyncjs__browser_tcg_js_yield","_browser_tcg_js_stats","_browser_tcg_js_clock_stats","_browser_tcg_js_run_pc_trace","_browser_tcg_js_late_pc_buckets","_wasm64_ide_stat","_hpet_js_stats","_hpet_js_int_env","_hpet_js_input_boost_min_period_ms","_pit_js_stats","_xhci_js_stats","_xhci_js_ring_stats","_xhci_js_trb_stats","_xhci_js_event_stats","_xhci_js_intr_stats","_xhci_js_bool_env","_xhci_js_mmio_stats","_xhci_js_dma_report_stats","_xhci_pci_js_intr_stats","_xhci_pci_js_bool_env","_usb_hid_js_stats","_usb_hid_js_report","_usb_hid_js_int_env","_cpu_irq_js_stats","_cpu_timers_wasm64_js_int_env","_cpu_timers_wasm64_js_post_input_scale_ppm","_tcg_wasm64_target_js_int_env","_tcg_wasm64_target_js_string_env","_wasm64_ioport_stats_enabled_js","_wasm64_ioport_stats","_x86_interrupt_js_stats","_x86_hardirq_state_js_stats","_x86_return_js_stats","_wasm64_x86_tb_state_stats","_wasm64_x86_tb_state_stats_enabled_js","_wasm64_x86_cpl_stats","_wasm64_x86_cpl_stats_enabled_js","_apic_js_stats","_instantiate_wasm","_wasm64_tci_trace_stats","_wasm64_tci_trace_call_stats","_wasm64_tci_trace_js_pc","_wasm64_tci_trace_js_all","_wasm64_get_js_instantiate_num","_wasm64_get_js_int_env","_wasm64_get_js_uint32_env","_wasm64_get_js_string_env","_wasm64_qemu_ldst_stats_js_sync","_wasm64_exact_preprobe_stats_js_sync","_wasm64_postdiff_workunit_stats_js_sync","_wasm64_postdiff_exact_probe_stats_js_sync","_wasm64_postdiff_state_contract_js_sample","_wasm64_qemu_ldst_pc_stats_js_sync","_wasm64_qemu_ldst_pc_split_stats_js_sync","_wasm64_qemu_ldst_pc_ordinal_stats_js_sync","_wasm64_qemu_ldst_pc_ordinal_detail_js_sync","_wasm64_qemu_ldst_pc_ordinal_event_js_sync","_wasm64_qemu_ldst_pc_shape_js_record_raw","_wasm64_get_host_event_seq","_wasm64_host_event_js_stats","_wasm64_tcg_exit_reason_js_stats","_wasm64_get_post_input_runtime_tb_budget","_wasm64_get_post_input_same_tb_loop_budget","_wasm64_get_post_input_pc_same_tb_loop_budget","_wasm64_post_input_pc_force_tci_active","_wasm64_late_route_bucket_js_stats","_wasm64_late_route_cstats_js_active","_wasm64_late_route_cstats_js_flush","_wasm64_late_route_top_tb_js_stats","_wasm64_late_route_control_js_stats","_wasm64_same_tb_loop_js_stats","_wasm64_selected_pc_loop_js_stats","_wasm64_trace_js_stats","_wasm64_trace_dispatch_js_stats","_wasm64_trace_runtime_probe_js_stats","_wasm64_superblock_candidate_js_stats","_wasm64_superblock_plan_js_stats","_wasm64_superblock_build_js","_wasm64_superblock_store_helper_disable_triggered","_wasm64_superblock_helper_chain_disable_triggered","_wasm64_superblock_helper_chain_skip_consume","_wasm64_superblock_store_helper_exit_triggered","_wasm64_superblock_background_build_guard_js_stats","_wasm64_partial_resume_js_stats","_wasm64_tcg_boundary_trace_js_stats","_wasm64_post873_tb_exit_edge_js_stats","_wasm64_superblock_resume_followup_js_stats","_wasm64_superblock_entry_pc_call_limit_js_stats","_wasm64_superblock_exec_js_stats","_wasm64_superblock_boundary_epoch_js_stats","_wasm64_superblock_unknown_missing_budget_admission_blocked","_wasm64_superblock_inline_helper_budget_admission_blocked","_wasm64_superblock_unknown_missing_budget_exhausted","_wasm64_superblock_inline_helper_revalidation_boundary","_wasm64_post_input_force_tci_active","_wasm64_trace_post_input_active","_wasm64_superblock_post_input_block_active","_wasm64_superblock_post_input_interrupt_pending","_wasm64_superblock_post_input_interrupt_epoch","_wasm64_tci_yield_js_stats","_init_wasm_js","___asyncjs__qio_channel_browser_http_fetch_range_async","___asyncjs__browser_http_fetch_range_async","___asyncjs__browser_overlay_fetch_range_async","_browser_chardev_js_read","_browser_chardev_js_write","_main_loop_wasm64_epoch_stats_enabled_js","_main_loop_wasm64_epoch_js_stats","___asyncjs__qemu_js_sleep","_qemu_js_host_tick_hz","___em_lib_deps_libffi","_unbox_small_structs","_ffi_call_js","_ffi_closure_alloc_js","_ffi_closure_free_js","_ffi_prep_closure_loc_js","_main","onRuntimeInitialized"].forEach((prop) => {
  if (!Object.getOwnPropertyDescriptor(readyPromise, prop)) {
    Object.defineProperty(readyPromise, prop, {
      get: () => abort('You are getting ' + prop + ' on the Promise object, instead of the instance. Use .then() to get called back with the instance, see the MODULARIZE docs in src/settings.js'),
      set: () => abort('You are setting ' + prop + ' on the Promise object, instead of the instance. Use .then() to get called back with the instance, see the MODULARIZE docs in src/settings.js'),
    });
  }
});

// Determine the runtime environment we are in. You can customize this by
// setting the ENVIRONMENT setting at compile time (see settings.js).

var ENVIRONMENT_IS_WEB = false;
var ENVIRONMENT_IS_WORKER = true;
var ENVIRONMENT_IS_NODE = false;
var ENVIRONMENT_IS_SHELL = false;

// --pre-jses are emitted after the Module integration code, so that they can
// refer to Module (if they choose; they can also define Module)


// Sometimes an existing Module object exists with properties
// meant to overwrite the default module functionality. Here
// we collect those properties and reapply _after_ we configure
// the current environment's defaults to avoid having to be so
// defensive during initialization.
var moduleOverrides = Object.assign({}, Module);

var arguments_ = [];
var thisProgram = './this.program';
var quit_ = (status, toThrow) => {
  throw toThrow;
};

// `/` should be present at the end if `scriptDirectory` is not empty
var scriptDirectory = '';
function locateFile(path) {
  if (Module['locateFile']) {
    return Module['locateFile'](path, scriptDirectory);
  }
  return scriptDirectory + path;
}

// Hooks that are implemented differently in different runtime environments.
var readAsync, readBinary;

if (ENVIRONMENT_IS_SHELL) {

  if ((typeof process == 'object' && typeof require === 'function') || typeof window == 'object' || typeof WorkerGlobalScope != 'undefined') throw new Error('not compiled for this environment (did you build to HTML and try to run it not on the web, or set ENVIRONMENT to something - like node - and run it someplace else - like on the web?)');

} else

// Note that this includes Node.js workers when relevant (pthreads is enabled).
// Node.js workers are detected as a combination of ENVIRONMENT_IS_WORKER and
// ENVIRONMENT_IS_NODE.
if (ENVIRONMENT_IS_WEB || ENVIRONMENT_IS_WORKER) {
  if (ENVIRONMENT_IS_WORKER) { // Check worker, not web, since window could be polyfilled
    scriptDirectory = self.location.href;
  } else if (typeof document != 'undefined' && document.currentScript) { // web
    scriptDirectory = document.currentScript.src;
  }
  // When MODULARIZE, this JS may be executed later, after document.currentScript
  // is gone, so we saved it, and we use it here instead of any other info.
  if (_scriptName) {
    scriptDirectory = _scriptName;
  }
  // blob urls look like blob:http://site.com/etc/etc and we cannot infer anything from them.
  // otherwise, slice off the final part of the url to find the script directory.
  // if scriptDirectory does not contain a slash, lastIndexOf will return -1,
  // and scriptDirectory will correctly be replaced with an empty string.
  // If scriptDirectory contains a query (starting with ?) or a fragment (starting with #),
  // they are removed because they could contain a slash.
  if (scriptDirectory.startsWith('blob:')) {
    scriptDirectory = '';
  } else {
    scriptDirectory = scriptDirectory.substr(0, scriptDirectory.replace(/[?#].*/, '').lastIndexOf('/')+1);
  }

  if (!(typeof window == 'object' || typeof WorkerGlobalScope != 'undefined')) throw new Error('not compiled for this environment (did you build to HTML and try to run it not on the web, or set ENVIRONMENT to something - like node - and run it someplace else - like on the web?)');

  {
// include: web_or_worker_shell_read.js
if (ENVIRONMENT_IS_WORKER) {
    readBinary = (url) => {
      var xhr = new XMLHttpRequest();
      xhr.open('GET', url, false);
      xhr.responseType = 'arraybuffer';
      xhr.send(null);
      return new Uint8Array(/** @type{!ArrayBuffer} */(xhr.response));
    };
  }

  readAsync = async (url) => {
    assert(!isFileURI(url), "readAsync does not work with file:// URLs");
    var response = await fetch(url, { credentials: 'same-origin' });
    if (response.ok) {
      return response.arrayBuffer();
    }
    throw new Error(response.status + ' : ' + response.url);
  };
// end include: web_or_worker_shell_read.js
  }
} else
{
  throw new Error('environment detection error');
}

var out = Module['print'] || console.log.bind(console);
var err = Module['printErr'] || console.error.bind(console);

// Merge back in the overrides
Object.assign(Module, moduleOverrides);
// Free the object hierarchy contained in the overrides, this lets the GC
// reclaim data used.
moduleOverrides = null;
checkIncomingModuleAPI();

// Emit code to handle expected values on the Module object. This applies Module.x
// to the proper local x. This has two benefits: first, we only emit it if it is
// expected to arrive, and second, by using a local everywhere else that can be
// minified.

if (Module['arguments']) arguments_ = Module['arguments'];legacyModuleProp('arguments', 'arguments_');

if (Module['thisProgram']) thisProgram = Module['thisProgram'];legacyModuleProp('thisProgram', 'thisProgram');

// perform assertions in shell.js after we set up out() and err(), as otherwise if an assertion fails it cannot print the message
// Assertions on removed incoming Module JS APIs.
assert(typeof Module['memoryInitializerPrefixURL'] == 'undefined', 'Module.memoryInitializerPrefixURL option was removed, use Module.locateFile instead');
assert(typeof Module['pthreadMainPrefixURL'] == 'undefined', 'Module.pthreadMainPrefixURL option was removed, use Module.locateFile instead');
assert(typeof Module['cdInitializerPrefixURL'] == 'undefined', 'Module.cdInitializerPrefixURL option was removed, use Module.locateFile instead');
assert(typeof Module['filePackagePrefixURL'] == 'undefined', 'Module.filePackagePrefixURL option was removed, use Module.locateFile instead');
assert(typeof Module['read'] == 'undefined', 'Module.read option was removed');
assert(typeof Module['readAsync'] == 'undefined', 'Module.readAsync option was removed (modify readAsync in JS)');
assert(typeof Module['readBinary'] == 'undefined', 'Module.readBinary option was removed (modify readBinary in JS)');
assert(typeof Module['setWindowTitle'] == 'undefined', 'Module.setWindowTitle option was removed (modify emscripten_set_window_title in JS)');
assert(typeof Module['TOTAL_MEMORY'] == 'undefined', 'Module.TOTAL_MEMORY has been renamed Module.INITIAL_MEMORY');
legacyModuleProp('asm', 'wasmExports');
legacyModuleProp('readAsync', 'readAsync');
legacyModuleProp('readBinary', 'readBinary');
legacyModuleProp('setWindowTitle', 'setWindowTitle');
var IDBFS = 'IDBFS is no longer included by default; build with -lidbfs.js';
var PROXYFS = 'PROXYFS is no longer included by default; build with -lproxyfs.js';
var WORKERFS = 'WORKERFS is no longer included by default; build with -lworkerfs.js';
var FETCHFS = 'FETCHFS is no longer included by default; build with -lfetchfs.js';
var ICASEFS = 'ICASEFS is no longer included by default; build with -licasefs.js';
var JSFILEFS = 'JSFILEFS is no longer included by default; build with -ljsfilefs.js';
var OPFS = 'OPFS is no longer included by default; build with -lopfs.js';

var NODEFS = 'NODEFS is no longer included by default; build with -lnodefs.js';

assert(!ENVIRONMENT_IS_WEB, 'web environment detected but not enabled at build time.  Add `web` to `-sENVIRONMENT` to enable.');

assert(!ENVIRONMENT_IS_NODE, 'node environment detected but not enabled at build time.  Add `node` to `-sENVIRONMENT` to enable.');

assert(!ENVIRONMENT_IS_SHELL, 'shell environment detected but not enabled at build time.  Add `shell` to `-sENVIRONMENT` to enable.');

// end include: shell.js

// include: preamble.js
// === Preamble library stuff ===

// Documentation for the public APIs defined in this file must be updated in:
//    site/source/docs/api_reference/preamble.js.rst
// A prebuilt local version of the documentation is available at:
//    site/build/text/docs/api_reference/preamble.js.txt
// You can also build docs locally as HTML or other formats in site/
// An online HTML version (which may be of a different version of Emscripten)
//    is up at http://kripken.github.io/emscripten-site/docs/api_reference/preamble.js.html

var wasmBinary = Module['wasmBinary'];legacyModuleProp('wasmBinary', 'wasmBinary');

if (typeof WebAssembly != 'object') {
  err('no native wasm support detected');
}

// include: base64Utils.js
// Converts a string of base64 into a byte array (Uint8Array).
function intArrayFromBase64(s) {

  var decoded = atob(s);
  var bytes = new Uint8Array(decoded.length);
  for (var i = 0 ; i < decoded.length ; ++i) {
    bytes[i] = decoded.charCodeAt(i);
  }
  return bytes;
}

// If filename is a base64 data URI, parses and returns data (Buffer on node,
// Uint8Array otherwise). If filename is not a base64 data URI, returns undefined.
function tryParseAsDataURI(filename) {
  if (!isDataURI(filename)) {
    return;
  }

  return intArrayFromBase64(filename.slice(dataURIPrefix.length));
}
// end include: base64Utils.js
// Wasm globals

var wasmMemory;

//========================================
// Runtime essentials
//========================================

// whether we are quitting the application. no code should run after this.
// set in exit() and abort()
var ABORT = false;

// set by exit() and abort().  Passed to 'onExit' handler.
// NOTE: This is also used as the process return code code in shell environments
// but only when noExitRuntime is false.
var EXITSTATUS;

// In STRICT mode, we only define assert() when ASSERTIONS is set.  i.e. we
// don't define it at all in release modes.  This matches the behaviour of
// MINIMAL_RUNTIME.
// TODO(sbc): Make this the default even without STRICT enabled.
/** @type {function(*, string=)} */
function assert(condition, text) {
  if (!condition) {
    abort('Assertion failed' + (text ? ': ' + text : ''));
  }
}

// We used to include malloc/free by default in the past. Show a helpful error in
// builds with assertions.

// Memory management

var HEAP,
/** @type {!Int8Array} */
  HEAP8,
/** @type {!Uint8Array} */
  HEAPU8,
/** @type {!Int16Array} */
  HEAP16,
/** @type {!Uint16Array} */
  HEAPU16,
/** @type {!Int32Array} */
  HEAP32,
/** @type {!Uint32Array} */
  HEAPU32,
/** @type {!Float32Array} */
  HEAPF32,
/* BigInt64Array type is not correctly defined in closure
/** not-@type {!BigInt64Array} */
  HEAP64,
/* BigUint64Array type is not correctly defined in closure
/** not-t@type {!BigUint64Array} */
  HEAPU64,
/** @type {!Float64Array} */
  HEAPF64;

// include: runtime_shared.js
function updateMemoryViews() {
  var b = wasmMemory.buffer;
  Module['HEAP8'] = HEAP8 = new Int8Array(b);
  Module['HEAP16'] = HEAP16 = new Int16Array(b);
  Module['HEAPU8'] = HEAPU8 = new Uint8Array(b);
  Module['HEAPU16'] = HEAPU16 = new Uint16Array(b);
  Module['HEAP32'] = HEAP32 = new Int32Array(b);
  Module['HEAPU32'] = HEAPU32 = new Uint32Array(b);
  Module['HEAPF32'] = HEAPF32 = new Float32Array(b);
  Module['HEAPF64'] = HEAPF64 = new Float64Array(b);
  Module['HEAP64'] = HEAP64 = new BigInt64Array(b);
  Module['HEAPU64'] = HEAPU64 = new BigUint64Array(b);
}

// end include: runtime_shared.js
assert(!Module['STACK_SIZE'], 'STACK_SIZE can no longer be set at runtime.  Use -sSTACK_SIZE at link time')

assert(typeof Int32Array != 'undefined' && typeof Float64Array !== 'undefined' && Int32Array.prototype.subarray != undefined && Int32Array.prototype.set != undefined,
       'JS engine does not provide full typed array support');

// If memory is defined in wasm, the user can't provide it, or set INITIAL_MEMORY
assert(!Module['wasmMemory'], 'Use of `wasmMemory` detected.  Use -sIMPORTED_MEMORY to define wasmMemory externally');
assert(!Module['INITIAL_MEMORY'], 'Detected runtime INITIAL_MEMORY setting.  Use -sIMPORTED_MEMORY to define wasmMemory dynamically');

// include: runtime_stack_check.js
// Initializes the stack cookie. Called at the startup of main and at the startup of each thread in pthreads mode.
function writeStackCookie() {
  var max = _emscripten_stack_get_end();
  assert((max & 3) == 0);
  // If the stack ends at address zero we write our cookies 4 bytes into the
  // stack.  This prevents interference with SAFE_HEAP and ASAN which also
  // monitor writes to address zero.
  if (max == 0) {
    max += 4;
  }
  // The stack grow downwards towards _emscripten_stack_get_end.
  // We write cookies to the final two words in the stack and detect if they are
  // ever overwritten.
  HEAPU32[((max)/4)] = 0x02135467;
  HEAPU32[(((max)+(4))/4)] = 0x89BACDFE;
  // Also test the global address 0 for integrity.
  HEAPU32[((0)/4)] = 1668509029;
}

function checkStackCookie() {
  if (ABORT) return;
  var max = _emscripten_stack_get_end();
  // See writeStackCookie().
  if (max == 0) {
    max += 4;
  }
  var cookie1 = HEAPU32[((max)/4)];
  var cookie2 = HEAPU32[(((max)+(4))/4)];
  if (cookie1 != 0x02135467 || cookie2 != 0x89BACDFE) {
    abort(`Stack overflow! Stack cookie has been overwritten at ${ptrToString(max)}, expected hex dwords 0x89BACDFE and 0x2135467, but received ${ptrToString(cookie2)} ${ptrToString(cookie1)}`);
  }
  // Also test the global address 0 for integrity.
  if (HEAPU32[((0)/4)] != 0x63736d65 /* 'emsc' */) {
    abort('Runtime error: The application has corrupted its heap memory area (address zero)!');
  }
}
// end include: runtime_stack_check.js
var __ATPRERUN__  = []; // functions called before the runtime is initialized
var __ATINIT__    = []; // functions called during startup
var __ATMAIN__    = []; // functions called when main() is to be run
var __ATEXIT__    = []; // functions called during shutdown
var __ATPOSTRUN__ = []; // functions called after the main() is called

var runtimeInitialized = false;

function preRun() {
  if (Module['preRun']) {
    if (typeof Module['preRun'] == 'function') Module['preRun'] = [Module['preRun']];
    while (Module['preRun'].length) {
      addOnPreRun(Module['preRun'].shift());
    }
  }
  callRuntimeCallbacks(__ATPRERUN__);
}

function initRuntime() {
  assert(!runtimeInitialized);
  runtimeInitialized = true;

  checkStackCookie();

  SOCKFS.root = FS.mount(SOCKFS, {}, null);

if (!Module['noFSInit'] && !FS.initialized)
  FS.init();
FS.ignorePermissions = false;

TTY.init();
PIPEFS.root = FS.mount(PIPEFS, {}, null);
  callRuntimeCallbacks(__ATINIT__);
}

function preMain() {
  checkStackCookie();
  
  callRuntimeCallbacks(__ATMAIN__);
}

function postRun() {
  checkStackCookie();

  if (Module['postRun']) {
    if (typeof Module['postRun'] == 'function') Module['postRun'] = [Module['postRun']];
    while (Module['postRun'].length) {
      addOnPostRun(Module['postRun'].shift());
    }
  }

  callRuntimeCallbacks(__ATPOSTRUN__);
}

function addOnPreRun(cb) {
  __ATPRERUN__.unshift(cb);
}

function addOnInit(cb) {
  __ATINIT__.unshift(cb);
}

function addOnPreMain(cb) {
  __ATMAIN__.unshift(cb);
}

function addOnExit(cb) {
}

function addOnPostRun(cb) {
  __ATPOSTRUN__.unshift(cb);
}

// include: runtime_math.js
// https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/Math/imul

// https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/Math/fround

// https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/Math/clz32

// https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/Math/trunc

assert(Math.imul, 'This browser does not support Math.imul(), build with LEGACY_VM_SUPPORT or POLYFILL_OLD_MATH_FUNCTIONS to add in a polyfill');
assert(Math.fround, 'This browser does not support Math.fround(), build with LEGACY_VM_SUPPORT or POLYFILL_OLD_MATH_FUNCTIONS to add in a polyfill');
assert(Math.clz32, 'This browser does not support Math.clz32(), build with LEGACY_VM_SUPPORT or POLYFILL_OLD_MATH_FUNCTIONS to add in a polyfill');
assert(Math.trunc, 'This browser does not support Math.trunc(), build with LEGACY_VM_SUPPORT or POLYFILL_OLD_MATH_FUNCTIONS to add in a polyfill');
// end include: runtime_math.js
// A counter of dependencies for calling run(). If we need to
// do asynchronous work before running, increment this and
// decrement it. Incrementing must happen in a place like
// Module.preRun (used by emcc to add file preloading).
// Note that you can add dependencies in preRun, even though
// it happens right before run - run will be postponed until
// the dependencies are met.
var runDependencies = 0;
var dependenciesFulfilled = null; // overridden to take different actions when all run dependencies are fulfilled
var runDependencyTracking = {};
var runDependencyWatcher = null;

function getUniqueRunDependency(id) {
  var orig = id;
  while (1) {
    if (!runDependencyTracking[id]) return id;
    id = orig + Math.random();
  }
}

function addRunDependency(id) {
  runDependencies++;

  Module['monitorRunDependencies']?.(runDependencies);

  if (id) {
    assert(!runDependencyTracking[id]);
    runDependencyTracking[id] = 1;
    if (runDependencyWatcher === null && typeof setInterval != 'undefined') {
      // Check for missing dependencies every few seconds
      runDependencyWatcher = setInterval(() => {
        if (ABORT) {
          clearInterval(runDependencyWatcher);
          runDependencyWatcher = null;
          return;
        }
        var shown = false;
        for (var dep in runDependencyTracking) {
          if (!shown) {
            shown = true;
            err('still waiting on run dependencies:');
          }
          err(`dependency: ${dep}`);
        }
        if (shown) {
          err('(end of list)');
        }
      }, 10000);
    }
  } else {
    err('warning: run dependency added without ID');
  }
}

function removeRunDependency(id) {
  runDependencies--;

  Module['monitorRunDependencies']?.(runDependencies);

  if (id) {
    assert(runDependencyTracking[id]);
    delete runDependencyTracking[id];
  } else {
    err('warning: run dependency removed without ID');
  }
  if (runDependencies == 0) {
    if (runDependencyWatcher !== null) {
      clearInterval(runDependencyWatcher);
      runDependencyWatcher = null;
    }
    if (dependenciesFulfilled) {
      var callback = dependenciesFulfilled;
      dependenciesFulfilled = null;
      callback(); // can add another dependenciesFulfilled
    }
  }
}

/** @param {string|number=} what */
function abort(what) {
  Module['onAbort']?.(what);

  what = 'Aborted(' + what + ')';
  // TODO(sbc): Should we remove printing and leave it up to whoever
  // catches the exception?
  err(what);

  ABORT = true;

  if (what.indexOf('RuntimeError: unreachable') >= 0) {
    what += '. "unreachable" may be due to ASYNCIFY_STACK_SIZE not being large enough (try increasing it)';
  }

  // Use a wasm runtime error, because a JS error might be seen as a foreign
  // exception, which means we'd run destructors on it. We need the error to
  // simply make the program stop.
  // FIXME This approach does not work in Wasm EH because it currently does not assume
  // all RuntimeErrors are from traps; it decides whether a RuntimeError is from
  // a trap or not based on a hidden field within the object. So at the moment
  // we don't have a way of throwing a wasm trap from JS. TODO Make a JS API that
  // allows this in the wasm spec.

  // Suppress closure compiler warning here. Closure compiler's builtin extern
  // definition for WebAssembly.RuntimeError claims it takes no arguments even
  // though it can.
  // TODO(https://github.com/google/closure-compiler/pull/3913): Remove if/when upstream closure gets fixed.
  /** @suppress {checkTypes} */
  var e = new WebAssembly.RuntimeError(what);

  readyPromiseReject(e);
  // Throw the error whether or not MODULARIZE is set because abort is used
  // in code paths apart from instantiation where an exception is expected
  // to be thrown when abort is called.
  throw e;
}

// include: memoryprofiler.js
// end include: memoryprofiler.js
// include: URIUtils.js
// Prefix of data URIs emitted by SINGLE_FILE and related options.
var dataURIPrefix = 'data:application/octet-stream;base64,';

/**
 * Indicates whether filename is a base64 data URI.
 * @noinline
 */
var isDataURI = (filename) => filename.startsWith(dataURIPrefix);

/**
 * Indicates whether filename is delivered via file protocol (as opposed to http/https)
 * @noinline
 */
var isFileURI = (filename) => filename.startsWith('file://');
// end include: URIUtils.js
function createExportWrapper(name, nargs) {
  return (...args) => {
    assert(runtimeInitialized, `native function \`${name}\` called before runtime initialization`);
    var f = wasmExports[name];
    assert(f, `exported native function \`${name}\` not found`);
    // Only assert for too many arguments. Too few can be valid since the missing arguments will be zero filled.
    assert(args.length <= nargs, `native function \`${name}\` called with ${args.length} args but expects ${nargs}`);
    return f(...args);
  };
}

// include: runtime_exceptions.js
// end include: runtime_exceptions.js
function findWasmBinary() {
  if (Module['locateFile']) {
    var f = 'qemu-system-x86_64.wasm';
    if (!isDataURI(f)) {
      return locateFile(f);
    }
    return f;
  }
  // Use bundler-friendly `new URL(..., import.meta.url)` pattern; works in browsers too.
  return new URL('qemu-system-x86_64.wasm', import.meta.url).href;
}

var wasmBinaryFile;

function getBinarySync(file) {
  if (file == wasmBinaryFile && wasmBinary) {
    return new Uint8Array(wasmBinary);
  }
  if (readBinary) {
    return readBinary(file);
  }
  throw 'both async and sync fetching of the wasm failed';
}

async function getWasmBinary(binaryFile) {
  // If we don't have the binary yet, load it asynchronously using readAsync.
  if (!wasmBinary
      ) {
    // Fetch the binary using readAsync
    try {
      var response = await readAsync(binaryFile);
      return new Uint8Array(response);
    } catch {
      // Fall back to getBinarySync below;
    }
  }

  // Otherwise, getBinarySync should be able to get it synchronously
  return getBinarySync(binaryFile);
}

async function instantiateArrayBuffer(binaryFile, imports) {
  try {
    var binary = await getWasmBinary(binaryFile);
    var instance = await WebAssembly.instantiate(binary, imports);
    return instance;
  } catch (reason) {
    err(`failed to asynchronously prepare wasm: ${reason}`);

    // Warn on some common problems.
    if (isFileURI(wasmBinaryFile)) {
      err(`warning: Loading from a file URI (${wasmBinaryFile}) is not supported in most browsers. See https://emscripten.org/docs/getting_started/FAQ.html#how-do-i-run-a-local-webserver-for-testing-why-does-my-program-stall-in-downloading-or-preparing`);
    }
    abort(reason);
  }
}

async function instantiateAsync(binary, binaryFile, imports) {
  if (!binary &&
      typeof WebAssembly.instantiateStreaming == 'function' &&
      !isDataURI(binaryFile) &&
      typeof fetch == 'function') {
    try {
      var response = fetch(binaryFile, { credentials: 'same-origin' });
      var instantiationResult = await WebAssembly.instantiateStreaming(response, imports);
      return instantiationResult;
    } catch (reason) {
      // We expect the most common failure cause to be a bad MIME type for the binary,
      // in which case falling back to ArrayBuffer instantiation should work.
      err(`wasm streaming compile failed: ${reason}`);
      err('falling back to ArrayBuffer instantiation');
      // fall back of instantiateArrayBuffer below
    };
  }
  return instantiateArrayBuffer(binaryFile, imports);
}

function getWasmImports() {
  // instrumenting imports is used in asyncify in two ways: to add assertions
  // that check for proper import use, and for ASYNCIFY=2 we use them to set up
  // the Promise API on the import side.
  Asyncify.instrumentWasmImports(wasmImports);
  // prepare imports
  return {
    'env': wasmImports,
    'wasi_snapshot_preview1': wasmImports,
  }
}

// Create the wasm instance.
// Receives the wasm imports, returns the exports.
async function createWasm() {
  // Load the wasm module and create an instance of using native support in the JS engine.
  // handle a generated wasm instance, receiving its exports and
  // performing other necessary setup
  /** @param {WebAssembly.Module=} module*/
  function receiveInstance(instance, module) {
    wasmExports = instance.exports;

    wasmExports = Asyncify.instrumentWasmExports(wasmExports);

    wasmExports = applySignatureConversions(wasmExports);

    

    wasmMemory = wasmExports['memory'];
    
    assert(wasmMemory, 'memory not found in wasm exports');
    updateMemoryViews();

    wasmTable = wasmExports['__indirect_function_table'];
    
    assert(wasmTable, 'table not found in wasm exports');

    addOnInit(wasmExports['__wasm_call_ctors']);

    removeRunDependency('wasm-instantiate');
    return wasmExports;
  }
  // wait for the pthread pool (if any)
  addRunDependency('wasm-instantiate');

  // Prefer streaming instantiation if available.
  // Async compilation can be confusing when an error on the page overwrites Module
  // (for example, if the order of elements is wrong, and the one defining Module is
  // later), so we save Module and check it later.
  var trueModule = Module;
  function receiveInstantiationResult(result) {
    // 'result' is a ResultObject object which has both the module and instance.
    // receiveInstance() will swap in the exports (to Module.asm) so they can be called
    assert(Module === trueModule, 'the Module object should not be replaced during async compilation - perhaps the order of HTML elements is wrong?');
    trueModule = null;
    // TODO: Due to Closure regression https://github.com/google/closure-compiler/issues/3193, the above line no longer optimizes out down to the following line.
    // When the regression is fixed, can restore the above PTHREADS-enabled path.
    receiveInstance(result['instance']);
  }

  var info = getWasmImports();

  // User shell pages can write their own Module.instantiateWasm = function(imports, successCallback) callback
  // to manually instantiate the Wasm module themselves. This allows pages to
  // run the instantiation parallel to any other async startup actions they are
  // performing.
  // Also pthreads and wasm workers initialize the wasm instance through this
  // path.
  if (Module['instantiateWasm']) {
    try {
      return Module['instantiateWasm'](info, receiveInstance);
    } catch(e) {
      err(`Module.instantiateWasm callback failed with error: ${e}`);
        // If instantiation fails, reject the module ready promise.
        readyPromiseReject(e);
    }
  }

  wasmBinaryFile ??= findWasmBinary();

  try {
    var result = await instantiateAsync(wasmBinary, wasmBinaryFile, info);
    receiveInstantiationResult(result);
    return result;
  } catch (e) {
    // If instantiation fails, reject the module ready promise.
    readyPromiseReject(e);
    return;
  }
}

// include: runtime_debug.js
// Endianness check
(() => {
  var h16 = new Int16Array(1);
  var h8 = new Int8Array(h16.buffer);
  h16[0] = 0x6373;
  if (h8[0] !== 0x73 || h8[1] !== 0x63) throw 'Runtime error: expected the system to be little-endian! (Run with -sSUPPORT_BIG_ENDIAN to bypass)';
})();

if (Module['ENVIRONMENT']) {
  throw new Error('Module.ENVIRONMENT has been deprecated. To force the environment, use the ENVIRONMENT compile-time option (for example, -sENVIRONMENT=web or -sENVIRONMENT=node)');
}

function legacyModuleProp(prop, newName, incoming=true) {
  if (!Object.getOwnPropertyDescriptor(Module, prop)) {
    Object.defineProperty(Module, prop, {
      configurable: true,
      get() {
        let extra = incoming ? ' (the initial value can be provided on Module, but after startup the value is only looked for on a local variable of that name)' : '';
        abort(`\`Module.${prop}\` has been replaced by \`${newName}\`` + extra);

      }
    });
  }
}

function ignoredModuleProp(prop) {
  if (Object.getOwnPropertyDescriptor(Module, prop)) {
    abort(`\`Module.${prop}\` was supplied but \`${prop}\` not included in INCOMING_MODULE_JS_API`);
  }
}

// forcing the filesystem exports a few things by default
function isExportedByForceFilesystem(name) {
  return name === 'FS_createPath' ||
         name === 'FS_createDataFile' ||
         name === 'FS_createPreloadedFile' ||
         name === 'FS_unlink' ||
         name === 'addRunDependency' ||
         // The old FS has some functionality that WasmFS lacks.
         name === 'FS_createLazyFile' ||
         name === 'FS_createDevice' ||
         name === 'removeRunDependency';
}

/**
 * Intercept access to a global symbol.  This enables us to give informative
 * warnings/errors when folks attempt to use symbols they did not include in
 * their build, or no symbols that no longer exist.
 */
function hookGlobalSymbolAccess(sym, func) {
  if (typeof globalThis != 'undefined' && !Object.getOwnPropertyDescriptor(globalThis, sym)) {
    Object.defineProperty(globalThis, sym, {
      configurable: true,
      get() {
        func();
        return undefined;
      }
    });
  }
}

function missingGlobal(sym, msg) {
  hookGlobalSymbolAccess(sym, () => {
    warnOnce(`\`${sym}\` is not longer defined by emscripten. ${msg}`);
  });
}

missingGlobal('buffer', 'Please use HEAP8.buffer or wasmMemory.buffer');
missingGlobal('asm', 'Please use wasmExports instead');

function missingLibrarySymbol(sym) {
  hookGlobalSymbolAccess(sym, () => {
    // Can't `abort()` here because it would break code that does runtime
    // checks.  e.g. `if (typeof SDL === 'undefined')`.
    var msg = `\`${sym}\` is a library symbol and not included by default; add it to your library.js __deps or to DEFAULT_LIBRARY_FUNCS_TO_INCLUDE on the command line`;
    // DEFAULT_LIBRARY_FUNCS_TO_INCLUDE requires the name as it appears in
    // library.js, which means $name for a JS name with no prefix, or name
    // for a JS name like _name.
    var librarySymbol = sym;
    if (!librarySymbol.startsWith('_')) {
      librarySymbol = '$' + sym;
    }
    msg += ` (e.g. -sDEFAULT_LIBRARY_FUNCS_TO_INCLUDE='${librarySymbol}')`;
    if (isExportedByForceFilesystem(sym)) {
      msg += '. Alternatively, forcing filesystem support (-sFORCE_FILESYSTEM) can export this for you';
    }
    warnOnce(msg);
  });

  // Any symbol that is not included from the JS library is also (by definition)
  // not exported on the Module object.
  unexportedRuntimeSymbol(sym);
}

function unexportedRuntimeSymbol(sym) {
  if (!Object.getOwnPropertyDescriptor(Module, sym)) {
    Object.defineProperty(Module, sym, {
      configurable: true,
      get() {
        var msg = `'${sym}' was not exported. add it to EXPORTED_RUNTIME_METHODS (see the Emscripten FAQ)`;
        if (isExportedByForceFilesystem(sym)) {
          msg += '. Alternatively, forcing filesystem support (-sFORCE_FILESYSTEM) can export this for you';
        }
        abort(msg);
      }
    });
  }
}

// Used by XXXXX_DEBUG settings to output debug messages.
function dbg(...args) {
  // TODO(sbc): Make this configurable somehow.  Its not always convenient for
  // logging to show up as warnings.
  console.warn(...args);
}
// end include: runtime_debug.js
// === Body ===

var ASM_CONSTS = {
  18259947: ($0, $1, $2, $3, $4, $5, $6, $7, $8) => { const ptr = Number($0); const width = $1; const height = $2; const stride = $3; const format = $4; const x = $5; const y = $6; const w = $7; const h = $8; const doc = globalThis.document; if (!doc) { return; } const canvas = doc.getElementById('display-canvas'); if (!canvas) { return; } const state = globalThis.__qemuWasm64CanvasState || {}; globalThis.__qemuWasm64CanvasState = state; let ctx = state.ctx; if (state.canvas !== canvas || !ctx) { ctx = canvas.getContext('2d', { alpha: false }); state.canvas = canvas; state.ctx = ctx; state.imageDataCache = new Map(); } if (!ctx) { return; } if (canvas.width !== width || canvas.height !== height) { canvas.width = width; canvas.height = height; canvas.dataset.width = String(width); canvas.dataset.height = String(height); canvas.style.display = 'block'; globalThis.__qemuWasm64Canvas = canvas; state.imageDataCache = new Map(); if (globalThis.__qemuWasm64UpdateCanvasMetrics) { globalThis.__qemuWasm64UpdateCanvasMetrics(); } } if (!globalThis.__qemuWasm64ResetCanvasStats) { globalThis.__qemuWasm64ResetCanvasStats = function() { const stats = {}; stats.version = 1; stats.calls = 0; stats.pixels = 0; stats.convertMs = 0; stats.putMs = 0; stats.totalMs = 0; stats.maxMs = 0; stats.maxPixels = 0; stats.last = null; stats.recent = []; stats.buckets = {}; stats.buckets.small = {}; stats.buckets.small.calls = 0; stats.buckets.small.pixels = 0; stats.buckets.small.totalMs = 0; stats.buckets.medium = {}; stats.buckets.medium.calls = 0; stats.buckets.medium.pixels = 0; stats.buckets.medium.totalMs = 0; stats.buckets.large = {}; stats.buckets.large.calls = 0; stats.buckets.large.pixels = 0; stats.buckets.large.totalMs = 0; globalThis.__qemuWasm64CanvasStats = stats; }; } if (!globalThis.__qemuWasm64CanvasStats || globalThis.__qemuWasm64CanvasStats.version !== 1) { globalThis.__qemuWasm64ResetCanvasStats(); } const drawStart = performance.now(); const src = HEAPU8; const src32 = HEAPU32; const pixels = w * h; const cacheKey = String(w) + "x" + String(h); let cache = state.imageDataCache; if (!cache) { cache = new Map(); state.imageDataCache = cache; } let cached = cache.get(cacheKey); if (!cached) { const imageData = ctx.createImageData(w, h); cached = {}; cached.imageData = imageData; cached.rgba = imageData.data; cached.dst32 = new Uint32Array(imageData.data.buffer); cache.set(cacheKey, cached); if (cache.size > 16) { cache.delete(cache.keys().next().value); } } const rgba = cached.rgba; const dst32 = cached.dst32; const canReplaceBlackFullscreen = !!globalThis.__qemuWasm64ReplaceBlackFullscreen && x === 0 && y === 0 && w === width && h === height; let replaceBlackFullscreen = false; const heapIndex = (addr, shift) => Math.floor(addr / Math.pow(2, shift)); const aligned32 = (ptr % 4) === 0 && (stride % 4) === 0; if (canReplaceBlackFullscreen) { replaceBlackFullscreen = true; if (aligned32) { for (let row = 0; row < h && replaceBlackFullscreen; row++) { let off = heapIndex(ptr + row * stride, 2); for (let col = 0; col < w; col++, off++) { if (src32[off] & 0x00ffffff) { replaceBlackFullscreen = false; break; } } } } else { for (let row = 0; row < h && replaceBlackFullscreen; row++) { let off = ptr + row * stride; for (let col = 0; col < w; col++, off += 4) { if (src[off] || src[off + 1] || src[off + 2]) { replaceBlackFullscreen = false; break; } } } } } const convertStart = performance.now(); if (replaceBlackFullscreen) { let dst = 0; for (let row = 0; row < h; row++) { for (let col = 0; col < w; col++) { dst32[dst++] = ((row >> 5) ^ (col >> 5)) & 1 ? 0xff605030 : 0xff58482a; } } } else if (aligned32) { let dst = 0; for (let row = 0; row < h; row++) { let off = heapIndex(ptr + (y + row) * stride + x * 4, 2); for (let col = 0; col < w; col++, off++) { const pixel = src32[off]; dst32[dst++] = 0xff000000 | ((pixel >>> 16) & 0x000000ff) | (pixel & 0x0000ff00) | ((pixel & 0x000000ff) << 16); } } } else { let dst = 0; for (let row = 0; row < h; row++) { let off = ptr + (y + row) * stride + x * 4; for (let col = 0; col < w; col++, off += 4) { rgba[dst++] = src[off + 2]; rgba[dst++] = src[off + 1]; rgba[dst++] = src[off + 0]; rgba[dst++] = 255; } } } const putStart = performance.now(); ctx.putImageData(cached.imageData, x, y); const putEnd = performance.now(); const convertMs = putStart - convertStart; const putMs = putEnd - putStart; const totalMs = putEnd - drawStart; const stats = globalThis.__qemuWasm64CanvasStats; const bucketName = pixels <= 4096 ? "small" : (pixels <= 65536 ? "medium" : "large"); const bucket = stats.buckets[bucketName]; stats.calls++; stats.pixels += pixels; stats.convertMs += convertMs; stats.putMs += putMs; stats.totalMs += totalMs; if (totalMs > stats.maxMs) { stats.maxMs = totalMs; stats.maxPixels = pixels; } bucket.calls++; bucket.pixels += pixels; bucket.totalMs += totalMs; stats.last = {}; stats.last.x = x; stats.last.y = y; stats.last.w = w; stats.last.h = h; stats.last.pixels = pixels; stats.last.convertMs = convertMs; stats.last.putMs = putMs; stats.last.totalMs = totalMs; stats.last.replaceBlackFullscreen = replaceBlackFullscreen; stats.recent.push(stats.last); if (stats.recent.length > 32) { stats.recent.shift(); } globalThis.__qemuWasm64CanvasUpdates = (globalThis.__qemuWasm64CanvasUpdates || 0) + 1; const last = {}; last.width = width; last.height = height; last.format = format; last.x = x; last.y = y; last.w = w; last.h = h; last.updates = globalThis.__qemuWasm64CanvasUpdates; globalThis.__qemuWasm64CanvasLastUpdate = last; },  
 18265438: ($0, $1) => { const canvas = document.getElementById('display-canvas'); if (!globalThis.__qemuWasm64UpdateCanvasMetrics) { globalThis.__qemuWasm64UpdateCanvasMetrics = function() { const c = document.getElementById('display-canvas'); if (!c) { return; } const rect = c.getBoundingClientRect(); globalThis.__qemuWasm64CanvasClientWidth = Math.max(1, Math.round(rect.width || c.width || $0)); globalThis.__qemuWasm64CanvasClientHeight = Math.max(1, Math.round(rect.height || c.height || $1)); }; window.addEventListener('resize', globalThis.__qemuWasm64UpdateCanvasMetrics); } if (canvas) { globalThis.__qemuWasm64UpdateCanvasMetrics(); } else { globalThis.__qemuWasm64CanvasClientWidth = $0; globalThis.__qemuWasm64CanvasClientHeight = $1; } },  
 18266169: ($0) => { return globalThis.__qemuWasm64CanvasClientWidth || $0; },  
 18266228: ($0) => { return globalThis.__qemuWasm64CanvasClientHeight || $0; },  
 18266288: () => { const canvas = document.getElementById('display-canvas'); if (canvas) { canvas.addEventListener('contextmenu', function(event) { event.preventDefault(); }); canvas.addEventListener('mousedown', function() { canvas.focus(); }); } },  
 18266521: ($0, $1, $2) => { globalThis.__qemuWasm64KeyEvents = (globalThis.__qemuWasm64KeyEvents || 0) + 1; globalThis.__qemuWasm64LastKeyCode = UTF8ToString($0); globalThis.__qemuWasm64LastKeyEventType = $1; globalThis.__qemuWasm64LastKeyMapped = $2; },  
 18266749: () => { const canvas = document.getElementById('display-canvas'); if (canvas) { canvas.focus(); } },  
 18266843: ($0, $1, $2, $3, $4, $5, $6, $7, $8) => { globalThis.__qemuWasm64StartClickMetaEvents = (globalThis.__qemuWasm64StartClickMetaEvents || 0) + 1; const last = {}; last.type = $0; last.button = $1; last.buttons = $2; last.rawButtons = $3; last.buttonMask = $4; last.targetX = $5; last.targetY = $6; last.mappedX = $7; last.mappedY = $8; last.passedThrough = true; globalThis.__qemuWasm64StartClickMetaLast = last; },  
 18267216: ($0, $1, $2, $3, $4, $5, $6, $7, $8, $9, $10) => { globalThis.__qemuWasm64MouseEvents = $0; const last = {}; last.type = $1; last.button = $2; last.buttons = $3; last.rawButtons = $4; last.buttonMask = $5; last.targetX = $6; last.targetY = $7; last.mappedX = $8; last.mappedY = $9; last.movementX = 0; last.movementY = 0; last.absolute = !!$10; last.absoluteRaw = !!$10; last.warpRelative = false; last.dx = 0; last.dy = 0; last.clientWidth = globalThis.__qemuWasm64CanvasClientWidth || 0; last.clientHeight = globalThis.__qemuWasm64CanvasClientHeight || 0; globalThis.__qemuWasm64LastMouse = last; },  
 18267768: ($0, $1) => { if (globalThis.__qemuWasm64LastMouse) { globalThis.__qemuWasm64LastMouse.dx = $0; globalThis.__qemuWasm64LastMouse.dy = $1; } },  
 18267898: () => { const mode = {}; mode.forceRelative = true; mode.selectedAbsolute = false; mode.inputAbsolute = false; mode.selectOk = false; globalThis.__qemuWasm64MouseMode = mode; },  
 18268069: ($0, $1, $2) => { const mode = {}; mode.forceRelative = false; mode.selectedAbsolute = !!$0; mode.inputAbsolute = !!$1; mode.selectOk = !!$2; globalThis.__qemuWasm64MouseMode = mode; },  
 18268238: () => { return !!globalThis.__qemuWasm64ForceRelativeMouse || !!(globalThis.Module && globalThis.Module.forceRelativeMouse); },  
 18268359: () => { return !!globalThis.__qemuWasm64MouseDebug; },  
 18268407: () => { return !!globalThis.__qemuWasm64StartClickMeta || !!(globalThis.Module && globalThis.Module.startClickMeta); },  
 18268520: ($0) => { removeFunction($0); },  
 18268544: ($0, $1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14, $15) => { const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value; const url = UTF8ToString(ptrToNumber($0)); const root = globalThis.__qemuWasm64MigrationStats || (globalThis.__qemuWasm64MigrationStats = { incoming: {} }); const incoming = root.incoming[url] || (root.incoming[url] = { url, backend: 'browser-http', readOnly: true, errors: [], }); incoming.size = Number($1); incoming.hasSize = !!Number($2); incoming.offset = Number($3); incoming.chunkSize = Number($4); incoming.reads = Number($5); incoming.readBytes = Number($6); incoming.rangeFetches = Number($7); incoming.rangeBytes = Number($8); incoming.cacheHits = Number($9); incoming.cacheReadBytes = Number($10); incoming.errorCount = Number($11); incoming.totalLatencyMs = Number($12); incoming.maxLatencyMs = Number($13); incoming.async = !!Number($14); incoming.eof = !!Number($15); incoming.updatedAt = Date.now(); },  
 18269444: ($0, $1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12) => { const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value; const url = UTF8ToString(ptrToNumber($0)); const root = globalThis.__qemuWasm64BlockStats || (globalThis.__qemuWasm64BlockStats = { backends: {} }); const backend = root.backends[url] || (root.backends[url] = { url, backend: 'browser-http', readOnly: true, writes: 0, writeBytes: 0, cacheHits: 0, overlayHits: 0, errors: [], }); backend.size = Number($1); backend.chunkSize = Number($2); backend.reads = Number($3); backend.readBytes = Number($4); backend.rangeFetches = Number($5); backend.rangeBytes = Number($6); backend.errorCount = Number($7); backend.totalLatencyMs = Number($8); backend.maxLatencyMs = Number($9); backend.p50Ms = Number($10); backend.p90Ms = Number($11); backend.async = !!Number($12); backend.inflight = 0; backend.updatedAt = Date.now(); },  
 18270292: ($0, $1, $2, $3) => { const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value; const url = UTF8ToString(ptrToNumber($0)); const from = Number($1); const len = Number($2); const dst = ptrToNumber($3); const to = from + len - 1; const startedAt = performance.now(); const root = globalThis.__qemuWasm64BlockWorkerStats || (globalThis.__qemuWasm64BlockWorkerStats = { backends: {} }); const backend = root.backends[url] || (root.backends[url] = { url, backend: 'browser-http', readOnly: true, reads: 0, readBytes: 0, rangeFetches: 0, rangeBytes: 0, inflight: 0, errors: [], recentRanges: [], }); backend.inflight++; try { const xhr = new XMLHttpRequest(); xhr.open('GET', url, false); xhr.responseType = 'arraybuffer'; xhr.setRequestHeader('Range', 'bytes=' + from + '-' + to); xhr.send(null); if (xhr.status !== 206 && !(from === 0 && xhr.status >= 200 && xhr.status < 300)) { throw new Error('range failed: status=' + xhr.status + ' range=' + from + '-' + to); } const bytes = new Uint8Array(xhr.response || new ArrayBuffer(0)); if (bytes.byteLength !== len) { throw new Error('short range: got=' + bytes.byteLength + ' want=' + len); } HEAPU8.set(bytes, dst); const elapsed = performance.now() - startedAt; backend.reads++; backend.readBytes += len; backend.rangeFetches++; backend.rangeBytes += len; backend.lastLatencyMs = elapsed; backend.maxLatencyMs = Math.max(backend.maxLatencyMs || 0, elapsed); backend.recentRanges.push({ kind: 'sync-worker', from, to, bytes: len, durationMs: elapsed, at: Date.now(), }); if (backend.recentRanges.length > 64) { backend.recentRanges.shift(); } return elapsed; } catch (err) { backend.errors.push(String(err)); if (backend.errors.length > 16) { backend.errors.shift(); } return -5; } finally { backend.inflight = Math.max(0, backend.inflight - 1); } },  
 18272089: ($0, $1, $2, $3) => { const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value; const fn = globalThis.__qemuWasm64BrowserOverlayEnsure; if (typeof fn !== 'function') { return -38; } return fn( UTF8ToString(ptrToNumber($0)), UTF8ToString(ptrToNumber($1)), Number($2), Number($3) ) | 0; },  
 18272378: ($0, $1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12) => { const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value; const id = UTF8ToString(ptrToNumber($0)); const url = UTF8ToString(ptrToNumber($1)); const root = globalThis.__qemuWasm64BlockStats || (globalThis.__qemuWasm64BlockStats = { backends: {} }); const backend = root.backends[id] || (root.backends[id] = { id, backend: 'browser-overlay', readOnly: false, cacheHits: 0, errors: [], }); backend.url = url; backend.size = Number($2); backend.chunkSize = Number($3); backend.reads = Number($4); backend.readBytes = Number($5); backend.writes = Number($6); backend.writeBytes = Number($7); backend.overlayHits = Number($8); backend.rangeFetches = Number($9); backend.rangeBytes = Number($10); backend.flushes = Number($11); backend.errorCount = Number($12); backend.inflight = 0; backend.updatedAt = Date.now(); },  
 18273214: ($0, $1, $2, $3, $4) => { const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value; const id = UTF8ToString(ptrToNumber($0)); const root = globalThis.__qemuWasm64BlockStats || (globalThis.__qemuWasm64BlockStats = { backends: {} }); const backend = root.backends[id] || (root.backends[id] = { id, backend: 'browser-overlay', readOnly: false, errors: [], }); backend.totalLatencyMs = Number($1); backend.maxLatencyMs = Number($2); backend.p50Ms = Number($3); backend.p90Ms = Number($4); backend.updatedAt = Date.now(); },  
 18273731: ($0) => { const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value; const fn = globalThis.__qemuWasm64BrowserOverlayFlush; if (typeof fn !== 'function') { return -38; } return fn(UTF8ToString(ptrToNumber($0))) | 0; },  
 18273962: ($0, $1, $2, $3) => { const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value; const fn = globalThis.__qemuWasm64BrowserOverlayRead; if (typeof fn !== 'function') { return -38; } return fn( UTF8ToString(ptrToNumber($0)), Number($1), Number($2), ptrToNumber($3), HEAPU8 ) | 0; },  
 18274243: ($0, $1, $2, $3) => { const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value; const fn = globalThis.__qemuWasm64BrowserOverlayWriteChunk; if (typeof fn !== 'function') { return -38; } return fn( UTF8ToString(ptrToNumber($0)), Number($1), Number($2), ptrToNumber($3), HEAPU8 ) | 0; }
};
function qemu_input_js_stats(event,handler_id,handler_name,input_type,detail_name,detail_value,down,synced_handlers) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const stats = globalThis.__qemuWasm64QemuInputStats || (globalThis.__qemuWasm64QemuInputStats = { sent: 0, dropped: 0, syncs: 0, recentEvents: [], }); const detailName = detail_name ? UTF8ToString(pn(detail_name)) : ""; if (event === 0) { stats.sent++; const item = { kind: "send", handlerId: Number(handler_id) | 0, handlerName: handler_name ? UTF8ToString(pn(handler_name)) : "", inputType: Number(input_type) | 0, detailName, detailValue: Number(detail_value) | 0, down: Number(down) | 0, at: Date.now(), }; stats.last = item; stats.recentEvents.push(item); } else if (event === 1) { stats.dropped++; const item = { kind: "drop", inputType: Number(input_type) | 0, detailName, detailValue: Number(detail_value) | 0, down: Number(down) | 0, at: Date.now(), }; stats.lastDrop = item; stats.recentEvents.push(item); } else if (event === 2) { stats.syncs++; stats.lastSyncHandlers = Number(synced_handlers) | 0; stats.recentEvents.push({ kind: "sync", syncedHandlers: Number(synced_handlers) | 0, at: Date.now(), }); } while (stats.recentEvents.length > 64) { stats.recentEvents.shift(); } stats.updatedAt = Date.now(); }
function qemu_input_js_bool_env(name) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return 0; } return /^(1|true|yes|on)$/i.test(String(raw)) ? 1 : 0; }
function qemu_input_js_handler_stats(event,handler_id,handler_name,mask) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const stats = globalThis.__qemuWasm64QemuInputStats || (globalThis.__qemuWasm64QemuInputStats = { sent: 0, dropped: 0, syncs: 0, recentEvents: [], }); const name = handler_name ? UTF8ToString(pn(handler_name)) : ""; const item = { id: Number(handler_id) | 0, name, mask: Number(mask) >>> 0, active: Number(event) === 1, at: Date.now(), }; const handlers = stats.handlers || (stats.handlers = []); const idx = handlers.findIndex(existing => existing.id === item.id); if (Number(event) === 2) { if (idx >= 0) { handlers.splice(idx, 1); } } else if (idx >= 0) { handlers[idx] = item; } else { handlers.push(item); } stats.updatedAt = Date.now(); }
function browser_canvas_js_int_env(name) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } const value = Number(raw); if (!Number.isFinite(value) || value < 0) { return -1; } return Math.min(value, 0x7fffffff) | 0; }
function browser_canvas_js_registration_stats(event) { const stats = globalThis.__qemuWasm64CanvasRegistration || (globalThis.__qemuWasm64CanvasRegistration = { attempts: 0, noConsole: 0, noGraphic: 0, registered: 0, }); if (event === 0) { stats.attempts++; } else if (event === 1) { stats.noConsole++; } else if (event === 2) { stats.registered++; } else if (event === 3) { stats.noGraphic++; } stats.updatedAt = Date.now(); }
function browser_canvas_js_event_stats(event,width,height,x,y,w,h) { const stats = globalThis.__qemuWasm64CanvasEvents || (globalThis.__qemuWasm64CanvasEvents = { switchCalls: 0, updateCalls: 0, refreshCalls: 0, drawCalls: 0, drawSkipped: 0, placeholderSkips: 0, invalidSkips: 0, last: null, }); if (event === 0) { stats.switchCalls++; } else if (event === 1) { stats.updateCalls++; } else if (event === 2) { stats.refreshCalls++; } else if (event === 3) { stats.drawCalls++; } else if (event === 4) { stats.drawSkipped++; stats.placeholderSkips++; } else if (event === 5) { stats.drawSkipped++; stats.invalidSkips++; } stats.last = { event, width, height, x, y, w, h }; stats.updatedAt = Date.now(); }
function browser_canvas_js_pop_input(type_out,kind_out,x_out,y_out,button_out,buttons_out,down_out,dx_out,dy_out,code_out,code_cap) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const queue = globalThis.__qemuWasm64InputQueue || []; if (!queue.length) { return 0; } const env = globalThis.__qemuWasm64Env || {}; const deferMoveMs = Number(env.QEMU_WASM64_INPUT_DEFER_MOVE_BEFORE_BUTTON_MS || 0); const skipMoveBeforeButton = /^(1|true|on|yes)$/i.test(String( env.QEMU_WASM64_INPUT_SKIP_MOVE_BEFORE_BUTTON || "")); const minButtonHoldMsRaw = Number(env.QEMU_WASM64_INPUT_MIN_BUTTON_HOLD_MS || 0); const minButtonHoldMs = Number.isFinite(minButtonHoldMsRaw) && minButtonHoldMsRaw > 0 ? Math.min(minButtonHoldMsRaw, 5000) : 0; const holdState = globalThis.__qemuWasm64InputHoldState || (globalThis.__qemuWasm64InputHoldState = {}); let ev = queue[0] || {}; if (ev.type === 1 && ev.kind === 0) { let buttonIndex = -1; for (let i = 1; i < queue.length; i++) { const next = queue[i] || {}; if (next.type !== 1) { break; } if (next.kind === 1 || next.kind === 2) { buttonIndex = i; break; } } if (buttonIndex > 0 && skipMoveBeforeButton) { queue.splice(0, buttonIndex); ev = queue.shift() || {}; } else if (Number.isFinite(deferMoveMs) && deferMoveMs > 0 && Date.now() - Number(ev.at || 0) < deferMoveMs) { return 0; } else { ev = queue.shift() || {}; } } else { ev = queue.shift() || {}; } if (minButtonHoldMs > 0 && ev.type === 1 && ev.kind === 2) { const key = String(Number(ev.button) | 0); const downAt = Number(holdState[key] || 0); if (downAt > 0 && Date.now() - downAt < minButtonHoldMs) { queue.unshift(ev); return 0; } delete holdState[key]; } if (minButtonHoldMs > 0 && ev.type === 1 && ev.kind === 1) { holdState[String(Number(ev.button) | 0)] = Date.now(); } const typePtr = pn(type_out); const kindPtr = pn(kind_out); const xPtr = pn(x_out); const yPtr = pn(y_out); const buttonPtr = pn(button_out); const buttonsPtr = pn(buttons_out); const downPtr = pn(down_out); const dxPtr = pn(dx_out); const dyPtr = pn(dy_out); const codePtr = pn(code_out); const cap = Math.max(0, Number(code_cap) | 0); const code = String(ev.code || ""); HEAP32[Math.floor(typePtr / 4)] = ev.type | 0; HEAP32[Math.floor(kindPtr / 4)] = ev.kind | 0; HEAP32[Math.floor(xPtr / 4)] = ev.x | 0; HEAP32[Math.floor(yPtr / 4)] = ev.y | 0; HEAP32[Math.floor(buttonPtr / 4)] = ev.button | 0; HEAP32[Math.floor(buttonsPtr / 4)] = ev.buttons | 0; HEAP32[Math.floor(downPtr / 4)] = ev.down ? 1 : 0; HEAPF64[Math.floor(dxPtr / 8)] = Number(ev.deltaX || 0); HEAPF64[Math.floor(dyPtr / 8)] = Number(ev.deltaY || 0); if (cap > 0) { const n = Math.min(cap - 1, code.length); for (let i = 0; i < n; i++) { HEAPU8[codePtr + i] = code.charCodeAt(i) & 0xff; } HEAPU8[codePtr + n] = 0; } const stats = globalThis.__qemuWasm64InputStats || (globalThis.__qemuWasm64InputStats = { queued: 0, drained: 0 }); stats.queued = queue.length; stats.drained = (stats.drained || 0) + 1; stats.last = ev; stats.updatedAt = Date.now(); return 1; }
function browser_canvas_js_publish_input_stats(mouse_events) { const stats = globalThis.__qemuWasm64InputStats || (globalThis.__qemuWasm64InputStats = {}); stats.mouseEvents = Number(mouse_events); stats.queued = (globalThis.__qemuWasm64InputQueue || []).length; stats.updatedAt = Date.now(); if (typeof postMessage === 'function') { postMessage({ type: 'stats', stats: { input: stats } }); } }
function browser_canvas_js_publish_drain_stats(limit,drained) { const stats = globalThis.__qemuWasm64InputStats || (globalThis.__qemuWasm64InputStats = {}); stats.drainCalls = (stats.drainCalls || 0) + 1; stats.lastDrainLimit = Number(limit); stats.lastDrainCount = Number(drained); stats.queued = (globalThis.__qemuWasm64InputQueue || []).length; stats.updatedAt = Date.now(); }
function browser_canvas_js_update(surface,width,height,stride,format,x,y,w,h) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const ptr = pn(surface); const canvas = globalThis.__qemuWasm64DisplayCanvas; if (!canvas) { if (!globalThis.__qemuWasm64CanvasMissingReported && typeof postMessage === 'function') { globalThis.__qemuWasm64CanvasMissingReported = true; postMessage({ type: 'error', message: 'browser-canvas requires a transferred OffscreenCanvas', }); } return; } const state = globalThis.__qemuWasm64CanvasState || {}; globalThis.__qemuWasm64CanvasState = state; let ctx = state.ctx; if (state.canvas !== canvas || !ctx) { ctx = canvas.getContext('2d', { alpha: false }); state.canvas = canvas; state.ctx = ctx; state.imageDataCache = new Map(); } if (!ctx) { return; } if (canvas.width !== width || canvas.height !== height) { canvas.width = width; canvas.height = height; state.imageDataCache = new Map(); if (typeof postMessage === 'function') { postMessage({ type: 'display.resize', width, height }); } } if (!globalThis.__qemuWasm64CanvasStats || globalThis.__qemuWasm64CanvasStats.version !== 2) { globalThis.__qemuWasm64CanvasStats = { version: 2, calls: 0, pixels: 0, convertMs: 0, putMs: 0, totalMs: 0, maxMs: 0, maxPixels: 0, last: null, recent: [], updatedAt: 0, }; } const drawStart = performance.now(); const src = HEAPU8; const src32 = HEAPU32; const pixels = w * h; const cacheKey = String(w) + 'x' + String(h); let cache = state.imageDataCache; if (!cache) { cache = new Map(); state.imageDataCache = cache; } let cached = cache.get(cacheKey); if (!cached) { const imageData = ctx.createImageData(w, h); cached = { imageData, rgba: imageData.data, dst32: new Uint32Array(imageData.data.buffer), }; cache.set(cacheKey, cached); if (cache.size > 16) { cache.delete(cache.keys().next().value); } } const rgba = cached.rgba; const dst32 = cached.dst32; const aligned32 = (ptr % 4) === 0 && (stride % 4) === 0; const convertStart = performance.now(); if (aligned32) { let dst = 0; for (let row = 0; row < h; row++) { let off = Math.floor((ptr + (y + row) * stride + x * 4) / 4); for (let col = 0; col < w; col++, off++) { const pixel = src32[off]; dst32[dst++] = 0xff000000 | ((pixel >>> 16) & 0x000000ff) | (pixel & 0x0000ff00) | ((pixel & 0x000000ff) << 16); } } } else { let dst = 0; for (let row = 0; row < h; row++) { let off = ptr + (y + row) * stride + x * 4; for (let col = 0; col < w; col++, off += 4) { rgba[dst++] = src[off + 2]; rgba[dst++] = src[off + 1]; rgba[dst++] = src[off]; rgba[dst++] = 255; } } } const putStart = performance.now(); ctx.putImageData(cached.imageData, x, y); const putEnd = performance.now(); const stats = globalThis.__qemuWasm64CanvasStats; const convertMs = putStart - convertStart; const putMs = putEnd - putStart; const totalMs = putEnd - drawStart; stats.calls++; stats.pixels += pixels; stats.convertMs += convertMs; stats.putMs += putMs; stats.totalMs += totalMs; if (totalMs > stats.maxMs) { stats.maxMs = totalMs; stats.maxPixels = pixels; } stats.last = { width, height, format, x, y, w, h, pixels, convertMs, putMs, totalMs }; stats.recent.push(stats.last); if (stats.recent.length > 32) { stats.recent.shift(); } stats.updatedAt = Date.now(); globalThis.__qemuWasm64CanvasUpdates = (globalThis.__qemuWasm64CanvasUpdates || 0) + 1; globalThis.__qemuWasm64CanvasLastUpdate = { width, height, format, x, y, w, h, updates: globalThis.__qemuWasm64CanvasUpdates, }; if (typeof postMessage === 'function' && (!state.lastStatsPostAt || Date.now() - state.lastStatsPostAt > 500)) { state.lastStatsPostAt = Date.now(); postMessage({ type: 'stats', stats: { canvas: stats } }); } }
function browser_tcg_exec_trace_stats(event,start_pc,tb_pc,tb_ptr,ret,post_pc,tb_exit) { const toNumber = value => typeof value === 'bigint' ? Number(value) : value; const toHex = (value, bits = 0) => { let raw = typeof value === 'bigint' ? value : BigInt(Number(value) >>> 0); if (bits > 0) { const mask = (1n << BigInt(bits)) - 1n; raw &= mask; } return '0x' + raw.toString(16); }; const stats = globalThis.__qemuWasm64ExecTrace || (globalThis.__qemuWasm64ExecTrace = { total: 0, events: [], last: [], }); const sample = { event: Number(event) | 0, startPc: Number(toNumber(start_pc)) >>> 0, startPcHex: toHex(start_pc, 64), tbPc: Number(toNumber(tb_pc)) >>> 0, tbPcHex: toHex(tb_pc, 64), postPc: Number(toNumber(post_pc)) >>> 0, postPcHex: toHex(post_pc, 64), tbPtr: toHex(tb_ptr), ret: toHex(ret), tbExit: Number(tb_exit) | 0, at: Date.now(), }; stats.total++; if (sample.event === 1) { stats.entryTotal = (stats.entryTotal || 0) + 1; const counts = stats.byStartPcHex || (stats.byStartPcHex = {}); const unique = stats.uniqueStartPcHex || 0; if (counts[sample.startPcHex] !== undefined) { counts[sample.startPcHex]++; } else if (unique < 8192) { counts[sample.startPcHex] = 1; stats.uniqueStartPcHex = unique + 1; } else { stats.droppedUniqueStartPcHex = (stats.droppedUniqueStartPcHex || 0) + 1; } } if (stats.events.length < 512) { stats.events.push(sample); } stats.last.push(sample); if (stats.last.length > 256) { stats.last.shift(); } if (!stats.firstBadPost && sample.postPc >= 0x80000000 && sample.postPc < 0xff000000) { stats.firstBadPost = sample; stats.beforeFirstBadPost = stats.previous || null; stats.beforeFirstBadPostWindow = stats.last.slice(); } stats.previous = sample; }
function browser_tcg_exec_trace_js_enabled() { const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_EXEC_TRACE; return raw && !/^(0|false|off|no)$/i.test(String(raw)) ? 1 : 0; }
function browser_tcg_exec_trace_js_all_enabled() { const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_EXEC_TRACE; return /^(all|full|2)$/i.test(String(raw || "")) ? 1 : 0; }
function browser_tcg_exec_js_int_env(name) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } const value = Number(raw); if (!Number.isFinite(value) || value < 0) { return -1; } return Math.min(value, 0x7fffffff) | 0; }
function browser_tcg_exec_js_number_env(name) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } const value = Number(raw); if (!Number.isFinite(value) || value < 0) { return -1; } return value; }
function browser_tcg_exec_js_string_env(name,out,out_size) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || out_size <= 0) { return 0; } const text = String(raw); stringToUTF8(text, pn(out), Number(out_size) | 0); return text.length; }
function browser_tcg_short_pc_js_stats(pc,old_cflags,new_cflags,max_insns,source) { const toNumber = value => typeof value === 'bigint' ? Number(value) : value; const toHex = (value, bits = 0) => { let raw = typeof value === 'bigint' ? value : BigInt(Math.trunc(toNumber(value))); if (bits > 0) { const mask = (1n << BigInt(bits)) - 1n; raw &= mask; } return '0x' + raw.toString(16); }; const stats = globalThis.__qemuWasm64ShortPcStats || (globalThis.__qemuWasm64ShortPcStats = { total: 0, byPage: {}, last: [], }); const rawPc = typeof pc === 'bigint' ? BigInt.asUintN(64, pc) : BigInt.asUintN(64, BigInt(Math.trunc(toNumber(pc)))); const page = '0x' + (rawPc & ~0xfffn).toString(16); stats.total++; stats.byPage[page] = (stats.byPage[page] || 0) + 1; stats.last.push({ pc: toHex(pc, 64), page, oldCflags: Number(old_cflags) >>> 0, newCflags: Number(new_cflags) >>> 0, maxInsns: Number(max_insns) | 0, source: Number(source) | 0, at: Date.now(), }); if (stats.last.length > 128) { stats.last.shift(); } }
function browser_tcg_interrupt_js_stats(event,mask,handled,exception_index) { const stats = globalThis.__qemuWasm64TcgInterruptStats || (globalThis.__qemuWasm64TcgInterruptStats = { total: 0, pendingSeen: 0, targetCalls: 0, targetHandled: 0, targetIgnored: 0, recent: [], }); const names = [ 'pendingSeen', 'targetCalls', 'targetHandled', 'targetIgnored', ]; const name = names[Number(event) | 0] || 'unknown'; stats.total++; stats[name] = (stats[name] || 0) + 1; stats.last = { event: name, mask: Number(mask) | 0, handled: Number(handled) | 0, exceptionIndex: Number(exception_index) | 0, at: Date.now(), }; const env = globalThis.__qemuWasm64Env || {}; const recentTrace = /^(1|true|on|yes)$/i.test( String(env.QEMU_WASM64_INPUT_RECENT_TRACE || "")); stats.recent.push(stats.last); const maxRecent = recentTrace ? 4096 : 512; while (stats.recent.length > maxRecent) { stats.recent.shift(); } if (!stats.byMask) { stats.byMask = {}; } const key = String(Number(mask) | 0); stats.byMask[key] = (stats.byMask[key] || 0) + 1; }
function wasm64_store_mmu_trace_js_enabled() { const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_STORE_MMU_TRACE; return raw && !/^(0|false|off|no)$/i.test(String(raw)) ? 1 : 0; }
function wasm64_store_mmu_trace_stq_only_js_enabled() { const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_STORE_MMU_TRACE_STQ_ONLY; return raw && !/^(0|false|off|no)$/i.test(String(raw)) ? 1 : 0; }
function wasm64_store_mmu_counter_js_enabled() { const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_STORE_MMU_COUNTER; return raw && !/^(0|false|off|no)$/i.test(String(raw)) ? 1 : 0; }
function wasm64_store_mmu_counter_js_flush(calls,stb,stw,stl,stq,st16,unknown,size1,size2,size4,size8,size16,page_ram,page_mmio,page_discard,page_notdirty,page_watchpoint,page_tlb_fill,single_plain_ram,single_special,cross_plain_ram,cross_special,crosspage,tlb_fill,io_state_changed,irq_changed,exception_changed,stq_plain_ram,stq_special,stq_crosspage,flushes,last_helper,last_size,last_mmu_idx,last_class0,last_class1,last_crosspage,last_addr_low,last_ra_low) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const n = value => Number(pn(value)) || 0; const u32 = value => pn(value) >>> 0; const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.storeMmuCounter || (stats.storeMmuCounter = {}); const helperNames = [ 'helper_stb_mmu', 'helper_stw_mmu', 'helper_stl_mmu', 'helper_stq_mmu', 'helper_st16_mmu', 'unknown', ]; const className = value => { const cls = u32(value); const parts = []; if (cls & 1) { parts.push('mmio'); } if (cls & 2) { parts.push('discard'); } if (cls & 4) { parts.push('notdirty'); } if (cls & 8) { parts.push('watchpoint'); } if (cls & 16) { parts.push('ram'); } if (cls & 32) { parts.push('tlb-fill'); } return parts.join('+') || 'none'; }; root.enabled = true; root.calls = n(calls); root.byOp = { helper_stb_mmu: n(stb), helper_stw_mmu: n(stw), helper_stl_mmu: n(stl), helper_stq_mmu: n(stq), helper_st16_mmu: n(st16), unknown: n(unknown), }; root.bySize = { 1: n(size1), 2: n(size2), 4: n(size4), 8: n(size8), 16: n(size16), }; root.pageClass = { ram: n(page_ram), mmio: n(page_mmio), discard: n(page_discard), notdirty: n(page_notdirty), watchpoint: n(page_watchpoint), tlbFill: n(page_tlb_fill), }; root.pathClass = { singlePlainRam: n(single_plain_ram), singleSpecial: n(single_special), crossPlainRam: n(cross_plain_ram), crossSpecial: n(cross_special), crosspage: n(crosspage), }; root.effects = { tlbFill: n(tlb_fill), ioStateChanged: n(io_state_changed), irqChanged: n(irq_changed), exceptionChanged: n(exception_changed), }; root.stq = { plainRam: n(stq_plain_ram), special: n(stq_special), crosspage: n(stq_crosspage), }; root.flushes = n(flushes); root.last = { op: helperNames[u32(last_helper)] || 'unknown', size: u32(last_size), mmuIdx: u32(last_mmu_idx), class0: className(last_class0), class1: u32(last_crosspage) ? className(last_class1) : "", crosspage: !!u32(last_crosspage), addrLow: u32(last_addr_low), raLow: u32(last_ra_low), updatedAt: Date.now(), }; root.updatedAt = Date.now(); }
function wasm64_store_mmu_trace_js_record(op,size,addr_low,addr_high,val_low,val_high,oi,memop,mmu_idx,ra_low,ra_high,crosspage,class0,class1,flags0,flags1,lookup0,lookup1,tlb_fill0,tlb_fill1,phys0_low,phys1_low,mem_io_pc_before_low,mem_io_pc_after_low,can_do_io_before,can_do_io_after,irq_before,irq_after,exc_before,exc_after) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const u32 = value => pn(value) >>> 0; const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.storeMmuTrace || (stats.storeMmuTrace = { calls: 0, byOp: {}, byPath: {}, bySize: {}, byMmuIdx: {}, crosspage: 0, tlbFill: 0, ioStateChanged: 0, irqChanged: 0, exceptionChanged: 0, byRaLow: {}, recent: [], }); const maxRaEntries = Math.max(1, Math.min(100000, Number(env.QEMU_WASM64_STORE_MMU_TRACE_MAX_RA || 4096) || 4096)); const recentLimit = Math.max(0, Math.min(4096, Number(env.QEMU_WASM64_STORE_MMU_TRACE_RECENT_LIMIT || 128) || 128)); if (!root._raKeys) { Object.defineProperty(root, '_raKeys', { value: new Set(Object.keys(root.byRaLow || {}) .filter(key => key !== '__overflow__')), enumerable: false, }); } const className = value => { const cls = u32(value); const parts = []; if (cls & 1) { parts.push('mmio'); } if (cls & 2) { parts.push('discard'); } if (cls & 4) { parts.push('notdirty'); } if (cls & 8) { parts.push('watchpoint'); } if (cls & 16) { parts.push('ram'); } if (cls & 32) { parts.push('tlb-fill'); } return parts.join('+') || 'none'; }; const bump = (map, key) => { map[key] = (map[key] || 0) + 1; }; const opName = UTF8ToString(pn(op)); const path0 = className(class0); const path1 = u32(crosspage) ? className(class1) : ""; const path = path1 ? `${path0}|${path1}` : path0; const sample = { op: opName, size: u32(size), addrLow: u32(addr_low), addrHigh: u32(addr_high), valLow: u32(val_low), valHigh: u32(val_high), oi: u32(oi), memop: u32(memop), mmuIdx: u32(mmu_idx), raLow: u32(ra_low), raHigh: u32(ra_high), crosspage: !!u32(crosspage), path, path0, path1, flags0: u32(flags0), flags1: u32(flags1), lookupFlags0: u32(lookup0), lookupFlags1: u32(lookup1), tlbFill0: !!u32(tlb_fill0), tlbFill1: !!u32(tlb_fill1), phys0Low: u32(phys0_low), phys1Low: u32(phys1_low), memIoPcBeforeLow: u32(mem_io_pc_before_low), memIoPcAfterLow: u32(mem_io_pc_after_low), canDoIoBefore: !!u32(can_do_io_before), canDoIoAfter: !!u32(can_do_io_after), irqBefore: u32(irq_before), irqAfter: u32(irq_after), excBefore: pn(exc_before) | 0, excAfter: pn(exc_after) | 0, updatedAt: Date.now(), }; root.calls++; bump(root.byOp, opName); bump(root.byPath, path); bump(root.bySize, String(sample.size)); bump(root.byMmuIdx, String(sample.mmuIdx)); if (sample.crosspage) { root.crosspage++; } if (sample.tlbFill0 || sample.tlbFill1) { root.tlbFill++; } if (sample.memIoPcBeforeLow !== sample.memIoPcAfterLow || sample.canDoIoBefore !== sample.canDoIoAfter) { root.ioStateChanged++; } if (sample.irqBefore !== sample.irqAfter) { root.irqChanged++; } if (sample.excBefore !== sample.excAfter) { root.exceptionChanged++; } let raKey = String(sample.raLow); let raEntry = root.byRaLow[raKey]; if (!raEntry) { if (root._raKeys.size < maxRaEntries) { root._raKeys.add(raKey); raEntry = root.byRaLow[raKey] = { count: 0, byPath: {}, }; } else { root.raOverflow = (root.raOverflow || 0) + 1; raKey = '__overflow__'; raEntry = root.byRaLow[raKey] || (root.byRaLow[raKey] = { count: 0, byPath: {}, }); } } raEntry.count++; bump(raEntry.byPath, path); raEntry.last = { op: sample.op, size: sample.size, addrLow: sample.addrLow, addrHigh: sample.addrHigh, valLow: sample.valLow, valHigh: sample.valHigh, oi: sample.oi, memop: sample.memop, mmuIdx: sample.mmuIdx, path: sample.path, flags0: sample.flags0, lookupFlags0: sample.lookupFlags0, tlbFill0: sample.tlbFill0, phys0Low: sample.phys0Low, memIoPcBeforeLow: sample.memIoPcBeforeLow, memIoPcAfterLow: sample.memIoPcAfterLow, canDoIoBefore: sample.canDoIoBefore, canDoIoAfter: sample.canDoIoAfter, irqBefore: sample.irqBefore, irqAfter: sample.irqAfter, excBefore: sample.excBefore, excAfter: sample.excAfter, updatedAt: sample.updatedAt, }; root.last = sample; if (recentLimit > 0) { root.recent.push(sample); if (root.recent.length > recentLimit) { root.recent.shift(); } } }
function browser_tcg_js_int_env(name) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } const value = Number(raw); if (!Number.isFinite(value) || value < 0) { return -1; } return Math.min(value, 0x7fffffff) | 0; }
function browser_tcg_js_post_input_host_yield_interval(fallback_interval) { const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); if (!until || Date.now() > until) { return Number(fallback_interval) >>> 0; } const env = globalThis.__qemuWasm64Env || {}; const interval = Number(globalThis.__qemuWasm64TcgPostInputHostYieldInterval || env.QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL || 0); if (!Number.isFinite(interval) || interval <= 0) { return Number(fallback_interval) >>> 0; } return Math.min(interval, 10000) >>> 0; }
function browser_tcg_js_post_input_int_env(name,fallback_value) { const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); if (!until || Date.now() > until) { return Number(fallback_value) | 0; } const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return Number(fallback_value) | 0; } const value = Number(raw); if (!Number.isFinite(value) || value < 0) { return Number(fallback_value) | 0; } return Math.min(value, 0x7fffffff) | 0; }
function browser_tcg_js_post_input_active() { const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); return until && Date.now() <= until ? 1 : 0; }
function browser_tcg_js_hpet_delta_no_guest_timer_skip_active() { const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); if (!until || Date.now() > until) { return 0; } const env = globalThis.__qemuWasm64Env || {}; const isOn = value => /^(1|true|on|yes)$/i.test(String(value || "")); const legacyEnabled = isOn( env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_ALLOW_NO_GUEST_TIMER_SKIP); const stateBoundaryEnabled = isOn( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_NO_GUEST_TIMER_SKIP); if (!legacyEnabled && !stateBoundaryEnabled) { return 0; } const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const thresholdRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_NO_GUEST_TIMER_SKIP_THRESHOLD || 20); const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0 ? thresholdRaw : 20; const wasmTb = globalThis.__qemuWasm64WasmTbStats || {}; const exact = wasmTb.postdiffExactProbe || {}; const tcgStats = globalThis.__qemuWasm64TcgStats || {}; const selectedPcLoopStats = tcgStats.selectedPcLoopStats || {}; const selectedByPc = selectedPcLoopStats.byPc || {}; const pc56867d0Returns = Number( (selectedByPc.pc56867d0 && selectedByPc.pc56867d0.returns) || 0); let pc5b11ddWindowBypassHpetDelta = false; let pc56867d0PrewindowRiskBypassHpetDelta = false; let pc56867d0PrewindowRisk = false; if (stateBoundaryEnabled && isOn( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_BYPASS_MIN_EXACT)) { const preBypassPc5b11dd = Number(exact.pc5b11ddEnter || 0); const preBypassWindowMinRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MIN || 1000); const preBypassWindowMaxRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MAX || 1200); const preBypassWindowMin = Number.isFinite(preBypassWindowMinRaw) && preBypassWindowMinRaw >= 0 ? preBypassWindowMinRaw : 1000; const preBypassWindowMax = Number.isFinite(preBypassWindowMaxRaw) && preBypassWindowMaxRaw >= preBypassWindowMin ? preBypassWindowMaxRaw : 1200; pc5b11ddWindowBypassHpetDelta = preBypassPc5b11dd >= preBypassWindowMin && preBypassPc5b11dd <= preBypassWindowMax; } if (stateBoundaryEnabled && isOn( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC56867D0_PREWINDOW_RISK)) { const preRiskPc5b11dd = Number(exact.pc5b11ddEnter || 0); const preRiskPc5b1120 = Number(exact.pc5b1120Enter || 0); const preRiskWindowMinRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MIN || 1000); const preRiskWindowMin = Number.isFinite(preRiskWindowMinRaw) && preRiskWindowMinRaw >= 0 ? preRiskWindowMinRaw : 1000; const preRiskMinReturnsRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC56867D0_PREWINDOW_MIN_RETURNS || 1024); const preRiskMinReturns = Number.isFinite(preRiskMinReturnsRaw) && preRiskMinReturnsRaw >= 0 ? preRiskMinReturnsRaw : 1024; const preRiskMaxPc5b1120Raw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC56867D0_PREWINDOW_MAX_PC5B1120 || 120000); const preRiskMaxPc5b1120 = Number.isFinite(preRiskMaxPc5b1120Raw) && preRiskMaxPc5b1120Raw >= 0 ? preRiskMaxPc5b1120Raw : 120000; pc56867d0PrewindowRiskBypassHpetDelta = pc56867d0Returns >= preRiskMinReturns && preRiskPc5b11dd < preRiskWindowMin && preRiskPc5b1120 <= preRiskMaxPc5b1120; } if (hpetDelta < threshold && !pc5b11ddWindowBypassHpetDelta && !pc56867d0PrewindowRiskBypassHpetDelta) { return 0; } let reason = "hpet-delta"; if (stateBoundaryEnabled) { const minPc5510e0Raw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_MIN_PC5510E0 || 30000); const minPc5b1120Raw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_MIN_PC5B1120 || 600000); const maxPc5b11ddRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_MAX_PC5B11DD || -1); const minPc5510e0 = Number.isFinite(minPc5510e0Raw) && minPc5510e0Raw >= 0 ? minPc5510e0Raw : 30000; const minPc5b1120 = Number.isFinite(minPc5b1120Raw) && minPc5b1120Raw >= 0 ? minPc5b1120Raw : 600000; const maxPc5b11dd = Number.isFinite(maxPc5b11ddRaw) && maxPc5b11ddRaw >= 0 ? maxPc5b11ddRaw : -1; const pc5510e0 = Number(exact.pc5510e0Enter || 0); const pc5b1120 = Number(exact.pc5b1120Enter || 0); const pc5b11dd = Number(exact.pc5b11ddEnter || 0); if (isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_BOUNDARY_WINDOW_SYNC)) { const syncStats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const root = syncStats.pc56867d0PhaseSameTbBudget; if (root) { const numberEnv = (name, fallback) => { const raw = Number(env[name]); return Number.isFinite(raw) ? raw : fallback; }; const releaseMinReturns = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MIN_RETURNS", 4096)); const releaseMinPc5510e0 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MIN_PC5510E0", 0)); const releaseMaxPc5510e0 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MAX_PC5510E0", 42000)); const releaseMinPc5b1120 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MIN_PC5B1120", 60000)); const releaseMaxPc5b1120 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MAX_PC5B1120", 0)); const releaseMinPc5b11dd = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MIN_PC5B11DD", 1136)); const releaseMaxPc5b11dd = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MAX_PC5B11DD", 1399)); const releaseWindowExitReason = (() => { if (pc56867d0Returns < releaseMinReturns) { return "returns-min"; } if (pc5510e0 < releaseMinPc5510e0) { return "pc5510e0-min"; } if (releaseMaxPc5510e0 && pc5510e0 > releaseMaxPc5510e0) { return "pc5510e0-max"; } if (pc5b1120 < releaseMinPc5b1120) { return "pc5b1120-min"; } if (releaseMaxPc5b1120 && pc5b1120 > releaseMaxPc5b1120) { return "pc5b1120-max"; } if (pc5b11dd < releaseMinPc5b11dd) { return "pc5b11dd-min"; } if (releaseMaxPc5b11dd && pc5b11dd > releaseMaxPc5b11dd) { return "pc5b11dd-max"; } return ""; })(); const nowSync = Date.now(); root.boundaryWindowChecks = (root.boundaryWindowChecks || 0) + 1; root.boundaryWindowLastAt = nowSync; root.boundaryWindowLastExact = { pc5510e0, pc5b1120, pc5b11dd, }; root.boundaryWindowLastReturns = pc56867d0Returns; root.boundaryWindowLastExitReason = releaseWindowExitReason; root.boundaryWindowConfig = { releaseMinReturns, releaseMinPc5510e0, releaseMaxPc5510e0, releaseMinPc5b1120, releaseMaxPc5b1120, releaseMinPc5b11dd, releaseMaxPc5b11dd, }; if (releaseWindowExitReason) { const wasCooling = Number(root.releaseCooldownUntilCheck || 0) > 0 || Number(root.releaseCooldownUntilMs || 0) > nowSync; const hasReleaseState = wasCooling || Number(root.releaseHits || 0) > 0 || Number(root.cooldownHits || 0) > 0 || !!root.boundaryReleaseBlocked; if (hasReleaseState) { root.boundaryReleaseBlocked = true; root.boundaryReleaseBlockedReason = releaseWindowExitReason; root.boundaryReleaseBlockedAt = nowSync; root.boundaryReleaseBlockedExact = { pc5510e0, pc5b1120, pc5b11dd, }; root.boundaryReleaseBlockedReturns = pc56867d0Returns; root.boundaryWindowBlocks = (root.boundaryWindowBlocks || 0) + 1; if (wasCooling) { root.releaseCooldownUntilCheck = 0; root.releaseCooldownUntilMs = 0; root.boundaryWindowDisarms = (root.boundaryWindowDisarms || 0) + 1; } } } else { root.boundaryWindowInWindow = (root.boundaryWindowInWindow || 0) + 1; } } } const progressTargetHoldBoundary = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_HOLD_BOUNDARY || env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_HOLD); if (progressTargetHoldBoundary) { const holdStats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const holdRoot = holdStats.pc56867d0PhaseSameTbBudget || {}; if (holdRoot.progressTargetHoldActive) { const holdExact = holdRoot.progressTargetHoldExact || {}; const pulseChecksRaw = Number( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_HOLD_PULSE_CHECKS || 0); const pulseChecks = Number.isFinite(pulseChecksRaw) && pulseChecksRaw > 0 ? Math.min(pulseChecksRaw, 1000000) : 0; const pulseMaxPc5b11ddRaw = Number( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_HOLD_PULSE_MAX_PC5B11DD || 1450); const pulseMaxPc5b11dd = Number.isFinite(pulseMaxPc5b11ddRaw) && pulseMaxPc5b11ddRaw >= 0 ? pulseMaxPc5b11ddRaw : 1450; const nowHold = Date.now(); holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHold = true; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldAt = nowHold; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPc5510e0 = pc5510e0; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPc5b1120 = pc5b1120; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPc5b11dd = pc5b11dd; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldLatchedAt = holdRoot.progressTargetHoldAt || 0; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldLatchedPc5510e0 = Number(holdExact.pc5510e0 || 0); holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldLatchedPc5b1120 = Number(holdExact.pc5b1120 || 0); holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldLatchedPc5b11dd = Number(holdExact.pc5b11dd || 0); holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseChecks = pulseChecks; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseMaxPc5b11dd = pulseMaxPc5b11dd; if (pulseChecks > 0) { holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseUsed = Number(holdRoot.progressTargetHoldPulseUsed || 0); if (pc5b11dd > pulseMaxPc5b11dd) { holdRoot.progressTargetHoldPulseGuardHits = (holdRoot.progressTargetHoldPulseGuardHits || 0) + 1; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseGuard = true; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "progress-target-pulse-guard"; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; holdStats.postInputStateBoundaryNoGuestTimerSkipWaits = (holdStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowHold; return 0; } if (Number(holdRoot.progressTargetHoldPulseUsed || 0) >= pulseChecks) { holdRoot.progressTargetHoldPulseExhausted = (holdRoot.progressTargetHoldPulseExhausted || 0) + 1; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseExhausted = true; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "progress-target-pulse-exhausted"; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; holdStats.postInputStateBoundaryNoGuestTimerSkipWaits = (holdStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowHold; return 0; } holdRoot.progressTargetHoldPulseUsed = (holdRoot.progressTargetHoldPulseUsed || 0) + 1; holdRoot.progressTargetHoldPulseHits = (holdRoot.progressTargetHoldPulseHits || 0) + 1; holdRoot.progressTargetHoldPulseLastAt = nowHold; holdRoot.progressTargetHoldPulseLastExact = { pc5510e0, pc5b1120, pc5b11dd }; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseActive = true; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseUsed = holdRoot.progressTargetHoldPulseUsed || 0; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulsePc5510e0 = pc5510e0; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulsePc5b1120 = pc5b1120; holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulsePc5b11dd = pc5b11dd; } else { holdStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "progress-target-hold"; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; holdStats.postInputStateBoundaryNoGuestTimerSkipWaits = (holdStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; holdStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowHold; return 0; } } } const twoStageHandoffBoundary = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_BOUNDARY || env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF); if (twoStageHandoffBoundary) { const handoffStats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const handoffRoot = handoffStats.pc56867d0PhaseSameTbBudget || {}; const handoffNumberEnv = (name, fallback, minValue, maxValue) => { const raw = Number(env[name]); const value = Number.isFinite(raw) ? raw : fallback; return Math.min(Math.max(value, minValue), maxValue); }; const stage1ReleasePulseEnabled = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_PULSE); const stage1ReleasePulseChecks = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_PULSE_CHECKS", 0, 0, 1000000); const stage1ReleasePulseMaxPc5510e0 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_PULSE_MAX_PC5510E0", 60000, 0, 0x7fffffff); const stage1ReleasePulseMaxPc5b1120 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_PULSE_MAX_PC5B1120", 900000, 0, 0x7fffffff); const stage1ReleasePulseMaxPc5b11dd = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_PULSE_MAX_PC5B11DD", 2000, 0, 0x7fffffff); const stage1ReleaseContinueEnabled = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE); const stage1ReleaseContinueMaxChecks = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_MAX_CHECKS", 0, 0, 1000000); const stage1ReleaseContinueGraceChecks = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_GRACE_CHECKS", 0, 0, 1000000); const stage1ReleaseContinueRegraceOnProgress = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_REGRACE_ON_PROGRESS); const stage1ReleaseContinueRegraceChecks = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_REGRACE_CHECKS", stage1ReleaseContinueGraceChecks, 0, 1000000); const stage1ReleaseContinuePlateauChecks = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_PLATEAU_CHECKS", 64, 1, 1000000); const stage1ReleaseContinueMinDeltaPc5b1120 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_MIN_DELTA_PC5B1120", 1, 0, 1000000); const stage1ReleaseContinueMaxPc5510e0 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_MAX_PC5510E0", 60000, 0, 0x7fffffff); const stage1ReleaseContinueMaxPc5b1120 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_MAX_PC5B1120", 900000, 0, 0x7fffffff); const stage1ReleaseContinueMinPc5b11dd = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_MIN_PC5B11DD", 1136, 0, 0x7fffffff); const stage1ReleaseContinueMaxPc5b11dd = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_MAX_PC5B11DD", 2000, stage1ReleaseContinueMinPc5b11dd, 0x7fffffff); const stage1ReleaseContinueTargetDrainEnabled = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN); const stage1ReleaseContinueTargetDrainChecks = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_CHECKS", 0, 0, 1000000); const stage1ReleaseContinueTargetDrainSticky = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_STICKY || "1"); const stage1ReleaseContinueTargetDrainMinPc5510e0 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_MIN_PC5510E0", 0, 0, 0x7fffffff); const stage1ReleaseContinueTargetDrainMaxPc5510e0 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_MAX_PC5510E0", 60000, 0, 0x7fffffff); const stage1ReleaseContinueTargetDrainMinPc5b1120 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_MIN_PC5B1120", 240000, 0, 0x7fffffff); const stage1ReleaseContinueTargetDrainMaxPc5b1120 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_MAX_PC5B1120", 900000, stage1ReleaseContinueTargetDrainMinPc5b1120, 0x7fffffff); const stage1ReleaseContinueTargetDrainMinPc5b11dd = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_MIN_PC5B11DD", 1399, 0, 0x7fffffff); const stage1ReleaseContinueTargetDrainMaxPc5b11dd = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_MAX_PC5B11DD", 2000, stage1ReleaseContinueTargetDrainMinPc5b11dd, 0x7fffffff); const stage1ReleaseContinueTransitionExitEnabled = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT); const stage1ReleaseContinueTransitionExitMinPc5b1120 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_MIN_PC5B1120", 0, 0, 0x7fffffff); const stage1ReleaseContinueTransitionExitMinPc5b11dd = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_MIN_PC5B11DD", 1399, 0, 0x7fffffff); const stage1ReleaseContinueTransitionExitMaxPc5b11dd = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_MAX_PC5B11DD", 2000, stage1ReleaseContinueTransitionExitMinPc5b11dd, 0x7fffffff); const stage1ReleaseContinueTransitionExitRestoreHandoffActive = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_RESTORE_HANDOFF_ACTIVE); const stage1ReleaseContinueTransitionExitPostRunEnabled = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN); const stage1ReleaseContinueTransitionExitPostRunChecks = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN_CHECKS", 0, 0, 1000000); const stage1ReleaseContinueTransitionExitPostRunMaxPc5510e0 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN_MAX_PC5510E0", 60000, 0, 0x7fffffff); const stage1ReleaseContinueTransitionExitPostRunMinPc5b1120 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN_MIN_PC5B1120", 240000, 0, 0x7fffffff); const stage1ReleaseContinueTransitionExitPostRunMaxPc5b1120 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN_MAX_PC5B1120", 900000, stage1ReleaseContinueTransitionExitPostRunMinPc5b1120, 0x7fffffff); const stage1ReleaseContinueTransitionExitPostRunMinPc5b11dd = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN_MIN_PC5B11DD", 1399, 0, 0x7fffffff); const stage1ReleaseContinueTransitionExitPostRunMaxPc5b11dd = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN_MAX_PC5B11DD", 2000, stage1ReleaseContinueTransitionExitPostRunMinPc5b11dd, 0x7fffffff); const stage1ReleaseContinue1136ReleaseEnabled = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE); const stage1ReleaseContinue1136ReleaseMinPc5510e0 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_MIN_PC5510E0", 0, 0, 0x7fffffff); const stage1ReleaseContinue1136ReleaseMaxPc5510e0 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_MAX_PC5510E0", 60000, stage1ReleaseContinue1136ReleaseMinPc5510e0, 0x7fffffff); const stage1ReleaseContinue1136ReleaseMinPc5b1120 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_MIN_PC5B1120", 240000, 0, 0x7fffffff); const stage1ReleaseContinue1136ReleaseMaxPc5b1120 = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_MAX_PC5B1120", 500000, stage1ReleaseContinue1136ReleaseMinPc5b1120, 0x7fffffff); const stage1ReleaseContinue1136ReleaseMinPc5b11dd = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_MIN_PC5B11DD", 1136, 0, 0x7fffffff); const stage1ReleaseContinue1136ReleaseMaxPc5b11dd = handoffNumberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_MAX_PC5B11DD", 1136, stage1ReleaseContinue1136ReleaseMinPc5b11dd, 0x7fffffff); const stage1ReleaseContinue1136ReleaseRestoreHandoffActive = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_RESTORE_HANDOFF_ACTIVE || "1"); const stage1ReleaseContinue1136ReleaseResetStageSkips = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_RESET_STAGE_SKIPS || "1"); const stage1ReleaseContinue1136ReleaseReturnRun = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_RETURN_RUN || "1"); const stage1ReleaseContinue1136ReleaseLockoutReleaseWindow = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_LOCKOUT_RELEASE_WINDOW || "1"); const stage1ReleaseContinue1136ReleaseDirectFromWindow = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_DIRECT_FROM_WINDOW); const stage1ReleasePulse = handoffRoot.twoStageHandoffStage1ReleasePulse; if (stage1ReleasePulse && stage1ReleasePulse.active) { const nowPulse = Date.now(); const used = Number(stage1ReleasePulse.used || 0); const limit = Number(stage1ReleasePulse.checks || 0); const outOfWindow = (stage1ReleasePulse.maxPc5510e0 && pc5510e0 > stage1ReleasePulse.maxPc5510e0) || (stage1ReleasePulse.maxPc5b1120 && pc5b1120 > stage1ReleasePulse.maxPc5b1120) || (stage1ReleasePulse.maxPc5b11dd && pc5b11dd > stage1ReleasePulse.maxPc5b11dd); stage1ReleasePulse.lastAt = nowPulse; stage1ReleasePulse.lastExact = { pc5510e0, pc5b1120, pc5b11dd }; stage1ReleasePulse.lastUsed = used; stage1ReleasePulse.lastLimit = limit; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulse = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseChecks = limit; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseUsed = used; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulsePc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulsePc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulsePc5b11dd = pc5b11dd; if (outOfWindow) { stage1ReleasePulse.active = false; stage1ReleasePulse.guardStops = Number(stage1ReleasePulse.guardStops || 0) + 1; stage1ReleasePulse.guardAt = nowPulse; stage1ReleasePulse.guardExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseGuard = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-release-pulse-guard"; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits = (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowPulse; } else if (limit > 0 && used < limit) { stage1ReleasePulse.used = used + 1; stage1ReleasePulse.hits = Number(stage1ReleasePulse.hits || 0) + 1; stage1ReleasePulse.lastHitAt = nowPulse; stage1ReleasePulse.lastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseActive = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseUsed = stage1ReleasePulse.used; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-release-pulse-run"; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits = (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowPulse; return 0; } else { stage1ReleasePulse.active = false; stage1ReleasePulse.exhausted = Number(stage1ReleasePulse.exhausted || 0) + 1; stage1ReleasePulse.exhaustedAt = nowPulse; stage1ReleasePulse.exhaustedExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseExhausted = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-release-pulse-exhausted"; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits = (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowPulse; } } const stage1ReleasePostTransitionRun = handoffRoot.twoStageHandoffStage1ReleasePostTransitionRun; if (stage1ReleasePostTransitionRun && stage1ReleasePostTransitionRun.active) { const nowPostRun = Date.now(); const used = Number(stage1ReleasePostTransitionRun.used || 0); const limit = Number(stage1ReleasePostTransitionRun.checks || 0); const maxPc5510e0 = Number(stage1ReleasePostTransitionRun.maxPc5510e0 || 0); const minPc5b1120 = Number(stage1ReleasePostTransitionRun.minPc5b1120 || 0); const maxPc5b1120 = Number(stage1ReleasePostTransitionRun.maxPc5b1120 || 0); const minPc5b11dd = Number(stage1ReleasePostTransitionRun.minPc5b11dd || 0); const maxPc5b11dd = Number(stage1ReleasePostTransitionRun.maxPc5b11dd || 0); const inWindow = (!maxPc5510e0 || pc5510e0 <= maxPc5510e0) && pc5b1120 >= minPc5b1120 && (!maxPc5b1120 || pc5b1120 <= maxPc5b1120) && pc5b11dd >= minPc5b11dd && (!maxPc5b11dd || pc5b11dd <= maxPc5b11dd); stage1ReleasePostTransitionRun.lastAt = nowPostRun; stage1ReleasePostTransitionRun.lastExact = { pc5510e0, pc5b1120, pc5b11dd }; stage1ReleasePostTransitionRun.lastInWindow = inWindow; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRun = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunChecks = limit; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunUsed = used; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunInWindow = inWindow; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunPc5b11dd = pc5b11dd; if (!inWindow) { stage1ReleasePostTransitionRun.active = false; stage1ReleasePostTransitionRun.guardStops = Number(stage1ReleasePostTransitionRun.guardStops || 0) + 1; stage1ReleasePostTransitionRun.guardAt = nowPostRun; stage1ReleasePostTransitionRun.guardExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunGuard = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-release-post-transition-run-guard"; } else if (limit > 0 && used >= limit) { stage1ReleasePostTransitionRun.active = false; stage1ReleasePostTransitionRun.exhausted = Number(stage1ReleasePostTransitionRun.exhausted || 0) + 1; stage1ReleasePostTransitionRun.exhaustedAt = nowPostRun; stage1ReleasePostTransitionRun.exhaustedExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunExhausted = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-release-post-transition-run-exhausted"; } else { stage1ReleasePostTransitionRun.used = used + 1; stage1ReleasePostTransitionRun.hits = Number(stage1ReleasePostTransitionRun.hits || 0) + 1; stage1ReleasePostTransitionRun.lastHitAt = nowPostRun; stage1ReleasePostTransitionRun.lastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunActive = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunUsed = stage1ReleasePostTransitionRun.used; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-release-post-transition-run"; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits = (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowPostRun; return 0; } handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits = (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowPostRun; } const stage1ReleaseContinue = handoffRoot.twoStageHandoffStage1ReleaseContinue; if (stage1ReleaseContinue && stage1ReleaseContinue.active) { const nowContinue = Date.now(); const used = Number(stage1ReleaseContinue.used || 0); const limit = Number(stage1ReleaseContinue.maxChecks || 0); const graceLimit = Number(stage1ReleaseContinue.graceChecks || 0); const regraceChecks = Number(stage1ReleaseContinue.regraceChecks || 0); let graceUntil = Number(stage1ReleaseContinue.graceUntil || graceLimit); const plateauLimit = Number(stage1ReleaseContinue.plateauChecks || 0); const minDelta = Number(stage1ReleaseContinue.minDeltaPc5b1120 || 0); const lastPc5b1120 = Number(stage1ReleaseContinue.lastPc5b1120 || 0); const graceActive = graceUntil > 0 && used < graceUntil; const targetDrainEnabled = !!stage1ReleaseContinue.targetDrain; const targetDrainChecks = Number(stage1ReleaseContinue.targetDrainChecks || 0); const targetDrainSticky = stage1ReleaseContinue.targetDrainSticky !== false; const targetDrainMinPc5510e0 = Number(stage1ReleaseContinue.targetDrainMinPc5510e0 || 0); const targetDrainMaxPc5510e0 = Number(stage1ReleaseContinue.targetDrainMaxPc5510e0 || 0); const targetDrainMinPc5b1120 = Number(stage1ReleaseContinue.targetDrainMinPc5b1120 || 0); const targetDrainMaxPc5b1120 = Number(stage1ReleaseContinue.targetDrainMaxPc5b1120 || 0); const targetDrainMinPc5b11dd = Number(stage1ReleaseContinue.targetDrainMinPc5b11dd || 0); const targetDrainMaxPc5b11dd = Number(stage1ReleaseContinue.targetDrainMaxPc5b11dd || 0); let targetDrainUntil = Number(stage1ReleaseContinue.targetDrainUntil || 0); const targetDrainInWindow = targetDrainEnabled && targetDrainChecks > 0 && pc5510e0 >= targetDrainMinPc5510e0 && (!targetDrainMaxPc5510e0 || pc5510e0 <= targetDrainMaxPc5510e0) && pc5b1120 >= targetDrainMinPc5b1120 && (!targetDrainMaxPc5b1120 || pc5b1120 <= targetDrainMaxPc5b1120) && pc5b11dd >= targetDrainMinPc5b11dd && (!targetDrainMaxPc5b11dd || pc5b11dd <= targetDrainMaxPc5b11dd); if (targetDrainInWindow) { stage1ReleaseContinue.targetDrainHits = Number(stage1ReleaseContinue.targetDrainHits || 0) + 1; stage1ReleaseContinue.lastTargetDrainAt = nowContinue; stage1ReleaseContinue.lastTargetDrainExact = { pc5510e0, pc5b1120, pc5b11dd }; if (targetDrainSticky) { if (!stage1ReleaseContinue.targetDrainLatched) { stage1ReleaseContinue.targetDrainLatched = true; targetDrainUntil = used + targetDrainChecks; stage1ReleaseContinue.targetDrainUntil = targetDrainUntil; stage1ReleaseContinue.targetDrainArms = Number(stage1ReleaseContinue.targetDrainArms || 0) + 1; stage1ReleaseContinue.targetDrainArmedAt = nowContinue; stage1ReleaseContinue.targetDrainArmedExact = { pc5510e0, pc5b1120, pc5b11dd }; } } else { targetDrainUntil = Math.max(targetDrainUntil, used + 1); stage1ReleaseContinue.targetDrainUntil = targetDrainUntil; } } const targetDrainLatched = targetDrainSticky ? !!stage1ReleaseContinue.targetDrainLatched : targetDrainInWindow; const targetDrainActive = targetDrainEnabled && targetDrainChecks > 0 && targetDrainLatched && used < targetDrainUntil; const transitionExitEnabled = !!stage1ReleaseContinue.transitionExit; const transitionExitMinPc5b1120 = Number(stage1ReleaseContinue.transitionExitMinPc5b1120 || 0); const transitionExitMinPc5b11dd = Number(stage1ReleaseContinue.transitionExitMinPc5b11dd || 0); const transitionExitMaxPc5b11dd = Number(stage1ReleaseContinue.transitionExitMaxPc5b11dd || 0); const transitionExitInWindow = transitionExitEnabled && pc5b1120 >= transitionExitMinPc5b1120 && pc5b11dd >= transitionExitMinPc5b11dd && (!transitionExitMaxPc5b11dd || pc5b11dd <= transitionExitMaxPc5b11dd); const release1136Enabled = !!stage1ReleaseContinue.release1136; const release1136MinPc5510e0 = Number(stage1ReleaseContinue.release1136MinPc5510e0 || 0); const release1136MaxPc5510e0 = Number(stage1ReleaseContinue.release1136MaxPc5510e0 || 0); const release1136MinPc5b1120 = Number(stage1ReleaseContinue.release1136MinPc5b1120 || 0); const release1136MaxPc5b1120 = Number(stage1ReleaseContinue.release1136MaxPc5b1120 || 0); const release1136MinPc5b11dd = Number(stage1ReleaseContinue.release1136MinPc5b11dd || 0); const release1136MaxPc5b11dd = Number(stage1ReleaseContinue.release1136MaxPc5b11dd || 0); const release1136RestoreHandoffActive = stage1ReleaseContinue.release1136RestoreHandoffActive !== false; const release1136ResetStageSkips = stage1ReleaseContinue.release1136ResetStageSkips !== false; const release1136ReturnRun = stage1ReleaseContinue.release1136ReturnRun !== false; const release1136LockoutReleaseWindow = stage1ReleaseContinue.release1136LockoutReleaseWindow !== false; const release1136InWindow = release1136Enabled && targetDrainActive && pc5510e0 >= release1136MinPc5510e0 && (!release1136MaxPc5510e0 || pc5510e0 <= release1136MaxPc5510e0) && pc5b1120 >= release1136MinPc5b1120 && (!release1136MaxPc5b1120 || pc5b1120 <= release1136MaxPc5b1120) && pc5b11dd >= release1136MinPc5b11dd && (!release1136MaxPc5b11dd || pc5b11dd <= release1136MaxPc5b11dd); const counterProgress = pc5b1120 >= (lastPc5b1120 + Math.max(0, minDelta)); const progress = graceActive || targetDrainActive || counterProgress; const plateau = progress ? 0 : Number(stage1ReleaseContinue.plateau || 0) + 1; const outOfWindow = (stage1ReleaseContinue.maxPc5510e0 && pc5510e0 > stage1ReleaseContinue.maxPc5510e0) || (stage1ReleaseContinue.maxPc5b1120 && pc5b1120 > stage1ReleaseContinue.maxPc5b1120) || (stage1ReleaseContinue.minPc5b11dd && pc5b11dd < stage1ReleaseContinue.minPc5b11dd) || (stage1ReleaseContinue.maxPc5b11dd && pc5b11dd > stage1ReleaseContinue.maxPc5b11dd); stage1ReleaseContinue.lastAt = nowContinue; stage1ReleaseContinue.lastExact = { pc5510e0, pc5b1120, pc5b11dd }; if (counterProgress && stage1ReleaseContinue.regraceOnProgress && regraceChecks > 0) { graceUntil = Math.max(graceUntil, used + regraceChecks); stage1ReleaseContinue.graceUntil = graceUntil; stage1ReleaseContinue.regrants = Number(stage1ReleaseContinue.regrants || 0) + 1; stage1ReleaseContinue.lastRegrantAt = nowContinue; stage1ReleaseContinue.lastRegrantExact = { pc5510e0, pc5b1120, pc5b11dd }; } stage1ReleaseContinue.lastUsed = used; stage1ReleaseContinue.lastLimit = limit; stage1ReleaseContinue.lastGraceUntil = graceUntil; stage1ReleaseContinue.lastGraceActive = graceActive; stage1ReleaseContinue.lastTargetDrainInWindow = targetDrainInWindow; stage1ReleaseContinue.lastTargetDrainActive = targetDrainActive; stage1ReleaseContinue.lastTargetDrainLatched = targetDrainLatched; stage1ReleaseContinue.lastTargetDrainUntil = targetDrainUntil; stage1ReleaseContinue.last1136ReleaseInWindow = release1136InWindow; stage1ReleaseContinue.lastCounterProgress = counterProgress; stage1ReleaseContinue.lastProgress = progress; stage1ReleaseContinue.plateau = plateau; if (counterProgress) { stage1ReleaseContinue.lastPc5b1120 = pc5b1120; stage1ReleaseContinue.maxSeenPc5b1120 = Math.max(Number(stage1ReleaseContinue.maxSeenPc5b1120 || 0), pc5b1120); } handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueMaxChecks = limit; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueUsed = used; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueGraceChecks = graceLimit; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueGraceUntil = graceUntil; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueGraceActive = graceActive; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueRegraceChecks = regraceChecks; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueRegrants = Number(stage1ReleaseContinue.regrants || 0); handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrain = targetDrainEnabled; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainChecks = targetDrainChecks; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainSticky = targetDrainSticky; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainInWindow = targetDrainInWindow; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainActive = targetDrainActive; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainLatched = targetDrainLatched; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainUntil = targetDrainUntil; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainHits = Number(stage1ReleaseContinue.targetDrainHits || 0); handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainArms = Number(stage1ReleaseContinue.targetDrainArms || 0); handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePlateauChecks = plateauLimit; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePlateau = plateau; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueCounterProgress = counterProgress; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueProgress = progress; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExit = transitionExitEnabled; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExitInWindow = transitionExitInWindow; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136Release = release1136Enabled; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseInWindow = release1136InWindow; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseRestoreHandoffActive = release1136RestoreHandoffActive; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseResetStageSkips = release1136ResetStageSkips; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseReturnRun = release1136ReturnRun; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseLockoutReleaseWindow = release1136LockoutReleaseWindow; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePc5b11dd = pc5b11dd; if (transitionExitInWindow) { stage1ReleaseContinue.active = false; stage1ReleaseContinue.transitionExits = Number(stage1ReleaseContinue.transitionExits || 0) + 1; stage1ReleaseContinue.transitionExitAt = nowContinue; stage1ReleaseContinue.transitionExitExact = { pc5510e0, pc5b1120, pc5b11dd }; if (stage1ReleaseContinue.transitionExitRestoreHandoffActive) { handoffRoot.twoStageHandoffActive = true; handoffRoot.twoStageHandoffStage = "stage1-release-transition-exit"; handoffRoot.twoStageHandoffAt = nowContinue; handoffRoot.twoStageHandoffExact = { pc5510e0, pc5b1120, pc5b11dd }; } if (stage1ReleaseContinue.transitionExitPostRun && Number(stage1ReleaseContinue.transitionExitPostRunChecks || 0) > 0) { const postRun = handoffRoot.twoStageHandoffStage1ReleasePostTransitionRun || (handoffRoot.twoStageHandoffStage1ReleasePostTransitionRun = {}); postRun.active = true; postRun.checks = Number(stage1ReleaseContinue.transitionExitPostRunChecks || 0); postRun.used = 0; postRun.armedAt = nowContinue; postRun.armedExact = { pc5510e0, pc5b1120, pc5b11dd }; postRun.maxPc5510e0 = Number(stage1ReleaseContinue.transitionExitPostRunMaxPc5510e0 || 0); postRun.minPc5b1120 = Number(stage1ReleaseContinue.transitionExitPostRunMinPc5b1120 || 0); postRun.maxPc5b1120 = Number(stage1ReleaseContinue.transitionExitPostRunMaxPc5b1120 || 0); postRun.minPc5b11dd = Number(stage1ReleaseContinue.transitionExitPostRunMinPc5b11dd || 0); postRun.maxPc5b11dd = Number(stage1ReleaseContinue.transitionExitPostRunMaxPc5b11dd || 0); postRun.arms = Number(postRun.arms || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunArmed = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunChecks = postRun.checks; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunPc5b11dd = pc5b11dd; } handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExitHit = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExitRestoreHandoffActive = !!stage1ReleaseContinue.transitionExitRestoreHandoffActive; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-release-continue-transition-exit"; } else if (release1136InWindow) { stage1ReleaseContinue.active = false; stage1ReleaseContinue.release1136Hits = Number(stage1ReleaseContinue.release1136Hits || 0) + 1; stage1ReleaseContinue.release1136At = nowContinue; stage1ReleaseContinue.release1136Exact = { pc5510e0, pc5b1120, pc5b11dd }; if (release1136RestoreHandoffActive) { handoffRoot.twoStageHandoffActive = true; handoffRoot.twoStageHandoffStage = "stage1-release-continue-1136-release"; handoffRoot.twoStageHandoffAt = nowContinue; handoffRoot.twoStageHandoffExact = { pc5510e0, pc5b1120, pc5b11dd }; if (release1136ResetStageSkips) { handoffRoot.twoStageHandoffStage1Skips = 0; handoffRoot.twoStageHandoffStage2Skips = 0; handoffRoot.twoStageHandoffStage2PlateauChecks = 0; } if (release1136LockoutReleaseWindow) { handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockout = true; handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockoutAt = nowContinue; handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockoutExact = { pc5510e0, pc5b1120, pc5b11dd }; } } handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseHit = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-release-continue-1136-release"; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits = (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowContinue; if (release1136ReturnRun) { return 0; } } else if (outOfWindow) { stage1ReleaseContinue.active = false; stage1ReleaseContinue.guardStops = Number(stage1ReleaseContinue.guardStops || 0) + 1; stage1ReleaseContinue.guardAt = nowContinue; stage1ReleaseContinue.guardExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueGuard = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-release-continue-guard"; } else if (limit > 0 && used >= limit) { stage1ReleaseContinue.active = false; stage1ReleaseContinue.exhausted = Number(stage1ReleaseContinue.exhausted || 0) + 1; stage1ReleaseContinue.exhaustedAt = nowContinue; stage1ReleaseContinue.exhaustedExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueExhausted = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-release-continue-exhausted"; } else if (!graceActive && !targetDrainActive && plateauLimit > 0 && plateau >= plateauLimit) { stage1ReleaseContinue.active = false; stage1ReleaseContinue.plateauStops = Number(stage1ReleaseContinue.plateauStops || 0) + 1; stage1ReleaseContinue.plateauStopAt = nowContinue; stage1ReleaseContinue.plateauStopExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePlateauStop = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-release-continue-plateau"; } else { stage1ReleaseContinue.used = used + 1; stage1ReleaseContinue.hits = Number(stage1ReleaseContinue.hits || 0) + 1; stage1ReleaseContinue.lastHitAt = nowContinue; stage1ReleaseContinue.lastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueActive = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueUsed = stage1ReleaseContinue.used; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = targetDrainActive ? "stage1-release-continue-target-drain-run" : graceActive ? "stage1-release-continue-grace-run" : "stage1-release-continue-run"; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits = (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowContinue; return 0; } handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits = (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowContinue; } if (handoffRoot.twoStageHandoffActive) { const numberEnv = (name, fallback, minValue, maxValue) => { const raw = Number(env[name]); const value = Number.isFinite(raw) ? raw : fallback; return Math.min(Math.max(value, minValue), maxValue); }; const stage1MinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_MIN_PC5B11DD", 1136, 0, 0x7fffffff); const stage1StopPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_STOP_PC5B11DD", 1399, stage1MinPc5b11dd, 0x7fffffff); const stage1StopPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_STOP_PC5B1120", 90000, 0, 0x7fffffff); const stage1MaxSkips = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_MAX_SKIPS", 512, 0, 0x7fffffff); const stage2MaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE2_MAX_PC5B11DD", 1450, stage1StopPc5b11dd, 0x7fffffff); const stage2MaxSkips = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE2_MAX_SKIPS", 0, 0, 0x7fffffff); const stage2AdaptiveDecay = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE2_ADAPTIVE_DECAY); const stage2PlateauChecks = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE2_PLATEAU_CHECKS", 64, 1, 0x7fffffff); const stage2DecayMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE2_DECAY_MIN_PC5B11DD", stage1StopPc5b11dd, stage1StopPc5b11dd, 0x7fffffff); const recentMax = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_RECENT_MAX", 32, 0, 512); const stage1CapRecentMax = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_CAP_RECENT_MAX", 0, 0, 512); const stage1TargetHoldEnabled = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD); const stage1TargetHoldPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PC5B1120", 650000, 0, 0x7fffffff); const stage1TargetHoldMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_MAX_PC5B11DD", 1136, stage1MinPc5b11dd, 0x7fffffff); const stage1TargetHoldSkipBurst = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_SKIP_BURST", 4096, 0, 1000000); const stage1TargetHoldRunPulse = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_RUN_PULSE", 1, 0, 1000000); const stage1TargetHoldMaxCycles = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_MAX_CYCLES", 64, 0, 1000000); const stage1TargetHoldPlateauProbe = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_PROBE); const stage1TargetHoldPlateauChecks = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_CHECKS", 512, 1, 1000000); const stage1TargetHoldPlateauRelease = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_RELEASE); const stage1TargetHoldPlateauReleaseMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_RELEASE_MIN_PC5B1120", 240000, 0, 0x7fffffff); const stage1TargetHoldPlateauReleaseMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_RELEASE_MAX_PC5B1120", 300000, stage1TargetHoldPlateauReleaseMinPc5b1120, 0x7fffffff); const stage1TargetHoldPlateauReleaseMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_RELEASE_MIN_PC5B11DD", 1136, stage1MinPc5b11dd, 0x7fffffff); const stage1TargetHoldPlateauReleaseMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_RELEASE_MAX_PC5B11DD", 1136, stage1TargetHoldPlateauReleaseMinPc5b11dd, 0x7fffffff); const stage1ReleaseWindowEnabled = isOn( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW); const stage1ReleaseWindowMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MIN_PC5510E0", 0, 0, 0x7fffffff); const stage1ReleaseWindowMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MAX_PC5510E0", 0, stage1ReleaseWindowMinPc5510e0, 0x7fffffff); const stage1ReleaseWindowMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MIN_PC5B1120", 280000, 0, 0x7fffffff); const stage1ReleaseWindowMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MAX_PC5B1120", 350000, stage1ReleaseWindowMinPc5b1120, 0x7fffffff); const stage1ReleaseWindowMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MIN_PC5B11DD", 1399, stage1MinPc5b11dd, 0x7fffffff); const stage1ReleaseWindowMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MAX_PC5B11DD", 1450, stage1ReleaseWindowMinPc5b11dd, 0x7fffffff); const nowHandoff = Date.now(); handoffRoot.twoStageHandoffBoundaryChecks = (handoffRoot.twoStageHandoffBoundaryChecks || 0) + 1; handoffRoot.twoStageHandoffBoundaryLastAt = nowHandoff; handoffRoot.twoStageHandoffBoundaryLastExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffRoot.twoStageHandoffBoundaryLastReturns = pc56867d0Returns; handoffRoot.twoStageHandoffBoundaryConfig = { stage1MinPc5b11dd, stage1StopPc5b11dd, stage1StopPc5b1120, stage1MaxSkips, stage2MaxPc5b11dd, stage2MaxSkips, stage2AdaptiveDecay, stage2PlateauChecks, stage2DecayMinPc5b11dd, recentMax, stage1CapRecentMax, stage1TargetHoldEnabled, stage1TargetHoldPc5b1120, stage1TargetHoldMaxPc5b11dd, stage1TargetHoldSkipBurst, stage1TargetHoldRunPulse, stage1TargetHoldMaxCycles, stage1TargetHoldPlateauProbe, stage1TargetHoldPlateauChecks, stage1TargetHoldPlateauRelease, stage1TargetHoldPlateauReleaseMinPc5b1120, stage1TargetHoldPlateauReleaseMaxPc5b1120, stage1TargetHoldPlateauReleaseMinPc5b11dd, stage1TargetHoldPlateauReleaseMaxPc5b11dd, stage1ReleaseWindowEnabled, stage1ReleaseWindowMinPc5510e0, stage1ReleaseWindowMaxPc5510e0, stage1ReleaseWindowMinPc5b1120, stage1ReleaseWindowMaxPc5b1120, stage1ReleaseWindowMinPc5b11dd, stage1ReleaseWindowMaxPc5b11dd, stage1ReleaseContinueEnabled, stage1ReleaseContinueMaxChecks, stage1ReleaseContinueGraceChecks, stage1ReleaseContinueRegraceOnProgress, stage1ReleaseContinueRegraceChecks, stage1ReleaseContinuePlateauChecks, stage1ReleaseContinueMinDeltaPc5b1120, stage1ReleaseContinueMaxPc5510e0, stage1ReleaseContinueMaxPc5b1120, stage1ReleaseContinueMinPc5b11dd, stage1ReleaseContinueMaxPc5b11dd, stage1ReleaseContinueTargetDrainEnabled, stage1ReleaseContinueTargetDrainChecks, stage1ReleaseContinueTargetDrainSticky, stage1ReleaseContinueTargetDrainMinPc5510e0, stage1ReleaseContinueTargetDrainMaxPc5510e0, stage1ReleaseContinueTargetDrainMinPc5b1120, stage1ReleaseContinueTargetDrainMaxPc5b1120, stage1ReleaseContinueTargetDrainMinPc5b11dd, stage1ReleaseContinueTargetDrainMaxPc5b11dd, stage1ReleaseContinueTransitionExitEnabled, stage1ReleaseContinueTransitionExitMinPc5b1120, stage1ReleaseContinueTransitionExitMinPc5b11dd, stage1ReleaseContinueTransitionExitMaxPc5b11dd, stage1ReleaseContinueTransitionExitRestoreHandoffActive, stage1ReleaseContinue1136ReleaseEnabled, stage1ReleaseContinue1136ReleaseMinPc5510e0, stage1ReleaseContinue1136ReleaseMaxPc5510e0, stage1ReleaseContinue1136ReleaseMinPc5b1120, stage1ReleaseContinue1136ReleaseMaxPc5b1120, stage1ReleaseContinue1136ReleaseMinPc5b11dd, stage1ReleaseContinue1136ReleaseMaxPc5b11dd, stage1ReleaseContinue1136ReleaseRestoreHandoffActive, stage1ReleaseContinue1136ReleaseResetStageSkips, stage1ReleaseContinue1136ReleaseReturnRun, stage1ReleaseContinue1136ReleaseLockoutReleaseWindow, }; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoff = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage = handoffRoot.twoStageHandoffStage || ""; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffAt = handoffRoot.twoStageHandoffAt || 0; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffPc5b11dd = pc5b11dd; const recordHandoffEvent = event => { if (!recentMax) { return; } const sample = { at: nowHandoff, event, pc5510e0, pc5b1120, pc5b11dd, returns: pc56867d0Returns, hpetDelta, active: !!handoffRoot.twoStageHandoffActive, stage: handoffRoot.twoStageHandoffStage || "", stage1Skips: Number(handoffRoot.twoStageHandoffStage1Skips || 0), stage2Skips: Number(handoffRoot.twoStageHandoffStage2Skips || 0), stage2PlateauChecks: Number(handoffRoot.twoStageHandoffStage2PlateauChecks || 0), }; const recent = handoffRoot.twoStageHandoffRecent || (handoffRoot.twoStageHandoffRecent = []); const prev = recent.length ? recent[recent.length - 1] : null; if (prev && prev.event === sample.event && prev.pc5510e0 === sample.pc5510e0 && prev.pc5b1120 === sample.pc5b1120 && prev.pc5b11dd === sample.pc5b11dd) { prev.repeat = (prev.repeat || 1) + 1; prev.lastAt = nowHandoff; handoffRoot.twoStageHandoffLastEvent = prev; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffRecent = recent.slice(); return; } recent.push(sample); while (recent.length > recentMax) { recent.shift(); } handoffRoot.twoStageHandoffLastEvent = sample; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffRecent = recent.slice(); }; const recordStage1CapMilestone = reason => { if (!stage1CapRecentMax) { return; } const displayStats = globalThis.__qemuWasm64DisplayStats || {}; const sample = { at: nowHandoff, reason, pc5510e0, pc5b1120, pc5b11dd, returns: pc56867d0Returns, hpetDelta, active: !!handoffRoot.twoStageHandoffActive, stage: handoffRoot.twoStageHandoffStage || "", stage1Skips: Number(handoffRoot.twoStageHandoffStage1Skips || 0), stage2Skips: Number(handoffRoot.twoStageHandoffStage2Skips || 0), displayUpdates: Number(displayStats.updates || 0), displayPuts: Number(displayStats.puts || 0), }; if (!handoffRoot.twoStageHandoffStage1CapFirstExact) { handoffRoot.twoStageHandoffStage1CapFirstAt = nowHandoff; handoffRoot.twoStageHandoffStage1CapFirstExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffRoot.twoStageHandoffStage1CapFirstReturns = pc56867d0Returns; } const setFirst = (key, condition) => { if (condition && !handoffRoot[key]) { handoffRoot[key] = sample; } }; setFirst("twoStageHandoffPostStage1CapFirstPc5b11ddGt1136", pc5b11dd > 1136); setFirst("twoStageHandoffPostStage1CapFirstPc5b11ddGe1200", pc5b11dd >= 1200); setFirst("twoStageHandoffPostStage1CapFirstPc5b11ddGe1399", pc5b11dd >= 1399); setFirst("twoStageHandoffPostStage1CapFirstPc5b11ddGe1662", pc5b11dd >= 1662); setFirst("twoStageHandoffPostStage1CapFirstPc5b1120Ge300k", pc5b1120 >= 300000); setFirst("twoStageHandoffPostStage1CapFirstPc5b1120Ge480k", pc5b1120 >= 480000); setFirst("twoStageHandoffPostStage1CapFirstPc5b1120Ge650k", pc5b1120 >= 650000); setFirst("twoStageHandoffPostStage1CapFirstPc5b1120Ge700k", pc5b1120 >= 700000); const recent = handoffRoot.twoStageHandoffPostStage1CapRecent || (handoffRoot.twoStageHandoffPostStage1CapRecent = []); const prev = recent.length ? recent[recent.length - 1] : null; if (prev && prev.reason === sample.reason && prev.pc5510e0 === sample.pc5510e0 && prev.pc5b1120 === sample.pc5b1120 && prev.pc5b11dd === sample.pc5b11dd) { prev.repeat = (prev.repeat || 1) + 1; prev.lastAt = nowHandoff; handoffRoot.twoStageHandoffPostStage1CapLast = prev; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffPostStage1CapRecent = recent.slice(); return; } recent.push(sample); while (recent.length > stage1CapRecentMax) { recent.shift(); } handoffRoot.twoStageHandoffPostStage1CapLast = sample; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffPostStage1CapRecent = recent.slice(); }; if (stage1MaxSkips && Number(handoffRoot.twoStageHandoffStage1Skips || 0) >= stage1MaxSkips) { recordStage1CapMilestone("stage1-cap-boundary"); } if (handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockout && pc5b11dd > stage1ReleaseContinue1136ReleaseMaxPc5b11dd) { handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockout = false; handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockoutClearedAt = nowHandoff; handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockoutClearedExact = { pc5510e0, pc5b1120, pc5b11dd }; } const stage1ReleaseContinue1136ReleaseWindowLocked = !!handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockout; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseWindowLocked = stage1ReleaseContinue1136ReleaseWindowLocked; if (stage1ReleaseWindowEnabled && !stage1ReleaseContinue1136ReleaseWindowLocked && stage1MaxSkips && Number(handoffRoot.twoStageHandoffStage1Skips || 0) >= stage1MaxSkips && pc5510e0 >= stage1ReleaseWindowMinPc5510e0 && (!stage1ReleaseWindowMaxPc5510e0 || pc5510e0 <= stage1ReleaseWindowMaxPc5510e0) && pc5b1120 >= stage1ReleaseWindowMinPc5b1120 && pc5b1120 <= stage1ReleaseWindowMaxPc5b1120 && pc5b11dd >= stage1ReleaseWindowMinPc5b11dd && pc5b11dd <= stage1ReleaseWindowMaxPc5b11dd) { const hold = handoffRoot.twoStageHandoffStage1TargetHold || (handoffRoot.twoStageHandoffStage1TargetHold = { checks: 0, skipHits: 0, runPulses: 0, cycles: 0, completions: 0, guards: 0, maxCycleStops: 0, }); hold.releaseWindowHits = (hold.releaseWindowHits || 0) + 1; hold.releaseWindowAt = nowHandoff; hold.releaseWindowExact = { pc5510e0, pc5b1120, pc5b11dd }; hold.lastReason = "stage1-release-window"; hold.config = { stage1TargetHoldPc5b1120, stage1TargetHoldMaxPc5b11dd, stage1TargetHoldSkipBurst, stage1TargetHoldRunPulse, stage1TargetHoldMaxCycles, stage1TargetHoldPlateauProbe, stage1TargetHoldPlateauChecks, stage1TargetHoldPlateauRelease, stage1TargetHoldPlateauReleaseMinPc5b1120, stage1TargetHoldPlateauReleaseMaxPc5b1120, stage1TargetHoldPlateauReleaseMinPc5b11dd, stage1TargetHoldPlateauReleaseMaxPc5b11dd, stage1ReleaseWindowEnabled, stage1ReleaseWindowMinPc5510e0, stage1ReleaseWindowMaxPc5510e0, stage1ReleaseWindowMinPc5b1120, stage1ReleaseWindowMaxPc5b1120, stage1ReleaseWindowMinPc5b11dd, stage1ReleaseWindowMaxPc5b11dd, stage1ReleasePulseEnabled, stage1ReleasePulseChecks, stage1ReleasePulseMaxPc5510e0, stage1ReleasePulseMaxPc5b1120, stage1ReleasePulseMaxPc5b11dd, stage1ReleaseContinueEnabled, stage1ReleaseContinueMaxChecks, stage1ReleaseContinueGraceChecks, stage1ReleaseContinueRegraceOnProgress, stage1ReleaseContinueRegraceChecks, stage1ReleaseContinuePlateauChecks, stage1ReleaseContinueMinDeltaPc5b1120, stage1ReleaseContinueMaxPc5510e0, stage1ReleaseContinueMaxPc5b1120, stage1ReleaseContinueMinPc5b11dd, stage1ReleaseContinueMaxPc5b11dd, stage1ReleaseContinueTargetDrainEnabled, stage1ReleaseContinueTargetDrainChecks, stage1ReleaseContinueTargetDrainSticky, stage1ReleaseContinueTargetDrainMinPc5510e0, stage1ReleaseContinueTargetDrainMaxPc5510e0, stage1ReleaseContinueTargetDrainMinPc5b1120, stage1ReleaseContinueTargetDrainMaxPc5b1120, stage1ReleaseContinueTargetDrainMinPc5b11dd, stage1ReleaseContinueTargetDrainMaxPc5b11dd, stage1ReleaseContinueTransitionExitEnabled, stage1ReleaseContinueTransitionExitMinPc5b1120, stage1ReleaseContinueTransitionExitMinPc5b11dd, stage1ReleaseContinueTransitionExitMaxPc5b11dd, stage1ReleaseContinueTransitionExitRestoreHandoffActive, stage1ReleaseContinueTransitionExitPostRunEnabled, stage1ReleaseContinueTransitionExitPostRunChecks, stage1ReleaseContinueTransitionExitPostRunMaxPc5510e0, stage1ReleaseContinueTransitionExitPostRunMinPc5b1120, stage1ReleaseContinueTransitionExitPostRunMaxPc5b1120, stage1ReleaseContinueTransitionExitPostRunMinPc5b11dd, stage1ReleaseContinueTransitionExitPostRunMaxPc5b11dd, stage1ReleaseContinue1136ReleaseEnabled, stage1ReleaseContinue1136ReleaseMinPc5510e0, stage1ReleaseContinue1136ReleaseMaxPc5510e0, stage1ReleaseContinue1136ReleaseMinPc5b1120, stage1ReleaseContinue1136ReleaseMaxPc5b1120, stage1ReleaseContinue1136ReleaseMinPc5b11dd, stage1ReleaseContinue1136ReleaseMaxPc5b11dd, stage1ReleaseContinue1136ReleaseRestoreHandoffActive, stage1ReleaseContinue1136ReleaseResetStageSkips, stage1ReleaseContinue1136ReleaseReturnRun, stage1ReleaseContinue1136ReleaseLockoutReleaseWindow, stage1ReleaseContinue1136ReleaseDirectFromWindow, }; handoffRoot.twoStageHandoffActive = false; handoffRoot.twoStageHandoffStage = "stage1-release-window"; handoffRoot.twoStageHandoffStage1ReleaseWindowAt = nowHandoff; handoffRoot.twoStageHandoffStage1ReleaseWindowExact = { pc5510e0, pc5b1120, pc5b11dd }; const direct1136ReleaseWindow = stage1ReleaseContinue1136ReleaseEnabled && pc5510e0 >= stage1ReleaseContinue1136ReleaseMinPc5510e0 && (!stage1ReleaseContinue1136ReleaseMaxPc5510e0 || pc5510e0 <= stage1ReleaseContinue1136ReleaseMaxPc5510e0) && pc5b1120 >= stage1ReleaseContinue1136ReleaseMinPc5b1120 && (!stage1ReleaseContinue1136ReleaseMaxPc5b1120 || pc5b1120 <= stage1ReleaseContinue1136ReleaseMaxPc5b1120) && pc5b11dd >= stage1ReleaseContinue1136ReleaseMinPc5b11dd && (!stage1ReleaseContinue1136ReleaseMaxPc5b11dd || pc5b11dd <= stage1ReleaseContinue1136ReleaseMaxPc5b11dd); hold.releaseWindow1136DirectCandidateAt = nowHandoff; hold.releaseWindow1136DirectCandidateExact = { pc5510e0, pc5b1120, pc5b11dd }; hold.releaseWindow1136DirectCandidateInWindow = direct1136ReleaseWindow; hold.releaseWindow1136DirectEnabled = stage1ReleaseContinue1136ReleaseDirectFromWindow; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindow1136Direct = stage1ReleaseContinue1136ReleaseDirectFromWindow; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindow1136DirectInWindow = direct1136ReleaseWindow; if (stage1ReleaseContinue1136ReleaseDirectFromWindow && direct1136ReleaseWindow) { hold.releaseWindow1136DirectHits = Number(hold.releaseWindow1136DirectHits || 0) + 1; hold.releaseWindow1136DirectAt = nowHandoff; hold.releaseWindow1136DirectExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffRoot.twoStageHandoffActive = !!stage1ReleaseContinue1136ReleaseRestoreHandoffActive; handoffRoot.twoStageHandoffStage = "stage1-release-continue-1136-release"; handoffRoot.twoStageHandoffAt = nowHandoff; handoffRoot.twoStageHandoffExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffRoot.twoStageHandoffStage1ReleaseWindow1136DirectAt = nowHandoff; handoffRoot.twoStageHandoffStage1ReleaseWindow1136DirectExact = { pc5510e0, pc5b1120, pc5b11dd }; if (stage1ReleaseContinue1136ReleaseResetStageSkips) { handoffRoot.twoStageHandoffStage1Skips = 0; handoffRoot.twoStageHandoffStage2Skips = 0; handoffRoot.twoStageHandoffStage2PlateauChecks = 0; } if (stage1ReleaseContinue1136ReleaseLockoutReleaseWindow) { handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockout = true; handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockoutAt = nowHandoff; handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockoutExact = { pc5510e0, pc5b1120, pc5b11dd }; } handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage = handoffRoot.twoStageHandoffStage; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindow = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindowPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindowPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindowPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136Release = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseInWindow = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseHit = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindow1136DirectHit = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-release-window-1136-direct-release"; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits = (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowHandoff; recordHandoffEvent("stage1-release-window-1136-direct-release"); recordStage1CapMilestone("stage1-release-window-1136-direct-release"); if (stage1ReleaseContinue1136ReleaseReturnRun) { return 0; } } else { hold.releaseWindow1136DirectBlocked = Number(hold.releaseWindow1136DirectBlocked || 0) + 1; hold.releaseWindow1136DirectBlockedReason = !stage1ReleaseContinue1136ReleaseDirectFromWindow ? "disabled" : "window"; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindow1136DirectBlockedReason = hold.releaseWindow1136DirectBlockedReason; } if (stage1ReleasePulseEnabled && stage1ReleasePulseChecks > 0) { const pulse = handoffRoot.twoStageHandoffStage1ReleasePulse || (handoffRoot.twoStageHandoffStage1ReleasePulse = {}); pulse.active = true; pulse.checks = stage1ReleasePulseChecks; pulse.used = 0; pulse.armedAt = nowHandoff; pulse.armedExact = { pc5510e0, pc5b1120, pc5b11dd }; pulse.maxPc5510e0 = stage1ReleasePulseMaxPc5510e0; pulse.maxPc5b1120 = stage1ReleasePulseMaxPc5b1120; pulse.maxPc5b11dd = stage1ReleasePulseMaxPc5b11dd; pulse.arms = Number(pulse.arms || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseArmed = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseChecks = stage1ReleasePulseChecks; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulsePc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulsePc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulsePc5b11dd = pc5b11dd; } if (stage1ReleaseContinueEnabled && stage1ReleaseContinueMaxChecks > 0) { const cont = handoffRoot.twoStageHandoffStage1ReleaseContinue || (handoffRoot.twoStageHandoffStage1ReleaseContinue = {}); cont.active = true; cont.maxChecks = stage1ReleaseContinueMaxChecks; cont.graceChecks = stage1ReleaseContinueGraceChecks; cont.graceUntil = stage1ReleaseContinueGraceChecks; cont.regraceOnProgress = stage1ReleaseContinueRegraceOnProgress; cont.regraceChecks = stage1ReleaseContinueRegraceChecks; cont.plateauChecks = stage1ReleaseContinuePlateauChecks; cont.minDeltaPc5b1120 = stage1ReleaseContinueMinDeltaPc5b1120; cont.used = 0; cont.plateau = 0; cont.lastPc5b1120 = pc5b1120; cont.maxSeenPc5b1120 = pc5b1120; cont.armedAt = nowHandoff; cont.armedExact = { pc5510e0, pc5b1120, pc5b11dd }; cont.maxPc5510e0 = stage1ReleaseContinueMaxPc5510e0; cont.maxPc5b1120 = stage1ReleaseContinueMaxPc5b1120; cont.minPc5b11dd = stage1ReleaseContinueMinPc5b11dd; cont.maxPc5b11dd = stage1ReleaseContinueMaxPc5b11dd; cont.targetDrain = stage1ReleaseContinueTargetDrainEnabled; cont.targetDrainChecks = stage1ReleaseContinueTargetDrainChecks; cont.targetDrainSticky = stage1ReleaseContinueTargetDrainSticky; cont.targetDrainUntil = 0; cont.targetDrainLatched = false; cont.targetDrainMinPc5510e0 = stage1ReleaseContinueTargetDrainMinPc5510e0; cont.targetDrainMaxPc5510e0 = stage1ReleaseContinueTargetDrainMaxPc5510e0; cont.targetDrainMinPc5b1120 = stage1ReleaseContinueTargetDrainMinPc5b1120; cont.targetDrainMaxPc5b1120 = stage1ReleaseContinueTargetDrainMaxPc5b1120; cont.targetDrainMinPc5b11dd = stage1ReleaseContinueTargetDrainMinPc5b11dd; cont.targetDrainMaxPc5b11dd = stage1ReleaseContinueTargetDrainMaxPc5b11dd; cont.transitionExit = stage1ReleaseContinueTransitionExitEnabled; cont.transitionExitMinPc5b1120 = stage1ReleaseContinueTransitionExitMinPc5b1120; cont.transitionExitMinPc5b11dd = stage1ReleaseContinueTransitionExitMinPc5b11dd; cont.transitionExitMaxPc5b11dd = stage1ReleaseContinueTransitionExitMaxPc5b11dd; cont.transitionExitRestoreHandoffActive = stage1ReleaseContinueTransitionExitRestoreHandoffActive; cont.transitionExitPostRun = stage1ReleaseContinueTransitionExitPostRunEnabled; cont.transitionExitPostRunChecks = stage1ReleaseContinueTransitionExitPostRunChecks; cont.transitionExitPostRunMaxPc5510e0 = stage1ReleaseContinueTransitionExitPostRunMaxPc5510e0; cont.transitionExitPostRunMinPc5b1120 = stage1ReleaseContinueTransitionExitPostRunMinPc5b1120; cont.transitionExitPostRunMaxPc5b1120 = stage1ReleaseContinueTransitionExitPostRunMaxPc5b1120; cont.transitionExitPostRunMinPc5b11dd = stage1ReleaseContinueTransitionExitPostRunMinPc5b11dd; cont.transitionExitPostRunMaxPc5b11dd = stage1ReleaseContinueTransitionExitPostRunMaxPc5b11dd; cont.release1136 = stage1ReleaseContinue1136ReleaseEnabled; cont.release1136MinPc5510e0 = stage1ReleaseContinue1136ReleaseMinPc5510e0; cont.release1136MaxPc5510e0 = stage1ReleaseContinue1136ReleaseMaxPc5510e0; cont.release1136MinPc5b1120 = stage1ReleaseContinue1136ReleaseMinPc5b1120; cont.release1136MaxPc5b1120 = stage1ReleaseContinue1136ReleaseMaxPc5b1120; cont.release1136MinPc5b11dd = stage1ReleaseContinue1136ReleaseMinPc5b11dd; cont.release1136MaxPc5b11dd = stage1ReleaseContinue1136ReleaseMaxPc5b11dd; cont.release1136RestoreHandoffActive = stage1ReleaseContinue1136ReleaseRestoreHandoffActive; cont.release1136ResetStageSkips = stage1ReleaseContinue1136ReleaseResetStageSkips; cont.release1136ReturnRun = stage1ReleaseContinue1136ReleaseReturnRun; cont.release1136LockoutReleaseWindow = stage1ReleaseContinue1136ReleaseLockoutReleaseWindow; cont.arms = Number(cont.arms || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueArmed = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueMaxChecks = stage1ReleaseContinueMaxChecks; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueGraceChecks = stage1ReleaseContinueGraceChecks; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueGraceUntil = stage1ReleaseContinueGraceChecks; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueRegraceChecks = stage1ReleaseContinueRegraceChecks; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrain = stage1ReleaseContinueTargetDrainEnabled; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainChecks = stage1ReleaseContinueTargetDrainChecks; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainSticky = stage1ReleaseContinueTargetDrainSticky; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExit = stage1ReleaseContinueTransitionExitEnabled; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExitPostRun = stage1ReleaseContinueTransitionExitPostRunEnabled; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExitPostRunChecks = stage1ReleaseContinueTransitionExitPostRunChecks; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136Release = stage1ReleaseContinue1136ReleaseEnabled; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePlateauChecks = stage1ReleaseContinuePlateauChecks; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePc5b11dd = pc5b11dd; } handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage = handoffRoot.twoStageHandoffStage; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindow = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindowPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindowPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindowPc5b11dd = pc5b11dd; recordHandoffEvent("stage1-release-window"); recordStage1CapMilestone("stage1-release-window"); return 0; } if (stage1TargetHoldEnabled && stage1MaxSkips && Number(handoffRoot.twoStageHandoffStage1Skips || 0) >= stage1MaxSkips && pc5b11dd >= stage1MinPc5b11dd && pc5b11dd <= stage1TargetHoldMaxPc5b11dd && stage1TargetHoldPc5b1120 > 0) { const hold = handoffRoot.twoStageHandoffStage1TargetHold || (handoffRoot.twoStageHandoffStage1TargetHold = { checks: 0, skipHits: 0, runPulses: 0, cycles: 0, completions: 0, guards: 0, maxCycleStops: 0, }); hold.checks++; hold.lastAt = nowHandoff; hold.lastExact = { pc5510e0, pc5b1120, pc5b11dd }; hold.lastReturns = pc56867d0Returns; hold.config = { stage1TargetHoldPc5b1120, stage1TargetHoldMaxPc5b11dd, stage1TargetHoldSkipBurst, stage1TargetHoldRunPulse, stage1TargetHoldMaxCycles, stage1TargetHoldPlateauProbe, stage1TargetHoldPlateauChecks, stage1TargetHoldPlateauRelease, stage1TargetHoldPlateauReleaseMinPc5b1120, stage1TargetHoldPlateauReleaseMaxPc5b1120, stage1TargetHoldPlateauReleaseMinPc5b11dd, stage1TargetHoldPlateauReleaseMaxPc5b11dd, stage1ReleaseWindowEnabled, stage1ReleaseWindowMinPc5b1120, stage1ReleaseWindowMaxPc5b1120, stage1ReleaseWindowMinPc5b11dd, stage1ReleaseWindowMaxPc5b11dd, }; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHold = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldTargetPc5b1120 = stage1TargetHoldPc5b1120; if (stage1TargetHoldPlateauProbe) { const plateau = hold.plateau || (hold.plateau = { checks: 0, stableChecks: 0, hits: 0, overThresholdChecks: 0, }); const progressKey = `${pc5b1120}/${pc5b11dd}`; const compactSelectedPc = name => { const selected = handoffStats.selectedPcLoopStats || {}; const byPc = selected.byPc || {}; const item = byPc[name]; if (!item) { return null; } return { returns: Number(item.returns || 0), iterations: Number(item.iterations || 0), lastRoute: Number(item.lastRoute || 0), lastLoops: Number(item.lastLoops || 0), firstExact: item.firstExact || null, lastExact: item.lastExact || null, lastAt: Number(item.lastAt || 0), lastTb: item.lastTb ? { tbPtr: item.lastTb.tbPtr || "", counter: Number(item.lastTb.counter || 0), helperAccessClass: item.lastTb.helperAccessClass || "", importCounts: item.lastTb.importCounts || null, trace: item.lastTb.trace || null, } : null, }; }; const selectedSnapshot = () => { const out = {}; for (const name of [ "pc5510e0", "pc5b1120", "pc5b11ba", "pc5b11cf", "pc5b11dd", "pc5b1210", "pc5b1265", "pc30dd19c0", "pc56867d0" ]) { out[name] = compactSelectedPc(name); } return out; }; plateau.checks++; if (plateau.lastProgressKey === progressKey) { plateau.stableChecks = Number(plateau.stableChecks || 0) + 1; } else { plateau.lastProgressKey = progressKey; plateau.stableChecks = 1; plateau.stableStartAt = nowHandoff; plateau.stableStartExact = { pc5510e0, pc5b1120, pc5b11dd }; plateau.stableStartReturns = pc56867d0Returns; } plateau.lastAt = nowHandoff; plateau.lastExact = { pc5510e0, pc5b1120, pc5b11dd }; plateau.lastReturns = pc56867d0Returns; plateau.threshold = stage1TargetHoldPlateauChecks; if (Number(plateau.stableChecks || 0) >= stage1TargetHoldPlateauChecks) { const displayStats = globalThis.__qemuWasm64DisplayStats || {}; plateau.overThresholdChecks = Number(plateau.overThresholdChecks || 0) + 1; if (!plateau.firstHitAt) { plateau.hits++; plateau.firstHitAt = nowHandoff; plateau.firstHitExact = { pc5510e0, pc5b1120, pc5b11dd }; plateau.firstHitReturns = pc56867d0Returns; plateau.firstHitSelected = selectedSnapshot(); } plateau.lastHitAt = nowHandoff; plateau.lastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; plateau.lastHitReturns = pc56867d0Returns; plateau.lastHitSelected = selectedSnapshot(); plateau.display = { updates: Number(displayStats.updates || 0), puts: Number(displayStats.puts || 0), }; plateau.tcg = { entries: Number(handoffStats.entries || 0), schedules: Number(handoffStats.schedules || 0), guestTimerProgress: Number(handoffStats.guestTimerProgress || 0), hpetDelta, }; handoffRoot.twoStageHandoffStage1TargetHoldPlateau = plateau; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPlateau = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPlateauStableChecks = Number(plateau.stableChecks || 0); handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPlateauPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPlateauPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPlateauPc5b11dd = pc5b11dd; recordHandoffEvent("stage1-target-hold-plateau"); recordStage1CapMilestone("stage1-target-hold-plateau"); if (stage1TargetHoldPlateauRelease && !plateau.releaseFired && pc5b1120 >= stage1TargetHoldPlateauReleaseMinPc5b1120 && pc5b1120 <= stage1TargetHoldPlateauReleaseMaxPc5b1120 && pc5b11dd >= stage1TargetHoldPlateauReleaseMinPc5b11dd && pc5b11dd <= stage1TargetHoldPlateauReleaseMaxPc5b11dd) { plateau.releaseFired = true; plateau.releaseAt = nowHandoff; plateau.releaseExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffRoot.twoStageHandoffActive = false; handoffRoot.twoStageHandoffStage = "stage1-target-hold-plateau-release"; handoffRoot.twoStageHandoffStage1TargetHoldPlateauReleaseAt = nowHandoff; handoffRoot.twoStageHandoffStage1TargetHoldPlateauReleaseExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage = handoffRoot.twoStageHandoffStage; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPlateauRelease = true; recordHandoffEvent("stage1-target-hold-plateau-release"); recordStage1CapMilestone("stage1-target-hold-plateau-release"); return 0; } } } if (pc5b1120 >= stage1TargetHoldPc5b1120) { hold.completions++; hold.completedAt = nowHandoff; hold.completedExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffRoot.twoStageHandoffActive = false; handoffRoot.twoStageHandoffStage = "stage1-target-hold-complete"; handoffRoot.twoStageHandoffStage1TargetHoldCompletedAt = nowHandoff; handoffRoot.twoStageHandoffStage1TargetHoldCompletedExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage = handoffRoot.twoStageHandoffStage; recordHandoffEvent("stage1-target-hold-complete"); recordStage1CapMilestone("stage1-target-hold-complete"); return 0; } if (stage1TargetHoldMaxCycles > 0 && Number(hold.cycles || 0) >= stage1TargetHoldMaxCycles) { hold.maxCycleStops++; hold.lastReason = "stage1-target-hold-max-cycles"; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "stage1-target-hold-max-cycles"; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits = (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowHandoff; recordHandoffEvent("stage1-target-hold-max-cycles"); recordStage1CapMilestone("stage1-target-hold-max-cycles"); return 0; } if (Number(hold.runRemaining || 0) > 0) { hold.runRemaining = Number(hold.runRemaining || 0) - 1; hold.runPulses++; hold.lastReason = "stage1-target-hold-run-pulse"; recordHandoffEvent("stage1-target-hold-run-pulse"); recordStage1CapMilestone("stage1-target-hold-run-pulse"); return 0; } if (stage1TargetHoldSkipBurst > 0 && Number(hold.skipUsed || 0) < stage1TargetHoldSkipBurst) { hold.skipUsed = Number(hold.skipUsed || 0) + 1; hold.skipHits++; hold.lastReason = "stage1-target-hold-skip"; handoffStats.postInputHpetDeltaNoGuestTimerSkipActive = true; handoffStats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta; handoffStats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold; handoffStats.postInputHpetDeltaNoGuestTimerSkipReason = "stage1-target-hold"; handoffStats.postInputStateBoundaryNoGuestTimerSkipActive = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipChecks = (handoffStats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipAt = nowHandoff; handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldSkipUsed = hold.skipUsed; recordHandoffEvent("stage1-target-hold-skip"); recordStage1CapMilestone("stage1-target-hold-skip"); return 1; } hold.skipUsed = 0; hold.cycles = Number(hold.cycles || 0) + 1; hold.runRemaining = Math.max(0, stage1TargetHoldRunPulse - 1); hold.runPulses++; hold.lastReason = "stage1-target-hold-run-pulse"; recordHandoffEvent("stage1-target-hold-run-pulse"); recordStage1CapMilestone("stage1-target-hold-run-pulse"); return 0; } else if (stage1TargetHoldEnabled && stage1MaxSkips && Number(handoffRoot.twoStageHandoffStage1Skips || 0) >= stage1MaxSkips && pc5b11dd > stage1TargetHoldMaxPc5b11dd) { const hold = handoffRoot.twoStageHandoffStage1TargetHold || (handoffRoot.twoStageHandoffStage1TargetHold = {}); hold.guards = (hold.guards || 0) + 1; hold.guardAt = nowHandoff; hold.guardExact = { pc5510e0, pc5b1120, pc5b11dd }; hold.lastReason = "stage1-target-hold-guard"; recordHandoffEvent("stage1-target-hold-guard"); recordStage1CapMilestone("stage1-target-hold-guard"); } let handoffDecayed = false; if (stage2AdaptiveDecay && pc5b11dd >= stage2DecayMinPc5b11dd) { const lastExact = handoffRoot.twoStageHandoffStage2LastExact || {}; const lastPc5b11dd = Number(lastExact.pc5b11dd || 0); const lastPc5b1120 = Number(lastExact.pc5b1120 || 0); const hasLast = !!handoffRoot.twoStageHandoffStage2LastExact; const progressed = !hasLast || pc5b11dd > lastPc5b11dd || pc5b1120 > lastPc5b1120; if (progressed) { handoffRoot.twoStageHandoffStage2PlateauChecks = 0; handoffRoot.twoStageHandoffStage2ProgressHits = (handoffRoot.twoStageHandoffStage2ProgressHits || 0) + 1; recordHandoffEvent("stage2-progress"); recordStage1CapMilestone("stage2-progress"); } else { handoffRoot.twoStageHandoffStage2PlateauChecks = (handoffRoot.twoStageHandoffStage2PlateauChecks || 0) + 1; } handoffRoot.twoStageHandoffStage2LastExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage2PlateauChecks = handoffRoot.twoStageHandoffStage2PlateauChecks || 0; if (handoffRoot.twoStageHandoffStage2PlateauChecks >= stage2PlateauChecks) { handoffRoot.twoStageHandoffActive = false; handoffRoot.twoStageHandoffStage = "stage2-adaptive-decay"; handoffRoot.twoStageHandoffAdaptiveDecayAt = nowHandoff; handoffRoot.twoStageHandoffAdaptiveDecayExact = { pc5510e0, pc5b1120, pc5b11dd }; handoffRoot.twoStageHandoffAdaptiveDecayReason = "two-stage-handoff-stage2-adaptive-decay"; handoffRoot.twoStageHandoffBoundaryLastReason = "two-stage-handoff-stage2-adaptive-decay"; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage = handoffRoot.twoStageHandoffStage; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage2Decayed = true; recordHandoffEvent("stage2-adaptive-decay"); recordStage1CapMilestone("stage2-adaptive-decay"); handoffDecayed = true; } } if (!handoffDecayed && pc5b11dd >= stage1MinPc5b11dd && pc5b11dd < stage1StopPc5b11dd && (!stage1StopPc5b1120 || pc5b1120 < stage1StopPc5b1120) && (!stage1MaxSkips || Number(handoffRoot.twoStageHandoffStage1Skips || 0) < stage1MaxSkips)) { handoffRoot.twoStageHandoffStage1Skips = (handoffRoot.twoStageHandoffStage1Skips || 0) + 1; handoffRoot.twoStageHandoffBoundaryLastReason = "two-stage-handoff-stage1-skip"; if (handoffRoot.twoStageHandoffStage1Skips === 1) { recordHandoffEvent("stage1-first-skip"); } else if (stage1MaxSkips && handoffRoot.twoStageHandoffStage1Skips === stage1MaxSkips) { recordHandoffEvent("stage1-skip-cap-reached"); recordStage1CapMilestone("stage1-skip-cap-reached"); } handoffStats.postInputHpetDeltaNoGuestTimerSkipActive = true; handoffStats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta; handoffStats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold; handoffStats.postInputHpetDeltaNoGuestTimerSkipReason = "two-stage-handoff-stage1"; handoffStats.postInputHpetDeltaNoGuestTimerSkipChecks = (handoffStats.postInputHpetDeltaNoGuestTimerSkipChecks || 0) + 1; handoffStats.postInputHpetDeltaNoGuestTimerSkipAt = nowHandoff; handoffStats.postInputStateBoundaryNoGuestTimerSkipActive = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipChecks = (handoffStats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipAt = nowHandoff; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage1Skips = handoffRoot.twoStageHandoffStage1Skips || 0; return 1; } if (!handoffDecayed && stage2MaxSkips && pc5b11dd >= stage1StopPc5b11dd && pc5b11dd <= stage2MaxPc5b11dd && Number(handoffRoot.twoStageHandoffStage2Skips || 0) < stage2MaxSkips) { handoffRoot.twoStageHandoffStage2Skips = (handoffRoot.twoStageHandoffStage2Skips || 0) + 1; handoffRoot.twoStageHandoffBoundaryLastReason = "two-stage-handoff-stage2-skip"; if (handoffRoot.twoStageHandoffStage2Skips === 1) { recordHandoffEvent("stage2-first-skip"); } else if (stage2MaxSkips && handoffRoot.twoStageHandoffStage2Skips === stage2MaxSkips) { recordHandoffEvent("stage2-skip-cap-reached"); } handoffStats.postInputHpetDeltaNoGuestTimerSkipActive = true; handoffStats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta; handoffStats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold; handoffStats.postInputHpetDeltaNoGuestTimerSkipReason = "two-stage-handoff-stage2"; handoffStats.postInputHpetDeltaNoGuestTimerSkipChecks = (handoffStats.postInputHpetDeltaNoGuestTimerSkipChecks || 0) + 1; handoffStats.postInputHpetDeltaNoGuestTimerSkipAt = nowHandoff; handoffStats.postInputStateBoundaryNoGuestTimerSkipActive = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipChecks = (handoffStats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipAt = nowHandoff; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage1Skips = handoffRoot.twoStageHandoffStage1Skips || 0; handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage2Skips = handoffRoot.twoStageHandoffStage2Skips || 0; return 1; } if (!handoffDecayed) { let stopReason = ""; if (pc5b11dd < stage1MinPc5b11dd) { stopReason = "two-stage-handoff-await-stage1"; } else if (pc5b11dd < stage1StopPc5b11dd && stage1MaxSkips && Number(handoffRoot.twoStageHandoffStage1Skips || 0) >= stage1MaxSkips) { stopReason = "two-stage-handoff-stage1-skip-cap"; } else if (stage1StopPc5b1120 && pc5b1120 >= stage1StopPc5b1120) { stopReason = "two-stage-handoff-stage1-pc5b1120-stop"; } else if (stage2MaxSkips && pc5b11dd >= stage1StopPc5b11dd && pc5b11dd <= stage2MaxPc5b11dd && Number(handoffRoot.twoStageHandoffStage2Skips || 0) >= stage2MaxSkips) { stopReason = "two-stage-handoff-stage2-skip-cap"; } else if (pc5b11dd >= stage1StopPc5b11dd && pc5b11dd <= stage2MaxPc5b11dd) { stopReason = "two-stage-handoff-stage2-stop"; } else if (pc5b11dd > stage2MaxPc5b11dd) { stopReason = "two-stage-handoff-stage2-guard"; } if (stopReason) { handoffRoot.twoStageHandoffBoundaryStops = (handoffRoot.twoStageHandoffBoundaryStops || 0) + 1; handoffRoot.twoStageHandoffBoundaryLastReason = stopReason; handoffRoot.twoStageHandoffBoundaryStopExact = { pc5510e0, pc5b1120, pc5b11dd }; recordHandoffEvent(stopReason); handoffStats.postInputStateBoundaryNoGuestTimerSkipWaiting = true; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason = stopReason; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits = (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowHandoff; return 0; } } } } const pc5b11ddWindowBypassMinExactEnabled = isOn( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_BYPASS_MIN_EXACT); const bypassWindowMinRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MIN || 1000); const bypassWindowMaxRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MAX || 1200); const bypassWindowMin = Number.isFinite(bypassWindowMinRaw) && bypassWindowMinRaw >= 0 ? bypassWindowMinRaw : 1000; const bypassWindowMax = Number.isFinite(bypassWindowMaxRaw) && bypassWindowMaxRaw >= bypassWindowMin ? bypassWindowMaxRaw : 1200; const pc5b11ddWindowBypassMinExact = pc5b11ddWindowBypassMinExactEnabled && pc5b11dd >= bypassWindowMin && pc5b11dd <= bypassWindowMax; const pc56867d0PrewindowRiskEnabled = isOn( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC56867D0_PREWINDOW_RISK); const pc56867d0PrewindowRiskMinReturns = (() => { const raw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC56867D0_PREWINDOW_MIN_RETURNS || 1024); return Number.isFinite(raw) && raw >= 0 ? raw : 1024; })(); const pc56867d0PrewindowRiskMaxPc5b1120 = (() => { const raw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC56867D0_PREWINDOW_MAX_PC5B1120 || 120000); return Number.isFinite(raw) && raw >= 0 ? raw : 120000; })(); pc56867d0PrewindowRisk = pc56867d0PrewindowRiskEnabled && pc56867d0Returns >= pc56867d0PrewindowRiskMinReturns && pc5b11dd < bypassWindowMin && pc5b1120 <= pc56867d0PrewindowRiskMaxPc5b1120; if (pc56867d0PrewindowRisk) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputStateBoundaryNoGuestTimerSkipPc56867d0PrewindowRisk = true; stats.postInputStateBoundaryNoGuestTimerSkipPc56867d0PrewindowRiskAt = Date.now(); stats.postInputStateBoundaryNoGuestTimerSkipPc56867d0PrewindowRiskReturns = pc56867d0Returns; stats.postInputStateBoundaryNoGuestTimerSkipPc56867d0PrewindowRiskMinReturns = pc56867d0PrewindowRiskMinReturns; stats.postInputStateBoundaryNoGuestTimerSkipPc56867d0PrewindowRiskMaxPc5b1120 = pc56867d0PrewindowRiskMaxPc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipPc56867d0PrewindowRiskHpetDelta = hpetDelta; } if (pc5b11ddWindowBypassMinExact) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassMinExact = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassMinExactAt = Date.now(); stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowMin = bypassWindowMin; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowMax = bypassWindowMax; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassHpetDelta = pc5b11ddWindowBypassHpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassHpetDeltaValue = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassHpetDeltaThreshold = threshold; } const earlyPc5b11ddWindowHoldIdleRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_HOLD_IDLE_MS || 0); const earlyPc5b11ddWindowHoldIdleMs = Number.isFinite(earlyPc5b11ddWindowHoldIdleRaw) && earlyPc5b11ddWindowHoldIdleRaw > 0 ? Math.min(earlyPc5b11ddWindowHoldIdleRaw, 60000) : 0; const deferPc5b11ddWindowUntilMinExact = isOn( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_DEFER_UNTIL_MIN_EXACT); const tailTransitionIdleRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_TAIL_TRANSITION_IDLE_MS || 0); const tailTransitionIdleMs = Number.isFinite(tailTransitionIdleRaw) && tailTransitionIdleRaw > 0 ? Math.min(tailTransitionIdleRaw, 60000) : 0; const tailTransitionWindowMode = tailTransitionIdleMs > 0; let tailTransitionReady = false; if (earlyPc5b11ddWindowHoldIdleMs > 0) { let hold = globalThis.__qemuWasm64StateBoundaryPc5b11ddWindowHold; if (!hold || hold.until !== until) { hold = globalThis.__qemuWasm64StateBoundaryPc5b11ddWindowHold = { until, active: false, released: false, }; } const windowMinRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MIN || 1000); const windowMaxRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MAX || 1200); const windowMin = Number.isFinite(windowMinRaw) && windowMinRaw >= 0 ? windowMinRaw : 1000; const windowMax = Number.isFinite(windowMaxRaw) && windowMaxRaw >= windowMin ? windowMaxRaw : 1200; const inWindow = pc5b11dd >= windowMin && pc5b11dd <= windowMax; if (tailTransitionWindowMode) { const tcg = globalThis.__qemuWasm64TcgStats || {}; const selected = tcg.selectedPcLoopStats || {}; const state = wasmTb.postdiffStateContract || {}; const selectedLastAt = Number(selected.lastAt || 0); const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0); const tailLastAt = Math.max(selectedLastAt, stateLastAt); const now = Date.now(); const tailIdleMs = tailLastAt > 0 ? now - tailLastAt : 0; const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); if (inWindow && !hold.active && !hold.released && !hold.deferred) { hold.deferred = true; hold.tailTransitionMode = true; hold.early = true; hold.deferredAt = now; hold.deferredTailLastAt = tailLastAt; hold.deferredSelectedLastAt = selectedLastAt; hold.deferredStateLastAt = stateLastAt; hold.deferredPc5510e0 = pc5510e0; hold.deferredPc5b1120 = pc5b1120; hold.deferredPc5b11dd = pc5b11dd; } if (hold.deferred && hold.tailTransitionMode && !hold.active && !hold.released) { if (tailLastAt > 0 && tailLastAt > Number(hold.deferredTailLastAt || 0)) { hold.tailTransitionResumed = true; hold.tailTransitionResumeTailLastAt = tailLastAt; hold.tailTransitionResumeSelectedLastAt = selectedLastAt; hold.tailTransitionResumeStateLastAt = stateLastAt; hold.tailTransitionResumeAt = now; } if (hold.tailTransitionResumed && tailLastAt > 0 && tailIdleMs >= tailTransitionIdleMs) { tailTransitionReady = true; hold.tailTransitionReady = true; hold.tailTransitionReadyAt = now; hold.tailTransitionReadyTailIdleMs = tailIdleMs; hold.tailTransitionReadyPc5510e0 = pc5510e0; hold.tailTransitionReadyPc5b1120 = pc5b1120; hold.tailTransitionReadyPc5b11dd = pc5b11dd; } stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSeen = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldEarly = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionMode = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionIdleMs = tailTransitionIdleMs; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferred = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredAt = hold.deferredAt || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5510e0 = hold.deferredPc5510e0 || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b1120 = hold.deferredPc5b1120 || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b11dd = hold.deferredPc5b11dd || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionResumed = !!hold.tailTransitionResumed; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionResumeTailLastAt = hold.tailTransitionResumeTailLastAt || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionReady = !!tailTransitionReady; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionReadyAt = hold.tailTransitionReadyAt || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionReadyPc5510e0 = hold.tailTransitionReadyPc5510e0 || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionReadyPc5b1120 = hold.tailTransitionReadyPc5b1120 || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionReadyPc5b11dd = hold.tailTransitionReadyPc5b11dd || 0; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs; stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt = selectedLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt = stateLastAt; } } if (!tailTransitionWindowMode && deferPc5b11ddWindowUntilMinExact && inWindow && !hold.active && !hold.released && !hold.deferred) { hold.deferred = true; hold.early = true; hold.deferredAt = Date.now(); hold.deferredPc5510e0 = pc5510e0; hold.deferredPc5b1120 = pc5b1120; hold.deferredPc5b11dd = pc5b11dd; const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSeen = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldEarly = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferred = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredAt = hold.deferredAt; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b11dd = pc5b11dd; } if (deferPc5b11ddWindowUntilMinExact && hold.deferred && !hold.active && !hold.released) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSeen = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldEarly = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferred = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredAt = hold.deferredAt || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5510e0 = hold.deferredPc5510e0 || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b1120 = hold.deferredPc5b1120 || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b11dd = hold.deferredPc5b11dd || 0; } else if (!tailTransitionWindowMode && (inWindow || hold.active || hold.released)) { const tcg = globalThis.__qemuWasm64TcgStats || {}; const selected = tcg.selectedPcLoopStats || {}; const state = wasmTb.postdiffStateContract || {}; const selectedLastAt = Number(selected.lastAt || 0); const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0); const tailLastAt = Math.max(selectedLastAt, stateLastAt); const now = Date.now(); const tailIdleMs = tailLastAt > 0 ? now - tailLastAt : 0; const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); if (!hold.active && !hold.released && inWindow) { hold.active = true; hold.early = true; hold.at = now; hold.tailLastAt = tailLastAt; hold.selectedLastAt = selectedLastAt; hold.stateLastAt = stateLastAt; hold.pc5510e0 = pc5510e0; hold.pc5b1120 = pc5b1120; hold.pc5b11dd = pc5b11dd; } stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSeen = !!(hold.active || hold.released); stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldEarly = !!hold.early; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldIdleMs = earlyPc5b11ddWindowHoldIdleMs; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowMin = windowMin; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowMax = windowMax; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldAt = hold.at || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldPc5510e0 = hold.pc5510e0 || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldPc5b1120 = hold.pc5b1120 || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldPc5b11dd = hold.pc5b11dd || 0; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs; stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt = selectedLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt = stateLastAt; if (hold.released) { stats.postInputStateBoundaryNoGuestTimerSkipWaiting = true; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "pc5b11dd-window-released-early"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now; return 0; } if (tailLastAt > 0 && tailIdleMs >= earlyPc5b11ddWindowHoldIdleMs) { hold.active = false; hold.released = true; hold.releasedAt = now; hold.releasedTailIdleMs = tailIdleMs; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleased = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasedAt = now; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasePc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasePc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasePc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "pc5b11dd-window-release-early"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now; return 0; } stats.postInputHpetDeltaNoGuestTimerSkipActive = true; stats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta; stats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold; stats.postInputHpetDeltaNoGuestTimerSkipReason = "state-boundary-pc5b11dd-window-hold-early"; stats.postInputHpetDeltaNoGuestTimerSkipChecks = (stats.postInputHpetDeltaNoGuestTimerSkipChecks || 0) + 1; stats.postInputHpetDeltaNoGuestTimerSkipAt = now; stats.postInputStateBoundaryNoGuestTimerSkipActive = true; stats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipChecks = (stats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipAt = now; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSkips = (stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSkips || 0) + 1; return 1; } } if (!tailTransitionReady && !pc5b11ddWindowBypassMinExact && !pc56867d0PrewindowRisk && (pc5510e0 < minPc5510e0 || pc5b1120 < minPc5b1120)) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputStateBoundaryNoGuestTimerSkipWaiting = true; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "min-exact"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipMinPc5510e0 = minPc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipMinPc5b1120 = minPc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipMaxPc5b11dd = maxPc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = Date.now(); return 0; } if (maxPc5b11dd >= 0 && pc5b11dd > maxPc5b11dd) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputStateBoundaryNoGuestTimerSkipWaiting = true; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "pc5b11dd-max"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipMinPc5510e0 = minPc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipMinPc5b1120 = minPc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipMaxPc5b11dd = maxPc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddMaxWaits = (stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddMaxWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = Date.now(); return 0; } const pc5b11ddWindowHoldIdleRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_HOLD_IDLE_MS || 0); const pc5b11ddWindowHoldIdleMs = Number.isFinite(pc5b11ddWindowHoldIdleRaw) && pc5b11ddWindowHoldIdleRaw > 0 ? Math.min(pc5b11ddWindowHoldIdleRaw, 60000) : 0; if (pc5b11ddWindowHoldIdleMs > 0 && !tailTransitionWindowMode) { let hold = globalThis.__qemuWasm64StateBoundaryPc5b11ddWindowHold; if (!hold || hold.until !== until) { hold = globalThis.__qemuWasm64StateBoundaryPc5b11ddWindowHold = { until, active: false, released: false, }; } const windowMinRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MIN || 1000); const windowMaxRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MAX || 1200); const windowMin = Number.isFinite(windowMinRaw) && windowMinRaw >= 0 ? windowMinRaw : 1000; const windowMax = Number.isFinite(windowMaxRaw) && windowMaxRaw >= windowMin ? windowMaxRaw : 1200; const inWindow = pc5b11dd >= windowMin && pc5b11dd <= windowMax; const deferredWindow = deferPc5b11ddWindowUntilMinExact && hold.deferred && !hold.released; if (inWindow || hold.active || hold.released || deferredWindow) { const tcg = globalThis.__qemuWasm64TcgStats || {}; const selected = tcg.selectedPcLoopStats || {}; const state = wasmTb.postdiffStateContract || {}; const selectedLastAt = Number(selected.lastAt || 0); const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0); const tailLastAt = Math.max(selectedLastAt, stateLastAt); const now = Date.now(); const tailIdleMs = tailLastAt > 0 ? now - tailLastAt : 0; const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); if (!hold.active && !hold.released && (inWindow || deferredWindow)) { hold.active = true; hold.deferred = false; hold.activatedFromDeferred = !!deferredWindow; hold.at = now; hold.tailLastAt = tailLastAt; hold.selectedLastAt = selectedLastAt; hold.stateLastAt = stateLastAt; hold.pc5510e0 = pc5510e0; hold.pc5b1120 = pc5b1120; hold.pc5b11dd = pc5b11dd; } stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSeen = !!(hold.active || hold.released); stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldEarly = !!hold.early; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowActivatedFromDeferred = !!hold.activatedFromDeferred; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldIdleMs = pc5b11ddWindowHoldIdleMs; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowMin = windowMin; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowMax = windowMax; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldAt = hold.at || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldPc5510e0 = hold.pc5510e0 || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldPc5b1120 = hold.pc5b1120 || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldPc5b11dd = hold.pc5b11dd || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredAt = hold.deferredAt || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5510e0 = hold.deferredPc5510e0 || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b1120 = hold.deferredPc5b1120 || 0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b11dd = hold.deferredPc5b11dd || 0; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs; stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt = selectedLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt = stateLastAt; if (hold.released) { stats.postInputStateBoundaryNoGuestTimerSkipWaiting = true; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "pc5b11dd-window-released"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now; return 0; } if (tailLastAt > 0 && tailIdleMs >= pc5b11ddWindowHoldIdleMs) { hold.active = false; hold.released = true; hold.releasedAt = now; hold.releasedTailIdleMs = tailIdleMs; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleased = true; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasedAt = now; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasePc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasePc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasePc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "pc5b11dd-window-release"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now; return 0; } stats.postInputHpetDeltaNoGuestTimerSkipActive = true; stats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta; stats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold; stats.postInputHpetDeltaNoGuestTimerSkipReason = "state-boundary-pc5b11dd-window-hold"; stats.postInputHpetDeltaNoGuestTimerSkipChecks = (stats.postInputHpetDeltaNoGuestTimerSkipChecks || 0) + 1; stats.postInputHpetDeltaNoGuestTimerSkipAt = now; stats.postInputStateBoundaryNoGuestTimerSkipActive = true; stats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipChecks = (stats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipAt = now; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSkips = (stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSkips || 0) + 1; return 1; } } if (tailTransitionReady) { reason = "state-boundary-pc5b11dd-tail-transition"; } else if (pc56867d0PrewindowRisk) { reason = "state-boundary-pc56867d0-prewindow-risk"; } else if (pc5b11ddWindowBypassMinExact) { reason = hpetDelta < threshold ? "state-boundary-pc5b11dd-window-bypass-hpet-delta" : "state-boundary-pc5b11dd-window-bypass-min-exact"; } const tailIdleClampRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_TAIL_IDLE_CLAMP_MS || 0); const tailIdleClampMs = Number.isFinite(tailIdleClampRaw) && tailIdleClampRaw > 0 ? Math.min(tailIdleClampRaw, 60000) : 0; if (tailIdleClampMs > 0) { let clamp = globalThis.__qemuWasm64StateBoundaryTailIdleClamp; if (!clamp || clamp.until !== until) { clamp = globalThis.__qemuWasm64StateBoundaryTailIdleClamp = { until, active: false, }; } const tcg = globalThis.__qemuWasm64TcgStats || {}; const selected = tcg.selectedPcLoopStats || {}; const state = wasmTb.postdiffStateContract || {}; const selectedLastAt = Number(selected.lastAt || 0); const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0); const tailLastAt = Math.max(selectedLastAt, stateLastAt); const now = Date.now(); const tailIdleMs = tailLastAt > 0 ? now - tailLastAt : 0; if (clamp.active || (tailLastAt > 0 && tailIdleMs >= tailIdleClampMs)) { if (!clamp.active) { clamp.active = true; clamp.at = now; clamp.tailLastAt = tailLastAt; clamp.selectedLastAt = selectedLastAt; clamp.stateLastAt = stateLastAt; clamp.tailIdleMs = tailIdleMs; clamp.pc5510e0 = pc5510e0; clamp.pc5b1120 = pc5b1120; clamp.pc5b11dd = pc5b11dd; } const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputHpetDeltaNoGuestTimerSkipActive = true; stats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta; stats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold; stats.postInputHpetDeltaNoGuestTimerSkipReason = "state-boundary-tail-idle-clamp"; stats.postInputHpetDeltaNoGuestTimerSkipChecks = (stats.postInputHpetDeltaNoGuestTimerSkipChecks || 0) + 1; stats.postInputHpetDeltaNoGuestTimerSkipAt = now; stats.postInputStateBoundaryNoGuestTimerSkipActive = true; stats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipChecks = (stats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipAt = now; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampActive = true; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampMs = tailIdleClampMs; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampAt = clamp.at || 0; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampPc5510e0 = clamp.pc5510e0 || 0; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampPc5b1120 = clamp.pc5b1120 || 0; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampPc5b11dd = clamp.pc5b11dd || 0; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampSkips = (stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampSkips || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs; stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt = selectedLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt = stateLastAt; return 1; } } const tailIdleLatchRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_TAIL_IDLE_LATCH_MS || 0); const tailIdleLatchMs = Number.isFinite(tailIdleLatchRaw) && tailIdleLatchRaw > 0 ? Math.min(tailIdleLatchRaw, 60000) : 0; if (tailIdleLatchMs > 0) { let latch = globalThis.__qemuWasm64StateBoundaryTailIdleLatch; if (!latch || latch.until !== until) { latch = globalThis.__qemuWasm64StateBoundaryTailIdleLatch = { until, active: false, }; } const tcg = globalThis.__qemuWasm64TcgStats || {}; const selected = tcg.selectedPcLoopStats || {}; const state = wasmTb.postdiffStateContract || {}; const selectedLastAt = Number(selected.lastAt || 0); const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0); const tailLastAt = Math.max(selectedLastAt, stateLastAt); const now = Date.now(); const tailIdleMs = tailLastAt > 0 ? now - tailLastAt : 0; const latchMaxRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_TAIL_IDLE_LATCH_MAX_PC5B11DD || -1); const latchMaxPc5b11dd = Number.isFinite(latchMaxRaw) && latchMaxRaw >= 0 ? latchMaxRaw : -1; if (latch.active) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchActive = true; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchMs = tailIdleLatchMs; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchAt = latch.at || 0; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchPc5510e0 = latch.pc5510e0 || 0; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchPc5b1120 = latch.pc5b1120 || 0; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchPc5b11dd = latch.pc5b11dd || 0; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchStops = (stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchStops || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs; stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt = selectedLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt = stateLastAt; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "tail-idle-latched"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now; return 0; } if (tailLastAt > 0 && tailIdleMs >= tailIdleLatchMs) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchMs = tailIdleLatchMs; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchMaxPc5b11dd = latchMaxPc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs; stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt = selectedLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt = stateLastAt; if (latchMaxPc5b11dd >= 0 && pc5b11dd > latchMaxPc5b11dd) { stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchRejected = true; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchRejectPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchRejects = (stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchRejects || 0) + 1; } else { latch.active = true; latch.at = now; latch.tailLastAt = tailLastAt; latch.selectedLastAt = selectedLastAt; latch.stateLastAt = stateLastAt; latch.tailIdleMs = tailIdleMs; latch.pc5510e0 = pc5510e0; latch.pc5b1120 = pc5b1120; latch.pc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchActive = true; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchAt = now; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "tail-idle-latch"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now; return 0; } } } const tailIdleStopRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_TAIL_IDLE_STOP_MS || 0); const tailIdleStopMs = Number.isFinite(tailIdleStopRaw) && tailIdleStopRaw > 0 ? Math.min(tailIdleStopRaw, 60000) : 0; if (tailIdleStopMs > 0 && !pc56867d0PrewindowRisk) { const tcg = globalThis.__qemuWasm64TcgStats || {}; const selected = tcg.selectedPcLoopStats || {}; const state = wasmTb.postdiffStateContract || {}; const selectedLastAt = Number(selected.lastAt || 0); const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0); const tailLastAt = Math.max(selectedLastAt, stateLastAt); const now = Date.now(); const tailIdleMs = tailLastAt > 0 ? now - tailLastAt : 0; if (tailLastAt > 0 && tailIdleMs >= tailIdleStopMs) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputStateBoundaryNoGuestTimerSkipTailIdleStop = true; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleStopMs = tailIdleStopMs; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs; stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt = selectedLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt = stateLastAt; stats.postInputStateBoundaryNoGuestTimerSkipTailIdleStops = (stats.postInputStateBoundaryNoGuestTimerSkipTailIdleStops || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "tail-idle"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now; return 0; } } reason = tailTransitionReady ? "state-boundary-pc5b11dd-tail-transition" : pc56867d0PrewindowRisk ? "state-boundary-pc56867d0-prewindow-risk" : pc5b11ddWindowBypassMinExact ? hpetDelta < threshold ? "state-boundary-pc5b11dd-window-bypass-hpet-delta" : "state-boundary-pc5b11dd-window-bypass-min-exact" : "state-boundary"; } const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); if (stateBoundaryEnabled) { if (isOn( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_ADAPTIVE_BURST)) { const envNumber = (name, fallback, minValue, maxValue) => { const raw = Number(env[name] || fallback); if (!Number.isFinite(raw) || raw < minValue) { return fallback; } return Math.min(raw, maxValue); }; const pc5510e0 = Number(exact.pc5510e0Enter || 0); const pc5b1120 = Number(exact.pc5b1120Enter || 0); const pc5b11dd = Number(exact.pc5b11ddEnter || 0); const windowMin = envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MIN", 1000, 0, 0x7fffffff); const windowMax = envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MAX", 1200, windowMin, 0x7fffffff); const catchupMinPc5b1120 = envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_CATCHUP_MIN_PC5B1120", 250000, 0, 0x7fffffff); const catchupMinPc5510e0 = envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_CATCHUP_MIN_PC5510E0", 18000, 0, 0x7fffffff); const readyMinPc5b1120 = envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_READY_MIN_PC5B1120", 400000, 0, 0x7fffffff); const readyMinPc5510e0 = envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_READY_MIN_PC5510E0", 18000, 0, 0x7fffffff); const stopPc5b1120 = envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_STOP_PC5B1120", 700000, 0, 0x7fffffff); const totalSkipCap = envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_TOTAL_SKIP_CAP", 0, 0, 0x7fffffff); const escapePc5b11dd = envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_ESCAPE_PC5B11DD", 1200, 0, 0x7fffffff); const phaseConfig = { prewindowRisk: { burst: envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PREWINDOW_RISK_BURST", 32, 0, 0x7fffffff), cooldown: envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PREWINDOW_RISK_COOLDOWN", 256, 0, 0x7fffffff), }, early: { burst: envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_EARLY_BURST", 128, 0, 0x7fffffff), cooldown: envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_EARLY_COOLDOWN", 128, 0, 0x7fffffff), }, catchup: { burst: envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_CATCHUP_BURST", 128, 0, 0x7fffffff), cooldown: envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_CATCHUP_COOLDOWN", 32, 0, 0x7fffffff), }, settle: { burst: envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_SETTLE_BURST", 64, 0, 0x7fffffff), cooldown: envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_SETTLE_COOLDOWN", 192, 0, 0x7fffffff), }, escape: { burst: envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_ESCAPE_BURST", 32, 0, 0x7fffffff), cooldown: envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_ESCAPE_COOLDOWN", 256, 0, 0x7fffffff), }, ready: { burst: envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_READY_BURST", 128, 0, 0x7fffffff), cooldown: envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_READY_COOLDOWN", 128, 0, 0x7fffffff), }, }; const now = Date.now(); let adaptive = globalThis.__qemuWasm64StateBoundaryAdaptiveBurst; if (!adaptive || adaptive.until !== until) { adaptive = globalThis.__qemuWasm64StateBoundaryAdaptiveBurst = { until, seenWindow: false, used: 0, cooldown: 0, cycles: 0, phase: "", totalUsed: 0, }; } const inWindow = pc5b11dd >= windowMin && pc5b11dd <= windowMax; const activeWindow = inWindow || pc56867d0PrewindowRisk; if (inWindow && !adaptive.seenWindow) { adaptive.seenWindow = true; adaptive.firstAt = now; adaptive.firstPc5510e0 = pc5510e0; adaptive.firstPc5b1120 = pc5b1120; adaptive.firstPc5b11dd = pc5b11dd; } stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveBurst = true; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWindowMin = windowMin; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWindowMax = windowMax; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveSeenWindow = !!adaptive.seenWindow; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveFirstAt = adaptive.firstAt || 0; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveFirstPc5510e0 = adaptive.firstPc5510e0 || 0; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveFirstPc5b1120 = adaptive.firstPc5b1120 || 0; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveFirstPc5b11dd = adaptive.firstPc5b11dd || 0; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc56867d0Returns = pc56867d0Returns; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePrewindowRisk = !!pc56867d0PrewindowRisk; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCatchupMinPc5b1120 = catchupMinPc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCatchupMinPc5510e0 = catchupMinPc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveReadyMinPc5b1120 = readyMinPc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveReadyMinPc5510e0 = readyMinPc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveStopPc5b1120 = stopPc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveTotalSkipCap = totalSkipCap; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveEscapePc5b11dd = escapePc5b11dd; const pc56867d0WindowGuardEnabled = isOn( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PC56867D0_WINDOW_GUARD); const pc56867d0WindowGuardMinReturns = envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PC56867D0_WINDOW_GUARD_MIN_RETURNS", 2048, 0, 0x7fffffff); const pc56867d0WindowGuardMinPc5b11dd = envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PC56867D0_WINDOW_GUARD_MIN_PC5B11DD", windowMin, 0, 0x7fffffff); const pc56867d0WindowGuardMaxPc5b11dd = envNumber( "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PC56867D0_WINDOW_GUARD_MAX_PC5B11DD", windowMax, pc56867d0WindowGuardMinPc5b11dd, 0x7fffffff); const pc56867d0WindowGuard = pc56867d0WindowGuardEnabled && activeWindow && pc56867d0Returns >= pc56867d0WindowGuardMinReturns && pc5b11dd >= pc56867d0WindowGuardMinPc5b11dd && pc5b11dd <= pc56867d0WindowGuardMaxPc5b11dd; if (pc56867d0WindowGuardEnabled) { stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc56867d0WindowGuardEnabled = true; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc56867d0WindowGuardMinReturns = pc56867d0WindowGuardMinReturns; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc56867d0WindowGuardMinPc5b11dd = pc56867d0WindowGuardMinPc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc56867d0WindowGuardMaxPc5b11dd = pc56867d0WindowGuardMaxPc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc56867d0WindowGuardActive = pc56867d0WindowGuard; } if (!activeWindow) { stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWaitReason = adaptive.seenWindow ? "adaptive-window-exit" : "adaptive-await-window"; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWaitReason; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now; return 0; } if (pc56867d0WindowGuard) { stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWaitReason = "adaptive-pc56867d0-window-guard"; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "adaptive-pc56867d0-window-guard"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now; return 0; } if (pc5b1120 >= stopPc5b1120) { stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWaitReason = "adaptive-stop-pc5b1120"; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "adaptive-stop-pc5b1120"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now; return 0; } let phase = "early"; const escapedWindow = pc5b11dd > escapePc5b11dd && pc5b11dd <= windowMax; if (pc56867d0PrewindowRisk) { phase = "prewindowRisk"; } else if (escapedWindow) { phase = "escape"; } else if (pc5b1120 >= readyMinPc5b1120 && pc5510e0 >= readyMinPc5510e0) { phase = "ready"; } else if (pc5b1120 >= catchupMinPc5b1120 && pc5510e0 < catchupMinPc5510e0) { phase = "catchup"; } else if (pc5b1120 >= catchupMinPc5b1120) { phase = "settle"; } stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveEscapedWindow = escapedWindow; const config = phaseConfig[phase] || phaseConfig.early; if (adaptive.phase !== phase) { adaptive.phase = phase; adaptive.used = 0; adaptive.cooldown = 0; adaptive.phaseStartedAt = now; adaptive.phaseStartedPc5510e0 = pc5510e0; adaptive.phaseStartedPc5b1120 = pc5b1120; adaptive.phaseStartedPc5b11dd = pc5b11dd; } stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePhase = phase; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePhaseStartedAt = adaptive.phaseStartedAt || 0; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePhasePc5510e0 = adaptive.phaseStartedPc5510e0 || 0; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePhasePc5b1120 = adaptive.phaseStartedPc5b1120 || 0; stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePhasePc5b11dd = adaptive.phaseStartedPc5b11dd || 0; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveBurstMaxChecks = config.burst; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCooldownChecksTarget = config.cooldown; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCycles = adaptive.cycles; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveTotalUsed = adaptive.totalUsed; if (totalSkipCap > 0 && adaptive.totalUsed >= totalSkipCap) { stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWaitReason = "adaptive-total-skip-cap"; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "adaptive-total-skip-cap"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now; return 0; } if (config.burst <= 0) { stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWaitReason = "adaptive-phase-disabled"; stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "adaptive-phase-disabled"; stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120; stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd; stats.postInputStateBoundaryNoGuestTimerSkipWaits = (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now; return 0; } if (adaptive.cooldown > 0) { adaptive.cooldown--; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCooling = true; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCooldownRemaining = adaptive.cooldown; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCooldownChecks = (stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCooldownChecks || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveAt = now; return 0; } if (adaptive.used >= config.burst) { stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveExhausted = true; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveUsed = adaptive.used; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveExhaustedCount = (stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveExhaustedCount || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveExhaustedAt = now; adaptive.used = 0; adaptive.cooldown = config.cooldown; adaptive.cycles++; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCycles = adaptive.cycles; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCooldownRemaining = adaptive.cooldown; return 0; } adaptive.used++; adaptive.totalUsed++; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveUsed = adaptive.used; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveTotalUsed = adaptive.totalUsed; stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCycles = adaptive.cycles; reason = "state-boundary-pc5b11dd-adaptive-" + phase; } const burstMaxRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_SKIP_MAX_CHECKS || 0); const burstCooldownRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_SKIP_COOLDOWN_CHECKS || 0); const burstMax = Number.isFinite(burstMaxRaw) && burstMaxRaw > 0 ? Math.min(burstMaxRaw, 0x7fffffff) : 0; const burstCooldown = Number.isFinite(burstCooldownRaw) && burstCooldownRaw > 0 ? Math.min(burstCooldownRaw, 0x7fffffff) : 0; if (burstMax > 0) { let burstState = globalThis.__qemuWasm64StateBoundarySkipBurst; if (!burstState || burstState.until !== until) { burstState = globalThis.__qemuWasm64StateBoundarySkipBurst = { until, used: 0, cooldown: 0, cycles: 0, }; } if (burstState.cooldown > 0) { burstState.cooldown--; stats.postInputStateBoundaryNoGuestTimerSkipBurstCooling = true; stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownRemaining = burstState.cooldown; stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownChecks = (stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownChecks || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipBurstMaxChecks = burstMax; stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownChecksTarget = burstCooldown; stats.postInputStateBoundaryNoGuestTimerSkipBurstAt = Date.now(); return 0; } if (burstState.used >= burstMax) { stats.postInputStateBoundaryNoGuestTimerSkipBurstExhausted = true; stats.postInputStateBoundaryNoGuestTimerSkipBurstMaxChecks = burstMax; stats.postInputStateBoundaryNoGuestTimerSkipBurstUsed = burstState.used; stats.postInputStateBoundaryNoGuestTimerSkipBurstExhaustedCount = (stats.postInputStateBoundaryNoGuestTimerSkipBurstExhaustedCount || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipBurstExhaustedAt = Date.now(); if (burstCooldown > 0) { burstState.used = 0; burstState.cooldown = burstCooldown; burstState.cycles++; stats.postInputStateBoundaryNoGuestTimerSkipBurstCycles = burstState.cycles; stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownRemaining = burstState.cooldown; stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownChecksTarget = burstCooldown; } return 0; } burstState.used++; stats.postInputStateBoundaryNoGuestTimerSkipBurstMaxChecks = burstMax; stats.postInputStateBoundaryNoGuestTimerSkipBurstUsed = burstState.used; stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownChecksTarget = burstCooldown; stats.postInputStateBoundaryNoGuestTimerSkipBurstCycles = burstState.cycles; } } stats.postInputHpetDeltaNoGuestTimerSkipActive = true; stats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta; stats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold; stats.postInputHpetDeltaNoGuestTimerSkipChecks = (stats.postInputHpetDeltaNoGuestTimerSkipChecks || 0) + 1; stats.postInputHpetDeltaNoGuestTimerSkipAt = Date.now(); stats.postInputHpetDeltaNoGuestTimerSkipReason = reason; if (stateBoundaryEnabled) { stats.postInputStateBoundaryNoGuestTimerSkipActive = true; stats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta; stats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 = Number(exact.pc5510e0Enter || 0); stats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 = Number(exact.pc5b1120Enter || 0); stats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd = Number(exact.pc5b11ddEnter || 0); stats.postInputStateBoundaryNoGuestTimerSkipChecks = (stats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1; stats.postInputStateBoundaryNoGuestTimerSkipAt = Date.now(); } return 1; }
function browser_tcg_js_hpet_delta_guest_timer_yield_active() { const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); if (!until || Date.now() > until) { return 0; } const env = globalThis.__qemuWasm64Env || {}; const enabledRaw = env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_GUEST_TIMER_HOST_YIELD; if (!/^(1|true|on|yes)$/i.test(String(enabledRaw || ""))) { return 0; } const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const thresholdRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_GUEST_TIMER_HOST_YIELD_THRESHOLD || 20); const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0 ? thresholdRaw : 20; if (hpetDelta < threshold) { return 0; } const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputHpetDeltaGuestTimerYieldActive = true; stats.postInputHpetDeltaGuestTimerYieldDelta = hpetDelta; stats.postInputHpetDeltaGuestTimerYieldThreshold = threshold; stats.postInputHpetDeltaGuestTimerYieldChecks = (stats.postInputHpetDeltaGuestTimerYieldChecks || 0) + 1; stats.postInputHpetDeltaGuestTimerYieldAt = Date.now(); return 1; }
function browser_tcg_js_hpet_delta_guest_timer_drain_slices() { const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); if (!until || Date.now() > until) { return 0; } const env = globalThis.__qemuWasm64Env || {}; const slicesRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_GUEST_TIMER_DRAIN_SLICES || 0); if (!Number.isFinite(slicesRaw) || slicesRaw <= 0) { return 0; } const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const thresholdRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_GUEST_TIMER_DRAIN_THRESHOLD || 18); const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0 ? thresholdRaw : 18; if (hpetDelta < threshold) { return 0; } const slices = Math.min(slicesRaw, 1024) >>> 0; const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputHpetDeltaGuestTimerDrainActive = true; stats.postInputHpetDeltaGuestTimerDrainDelta = hpetDelta; stats.postInputHpetDeltaGuestTimerDrainThreshold = threshold; stats.postInputHpetDeltaGuestTimerDrainSlices = slices; stats.postInputHpetDeltaGuestTimerDrainArms = (stats.postInputHpetDeltaGuestTimerDrainArms || 0) + 1; stats.postInputHpetDeltaGuestTimerDrainAt = Date.now(); return slices; }
function browser_tcg_js_pc56867d0_exact_host_yield_active() { const env = globalThis.__qemuWasm64Env || {}; const isOn = value => /^(1|true|on|yes)$/i.test(String(value || "")); if (!isOn(env.QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD)) { return 0; } const postInputOnlyRaw = env.QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_POST_INPUT_ONLY; const postInputOnly = postInputOnlyRaw === undefined || postInputOnlyRaw === null || String(postInputOnlyRaw).length === 0 || isOn(postInputOnlyRaw); if (postInputOnly) { const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); if (!until || Date.now() > until) { return 0; } } const wasmTb = globalThis.__qemuWasm64WasmTbStats || {}; const exact = wasmTb.postdiffExactProbe || {}; const pc5510e0 = Number(exact.pc5510e0Enter || 0); const pc5b1120 = Number(exact.pc5b1120Enter || 0); const pc5b11dd = Number(exact.pc5b11ddEnter || 0); const numberEnv = (name, fallback, minValue, maxValue) => { const raw = Number(env[name]); const value = Number.isFinite(raw) ? raw : fallback; return Math.min(Math.max(value, minValue), maxValue); }; const minPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MIN_PC5510E0", 20000, 0, 0x7fffffff); const maxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MAX_PC5510E0", 42000, minPc5510e0, 0x7fffffff); const minPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MIN_PC5B1120", 480000, 0, 0x7fffffff); const maxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MAX_PC5B1120", 900000, minPc5b1120, 0x7fffffff); const minPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MIN_PC5B11DD", 1136, 0, 0x7fffffff); const maxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MAX_PC5B11DD", 1200, minPc5b11dd, 0x7fffffff); const tcgStats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const root = tcgStats.pc56867d0ExactHostYield || (tcgStats.pc56867d0ExactHostYield = { checks: 0, inWindow: 0, yields: 0, }); root.checks++; root.lastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lastConfig = { minPc5510e0, maxPc5510e0, minPc5b1120, maxPc5b1120, minPc5b11dd, maxPc5b11dd, postInputOnly, }; const inWindow = pc5510e0 >= minPc5510e0 && pc5510e0 <= maxPc5510e0 && pc5b1120 >= minPc5b1120 && pc5b1120 <= maxPc5b1120 && pc5b11dd >= minPc5b11dd && pc5b11dd <= maxPc5b11dd; if (!inWindow) { root.outOfWindow = (root.outOfWindow || 0) + 1; return 0; } root.inWindow++; root.lastInWindowAt = Date.now(); root.lastInWindowExact = { pc5510e0, pc5b1120, pc5b11dd }; const maxYields = numberEnv( "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MAX_YIELDS", 512, 0, 1000000); if (maxYields > 0 && Number(root.yields || 0) >= maxYields) { root.maxYieldStops = (root.maxYieldStops || 0) + 1; root.lastStopReason = "max-yields"; return 0; } const minIntervalMs = numberEnv( "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MIN_INTERVAL_MS", 0, 0, 60000); const now = Date.now(); if (minIntervalMs > 0 && root.lastYieldAt !== undefined && now - Number(root.lastYieldAt || 0) < minIntervalMs) { root.intervalStops = (root.intervalStops || 0) + 1; root.lastStopReason = "min-interval"; return 0; } root.yields = (root.yields || 0) + 1; root.lastYieldAt = now; root.lastYieldExact = { pc5510e0, pc5b1120, pc5b11dd }; return 1; }
function browser_tcg_js_post873_timer_handoff(event,a,b,c,start_pc,post_pc,ret) { const env = globalThis.__qemuWasm64Env || {}; const isOn = value => /^(1|true|on|yes)$/i.test(String(value || "")); if (!isOn(env.QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_TRACE)) { return; } const toNumber = value => typeof value === "bigint" ? Number(value) : value; const toRawU64 = value => { if (typeof value === "bigint") { return BigInt.asUintN(64, value); } const n = Number(value || 0); if (!Number.isFinite(n)) { return 0n; } return BigInt.asUintN(64, BigInt(Math.trunc(n))); }; const toHex = value => { const raw = toRawU64(value); return raw ? "0x" + raw.toString(16) : "0x0"; }; const envNum = (name, fallback) => { const raw = env[name]; if (raw === undefined || raw === null || String(raw).length === 0) { return fallback; } const parsed = Number(raw); return Number.isFinite(parsed) ? parsed : fallback; }; const copyPrimitiveMap = (source, limit) => { const out = {}; let count = 0; if (!source) { return out; } for (const key of Object.keys(source)) { if (count >= limit) { break; } const value = source[key]; const type = typeof value; if (value === null || type === "number" || type === "string" || type === "boolean") { out[key] = value; count++; } } return out; }; const copySelectedPc = obj => { if (!obj) { return null; } const out = copyPrimitiveMap(obj, 32); if (obj.last) { out.last = copyPrimitiveMap(obj.last, 32); } return out; }; const wasmTb = globalThis.__qemuWasm64WasmTbStats || {}; const exact = wasmTb.postdiffExactProbe || {}; const pc5510e0 = Number(exact.pc5510e0Enter || 0); const pc5b1120 = Number(exact.pc5b1120Enter || 0); const pc5b11dd = Number(exact.pc5b11ddEnter || 0); const minPc5510e0 = envNum( "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_MIN_PC5510E0", 0); const maxPc5510e0 = envNum( "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_MAX_PC5510E0", 2000); const minPc5b1120 = envNum( "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_MIN_PC5B1120", 36000); const maxPc5b1120 = envNum( "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_MAX_PC5B1120", 45000); const minPc5b11dd = envNum( "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_MIN_PC5B11DD", 873); const maxPc5b11dd = envNum( "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_MAX_PC5B11DD", 873); const inRange = (value, min, max) => value >= min && (max < 0 || value <= max); if (!inRange(pc5510e0, minPc5510e0, maxPc5510e0) || !inRange(pc5b1120, minPc5b1120, maxPc5b1120) || !inRange(pc5b11dd, minPc5b11dd, maxPc5b11dd)) { return; } const tcg = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const root = tcg.post873TimerHandoff || (tcg.post873TimerHandoff = { total: 0, byEvent: {}, byExact: {}, byHpetDelta: {}, recent: [], }); const names = [ "pre-timers", "post-timers", "guest-timer-yield", "quiet-cpu-skip", "no-guest-timer-cpu-skip", "no-cpu", "pre-cpu", "post-cpu", "post-cpu-timers", "post-cpu-guest-timer-yield", "pc56867d0-host-yield", "late-guest-timer-drain", ]; const eventId = Number(event) | 0; const eventName = names[eventId] || ("event-" + eventId); const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const exactKey = pc5510e0 + "/" + pc5b1120 + "/" + pc5b11dd; const hpetDeltaKey = String(Math.trunc(hpetDelta)); const cpuIrqStats = globalThis.__qemuWasm64CpuIrqStats || {}; const tcgIrqStats = globalThis.__qemuWasm64TcgInterruptStats || {}; const x86IrqStats = globalThis.__qemuWasm64X86InterruptStats || {}; const snapshotCounters = () => ({ at: Date.now(), entries: Number(tcg.entries || 0), exits: Number(tcg.exits || 0), timerProgress: Number(tcg.timerProgress || 0), guestTimerProgress: Number(tcg.guestTimerProgress || 0), hpetCallbacks: Number(hpet.callbacks || 0), hpetIrqUpdates: Number(hpet.irqUpdates || 0), cpuInterrupt: Number(cpuIrqStats.cpuInterrupt || 0), qemuCpuKick: Number(cpuIrqStats.qemuCpuKick || 0), pendingSeen: Number(tcgIrqStats.pendingSeen || 0), targetCalls: Number(tcgIrqStats.targetCalls || 0), targetHandled: Number(tcgIrqStats.targetHandled || 0), targetIgnored: Number(tcgIrqStats.targetIgnored || 0), hardDelivered: Number(x86IrqStats.hardDelivered || 0), nonePending: Number(x86IrqStats.nonePending || 0), x86Total: Number(x86IrqStats.total || 0), x86RecentLength: Array.isArray(x86IrqStats.recent) ? x86IrqStats.recent.length : 0, }); const summarizeX86Events = (before, after) => { const recent = Array.isArray(x86IrqStats.recent) ? x86IrqStats.recent : []; const beforeTotal = Number(before.x86Total || 0); const afterTotal = Number(after.x86Total || 0); const events = []; for (const ev of recent) { const seq = Number(ev && ev.seq || 0); if (seq > beforeTotal && seq <= afterTotal) { events.push({ seq, event: String(ev.event || ""), rawRequest: Number(ev.rawRequest || 0), pendingRequest: Number(ev.pendingRequest || 0), intno: Number(ev.intno || 0), at: Number(ev.at || 0), }); } } const byIntno = {}; const hardEvents = []; for (const ev of events) { if (ev.event !== "hardDelivered" || ev.intno < 0) { continue; } const key = String(ev.intno); byIntno[key] = (byIntno[key] || 0) + 1; hardEvents.push(ev); } const intnoKey = Object.keys(byIntno).sort((a, b) => Number(a) - Number(b)).join("+") || "none"; return { events, byIntno, intnoKey, hardEvents, }; }; const pcPageBucket = pcHex => { const hex = String(pcHex || "0").toLowerCase(); if (!hex.startsWith("0x") || hex.length <= 6) { return hex; } return hex.slice(0, Math.max(2, hex.length - 4)) + "xxxx"; }; const pcRegionBucket = pcHex => { const hex = String(pcHex || "0").toLowerCase(); if (hex.startsWith("0x7df4495b11")) { return "target-5b11"; } if (hex.startsWith("0x7df4495510")) { return "target-5510"; } if (hex.startsWith("0xfffff80030dd")) { return "k30dd"; } if (hex.startsWith("0xfffff8002e029")) { return "k2e029"; } if (hex.startsWith("0xfffff8002e04")) { return "k2e04"; } if (hex.startsWith("0xfffff8002e09")) { return "k2e09"; } if (hex.startsWith("0xfffff8002fd236")) { return "k2fd236"; } if (hex.startsWith("0xfffff8002f77") || hex.startsWith("0xfffff8002f78")) { return "k2f77-78"; } if (hex.startsWith("0xfffff8002e")) { return "k2e-other"; } if (hex.startsWith("0xfffff8002f")) { return "k2f-other"; } if (hex.startsWith("0xfffff736")) { return "kfffff736"; } if (hex.startsWith("0xfffff800")) { return "kfffff800-other"; } return pcPageBucket(hex); }; const deltaKeys = [ "entries", "exits", "timerProgress", "guestTimerProgress", "hpetCallbacks", "hpetIrqUpdates", "cpuInterrupt", "qemuCpuKick", "pendingSeen", "targetCalls", "targetHandled", "targetIgnored", "hardDelivered", "nonePending", ]; const emptyDeltaTotals = () => { const out = {}; for (const key of deltaKeys) { out[key] = 0; } return out; }; const makePathBucket = () => ({ unique: 0, overflow: 0, items: {}, }); const pathSample = window => { const first = window[0] || {}; const last = window[window.length - 1] || {}; const totals = emptyDeltaTotals(); const byIntno = {}; for (const edgeSample of window) { const edgeDeltas = edgeSample.deltas || {}; for (const key of deltaKeys) { totals[key] += Number(edgeDeltas[key] || 0); } for (const [intno, count] of Object.entries( edgeSample.x86ByIntno || {})) { byIntno[intno] = (byIntno[intno] || 0) + Number(count || 0); } } const intnoKey = Object.keys(byIntno).sort((a, b) => Number(a) - Number(b)).join("+") || "none"; return { firstSeq: first.seq, lastSeq: last.seq, len: window.length, startPcHex: first.startPcHex, postPcHex: last.postPcHex, startRegion: first.startRegion, postRegion: last.postRegion, hpetDeltaBefore: first.hpetDeltaBefore, hpetDeltaAfter: last.hpetDeltaAfter, deltas: totals, x86ByIntno: byIntno, x86IntnoKey: intnoKey, selectedAfter: last.selectedAfter, }; }; const addPathItem = (bucket, key, window, maxKeys) => { if (!key) { key = "(empty)"; } let item = bucket.items[key]; if (!item && bucket.unique >= maxKeys) { key = "__overflow__"; item = bucket.items[key]; bucket.overflow++; } if (!item) { item = { key, count: 0, first: null, last: null, deltaTotals: emptyDeltaTotals(), byIntno: {}, maxHardDelivered: 0, maxPendingSeen: 0, maxHostMs: 0, }; bucket.items[key] = item; if (key !== "__overflow__") { bucket.unique++; } } const sample = pathSample(window); item.count++; if (!item.first) { item.first = sample; } item.last = sample; for (const deltaKey of deltaKeys) { item.deltaTotals[deltaKey] += Number(sample.deltas[deltaKey] || 0); } for (const [intno, count] of Object.entries(sample.x86ByIntno || {})) { item.byIntno[intno] = (item.byIntno[intno] || 0) + Number(count || 0); } item.maxHardDelivered = Math.max( item.maxHardDelivered, Number(sample.deltas.hardDelivered || 0)); item.maxPendingSeen = Math.max( item.maxPendingSeen, Number(sample.deltas.pendingSeen || 0)); item.maxHostMs = Math.max( item.maxHostMs, window.reduce((sum, edgeSample) => sum + Number(edgeSample.hostMs || 0), 0)); }; root.total++; root.byEvent[eventName] = (root.byEvent[eventName] || 0) + 1; root.byExact[exactKey] = (root.byExact[exactKey] || 0) + 1; root.byHpetDelta[hpetDeltaKey] = (root.byHpetDelta[hpetDeltaKey] || 0) + 1; const selected = tcg.selectedPcLoopStats || {}; const selectedByPc = selected.byPc || {}; const selectedSubset = {}; for (const key of [ "pc30dd19c0", "pc5b1120", "pc5b11dd", "pc5510e0", "pc56867d0", "pc2e029111", ]) { if (selectedByPc[key]) { selectedSubset[key] = copySelectedPc(selectedByPc[key]); } } const item = { seq: root.total, at: Date.now(), event: eventName, a: Number(a) | 0, b: Number(b) | 0, c: Number(c) | 0, ret: Number(ret) | 0, startPcHex: toHex(start_pc), postPcHex: toHex(post_pc), exact: { pc5510e0Enter: pc5510e0, pc5b1120Enter: pc5b1120, pc5b11ddEnter: pc5b11dd, primitive: copyPrimitiveMap(exact, 80), }, hpet: { arms: Number(hpet.arms || 0), callbacks: Number(hpet.callbacks || 0), irqUpdates: Number(hpet.irqUpdates || 0), minPeriodOverrideCallbackDelta: hpetDelta, minPeriodOverrideCurrentMs: Number(hpet.minPeriodOverrideCurrentMs || 0), lastArm: hpet.lastArm || null, lastCallback: hpet.lastCallback || null, lastIrq: hpet.lastIrq || null, }, tcg: { entries: Number(tcg.entries || 0), exits: Number(tcg.exits || 0), schedules: Number(tcg.schedules || 0), timerRuns: Number(tcg.timerRuns || 0), timerProgress: Number(tcg.timerProgress || 0), guestTimerRuns: Number(tcg.guestTimerRuns || 0), guestTimerProgress: Number(tcg.guestTimerProgress || 0), noGuestTimerCpuSkips: Number(tcg.noGuestTimerCpuSkips || 0), noGuestTimerCpuHeartbeats: Number(tcg.noGuestTimerCpuHeartbeats || 0), lateGuestTimerDrainPulses: Number(tcg.lateGuestTimerDrainPulses || 0), postInputStateBoundaryNoGuestTimerSkipWaitReason: tcg.postInputStateBoundaryNoGuestTimerSkipWaitReason || "", postInputHpetDeltaNoGuestTimerSkipReason: tcg.postInputHpetDeltaNoGuestTimerSkipReason || "", }, selectedPcLoopStats: { last: copySelectedPc(selected.last), byPc: selectedSubset, }, irq: { cpu: copyPrimitiveMap(globalThis.__qemuWasm64CpuIrqStats, 64), tcg: copyPrimitiveMap(globalThis.__qemuWasm64TcgInterruptStats, 64), x86: copyPrimitiveMap(globalThis.__qemuWasm64X86InterruptStats, 64), }, }; if (!root.first) { root.first = item; } root.last = item; if (eventId === 6) { root.pendingCpuEdge = { seq: root.total, at: item.at, startPcHex: item.startPcHex, counters: snapshotCounters(), hpetDelta, exactKey, selectedLast: item.selectedPcLoopStats.last, }; } else if (eventId === 7) { const cpuEdges = root.cpuEdges || (root.cpuEdges = { total: 0, uniqueEdges: 0, overflowEdges: 0, byEdge: {}, byStart: {}, byPost: {}, byRet: {}, byHpetDelta: {}, recent: [], }); const pending = root.pendingCpuEdge || {}; if (!pending.counters) { cpuEdges.unpairedPostCpu = (cpuEdges.unpairedPostCpu || 0) + 1; cpuEdges.lastUnpairedPostCpu = { traceSeq: root.total, at: item.at, startPcHex: item.startPcHex, postPcHex: item.postPcHex, ret: item.ret, hpetDelta, exactKey, }; } else { const before = pending.counters || {}; const after = snapshotCounters(); const startHex = pending.startPcHex || item.startPcHex; const postHex = item.postPcHex; let edgeKey = startHex + ">" + postHex; const edgeMax = Math.max(1, Math.min(4096, envNum( "QEMU_WASM64_TCG_POST873_KERNEL_EDGE_MAX_EDGES", 4096))); let edge = cpuEdges.byEdge[edgeKey]; if (!edge && cpuEdges.uniqueEdges >= edgeMax) { edgeKey = "__overflow__"; edge = cpuEdges.byEdge[edgeKey]; cpuEdges.overflowEdges++; } if (!edge) { edge = { edge: edgeKey, startPcHex: startHex, postPcHex: postHex, count: 0, byRet: {}, first: null, last: null, deltaTotals: { entries: 0, exits: 0, timerProgress: 0, guestTimerProgress: 0, hpetCallbacks: 0, hpetIrqUpdates: 0, cpuInterrupt: 0, qemuCpuKick: 0, pendingSeen: 0, targetCalls: 0, targetHandled: 0, targetIgnored: 0, hardDelivered: 0, nonePending: 0, }, maxHostMs: 0, }; cpuEdges.byEdge[edgeKey] = edge; if (edgeKey !== "__overflow__") { cpuEdges.uniqueEdges++; } } const deltas = {}; for (const key of Object.keys(edge.deltaTotals)) { deltas[key] = Number(after[key] || 0) - Number(before[key] || 0); edge.deltaTotals[key] += deltas[key]; } const x86Edge = summarizeX86Events(before, after); const hostMs = Math.max(0, Number(after.at || 0) - Number(before.at || 0)); edge.maxHostMs = Math.max(edge.maxHostMs, hostMs); edge.count++; edge.byRet[String(item.ret)] = (edge.byRet[String(item.ret)] || 0) + 1; cpuEdges.total++; cpuEdges.byStart[startHex] = (cpuEdges.byStart[startHex] || 0) + 1; cpuEdges.byPost[postHex] = (cpuEdges.byPost[postHex] || 0) + 1; cpuEdges.byRet[String(item.ret)] = (cpuEdges.byRet[String(item.ret)] || 0) + 1; cpuEdges.byHpetDelta[hpetDeltaKey] = (cpuEdges.byHpetDelta[hpetDeltaKey] || 0) + 1; const sample = { seq: cpuEdges.total, traceSeq: root.total, at: item.at, edge: edgeKey, startPcHex: startHex, postPcHex: postHex, startPage: pcPageBucket(startHex), postPage: pcPageBucket(postHex), startRegion: pcRegionBucket(startHex), postRegion: pcRegionBucket(postHex), ret: item.ret, hostMs, hpetDeltaBefore: pending.hpetDelta, hpetDeltaAfter: hpetDelta, exactKey, deltas, x86ByIntno: x86Edge.byIntno, x86IntnoKey: x86Edge.intnoKey, x86Events: x86Edge.hardEvents.slice(-8), selectedBeforeKey: pending.selectedLast ? pending.selectedLast.key : "", selectedAfterKey: item.selectedPcLoopStats.last ? item.selectedPcLoopStats.last.key : "", }; if (isOn(env.QEMU_WASM64_TCG_POST873_KERNEL_EDGE_FULL_SAMPLE)) { sample.before = before; sample.after = after; sample.selectedBefore = pending.selectedLast || null; sample.selectedAfter = item.selectedPcLoopStats.last; } if (!edge.first) { edge.first = sample; } edge.last = sample; if (!cpuEdges.first) { cpuEdges.first = sample; } cpuEdges.last = sample; const edgeRecentMax = Math.max(0, Math.min(2048, envNum( "QEMU_WASM64_TCG_POST873_KERNEL_EDGE_RECENT_MAX", 128))); if (edgeRecentMax > 0) { cpuEdges.recent.push(sample); while (cpuEdges.recent.length > edgeRecentMax) { cpuEdges.recent.shift(); } } const pathMaxKeys = Math.max(1, Math.min(8192, envNum( "QEMU_WASM64_TCG_POST873_KERNEL_PATH_MAX_KEYS", 2048))); const pathRingMax = Math.max(4, Math.min(64, envNum( "QEMU_WASM64_TCG_POST873_KERNEL_PATH_RING_MAX", 32))); const pathRecentMax = Math.max(0, Math.min(1024, envNum( "QEMU_WASM64_TCG_POST873_KERNEL_PATH_RECENT_MAX", 96))); const paths = cpuEdges.paths || (cpuEdges.paths = { total: 0, ring: [], recentIrq: [], byStartRegion: {}, byPostRegion: {}, byRegionEdge: {}, byPageEdge: {}, byRegion4: makePathBucket(), byRegion8: makePathBucket(), byRegion16: makePathBucket(), byPage4: makePathBucket(), byExact4: makePathBucket(), irqRegion4: makePathBucket(), irqRegion8: makePathBucket(), irqPage4: makePathBucket(), byIntnoRegion4: makePathBucket(), byIntnoRegion8: makePathBucket(), byIntnoPage4: makePathBucket(), byIntnoExact4: makePathBucket(), byIntno: {}, }); for (const bucketName of [ "byRegion4", "byRegion8", "byRegion16", "byPage4", "byExact4", "irqRegion4", "irqRegion8", "irqPage4", "byIntnoRegion4", "byIntnoRegion8", "byIntnoPage4", "byIntnoExact4", ]) { if (!paths[bucketName]) { paths[bucketName] = makePathBucket(); } } if (!paths.byIntno) { paths.byIntno = {}; } const incPlain = (map, key) => { map[key] = (map[key] || 0) + 1; }; paths.total++; incPlain(paths.byStartRegion, sample.startRegion); incPlain(paths.byPostRegion, sample.postRegion); incPlain(paths.byRegionEdge, sample.startRegion + ">" + sample.postRegion); incPlain(paths.byPageEdge, sample.startPage + ">" + sample.postPage); const compactSample = { seq: sample.seq, edge: sample.edge, startPcHex: sample.startPcHex, postPcHex: sample.postPcHex, startPage: sample.startPage, postPage: sample.postPage, startRegion: sample.startRegion, postRegion: sample.postRegion, ret: sample.ret, hostMs: sample.hostMs, hpetDeltaBefore: sample.hpetDeltaBefore, hpetDeltaAfter: sample.hpetDeltaAfter, deltas: sample.deltas, x86ByIntno: sample.x86ByIntno, x86IntnoKey: sample.x86IntnoKey, x86Events: sample.x86Events, selectedAfter: sample.selectedAfterKey, }; paths.ring.push(compactSample); while (paths.ring.length > pathRingMax) { paths.ring.shift(); } const addWindowPaths = (width, regionBucket, pageBucket, exactBucket) => { if (paths.ring.length < width) { return; } const window = paths.ring.slice(paths.ring.length - width); addPathItem(regionBucket, window.map(edgeSample => edgeSample.postRegion).join(">"), window, pathMaxKeys); if (pageBucket) { addPathItem(pageBucket, window.map(edgeSample => edgeSample.postPage).join(">"), window, Math.max(128, Math.min(pathMaxKeys, 1024))); } if (exactBucket) { addPathItem(exactBucket, window.map(edgeSample => edgeSample.postPcHex).join(">"), window, Math.max(128, Math.min(pathMaxKeys, 1024))); } }; addWindowPaths(4, paths.byRegion4, paths.byPage4, paths.byExact4); addWindowPaths(8, paths.byRegion8, null, null); addWindowPaths(16, paths.byRegion16, null, null); if (sample.x86IntnoKey && sample.x86IntnoKey !== "none") { for (const [intno, count] of Object.entries(sample.x86ByIntno || {})) { paths.byIntno[intno] = (paths.byIntno[intno] || 0) + Number(count || 0); } const intno4 = paths.ring.slice(Math.max(0, paths.ring.length - 4)); const intno8 = paths.ring.slice(Math.max(0, paths.ring.length - 8)); if (intno4.length > 0) { const region4 = intno4.map(edgeSample => edgeSample.postRegion).join(">"); const page4 = intno4.map(edgeSample => edgeSample.postPage).join(">"); const exact4 = intno4.map(edgeSample => edgeSample.postPcHex).join(">"); addPathItem(paths.byIntnoRegion4, sample.x86IntnoKey + ":" + region4, intno4, pathMaxKeys); addPathItem(paths.byIntnoPage4, sample.x86IntnoKey + ":" + page4, intno4, Math.max(128, Math.min(pathMaxKeys, 1024))); addPathItem(paths.byIntnoExact4, sample.x86IntnoKey + ":" + exact4, intno4, Math.max(128, Math.min(pathMaxKeys, 512))); } if (intno8.length > 0) { addPathItem(paths.byIntnoRegion8, sample.x86IntnoKey + ":" + intno8.map(edgeSample => edgeSample.postRegion).join(">"), intno8, pathMaxKeys); } } const hasInterruptSignal = Number(sample.deltas.hardDelivered || 0) > 0 || Number(sample.deltas.pendingSeen || 0) > 0 || Number(sample.deltas.targetIgnored || 0) > 0; if (hasInterruptSignal) { const irq4 = paths.ring.slice(Math.max(0, paths.ring.length - 4)); const irq8 = paths.ring.slice(Math.max(0, paths.ring.length - 8)); if (irq4.length > 0) { addPathItem(paths.irqRegion4, irq4.map(edgeSample => edgeSample.postRegion).join(">"), irq4, pathMaxKeys); addPathItem(paths.irqPage4, irq4.map(edgeSample => edgeSample.postPage).join(">"), irq4, Math.max(128, Math.min(pathMaxKeys, 1024))); } if (irq8.length > 0) { addPathItem(paths.irqRegion8, irq8.map(edgeSample => edgeSample.postRegion).join(">"), irq8, pathMaxKeys); } if (pathRecentMax > 0) { paths.recentIrq.push({ seq: sample.seq, edge: sample.edge, startPcHex: sample.startPcHex, postPcHex: sample.postPcHex, startRegion: sample.startRegion, postRegion: sample.postRegion, hpetDeltaAfter: sample.hpetDeltaAfter, deltas: sample.deltas, x86ByIntno: sample.x86ByIntno, x86IntnoKey: sample.x86IntnoKey, x86Events: sample.x86Events, beforeRegionPath: irq8.map(edgeSample => edgeSample.postRegion), beforePagePath: irq4.map(edgeSample => edgeSample.postPage), selectedAfter: sample.selectedAfterKey, }); while (paths.recentIrq.length > pathRecentMax) { paths.recentIrq.shift(); } } } } root.pendingCpuEdge = null; } const recentMax = Math.max(0, Math.min(4096, envNum( "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_RECENT_MAX", 512))); if (recentMax > 0) { root.recent.push(item); while (root.recent.length > recentMax) { root.recent.shift(); } } }
function __asyncjs__browser_tcg_js_yield() { return Asyncify.handleAsync(async () => { await new Promise(resolve => setTimeout(resolve, 0)); }); }
function browser_tcg_js_stats(event,ret) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = { entries: 0, exits: 0, schedules: 0, kicks: 0, idleSchedules: 0, activeSchedules: 0, haltedExits: 0, otherExits: 0, hostYields: 0, timerRuns: 0, timerProgress: 0, inRun: false, lastRet: 0, lastIdle: false, }); if (event === 0) { stats.entries++; stats.inRun = true; stats.enteredAt = Date.now(); } else if (event === 1) { stats.exits++; stats.inRun = false; stats.lastRet = Number(ret) | 0; if ((Number(ret) | 0) === 0x10003) { stats.haltedExits++; } else { stats.otherExits++; } stats.exitedAt = Date.now(); } else if (event === 2) { stats.schedules++; stats.scheduledAt = Date.now(); } else if (event === 3) { stats.lastIdle = !!ret; if (ret) { stats.idleSchedules++; } else { stats.activeSchedules++; } } else if (event === 4) { stats.kicks++; stats.kickedAt = Date.now(); } else if (event === 5) { stats.hostYields++; stats.hostYieldedAt = Date.now(); } else if (event === 6) { stats.timerRuns++; if (ret) { stats.timerProgress++; } stats.timerRanAt = Date.now(); } else if (event === 7) { stats.mainLoopPolls = (stats.mainLoopPolls || 0) + 1; stats.mainLoopPolledAt = Date.now(); } else if (event === 8) { stats.dynamicCflagsChanges = (stats.dynamicCflagsChanges || 0) + 1; stats.dynamicCflags = Number(ret) >>> 0; stats.dynamicCflagsAt = Date.now(); } else if (event === 9) { stats.hostEventWakes = (stats.hostEventWakes || 0) + 1; stats.hostEventWokeAt = Date.now(); } else if (event === 10) { stats.quietSchedules = (stats.quietSchedules || 0) + 1; stats.quietScheduledAt = Date.now(); } else if (event === 11) { stats.quietCpuSkips = (stats.quietCpuSkips || 0) + 1; stats.quietCpuSkippedAt = Date.now(); } else if (event === 12) { stats.coalescedKicks = (stats.coalescedKicks || 0) + 1; stats.coalescedKickAt = Date.now(); } else if (event === 13) { stats.guestTimerRuns = (stats.guestTimerRuns || 0) + 1; if (ret) { stats.guestTimerProgress = (stats.guestTimerProgress || 0) + 1; } stats.guestTimerRanAt = Date.now(); } else if (event === 14) { stats.noGuestTimerCpuSkips = (stats.noGuestTimerCpuSkips || 0) + 1; stats.noGuestTimerCpuSkippedAt = Date.now(); } else if (event === 15) { stats.noGuestTimerCpuHeartbeats = (stats.noGuestTimerCpuHeartbeats || 0) + 1; stats.noGuestTimerCpuHeartbeatAt = Date.now(); } else if (event === 16) { stats.postInputHpetDeltaGuestTimerDrainDrained = (stats.postInputHpetDeltaGuestTimerDrainDrained || 0) + 1; stats.postInputHpetDeltaGuestTimerDrainRemaining = Number(ret) >>> 0; stats.postInputHpetDeltaGuestTimerDrainDrainedAt = Date.now(); } let traceRecent = globalThis.__qemuWasm64TcgSchedRecentTraceEnabled; if (traceRecent === undefined) { const env = globalThis.__qemuWasm64Env || {}; traceRecent = /^(1|true|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_SCHED_RECENT_TRACE || "")); globalThis.__qemuWasm64TcgSchedRecentTraceEnabled = !!traceRecent; const limitRaw = Number( env.QEMU_WASM64_TCG_SCHED_RECENT_TRACE_LIMIT || 2048); globalThis.__qemuWasm64TcgSchedRecentTraceLimit = Number.isFinite(limitRaw) && limitRaw > 0 ? Math.min(limitRaw | 0, 16384) : 2048; } if (traceRecent) { const recent = stats.recentSchedulerEvents || (stats.recentSchedulerEvents = []); recent.push({ event: Number(event) | 0, ret: Number(ret) | 0, at: Date.now(), entries: Number(stats.entries || 0), exits: Number(stats.exits || 0), schedules: Number(stats.schedules || 0), activeSchedules: Number(stats.activeSchedules || 0), idleSchedules: Number(stats.idleSchedules || 0), kicks: Number(stats.kicks || 0), hostYields: Number(stats.hostYields || 0), timerRuns: Number(stats.timerRuns || 0), timerProgress: Number(stats.timerProgress || 0), guestTimerRuns: Number(stats.guestTimerRuns || 0), guestTimerProgress: Number(stats.guestTimerProgress || 0), noGuestTimerCpuSkips: Number(stats.noGuestTimerCpuSkips || 0), noGuestTimerCpuHeartbeats: Number(stats.noGuestTimerCpuHeartbeats || 0), inRun: !!stats.inRun, lastIdle: !!stats.lastIdle, lastRet: Number(stats.lastRet || 0) | 0, }); const limit = Number(globalThis.__qemuWasm64TcgSchedRecentTraceLimit || 2048); while (recent.length > limit) { recent.shift(); } } }
function browser_tcg_js_clock_stats(host_ms,virtual_ms) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.hostClockMs = Number(host_ms); stats.virtualClockMs = Number(virtual_ms); if (stats.firstHostClockMs === undefined) { stats.firstHostClockMs = stats.hostClockMs; stats.firstVirtualClockMs = stats.virtualClockMs; } stats.hostClockDeltaMs = stats.hostClockMs - stats.firstHostClockMs; stats.virtualClockDeltaMs = stats.virtualClockMs - stats.firstVirtualClockMs; }
function browser_tcg_js_run_pc_trace(start_pc,post_pc,ret) { let enabled = globalThis.__qemuWasm64TcgRunPcTraceEnabled; if (enabled === undefined) { const env = globalThis.__qemuWasm64Env || {}; enabled = /^(1|true|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_RUN_PC_TRACE || "")); globalThis.__qemuWasm64TcgRunPcTraceEnabled = !!enabled; const limitRaw = Number( env.QEMU_WASM64_TCG_RUN_PC_TRACE_LIMIT || 4096); globalThis.__qemuWasm64TcgRunPcTraceLimit = Number.isFinite(limitRaw) && limitRaw > 0 ? Math.min(limitRaw | 0, 32768) : 4096; } if (!enabled) { return; } const toNumber = value => typeof value === 'bigint' ? Number(value) : value; const toHex = (value, bits = 0) => { let raw = typeof value === 'bigint' ? value : BigInt(Math.trunc(toNumber(value))); if (bits > 0) { raw &= (1n << BigInt(bits)) - 1n; } return '0x' + raw.toString(16); }; const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const hpet = globalThis.__qemuWasm64HpetStats || {}; const trace = stats.runPcTrace || (stats.runPcTrace = { total: 0, byStartPcHex: {}, byPostPcHex: {}, recent: [], }); const startHex = toHex(start_pc, 64); const postHex = toHex(post_pc, 64); const sample = { startPc: Number(toNumber(start_pc)) >>> 0, startPcHex: startHex, postPc: Number(toNumber(post_pc)) >>> 0, postPcHex: postHex, ret: Number(ret) | 0, at: Date.now(), entries: Number(stats.entries || 0), exits: Number(stats.exits || 0), schedules: Number(stats.schedules || 0), activeSchedules: Number(stats.activeSchedules || 0), hostYields: Number(stats.hostYields || 0), timerProgress: Number(stats.timerProgress || 0), guestTimerProgress: Number(stats.guestTimerProgress || 0), hpetCallbacks: Number(hpet.callbacks || 0), hpetCallbackDelta: Number(hpet.minPeriodOverrideCallbackDelta || 0), }; trace.total++; trace.byStartPcHex[startHex] = (trace.byStartPcHex[startHex] || 0) + 1; trace.byPostPcHex[postHex] = (trace.byPostPcHex[postHex] || 0) + 1; trace.recent.push(sample); const limit = Number(globalThis.__qemuWasm64TcgRunPcTraceLimit || 4096); while (trace.recent.length > limit) { trace.recent.shift(); } trace.last = sample; }
function browser_tcg_js_late_pc_buckets(start_pc,post_pc,ret) { let enabled = globalThis.__qemuWasm64TcgLatePcBucketsEnabled; if (enabled === undefined) { const env = globalThis.__qemuWasm64Env || {}; enabled = /^(1|true|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_LATE_PC_BUCKETS || "")); globalThis.__qemuWasm64TcgLatePcBucketsEnabled = !!enabled; const thresholdRaw = Number( env.QEMU_WASM64_TCG_LATE_PC_BUCKETS_HPET_DELTA_THRESHOLD || 18); globalThis.__qemuWasm64TcgLatePcBucketsThreshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0 ? thresholdRaw : 18; const pageBitsRaw = Number( env.QEMU_WASM64_TCG_LATE_PC_BUCKETS_PAGE_BITS || 12); globalThis.__qemuWasm64TcgLatePcBucketsPageBits = Number.isFinite(pageBitsRaw) && pageBitsRaw >= 8 && pageBitsRaw <= 20 ? pageBitsRaw | 0 : 12; const limitRaw = Number( env.QEMU_WASM64_TCG_LATE_PC_BUCKETS_LIMIT || 128); globalThis.__qemuWasm64TcgLatePcBucketsLimit = Number.isFinite(limitRaw) && limitRaw > 0 ? Math.min(limitRaw | 0, 4096) : 128; const recentLimitRaw = Number( env.QEMU_WASM64_TCG_LATE_PC_BUCKETS_RECENT_LIMIT || 64); globalThis.__qemuWasm64TcgLatePcBucketsRecentLimit = Number.isFinite(recentLimitRaw) && recentLimitRaw >= 0 ? Math.min(recentLimitRaw | 0, 2048) : 64; } if (!enabled) { return; } const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); const now = Date.now(); if (!until || now > until) { return; } const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const threshold = Number(globalThis.__qemuWasm64TcgLatePcBucketsThreshold || 18); if (hpetDelta < threshold) { return; } const pageBits = Number(globalThis.__qemuWasm64TcgLatePcBucketsPageBits || 12) | 0; const pageMaskBits = BigInt(pageBits); const toRawU64 = value => { if (typeof value === 'bigint') { return BigInt.asUintN(64, value); } const n = Number(value); if (!Number.isFinite(n)) { return 0n; } return BigInt.asUintN(64, BigInt(Math.trunc(n))); }; const toPageHex = value => { const raw = toRawU64(value); return '0x' + ((raw >> pageMaskBits) << pageMaskBits).toString(16); }; const toHex = value => '0x' + toRawU64(value).toString(16); const inc = (obj, key, limit) => { if (obj[key] === undefined && Object.keys(obj).length >= limit) { obj.__other__ = (obj.__other__ || 0) + 1; return; } obj[key] = (obj[key] || 0) + 1; }; const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const buckets = stats.latePcBuckets || (stats.latePcBuckets = { total: 0, threshold, pageBits, byStartPage: {}, byPostPage: {}, byPair: {}, byRet: {}, byHpetDelta: {}, recent: [], }); const limit = Number(globalThis.__qemuWasm64TcgLatePcBucketsLimit || 128) | 0; const recentLimit = Number(globalThis.__qemuWasm64TcgLatePcBucketsRecentLimit || 64) | 0; const startPage = toPageHex(start_pc); const postPage = toPageHex(post_pc); const pair = startPage + '->' + postPage; const retKey = String(Number(ret) | 0); const deltaKey = String(hpetDelta); buckets.total++; buckets.threshold = threshold; buckets.pageBits = pageBits; buckets.lastAt = now; buckets.lastHpetDelta = hpetDelta; if (buckets.firstAt === undefined) { buckets.firstAt = now; buckets.firstHpetDelta = hpetDelta; } inc(buckets.byStartPage, startPage, limit); inc(buckets.byPostPage, postPage, limit); inc(buckets.byPair, pair, limit); inc(buckets.byRet, retKey, limit); inc(buckets.byHpetDelta, deltaKey, limit); if (recentLimit > 0) { buckets.recent.push({ at: now, hpetDelta, startPcHex: toHex(start_pc), postPcHex: toHex(post_pc), startPage, postPage, ret: Number(ret) | 0, entries: Number(stats.entries || 0), timerProgress: Number(stats.timerProgress || 0), guestTimerProgress: Number(stats.guestTimerProgress || 0), }); while (buckets.recent.length > recentLimit) { buckets.recent.shift(); } } }
function wasm64_ide_stat(event,status,unit,nsector,sector) { const stats = globalThis.__qemuWasm64IdeStats || (globalThis.__qemuWasm64IdeStats = { events: 0, restartCb: 0, restartBh: 0, restartDma: 0, startDma: 0, dmaCb: 0, recent: [], }); stats.events++; const names = { 1: 'restartCb', 2: 'restartBh', 3: 'restartDma', 4: 'startDma', 5: 'dmaCb', }; const name = names[event] || ('event' + event); stats[name] = (stats[name] || 0) + 1; stats.last = { event: name, status: Number(status) | 0, unit: Number(unit) | 0, nsector: Number(nsector) | 0, sector: Number(sector), at: Date.now(), }; stats.recent.push(stats.last); if (stats.recent.length > 32) { stats.recent.shift(); } }
function hpet_js_stats(event,timer,route,tick,ns) { const toNumber = value => typeof value === 'bigint' ? Number(value) : value; const stats = globalThis.__qemuWasm64HpetStats || (globalThis.__qemuWasm64HpetStats = { arms: 0, callbacks: 0, irqUpdates: 0, }); const item = { timer: Number(timer) | 0, route: Number(route) | 0, tick: toNumber(tick), ns: toNumber(ns), }; if (event === 0) { stats.arms++; stats.lastArm = item; } else if (event === 1) { stats.callbacks++; stats.lastCallback = item; } else if (event === 2) { stats.irqUpdates++; stats.lastIrq = item; } stats.updatedAt = Date.now(); const env = globalThis.__qemuWasm64Env || {}; const isOn = value => /^(1|true|on|yes)$/i.test(String(value || "")); if (!isOn(env.QEMU_WASM64_HPET_POST873_TRACE)) { return; } const envNum = (name, fallback) => { const raw = env[name]; if (raw === undefined || raw === null || String(raw).length === 0) { return fallback; } const parsed = Number(raw); return Number.isFinite(parsed) ? parsed : fallback; }; const wasmTb = globalThis.__qemuWasm64WasmTbStats || {}; const exact = wasmTb.postdiffExactProbe || {}; const pc5510e0 = Number(exact.pc5510e0Enter || 0); const pc5b1120 = Number(exact.pc5b1120Enter || 0); const pc5b11dd = Number(exact.pc5b11ddEnter || 0); const inRange = (value, min, max) => value >= min && (max < 0 || value <= max); if (!inRange(pc5510e0, envNum("QEMU_WASM64_HPET_POST873_MIN_PC5510E0", 0), envNum("QEMU_WASM64_HPET_POST873_MAX_PC5510E0", 2000)) || !inRange(pc5b1120, envNum("QEMU_WASM64_HPET_POST873_MIN_PC5B1120", 36000), envNum("QEMU_WASM64_HPET_POST873_MAX_PC5B1120", 45000)) || !inRange(pc5b11dd, envNum("QEMU_WASM64_HPET_POST873_MIN_PC5B11DD", 873), envNum("QEMU_WASM64_HPET_POST873_MAX_PC5B11DD", 873))) { return; } const root = stats.post873Handoff || (stats.post873Handoff = { total: 0, byEvent: {}, byExact: {}, recent: [], }); const names = ["arm", "callback", "irq"]; const eventName = names[Number(event) | 0] || ("event-" + event); const exactKey = pc5510e0 + "/" + pc5b1120 + "/" + pc5b11dd; root.total++; root.byEvent[eventName] = (root.byEvent[eventName] || 0) + 1; root.byExact[exactKey] = (root.byExact[exactKey] || 0) + 1; const sample = { seq: root.total, at: stats.updatedAt, event: eventName, item, exact: { pc5510e0Enter: pc5510e0, pc5b1120Enter: pc5b1120, pc5b11ddEnter: pc5b11dd }, counts: { arms: stats.arms, callbacks: stats.callbacks, irqUpdates: stats.irqUpdates, minPeriodOverrideCallbackDelta: Number(stats.minPeriodOverrideCallbackDelta || 0), minPeriodOverrideCurrentMs: Number(stats.minPeriodOverrideCurrentMs || 0), }, }; if (!root.first) { root.first = sample; } root.last = sample; const recentMax = Math.max(0, Math.min(2048, envNum("QEMU_WASM64_HPET_POST873_RECENT_MAX", 256))); if (recentMax > 0) { root.recent.push(sample); while (root.recent.length > recentMax) { root.recent.shift(); } } }
function hpet_js_int_env(name) { const ptr = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(ptr(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } const value = Number(raw); if (!Number.isFinite(value)) { return -1; } return Math.max(-1, Math.min(0x7fffffff, value | 0)); }
function hpet_js_input_boost_min_period_ms() { const overrideUntil = Number(globalThis.__qemuWasm64HpetMinPeriodOverrideUntil || 0); const overrideMs = Number(globalThis.__qemuWasm64HpetMinPeriodOverrideMs || 0); if (overrideMs > 0 && overrideUntil > Date.now()) { const env = globalThis.__qemuWasm64Env || {}; const lateCallbacks = Number( env.QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE_CALLBACKS || 0); const lateMs = Number( env.QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE_MIN_PERIOD_MS || 0); const late2Callbacks = Number( env.QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE2_CALLBACKS || 0); const late2Ms = Number( env.QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE2_MIN_PERIOD_MS || 0); const late3Callbacks = Number( env.QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE3_CALLBACKS || 0); const late3Ms = Number( env.QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE3_MIN_PERIOD_MS || 0); const stats = globalThis.__qemuWasm64HpetStats || (globalThis.__qemuWasm64HpetStats = {}); const callbacks = Number(stats.callbacks || 0); const startCallbacks = Number( globalThis.__qemuWasm64HpetMinPeriodOverrideStartCallbacks || 0); const callbackDelta = Math.max(0, callbacks - startCallbacks); stats.minPeriodOverrideCallbackDelta = callbackDelta; stats.minPeriodOverrideLateActive = false; stats.minPeriodOverrideLateLevel = 0; stats.minPeriodOverrideCurrentMs = Math.min(overrideMs, 10000) | 0; const useLate = (level, callbacksThreshold, periodMs) => { if (Number.isFinite(callbacksThreshold) && Number.isFinite(periodMs) && callbacksThreshold > 0 && periodMs > 0 && callbackDelta >= callbacksThreshold) { stats.minPeriodOverrideLateActive = true; stats.minPeriodOverrideLateLevel = level; stats.minPeriodOverrideLateMs = Math.min(periodMs, 10000) | 0; stats.minPeriodOverrideCurrentMs = stats.minPeriodOverrideLateMs; return stats.minPeriodOverrideLateMs; } return 0; }; let selectedMs = useLate(3, late3Callbacks, late3Ms); if (selectedMs > 0) { return selectedMs; } selectedMs = useLate(2, late2Callbacks, late2Ms); if (selectedMs > 0) { return selectedMs; } selectedMs = useLate(1, lateCallbacks, lateMs); if (selectedMs > 0) { return selectedMs; } return Math.min(overrideMs, 10000) | 0; } const until = Number(globalThis.__qemuWasm64HpetInputBoostUntil || 0); if (!(until > Date.now())) { return -1; } const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_HPET_INPUT_MIN_PERIOD_MS; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } const value = Number(raw); if (!Number.isFinite(value) || value <= 0) { return -1; } return Math.min(value, 10000) | 0; }
function pit_js_stats(event,channel,irq_level,current_time,next_time) { const toNumber = value => typeof value === 'bigint' ? Number(value) : value; const stats = globalThis.__qemuWasm64PitStats || (globalThis.__qemuWasm64PitStats = { updates: 0, callbacks: 0, irqHigh: 0, irqLow: 0, }); const item = { channel: Number(channel) | 0, irqLevel: Number(irq_level) | 0, currentTime: toNumber(current_time), nextTime: toNumber(next_time), }; if (event === 0) { stats.updates++; if (item.irqLevel) { stats.irqHigh++; } else { stats.irqLow++; } stats.lastUpdate = item; } else if (event === 1) { stats.callbacks++; stats.lastCallback = item; } stats.updatedAt = Date.now(); }
function xhci_js_stats(event,slotid,epid,value) { const stats = globalThis.__qemuWasm64XhciStats || (globalThis.__qemuWasm64XhciStats = { wakeupEndpoint: 0, kickEp: 0, kickEpctx: 0, noRing: 0, emptyRing: 0, fired: 0, retryNak: 0, skipped: 0, doorbell: 0, commandDoorbell: 0, runtimeWrites: 0, portWakeup: 0, portNotify: 0, portRead: 0, portWrite: 0, }); const names = [ 'wakeupEndpoint', 'kickEp', 'kickEpctx', 'noRing', 'emptyRing', 'fired', 'retryNak', 'skipped', 'doorbell', 'commandDoorbell', 'runtimeWrites', 'portWakeup', 'portNotify', 'portRead', 'portWrite', ]; const name = names[Number(event) | 0] || "unknown"; const item = { event: name, slotid: Number(slotid) | 0, epid: Number(epid) | 0, value: Number(value) | 0, at: Date.now(), }; if (event === 0) { stats.wakeupEndpoint++; stats.lastWakeupEndpoint = item; } else if (event === 1) { stats.kickEp++; stats.lastKickEp = item; } else if (event === 2) { stats.kickEpctx++; stats.lastKickEpctx = item; } else if (event === 3) { stats.noRing++; stats.lastNoRing = item; } else if (event === 4) { stats.emptyRing++; stats.lastEmptyRing = item; } else if (event === 5) { stats.fired++; stats.lastFired = item; } else if (event === 6) { stats.retryNak++; stats.lastRetryNak = item; } else if (event === 7) { stats.skipped++; stats.lastSkipped = item; } else if (event === 8) { stats.doorbell++; stats.lastDoorbell = item; } else if (event === 9) { stats.commandDoorbell++; stats.lastCommandDoorbell = item; } else if (event === 10) { stats.runtimeWrites++; stats.lastRuntimeWrite = item; } else if (event === 11) { stats.portWakeup++; stats.lastPortWakeup = item; } else if (event === 12) { stats.portNotify++; stats.lastPortNotify = item; } else if (event === 13) { stats.portRead++; stats.lastPortRead = item; } else if (event === 14) { stats.portWrite++; stats.lastPortWrite = item; } const env = globalThis.__qemuWasm64Env || {}; const recent = stats.recentStats || (stats.recentStats = []); recent.push(item); const recentTrace = /^(1|true|on|yes)$/i.test( String(env.QEMU_WASM64_INPUT_RECENT_TRACE || "")); const maxRecent = recentTrace ? 4096 : 128; while (recent.length > maxRecent) { recent.shift(); } stats.updatedAt = Date.now(); }
function xhci_js_ring_stats(slotid,epid,state,type,ccs,length,low,high) { const stats = globalThis.__qemuWasm64XhciStats || (globalThis.__qemuWasm64XhciStats = {}); const hex = value => (Number(value) >>> 0).toString(16).padStart(8, '0'); const item = { slotid: Number(slotid) | 0, epid: Number(epid) | 0, state: Number(state) | 0, type: Number(type) | 0, ccs: Number(ccs) | 0, length: Number(length) | 0, dequeueLow: Number(low) >>> 0, dequeueHigh: Number(high) >>> 0, dequeue: `0x${hex(high)}${hex(low)}`, }; stats.ringSamples = (stats.ringSamples || 0) + 1; stats.lastRing = item; const key = `${item.slotid}.${item.epid}`; const byEndpoint = stats.ringByEndpoint || (stats.ringByEndpoint = {}); byEndpoint[key] = item; stats.updatedAt = Date.now(); }
function xhci_js_trb_stats(slotid,epid,status,control,param_low,param_high) { const stats = globalThis.__qemuWasm64XhciStats || (globalThis.__qemuWasm64XhciStats = {}); const hex = value => (Number(value) >>> 0).toString(16).padStart(8, '0'); const item = { slotid: Number(slotid) | 0, epid: Number(epid) | 0, status: Number(status) >>> 0, control: Number(control) >>> 0, cycle: Number(control) & 1, type: (Number(control) >>> 10) & 0x3f, parameter: `0x${hex(param_high)}${hex(param_low)}`, }; stats.trbSamples = (stats.trbSamples || 0) + 1; stats.lastTrb = item; const key = `${item.slotid}.${item.epid}`; const byEndpoint = stats.trbByEndpoint || (stats.trbByEndpoint = {}); byEndpoint[key] = item; stats.updatedAt = Date.now(); }
function xhci_js_event_stats(stage,v,type,ccode,slotid,epid,status,control,param_low,param_high,erdp_low,erdp_high,er_ep_idx,er_size,dp_idx) { const stats = globalThis.__qemuWasm64XhciStats || (globalThis.__qemuWasm64XhciStats = {}); const names = [ 'eventQueued', 'eventWritten', 'eventRingFull', 'eventDropped', ]; const name = names[Number(stage) | 0] || "eventUnknown"; const hex = value => (Number(value) >>> 0).toString(16).padStart(8, '0'); const item = { stage: name, interrupter: Number(v) | 0, type: Number(type) | 0, ccode: Number(ccode) | 0, slotid: Number(slotid) | 0, epid: Number(epid) | 0, status: Number(status) >>> 0, control: Number(control) >>> 0, parameterLow: Number(param_low) >>> 0, parameterHigh: Number(param_high) >>> 0, parameter: `0x${hex(param_high)}${hex(param_low)}`, erdpLow: Number(erdp_low) >>> 0, erdpHigh: Number(erdp_high) >>> 0, erdp: `0x${hex(erdp_high)}${hex(erdp_low)}`, erEpIdx: Number(er_ep_idx) | 0, erSize: Number(er_size) | 0, dpIdx: Number(dp_idx) | 0, at: Date.now(), }; stats[name] = (stats[name] || 0) + 1; stats.lastEvent = item; const recent = stats.recentEvents || (stats.recentEvents = []); recent.push(item); const env = globalThis.__qemuWasm64Env || {}; const recentTrace = /^(1|true|on|yes)$/i.test( String(env.QEMU_WASM64_INPUT_RECENT_TRACE || "")); const maxRecent = recentTrace ? 4096 : 64; while (recent.length > maxRecent) { recent.shift(); } stats.updatedAt = Date.now(); }
function xhci_js_intr_stats(stage,v,level,pending,iman,usbcmd,erdp_low,result) { const stats = globalThis.__qemuWasm64XhciStats || (globalThis.__qemuWasm64XhciStats = {}); const names = [ 'intrRaise', 'intrSkipPending', 'intrSkipDisabled', 'intrSkipCmdDisabled', 'intrNoCallback', 'intrCallback', 'intrUpdate', ]; const name = names[Number(stage) | 0] || "intrUnknown"; const item = { stage: name, interrupter: Number(v) | 0, level: Number(level) | 0, pending: Number(pending) | 0, iman: Number(iman) >>> 0, usbcmd: Number(usbcmd) >>> 0, erdpLow: Number(erdp_low) >>> 0, result: Number(result) | 0, ie: (Number(iman) & 2) ? 1 : 0, ip: (Number(iman) & 1) ? 1 : 0, inte: (Number(usbcmd) & 4) ? 1 : 0, at: Date.now(), }; stats[name] = (stats[name] || 0) + 1; stats.lastIntr = item; const recent = stats.recentIntr || (stats.recentIntr = []); recent.push(item); const env = globalThis.__qemuWasm64Env || {}; const recentTrace = /^(1|true|on|yes)$/i.test( String(env.QEMU_WASM64_INPUT_RECENT_TRACE || "")); const maxRecent = recentTrace ? 4096 : 64; while (recent.length > maxRecent) { recent.shift(); } stats.updatedAt = Date.now(); }
function xhci_js_bool_env(name) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return 0; } return /^(1|true|on|yes)$/i.test(String(raw)) ? 1 : 0; }
function xhci_js_mmio_stats(event,index,reg,value,pc_low,pc_high) { const stats = globalThis.__qemuWasm64XhciStats || (globalThis.__qemuWasm64XhciStats = {}); const names = [ 'mmioPortRead', 'mmioPortWrite', 'mmioRuntimeWrite', 'mmioDoorbellWrite', ]; const name = names[Number(event) | 0] || "mmioUnknown"; const hex = value => (Number(value) >>> 0).toString(16).padStart(8, '0'); const item = { event: name, index: Number(index) | 0, reg: Number(reg) >>> 0, value: Number(value) >>> 0, pcLow: Number(pc_low) >>> 0, pcHigh: Number(pc_high) >>> 0, pc: `0x${hex(pc_high)}${hex(pc_low)}`, at: Date.now(), }; stats[name] = (stats[name] || 0) + 1; stats.lastMmio = item; const recent = stats.recentMmio || (stats.recentMmio = []); recent.push(item); const env = globalThis.__qemuWasm64Env || {}; const recentTrace = /^(1|true|on|yes)$/i.test( String(env.QEMU_WASM64_INPUT_RECENT_TRACE || "")); const maxRecent = recentTrace ? 4096 : 64; while (recent.length > maxRecent) { recent.shift(); } stats.updatedAt = Date.now(); }
function xhci_js_dma_report_stats(slotid,epid,actual_len,read_len,addr_low,addr_high,b0,b1,b2,b3,b4,b5,b6,b7) { const stats = globalThis.__qemuWasm64XhciStats || (globalThis.__qemuWasm64XhciStats = {}); const hex = value => (Number(value) >>> 0).toString(16).padStart(8, '0'); const bytes = [ Number(b0) & 255, Number(b1) & 255, Number(b2) & 255, Number(b3) & 255, Number(b4) & 255, Number(b5) & 255, Number(b6) & 255, Number(b7) & 255, ].slice(0, Math.max(0, Number(read_len) | 0)); const item = { slotid: Number(slotid) | 0, epid: Number(epid) | 0, actualLength: Number(actual_len) | 0, readLength: Number(read_len) | 0, address: `0x${hex(addr_high)}${hex(addr_low)}`, bytes, at: Date.now(), }; stats.dmaReports = (stats.dmaReports || 0) + 1; stats.lastDmaReport = item; const recent = stats.recentDmaReports || (stats.recentDmaReports = []); recent.push(item); while (recent.length > 16) { recent.shift(); } stats.updatedAt = Date.now(); }
function xhci_pci_js_intr_stats(n,level,msix,msi,intx,result) { const stats = globalThis.__qemuWasm64XhciStats || (globalThis.__qemuWasm64XhciStats = {}); const item = { interrupter: Number(n) | 0, level: Number(level) | 0, msix: Number(msix) | 0, msi: Number(msi) | 0, intx: Number(intx) | 0, result: Number(result) | 0, }; stats.pciIntrRaise = (stats.pciIntrRaise || 0) + 1; if (item.msix && item.level) { stats.pciMsixNotify = (stats.pciMsixNotify || 0) + 1; } if (item.msi && item.level) { stats.pciMsiNotify = (stats.pciMsiNotify || 0) + 1; } if (item.intx) { stats.pciIntxSet = (stats.pciIntxSet || 0) + 1; } stats.lastPciIntr = item; stats.updatedAt = Date.now(); }
function xhci_pci_js_bool_env(name) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return 0; } return /^(1|true|on|yes)$/i.test(String(raw)) ? 1 : 0; }
function usb_hid_js_stats(event,kind,queued,value) { const stats = globalThis.__qemuWasm64UsbHidStats || (globalThis.__qemuWasm64UsbHidStats = { changed: 0, naks: 0, polls: 0, }); if (event === 0) { stats.changed++; stats.lastChanged = { kind: Number(kind) | 0, queued: Number(queued) | 0, }; const env = globalThis.__qemuWasm64Env || {}; const boostMs = Number(env.QEMU_WASM64_HPET_INPUT_BOOST_MS || 0); if (Number.isFinite(boostMs) && boostMs > 0) { globalThis.__qemuWasm64HpetInputBoostUntil = Date.now() + Math.min(boostMs, 60000); } } else if (event === 1) { stats.polls++; stats.lastPoll = { kind: Number(kind) | 0, queued: Number(queued) | 0, length: Number(value) | 0, }; } else if (event === 2) { stats.naks++; stats.lastNak = { kind: Number(kind) | 0, queued: Number(queued) | 0, }; } stats.updatedAt = Date.now(); }
function usb_hid_js_report(kind,queued,len,b0,b1,b2,b3,b4,b5,b6,b7) { const stats = globalThis.__qemuWasm64UsbHidStats || (globalThis.__qemuWasm64UsbHidStats = { changed: 0, naks: 0, polls: 0, }); const bytes = [ Number(b0) & 255, Number(b1) & 255, Number(b2) & 255, Number(b3) & 255, Number(b4) & 255, Number(b5) & 255, Number(b6) & 255, Number(b7) & 255, ].slice(0, Math.max(0, Math.min(Number(len) | 0, 8))); const report = { kind: Number(kind) | 0, queued: Number(queued) | 0, length: Number(len) | 0, bytes, at: Date.now(), }; const env = globalThis.__qemuWasm64Env || {}; const previousButtons = Number(stats.lastPointerButtons || 0) & 255; const currentButtons = bytes.length ? (Number(bytes[0]) & 255) : 0; const pointerPress = (Number(kind) | 0) !== 3 && !(previousButtons & 1) && (currentButtons & 1); const pointerRelease = (Number(kind) | 0) !== 3 && (previousButtons & 1) && !(currentButtons & 1); const pointerButtonChange = pointerPress || pointerRelease; const keyboardRelease = (Number(kind) | 0) === 3 && bytes.length > 0 && bytes.every(value => (Number(value) & 255) === 0); const tciMs = Number(env.QEMU_WASM64_TCG_POST_INPUT_TCI_MS || 0); if ((pointerButtonChange || keyboardRelease) && Number.isFinite(tciMs) && tciMs > 0) { globalThis.__qemuWasm64TcgPostInputTciUntil = Date.now() + Math.min(tciMs, 120000); } const tciCpl3Ms = Number( env.QEMU_WASM64_TCG_POST_INPUT_TCI_CPL3_MS || 0); if ((pointerButtonChange || keyboardRelease) && Number.isFinite(tciCpl3Ms) && tciCpl3Ms > 0) { globalThis.__qemuWasm64TcgPostInputTciCpl3Until = Date.now() + Math.min(tciCpl3Ms, 120000); } const boostMs = Number(env.QEMU_WASM64_TCG_POST_INPUT_BOOST_MS || 0); if ((pointerButtonChange || keyboardRelease) && Number.isFinite(boostMs) && boostMs > 0) { globalThis.__qemuWasm64TcgPostInputBoostUntil = Date.now() + Math.min(boostMs, 120000); const budget = Number( env.QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET || 65536); if (Number.isFinite(budget) && budget > 0) { globalThis.__qemuWasm64TcgPostInputRuntimeTbBudget = Math.min(budget, 0x7fffffff); } const hostYield = Number( env.QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL || 0); if (Number.isFinite(hostYield) && hostYield > 0) { globalThis.__qemuWasm64TcgPostInputHostYieldInterval = Math.min(hostYield, 10000); } } if ((Number(kind) | 0) !== 3 && (previousButtons & 1) && !(currentButtons & 1)) { const minMs = Number(env.QEMU_WASM64_HPET_AFTER_POINTER_UP_MIN_PERIOD_MS || 0); const durationMs = Number(env.QEMU_WASM64_HPET_AFTER_POINTER_UP_DURATION_MS || 0); if (Number.isFinite(minMs) && minMs > 0 && Number.isFinite(durationMs) && durationMs > 0) { const hpetStats = globalThis.__qemuWasm64HpetStats || {}; globalThis.__qemuWasm64HpetMinPeriodOverrideStartCallbacks = Number(hpetStats.callbacks || 0); globalThis.__qemuWasm64HpetMinPeriodOverrideMs = Math.min(minMs, 10000); globalThis.__qemuWasm64HpetMinPeriodOverrideUntil = Date.now() + Math.min(durationMs, 120000); } } if (pointerButtonChange || keyboardRelease) { const vclockScale = Number( env.QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM || 0); const vclockMs = Number( env.QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_MS || 0); if (Number.isFinite(vclockScale) && vclockScale > 0 && Number.isFinite(vclockMs) && vclockMs > 0) { globalThis.__qemuWasm64PostInputVirtualClockScalePpm = Math.min(vclockScale, 1000000); globalThis.__qemuWasm64PostInputVirtualClockScaleUntil = Date.now() + Math.min(vclockMs, 120000); } } if ((Number(kind) | 0) !== 3 && bytes.length) { stats.lastPointerButtons = currentButtons; } stats.lastReport = report; if (!stats.recentReports) { stats.recentReports = []; } stats.recentReports.push(report); if (stats.recentReports.length > 16) { stats.recentReports.shift(); } stats.updatedAt = Date.now(); }
function usb_hid_js_int_env(name) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } const value = Number(raw); if (!Number.isFinite(value) || value < 0) { return -1; } return Math.min(value, 0x7fffffff) | 0; }
function cpu_irq_js_stats(event,mask,is_self,irq_request,exit_request,halted) { const stats = globalThis.__qemuWasm64CpuIrqStats || (globalThis.__qemuWasm64CpuIrqStats = { total: 0, cpuSetInterrupt: 0, genericHandleInterrupt: 0, cpuInterrupt: 0, qemuCpuKick: 0, cpusKickThread: 0, }); const names = [ 'cpuSetInterrupt', 'genericHandleInterrupt', 'cpuInterrupt', 'qemuCpuKick', 'cpusKickThread', ]; const name = names[Number(event) | 0] || 'unknown'; stats.total++; stats[name] = (stats[name] || 0) + 1; stats.last = { event: name, mask: Number(mask) | 0, isSelf: Number(is_self) | 0, interruptRequest: Number(irq_request) | 0, exitRequest: Number(exit_request) | 0, halted: Number(halted) | 0, at: Date.now(), }; if (!stats.byMask) { stats.byMask = {}; } const key = String(Number(mask) | 0); stats.byMask[key] = (stats.byMask[key] || 0) + 1; }
function cpu_timers_wasm64_js_int_env(name) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } const value = Number(raw); if (!Number.isFinite(value) || value < 0) { return -1; } return Math.min(value, 0x7fffffff) | 0; }
function cpu_timers_wasm64_js_post_input_scale_ppm(fallback_ppm) { const until = Number(globalThis.__qemuWasm64PostInputVirtualClockScaleUntil || 0); if (!until || Date.now() > until) { return Number(fallback_ppm) | 0; } const env = globalThis.__qemuWasm64Env || {}; const value = Number(globalThis.__qemuWasm64PostInputVirtualClockScalePpm || env.QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM || 0); if (!Number.isFinite(value) || value < 1) { return Number(fallback_ppm) | 0; } const postInputScalePpm = Math.min(value, 1000000) | 0; const hpetDeltaScaleRaw = Number( env.QEMU_WASM64_POST_INPUT_HPET_DELTA_VIRTUAL_CLOCK_SCALE_PPM || 0); if (!Number.isFinite(hpetDeltaScaleRaw) || hpetDeltaScaleRaw < 1) { return postInputScalePpm; } const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const thresholdRaw = Number( env.QEMU_WASM64_POST_INPUT_HPET_DELTA_VIRTUAL_CLOCK_SCALE_THRESHOLD || 19); const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0 ? thresholdRaw : 19; if (hpetDelta < threshold) { return postInputScalePpm; } const hpetDeltaScalePpm = Math.min(hpetDeltaScaleRaw, 1000000) | 0; const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputHpetDeltaVirtualClockScaleActive = true; stats.postInputHpetDeltaVirtualClockScaleBasePpm = postInputScalePpm; stats.postInputHpetDeltaVirtualClockScalePpm = hpetDeltaScalePpm; stats.postInputHpetDeltaVirtualClockScaleDelta = hpetDelta; stats.postInputHpetDeltaVirtualClockScaleThreshold = threshold; stats.postInputHpetDeltaVirtualClockScaleHits = (stats.postInputHpetDeltaVirtualClockScaleHits || 0) + 1; stats.postInputHpetDeltaVirtualClockScaleAt = Date.now(); return hpetDeltaScalePpm; }
function tcg_wasm64_target_js_int_env(name) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } const value = Number(raw); if (!Number.isFinite(value) || value < 0) { return -1; } return Math.min(value, 0x7fffffff) | 0; }
function tcg_wasm64_target_js_string_env(name,out,out_size) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || out_size <= 0) { return 0; } const text = String(raw); stringToUTF8(text, pn(out), Number(out_size) | 0); return text.length; }
function wasm64_ioport_stats_enabled_js() { const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_IOPORT_TRACE; return raw && !/^(0|false|off|no)$/i.test(String(raw)) ? 1 : 0; }
function wasm64_ioport_stats(dir,size,port,data) { const p = Number(port) >>> 0; if (!(p === 0xcf8 || p === 0xcfc || p === 0xcf9 || p === 0x64 || p === 0x3c0 || p === 0x3c4 || p === 0x3c5 || p === 0x3ce || p === 0x3cf || p === 0x3d4 || p === 0x3d5 || p === 0x3da)) { return; } const root = globalThis.__qemuWasm64IoPortStats || (globalThis.__qemuWasm64IoPortStats = { ports: {}, total: 0 }); const key = '0x' + p.toString(16); const entry = root.ports[key] || (root.ports[key] = { in: 0, out: 0, last: null, }); if (dir) { entry.out++; } else { entry.in++; } entry.last = { dir: dir ? 'out' : 'in', size: Number(size) | 0, data: Number(data) >>> 0, at: Date.now(), }; root.total++; root.updatedAt = Date.now(); }
function x86_interrupt_js_stats(event,raw_request,pending_request,intno) { const stats = globalThis.__qemuWasm64X86InterruptStats || (globalThis.__qemuWasm64X86InterruptStats = { total: 0, pendingChecked: 0, hardDelivered: 0, otherDelivered: 0, nonePending: 0, recent: [], }); const names = [ 'pendingChecked', 'hardDelivered', 'otherDelivered', 'nonePending', ]; const name = names[Number(event) | 0] || 'unknown'; stats.total++; stats[name] = (stats[name] || 0) + 1; stats.last = { seq: Number(stats.total) | 0, event: name, rawRequest: Number(raw_request) | 0, pendingRequest: Number(pending_request) | 0, intno: Number(intno) | 0, at: Date.now(), }; const env = globalThis.__qemuWasm64Env || {}; const recentTrace = /^(1|true|on|yes)$/i.test( String(env.QEMU_WASM64_INPUT_RECENT_TRACE || "")); stats.recent.push(stats.last); const maxRecent = recentTrace ? 4096 : 512; while (stats.recent.length > maxRecent) { stats.recent.shift(); } if (!stats.byPendingRequest) { stats.byPendingRequest = {}; } const key = String(Number(pending_request) | 0); stats.byPendingRequest[key] = (stats.byPendingRequest[key] || 0) + 1; if ((Number(intno) | 0) >= 0) { if (!stats.byIntno) { stats.byIntno = {}; } const intnoKey = String(Number(intno) | 0); stats.byIntno[intnoKey] = (stats.byIntno[intnoKey] || 0) + 1; } }
function x86_hardirq_state_js_stats(phase,raw_request,pending_request,intno,eip_lo,eip_hi,eflags,hflags) { const stats = globalThis.__qemuWasm64X86InterruptStats || (globalThis.__qemuWasm64X86InterruptStats = { total: 0, pendingChecked: 0, hardDelivered: 0, otherDelivered: 0, nonePending: 0, recent: [], }); const phaseName = (Number(phase) | 0) === 0 ? 'before' : 'after'; const rip = `0x${((BigInt(Number(eip_hi) >>> 0) << 32n) | BigInt(Number(eip_lo) >>> 0)).toString(16)}`; const entry = { seq: (stats.hardStateTotal = (stats.hardStateTotal || 0) + 1), phase: phaseName, rawRequest: Number(raw_request) | 0, pendingRequest: Number(pending_request) | 0, intno: Number(intno) | 0, rip, eflags: `0x${(Number(eflags) >>> 0).toString(16)}`, hflags: `0x${(Number(hflags) >>> 0).toString(16)}`, at: Date.now(), }; stats.lastHardState = entry; if (!stats.hardStateRecent) { stats.hardStateRecent = []; } stats.hardStateRecent.push(entry); const env = globalThis.__qemuWasm64Env || {}; const maxRecent = Math.max(1, Number( env.QEMU_WASM64_X86_IRQ_STATE_RECENT_MAX || 256) | 0); while (stats.hardStateRecent.length > maxRecent) { stats.hardStateRecent.shift(); } if (!stats.hardStateByIntno) { stats.hardStateByIntno = {}; } const intnoKey = String(Number(intno) | 0); const bucket = stats.hardStateByIntno[intnoKey] || (stats.hardStateByIntno[intnoKey] = { before: 0, after: 0 }); bucket[phaseName] = (bucket[phaseName] || 0) + 1; bucket.last = entry; }
function x86_return_js_stats(event,old_cpl,new_cpl,selector,eip,cr3) { const toBig = value => typeof value === 'bigint' ? value : BigInt(Number(value) >>> 0); const env = globalThis.__qemuWasm64Env || {}; const enabled = env.QEMU_WASM64_X86_RETURN_HIST && !/^(0|false|off|no)$/i.test(String(env.QEMU_WASM64_X86_RETURN_HIST)); const stats = globalThis.__qemuWasm64X86ReturnStats || (globalThis.__qemuWasm64X86ReturnStats = { total: 0, sysret: 0, protectedRet: 0, sysexit: 0, toCpl3: 0, recent: [], }); const names = ['sysret', 'protectedRet', 'sysexit']; const name = names[Number(event) | 0] || 'unknown'; const eipBig = toBig(eip); const cr3Big = toBig(cr3); const eipHex = '0x' + eipBig.toString(16); const cr3Hex = '0x' + cr3Big.toString(16); stats.total++; stats[name] = (stats[name] || 0) + 1; if ((Number(new_cpl) | 0) === 3) { stats.toCpl3++; } stats.last = { event: name, oldCpl: Number(old_cpl) | 0, newCpl: Number(new_cpl) | 0, selector: Number(selector) >>> 0, eip: eipHex, cr3: cr3Hex, at: Date.now(), }; stats.recent.push(stats.last); if (stats.recent.length > 32) { stats.recent.shift(); } if (!enabled || (Number(new_cpl) | 0) !== 3) { return; } const limit = Math.max(16, Math.min(4096, Number(env.QEMU_WASM64_X86_RETURN_HIST_LIMIT || 512) || 512)); const pageHex = '0x' + (eipBig >> 12n).toString(16); const now = Date.now(); const cr3Bins = stats.cr3Bins || (stats.cr3Bins = {}); const pageBins = stats.pageBins || (stats.pageBins = {}); const pageKeys = stats.pageKeys || (stats.pageKeys = []); const cr3Bin = cr3Bins[cr3Hex] || (cr3Bins[cr3Hex] = { cr3: cr3Hex, count: 0, firstAt: now, }); cr3Bin.count++; cr3Bin.lastEip = eipHex; cr3Bin.lastEvent = name; cr3Bin.lastAt = now; const key = cr3Hex + '@' + pageHex; let pageBin = pageBins[key]; if (!pageBin) { pageBin = pageBins[key] = { key, cr3: cr3Hex, eipPage: pageHex, count: 0, firstEip: eipHex, firstAt: now, }; pageKeys.push(key); if (pageKeys.length > limit) { let dropIndex = 0; let dropCount = pageBins[pageKeys[0]]?.count ?? Number.MAX_SAFE_INTEGER; for (let i = 1; i < pageKeys.length; i++) { const count = pageBins[pageKeys[i]]?.count ?? Number.MAX_SAFE_INTEGER; if (count < dropCount) { dropIndex = i; dropCount = count; } } const dropKey = pageKeys.splice(dropIndex, 1)[0]; delete pageBins[dropKey]; stats.droppedPageBins = (stats.droppedPageBins || 0) + 1; } } pageBin.count++; pageBin.lastEip = eipHex; pageBin.lastEvent = name; pageBin.lastAt = now; }
function wasm64_x86_tb_state_stats(pc,eip,cs,cs_base,cs_flags,cr0,hflags,eax,ebx,ecx,edx,esi,edi,esp,stack0,tcg_cflags,next_cflags) { const stats = globalThis.__qemuWasm64X86TbStats || (globalThis.__qemuWasm64X86TbStats = { total: 0, interesting: 0, first: [], last: [], }); const sample = { pc: Number(pc) >>> 0, eip: Number(eip) >>> 0, cs: Number(cs) >>> 0, csBase: Number(cs_base) >>> 0, csFlags: Number(cs_flags) >>> 0, cr0: Number(cr0) >>> 0, hflags: Number(hflags) >>> 0, eax: Number(eax) >>> 0, ebx: Number(ebx) >>> 0, ecx: Number(ecx) >>> 0, edx: Number(edx) >>> 0, esi: Number(esi) >>> 0, edi: Number(edi) >>> 0, esp: Number(esp) >>> 0, stack0: Number(stack0) >>> 0, tcgCflags: Number(tcg_cflags) >>> 0, nextCflags: Number(next_cflags) >>> 0, at: Date.now(), }; stats.total++; stats.interesting++; if (stats.first.length < 4096) { stats.first.push(sample); } if (!stats.firstInvalid && sample.pc >= 0x80000000) { stats.firstInvalid = sample; stats.beforeFirstInvalid = stats.latest || null; } if (!stats.firstMidInvalid && sample.pc >= 0x80000000 && sample.pc < 0xff000000) { stats.firstMidInvalid = sample; stats.beforeFirstMidInvalid = stats.latest || null; stats.beforeFirstMidInvalidWindow = stats.last.slice(); } stats.last.push(sample); if (stats.last.length > 64) { stats.last.shift(); } stats.latest = sample; }
function wasm64_x86_tb_state_stats_enabled_js() { const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_X86_TB_TRACE; return raw && !/^(0|false|off|no)$/i.test(String(raw)) ? 1 : 0; }
function wasm64_x86_cpl_stats(pc,hflags,cs) { const toBig = value => typeof value === 'bigint' ? value : BigInt(Number(value) >>> 0); const stats = globalThis.__qemuWasm64X86CplStats || (globalThis.__qemuWasm64X86CplStats = { total: 0, cpl0: 0, cpl1: 0, cpl2: 0, cpl3: 0, }); const cpl = Number(hflags) & 3; stats.total++; stats[`cpl${cpl}`] = (stats[`cpl${cpl}`] || 0) + 1; stats.last = { pc: '0x' + toBig(pc).toString(16), hflags: Number(hflags) >>> 0, cpl, cs: Number(cs) >>> 0, at: Date.now(), }; }
function wasm64_x86_cpl_stats_enabled_js() { const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_X86_CPL_STATS; return raw && !/^(0|false|off|no)$/i.test(String(raw)) ? 1 : 0; }
function apic_js_stats(event,vector,lvt,initial_count,current_time,next_time) { const toNumber = value => typeof value === 'bigint' ? Number(value) : value; const stats = globalThis.__qemuWasm64ApicStats || (globalThis.__qemuWasm64ApicStats = { updates: 0, scheduled: 0, deleted: 0, delivered: 0, }); const item = { vector: Number(vector) | 0, lvt: Number(lvt) >>> 0, initialCount: Number(initial_count) >>> 0, currentTime: toNumber(current_time), nextTime: toNumber(next_time), }; if (event === 0) { stats.updates++; stats.scheduled++; stats.lastScheduled = item; } else if (event === 1) { stats.updates++; stats.deleted++; stats.lastDeleted = item; } else if (event === 2) { stats.delivered++; stats.lastDelivered = item; } stats.updatedAt = Date.now(); }
function instantiate_wasm(wasm_begin,wasm_size,import_vec_begin,import_vec_size,import_name_vec_begin,import_name_vec_size) { const env = globalThis.__qemuWasm64Env || {}; const statsEnabled = 1; const stats = statsEnabled ? (globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = { instantiateCalls: 0, moduleMs: 0, instanceMs: 0, totalMs: 0, maxMs: 0, })) : null; const startedAt = statsEnabled ? performance.now() : 0; const memory_v = new DataView(HEAP8.buffer); const wasm = HEAP8.subarray(bigintToI53Checked(wasm_begin), bigintToI53Checked(wasm_begin) + wasm_size); var helper = {}; helper.u = () => { return (Asyncify.state != Asyncify.State.Unwinding) ? 1 : 0; }; const helperStatsEnabled = env.QEMU_WASM64_HELPER_STATS && !/^(0|0|off|no)$/i.test(String(env.QEMU_WASM64_HELPER_STATS)); const helperStats = helperStatsEnabled ? (stats.helperCalls || (stats.helperCalls = {})) : null; const unitStatsEnabled = env.QEMU_WASM64_TRANSLATION_UNIT_STATS && !/^(0|0|off|no)$/i.test(String(env.QEMU_WASM64_TRANSLATION_UNIT_STATS)); const helperNames = unitStatsEnabled ? [] : null; const nameCount = Math.floor(Number(import_name_vec_size || 0) / 8); for (var i = 0; i < import_vec_size / 8; i++) { const idx = memory_v.getBigInt64( bigintToI53Checked(import_vec_begin) + i * 8, 1); const target = wasmTable.get(idx); if (!helperStatsEnabled && !unitStatsEnabled) { helper[i] = target; continue; } let name = `helper#${i}`; if (i < nameCount) { const namePtr = memory_v.getBigInt64( bigintToI53Checked(import_name_vec_begin) + i * 8, 1); if (namePtr) { name = UTF8ToString(bigintToI53Checked(namePtr)); } } if (helperNames) { helperNames.push(name); } if (!helperStatsEnabled) { helper[i] = target; continue; } helper[i] = (...args) => { const entry = helperStats[name] || (helperStats[name] = { calls: 0, }); entry.calls++; if (name.startsWith('gvec_') && args.length >= 4) { const desc = Number(args[3]) >>> 0; const descBins = entry.descBins || (entry.descBins = {}); descBins[desc] = (descBins[desc] || 0) + 1; } entry.updatedAt = Date.now(); return target(...args); }; } const cacheEnabled = env.QEMU_WASM64_WASM_MODULE_CACHE && !/^(0|0|off|no)$/i.test(String(env.QEMU_WASM64_WASM_MODULE_CACHE)); let mod = null; let cacheHit = 0; const moduleStartedAt = statsEnabled ? performance.now() : 0; if (cacheEnabled) { const limit = Math.max(1, Math.min(500000, Number(env.QEMU_WASM64_WASM_MODULE_CACHE_LIMIT || 100000) || 100000)); let h1 = 2166136261 >>> 0; let h2 = 0x9e3779b9 >>> 0; for (let i = 0; i < wasm.length; i++) { const b = wasm[i]; h1 ^= b; h1 = Math.imul(h1, 16777619) >>> 0; h2 = (Math.imul(h2 ^ b, 1597334677) + i) >>> 0; } const key = `${wasm.length}:${h1.toString(16)}:${h2.toString(16)}`; const root = Module.__wasm_tb; const cache = root.module_cache || (root.module_cache = new Map()); const cached = cache.get(key); if (cached && cached.bytes.length === wasm.length) { cacheHit = 1; for (let i = 0; i < wasm.length; i++) { if (cached.bytes[i] !== wasm[i]) { cacheHit = 0; break; } } if (cacheHit) { mod = cached.module; } } if (!mod) { mod = new WebAssembly.Module(new Uint8Array(wasm)); if (cache.size >= limit) { cache.clear(); if (stats) { stats.moduleCacheClears = (stats.moduleCacheClears || 0) + 1; } } cache.set(key, { module: mod, bytes: new Uint8Array(wasm) }); } if (stats) { stats.moduleCacheSize = cache.size; if (cacheHit) { stats.moduleCacheHits = (stats.moduleCacheHits || 0) + 1; } else { stats.moduleCacheMisses = (stats.moduleCacheMisses || 0) + 1; } } } else { mod = new WebAssembly.Module(new Uint8Array(wasm)); } const moduleEndedAt = statsEnabled ? performance.now() : 0; const inst = new WebAssembly.Instance(mod, { "env" : { "memory" : wasmMemory, }, "helper" : helper, }); const endedAt = statsEnabled ? performance.now() : 0; Module.__wasm_tb.inst_gc_registry.register(inst, "tbinstance"); if (stats) { const moduleMs = moduleEndedAt - moduleStartedAt; const instanceMs = endedAt - moduleEndedAt; const totalMs = endedAt - startedAt; stats.instantiateCalls++; stats.moduleMs += moduleMs; stats.instanceMs += instanceMs; stats.totalMs += totalMs; stats.maxMs = Math.max(stats.maxMs || 0, totalMs); stats.last = { wasmSize: Number(wasm_size) | 0, importSize: Number(import_vec_size) | 0, moduleMs, instanceMs, totalMs, }; if (unitStatsEnabled) { const units = stats.translationUnits || (stats.translationUnits = { count: 0, helperCountTotal: 0, helperTbCount: 0, noHelperTbCount: 0, wasmBytes: 0, importBytes: 0, moduleMs: 0, instanceMs: 0, byHelperCount: {}, byWasmBucket: {}, topHelpers: {}, }); const helperCount = helperNames.length; const wasmBytes = Number(wasm_size) | 0; const importBytes = Number(import_vec_size) | 0; const wasmBucket = `${Math.floor(wasmBytes / 1024)}KiB`; const helperBucket = String(helperCount); const helperEntry = units.byHelperCount[helperBucket] || (units.byHelperCount[helperBucket] = { count: 0, wasmBytes: 0, importBytes: 0, moduleMs: 0, instanceMs: 0, }); const wasmEntry = units.byWasmBucket[wasmBucket] || (units.byWasmBucket[wasmBucket] = { count: 0, helperCountTotal: 0, moduleMs: 0, instanceMs: 0, }); units.count++; units.helperCountTotal += helperCount; if (helperCount) { units.helperTbCount++; } else { units.noHelperTbCount++; } units.wasmBytes += wasmBytes; units.importBytes += importBytes; units.moduleMs += moduleMs; units.instanceMs += instanceMs; helperEntry.count++; helperEntry.wasmBytes += wasmBytes; helperEntry.importBytes += importBytes; helperEntry.moduleMs += moduleMs; helperEntry.instanceMs += instanceMs; wasmEntry.count++; wasmEntry.helperCountTotal += helperCount; wasmEntry.moduleMs += moduleMs; wasmEntry.instanceMs += instanceMs; for (const name of helperNames) { const entry = units.topHelpers[name] || (units.topHelpers[name] = { count: 0, }); entry.count++; } } stats.updatedAt = Date.now(); } return BigInt(addFunction(inst.exports.start, 'ii')); }
function wasm64_tci_trace_stats(stage,op,name,pc,eip,esp,stack0,taddr,r0,r1,r2,v0,v1,v2,aux) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const stats = globalThis.__qemuWasm64TciTrace || (globalThis.__qemuWasm64TciTrace = { total: 0, events: [], last: [], }); const sample = { stage: Number(stage) >>> 0, op: Number(op) >>> 0, name: name ? UTF8ToString(pn(name)) : "", pc: Number(pc) >>> 0, eip: Number(eip) >>> 0, esp: Number(esp) >>> 0, stack0: Number(stack0) >>> 0, taddr: Number(taddr) >>> 0, r0: Number(r0) >>> 0, r1: Number(r1) >>> 0, r2: Number(r2) >>> 0, v0: Number(v0) >>> 0, v1: Number(v1) >>> 0, v2: Number(v2) >>> 0, aux: Number(aux) >>> 0, at: Date.now(), }; if (stats.events.length < 512) { stats.events.push(sample); } stats.last.push(sample); if (stats.last.length > 128) { stats.last.shift(); } stats.total++; }
function wasm64_tci_trace_call_stats(stage,op,name,helper_name,pc,eip,esp,stack0,func,r0,r1,r2,v0,v1,v2,aux) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const stats = globalThis.__qemuWasm64TciTrace || (globalThis.__qemuWasm64TciTrace = { total: 0, events: [], last: [], }); const sample = { stage: Number(stage) >>> 0, op: Number(op) >>> 0, name: name ? UTF8ToString(pn(name)) : "", helper: helper_name ? UTF8ToString(pn(helper_name)) : "", pc: Number(pc) >>> 0, eip: Number(eip) >>> 0, esp: Number(esp) >>> 0, stack0: Number(stack0) >>> 0, func: Number(func) >>> 0, r0: Number(r0) >>> 0, r1: Number(r1) >>> 0, r2: Number(r2) >>> 0, v0: Number(v0) >>> 0, v1: Number(v1) >>> 0, v2: Number(v2) >>> 0, aux: Number(aux) >>> 0, at: Date.now(), }; if (stats.events.length < 512) { stats.events.push(sample); } stats.last.push(sample); if (stats.last.length > 128) { stats.last.shift(); } stats.total++; }
function wasm64_tci_trace_js_pc() { const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_TCI_TRACE_PC; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } const value = Number(raw); if (!Number.isFinite(value) || value < 0) { return -1; } return Math.min(value, 0x7fffffff) | 0; }
function wasm64_tci_trace_js_all() { const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_TCI_TRACE_ALL; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } return /^(0|0|off|no)$/i.test(String(raw)) ? 0 : 1; }
function wasm64_get_js_instantiate_num() { const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_INSTANTIATE_NUM; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } const value = Number(raw); if (!Number.isFinite(value) || value < 0) { return -1; } return Math.min(value, 0x7fffffff) | 0; }
function wasm64_get_js_int_env(name) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return -1; } const value = Number(raw); if (!Number.isFinite(value) || value < 0) { return -1; } return Math.min(value, 0x7fffffff) | 0; }
function wasm64_get_js_uint32_env(name) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || String(raw).length === 0) { return 0xffffffff; } const value = Number(raw); if (!Number.isFinite(value) || value < 0) { return 0xffffffff; } return value >>> 0; }
function wasm64_get_js_string_env(name,out,out_size) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const env = globalThis.__qemuWasm64Env || {}; const raw = env[UTF8ToString(pn(name))]; if (raw === undefined || raw === null || out_size <= 0) { return 0; } const text = String(raw); stringToUTF8(text, pn(out), Number(out_size) | 0); return text.length; }
function wasm64_qemu_ldst_stats_js_sync(ld_hit,ld_miss,st_hit,st_miss) { const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const totalLd = Number(ld_hit) + Number(ld_miss); const totalSt = Number(st_hit) + Number(st_miss); const total = totalLd + totalSt; stats.qemuLdst = { enabled: 1, ldHit: Number(ld_hit), ldMiss: Number(ld_miss), stHit: Number(st_hit), stMiss: Number(st_miss), totalLd, totalSt, total, ldHitPct: totalLd ? Number(ld_hit) * 100 / totalLd : 0, stHitPct: totalSt ? Number(st_hit) * 100 / totalSt : 0, hitPct: total ? (Number(ld_hit) + Number(st_hit)) * 100 / total : 0, updatedAt: Date.now(), }; }
function wasm64_exact_preprobe_stats_js_sync(all_hit,miss,compare_match,compare_mismatch,compare_fresh_miss,compare_pre_miss,consume_ld_enter,consume_ld_hit,consume_ld_miss,consume_st_enter,consume_st_hit,consume_st_miss,workunit_gate_enter,workunit_gate_hit_trap,workunit_gate_hit_passthrough,workunit_gate_miss_bypass,workunit_gate_force_miss,workunit_shadow_mem_enter,workunit_shadow_mem_slice,workunit_shadow_vec_enter,workunit_shadow_vec_slice,workunit_shadow_mid_enter,workunit_shadow_mid_slice,workunit_shadow_tail_enter,workunit_shadow_tail_slice,workunit_authoritative_enter,workunit_authoritative_store,workunit_authoritative_taken_exit,workunit_authoritative_taken_resume_current,workunit_authoritative_taken_direct_loop,workunit_authoritative_fallthrough_exit,workunit_local_v128_enter,workunit_local_v128_packed,workunit_local_v128_batch_enter,workunit_local_v128_batch_packed,other_target_scaffold_enter,other_target_scaffold_passthrough,other_target_preprobe_enter,other_target_preprobe_all_hit,other_target_preprobe_miss,other_target_shadow_load_enter,other_target_shadow_load_slice,other_target_store_state_enter,other_target_store_state_slice,other_target_store_state_store,other_target_store_state_taken_exit,other_target_store_state_taken_resume_current,other_target_store_state_taken_direct_loop,other_target_store_state_fallthrough_exit,other_target_store_state_guard_fallback) { const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const total = Number(all_hit) + Number(miss); const compareTotal = Number(compare_match) + Number(compare_mismatch) + Number(compare_fresh_miss) + Number(compare_pre_miss); const consumeLdTotal = Number(consume_ld_hit) + Number(consume_ld_miss); const consumeStTotal = Number(consume_st_hit) + Number(consume_st_miss); const otherTargetPreprobeTotal = Number(other_target_preprobe_all_hit) + Number(other_target_preprobe_miss); stats.exactPreprobe = { enabled: 1, allHit: Number(all_hit), miss: Number(miss), total, allHitPct: total ? Number(all_hit) * 100 / total : 0, missPct: total ? Number(miss) * 100 / total : 0, compareMatch: Number(compare_match), compareMismatch: Number(compare_mismatch), compareFreshMiss: Number(compare_fresh_miss), comparePreMiss: Number(compare_pre_miss), compareTotal, compareMismatchPct: compareTotal ? Number(compare_mismatch) * 100 / compareTotal : 0, compareFreshMissPct: compareTotal ? Number(compare_fresh_miss) * 100 / compareTotal : 0, comparePreMissPct: compareTotal ? Number(compare_pre_miss) * 100 / compareTotal : 0, consumeLdEnter: Number(consume_ld_enter), consumeLdHit: Number(consume_ld_hit), consumeLdMiss: Number(consume_ld_miss), consumeLdTotal, consumeLdHitPct: consumeLdTotal ? Number(consume_ld_hit) * 100 / consumeLdTotal : 0, consumeStEnter: Number(consume_st_enter), consumeStHit: Number(consume_st_hit), consumeStMiss: Number(consume_st_miss), consumeStTotal, consumeStHitPct: consumeStTotal ? Number(consume_st_hit) * 100 / consumeStTotal : 0, workunitGateEnter: Number(workunit_gate_enter), workunitGateHitTrap: Number(workunit_gate_hit_trap), workunitGateHitPassthrough: Number(workunit_gate_hit_passthrough), workunitGateMissBypass: Number(workunit_gate_miss_bypass), workunitGateForceMiss: Number(workunit_gate_force_miss), workunitShadowMemEnter: Number(workunit_shadow_mem_enter), workunitShadowMemSlice: Number(workunit_shadow_mem_slice), workunitShadowVecEnter: Number(workunit_shadow_vec_enter), workunitShadowVecSlice: Number(workunit_shadow_vec_slice), workunitShadowMidEnter: Number(workunit_shadow_mid_enter), workunitShadowMidSlice: Number(workunit_shadow_mid_slice), workunitShadowTailEnter: Number(workunit_shadow_tail_enter), workunitShadowTailSlice: Number(workunit_shadow_tail_slice), workunitAuthoritativeEnter: Number(workunit_authoritative_enter), workunitAuthoritativeStore: Number(workunit_authoritative_store), workunitAuthoritativeTakenExit: Number(workunit_authoritative_taken_exit), workunitAuthoritativeTakenResumeCurrent: Number(workunit_authoritative_taken_resume_current), workunitAuthoritativeTakenDirectLoop: Number(workunit_authoritative_taken_direct_loop), workunitAuthoritativeFallthroughExit: Number(workunit_authoritative_fallthrough_exit), workunitLocalV128Enter: Number(workunit_local_v128_enter), workunitLocalV128Packed: Number(workunit_local_v128_packed), workunitLocalV128BatchEnter: Number(workunit_local_v128_batch_enter), workunitLocalV128BatchPacked: Number(workunit_local_v128_batch_packed), otherTargetScaffoldEnter: Number(other_target_scaffold_enter), otherTargetScaffoldPassthrough: Number(other_target_scaffold_passthrough), otherTargetPreprobeEnter: Number(other_target_preprobe_enter), otherTargetPreprobeAllHit: Number(other_target_preprobe_all_hit), otherTargetPreprobeMiss: Number(other_target_preprobe_miss), otherTargetPreprobeTotal, otherTargetPreprobeAllHitPct: otherTargetPreprobeTotal ? Number(other_target_preprobe_all_hit) * 100 / otherTargetPreprobeTotal : 0, otherTargetShadowLoadEnter: Number(other_target_shadow_load_enter), otherTargetShadowLoadSlice: Number(other_target_shadow_load_slice), otherTargetStoreStateEnter: Number(other_target_store_state_enter), otherTargetStoreStateSlice: Number(other_target_store_state_slice), otherTargetStoreStateStore: Number(other_target_store_state_store), otherTargetStoreStateTakenExit: Number(other_target_store_state_taken_exit), otherTargetStoreStateTakenResumeCurrent: Number(other_target_store_state_taken_resume_current), otherTargetStoreStateTakenDirectLoop: Number(other_target_store_state_taken_direct_loop), otherTargetStoreStateFallthroughExit: Number(other_target_store_state_fallthrough_exit), otherTargetStoreStateGuardFallback: Number(other_target_store_state_guard_fallback), updatedAt: Date.now(), }; }
function wasm64_postdiff_workunit_stats_js_sync(enter,pc0_5b10eb,pc1_5b1120,pc2_5510e0) { const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); stats.postdiffWorkunit = { enabled: 1, enter: Number(enter), pc5b10eb: Number(pc0_5b10eb), pc5b1120: Number(pc1_5b1120), pc5510e0: Number(pc2_5510e0), updatedAt: Date.now(), }; }
function wasm64_postdiff_exact_probe_stats_js_sync(pc0_5b10eb_enter,pc1_5b1120_enter,pc1_5b1120_all_hit,pc1_5b1120_miss,pc2_5510e0_enter,pc2_5510e0_all_hit,pc2_5510e0_miss,pc3_5b11dd_enter,pc3_5b11dd_all_hit,pc3_5b11dd_miss) { const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const pc1Total = Number(pc1_5b1120_all_hit) + Number(pc1_5b1120_miss); const pc2Total = Number(pc2_5510e0_all_hit) + Number(pc2_5510e0_miss); const pc3Total = Number(pc3_5b11dd_all_hit) + Number(pc3_5b11dd_miss); const now = Date.now(); const exactSnapshot = { enabled: 1, pc5b10ebEnter: Number(pc0_5b10eb_enter), pc5b1120Enter: Number(pc1_5b1120_enter), pc5b1120AllHit: Number(pc1_5b1120_all_hit), pc5b1120Miss: Number(pc1_5b1120_miss), pc5b1120Total: pc1Total, pc5b1120AllHitPct: pc1Total ? Number(pc1_5b1120_all_hit) * 100 / pc1Total : 0, pc5510e0Enter: Number(pc2_5510e0_enter), pc5510e0AllHit: Number(pc2_5510e0_all_hit), pc5510e0Miss: Number(pc2_5510e0_miss), pc5510e0Total: pc2Total, pc5510e0AllHitPct: pc2Total ? Number(pc2_5510e0_all_hit) * 100 / pc2Total : 0, pc5b11ddEnter: Number(pc3_5b11dd_enter), pc5b11ddAllHit: Number(pc3_5b11dd_all_hit), pc5b11ddMiss: Number(pc3_5b11dd_miss), pc5b11ddTotal: pc3Total, pc5b11ddAllHitPct: pc3Total ? Number(pc3_5b11dd_all_hit) * 100 / pc3Total : 0, updatedAt: now, }; stats.postdiffExactProbe = exactSnapshot; const env = globalThis.__qemuWasm64Env || {}; const edgeEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_POSTDIFF_EXACT_EDGE_STATS || "")); if (!edgeEnabled) { return; } const compactExact = { pc5510e0: exactSnapshot.pc5510e0Enter, pc5b1120: exactSnapshot.pc5b1120Enter, pc5b11dd: exactSnapshot.pc5b11ddEnter, }; const edge = stats.postdiffExactEdgeStats || (stats.postdiffExactEdgeStats = { enabled: 1, samples: 0, increases: 0, recent: [], milestones: {}, }); const previous = edge.lastExact || null; const previousPc5b11dd = previous ? Number(previous.pc5b11dd || 0) : 0; const currentPc5b11dd = compactExact.pc5b11dd; const compactSelectedPc = (selected, key) => { const item = selected && selected.byPc ? selected.byPc[key] : null; if (!item) { return null; } return { returns: Number(item.returns || 0), iterations: Number(item.iterations || 0), lastLoops: Number(item.lastLoops || 0), firstExact: item.firstExact || null, lastExact: item.lastExact || null, lastAt: Number(item.lastAt || 0), }; }; const makeContext = () => { const tcg = globalThis.__qemuWasm64TcgStats || {}; const selected = tcg.selectedPcLoopStats || {}; const guard = (tcg.pc56867d0PhaseSameTbBudget || {}) .twoStageHandoffPcGuard || {}; const hpet = globalThis.__qemuWasm64HpetStats || {}; const selectedLast = selected.last ? { key: selected.last.key, guestPc: selected.last.guestPc, route: Number(selected.last.route || 0), loops: Number(selected.last.loops || 0), exact: selected.last.exact || null, at: Number(selected.last.at || 0), } : null; return { tcg: { entries: Number(tcg.entries || 0), schedules: Number(tcg.schedules || 0), guestTimerProgress: Number(tcg.guestTimerProgress || 0), }, hpet: { minPeriodOverrideCallbackDelta: Number(hpet.minPeriodOverrideCallbackDelta || 0), }, selectedLast, selectedByPc: { pc5b1120: compactSelectedPc(selected, "pc5b1120"), pc5510e0: compactSelectedPc(selected, "pc5510e0"), pc30dd19c0: compactSelectedPc(selected, "pc30dd19c0"), pc56867d0: compactSelectedPc(selected, "pc56867d0"), }, lowBasin873EntryAssist: { checks: Number(guard.lowBasin873EntryAssistChecks || 0), windowHits: Number(guard.lowBasin873EntryAssistWindowHits || 0), hits: Number(guard.lowBasin873EntryAssistHits || 0), lastWindowGuestPc: guard.lowBasin873EntryAssistLastWindowGuestPc || null, lastWindowExact: guard.lowBasin873EntryAssistLastWindowExact || null, maxSeenExact: guard.lowBasin873EntryAssistMaxSeenExact || null, maxSeenGuestPc: guard.lowBasin873EntryAssistMaxSeenGuestPc || null, firstAboveWindowExact: guard.lowBasin873EntryAssistFirstAboveWindowExact || null, firstAboveWindowGuestPc: guard.lowBasin873EntryAssistFirstAboveWindowGuestPc || null, }, guard: { lastReason: guard.lastReason || null, lastBudget: Number(guard.lastBudget || 0), waitReason: guard.postInputStateBoundaryNoGuestTimerSkipWaitReason || null, releaseWindowExact: guard.releaseWindowExact || null, }, }; }; const pushRecent = sample => { edge.recent.push(sample); const maxRecent = Math.max(1, Math.min(256, Number(env.QEMU_WASM64_POSTDIFF_EXACT_EDGE_RECENT_MAX || 64) || 64)); while (edge.recent.length > maxRecent) { edge.recent.shift(); edge.recentDropped = (edge.recentDropped || 0) + 1; } }; edge.samples++; if (!edge.firstExact) { edge.firstExact = compactExact; edge.firstAt = now; } if (currentPc5b11dd > previousPc5b11dd) { const sample = { at: now, from: previous, to: compactExact, deltaPc5b11dd: currentPc5b11dd - previousPc5b11dd, context: makeContext(), }; edge.increases++; edge.lastIncrease = sample; pushRecent(sample); } const rawThresholds = String( env.QEMU_WASM64_POSTDIFF_EXACT_EDGE_THRESHOLDS || "874,900,1000,1136,1399"); for (const part of rawThresholds.split(",")) { const threshold = Number(part.trim()); if (!Number.isFinite(threshold) || threshold <= 0) { continue; } const key = String(Math.trunc(threshold)); if (currentPc5b11dd >= threshold && previousPc5b11dd < threshold && !edge.milestones[key]) { edge.milestones[key] = { at: now, threshold, from: previous, to: compactExact, context: makeContext(), }; } } if (!edge.maxExact || currentPc5b11dd > Number(edge.maxExact.pc5b11dd || 0)) { edge.maxExact = compactExact; edge.maxAt = now; } edge.lastExact = compactExact; edge.lastAt = now; }
function wasm64_postdiff_state_contract_js_sample(stage,guest_pc,rip,rax,rcx,rdx,rbp,cc_dst,cc_src,cc_op,env_neg16,env_neg20,exact_pc5510e0,exact_pc5b1120,exact_pc5b11dd,exact_pc5b1120_all_hit,exact_pc5b1120_miss,exact_pc5b11dd_all_hit,exact_pc5b11dd_miss,wu_authoritative_enter,wu_authoritative_store,wu_authoritative_taken_exit,wu_authoritative_direct_loop,wu_authoritative_fallthrough_exit,wu_local_v128_enter,wu_local_v128_packed,wu_pc1_5b1120_enter,wu_pc1_5b1120_store,wu_pc1_5b1120_taken_exit,wu_pc1_5b1120_taken_direct_loop,wu_pc1_5b1120_fallthrough_exit,wu_pc4_5b11ba_enter,wu_pc4_5b11ba_store,wu_pc4_5b11ba_fallthrough_exit,wu_pc3_5b11dd_direct_enter,wu_pc3_5b11dd_store,wu_pc3_5b11dd_taken_exit,wu_pc3_5b11dd_fallthrough_exit) { const toU64 = value => { if (typeof value === "bigint") { return BigInt.asUintN(64, value); } const raw = BigInt(Math.trunc(Number(value) || 0)); return BigInt.asUintN(64, raw); }; const hex = value => "0x" + toU64(value).toString(16); const stageName = { 1: "entry", 2: "after", 101: "pc2-clone-enter", 102: "pc2-clone-after-loads", 103: "pc2-clone-after-simd", 104: "pc2-clone-after-store", 105: "pc2-clone-exit-taken", 106: "pc2-clone-exit-fallthrough", 107: "pc2-clone-resume-current-taken", 108: "pc2-clone-direct-loop-taken", }[Number(stage)] || `stage-${Number(stage)}`; const pcHex = hex(guest_pc); const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.postdiffStateContract || (stats.postdiffStateContract = { enabled: 1, total: 0, byPc: {}, byStage: {}, recent: [], }); const sample = { seq: root.total + 1, stage: stageName, pc: pcHex, rip: hex(rip), rax: hex(rax), rcx: hex(rcx), rdx: hex(rdx), rbp: hex(rbp), ccDst: hex(cc_dst), ccSrc: hex(cc_src), ccOp: Number(cc_op) >>> 0, envNeg16: Number(env_neg16) >>> 0, envNeg20: Number(env_neg20) | 0, exact: { pc5510e0: Number(exact_pc5510e0), pc5b1120: Number(exact_pc5b1120), pc5b11dd: Number(exact_pc5b11dd), pc5b1120AllHit: Number(exact_pc5b1120_all_hit), pc5b1120Miss: Number(exact_pc5b1120_miss), pc5b11ddAllHit: Number(exact_pc5b11dd_all_hit), pc5b11ddMiss: Number(exact_pc5b11dd_miss), }, workunit: { authoritativeEnter: Number(wu_authoritative_enter), authoritativeStore: Number(wu_authoritative_store), authoritativeTakenExit: Number(wu_authoritative_taken_exit), authoritativeTakenDirectLoop: Number(wu_authoritative_direct_loop), authoritativeFallthroughExit: Number(wu_authoritative_fallthrough_exit), localV128Enter: Number(wu_local_v128_enter), localV128Packed: Number(wu_local_v128_packed), perPc: { pc5b1120: { enter: Number(wu_pc1_5b1120_enter), store: Number(wu_pc1_5b1120_store), takenExit: Number(wu_pc1_5b1120_taken_exit), takenDirectLoop: Number(wu_pc1_5b1120_taken_direct_loop), fallthroughExit: Number(wu_pc1_5b1120_fallthrough_exit), }, pc5b11ba: { enter: Number(wu_pc4_5b11ba_enter), store: Number(wu_pc4_5b11ba_store), fallthroughExit: Number(wu_pc4_5b11ba_fallthrough_exit), }, pc5b11dd: { directEnter: Number(wu_pc3_5b11dd_direct_enter), store: Number(wu_pc3_5b11dd_store), takenExit: Number(wu_pc3_5b11dd_taken_exit), fallthroughExit: Number(wu_pc3_5b11dd_fallthrough_exit), }, }, }, at: Date.now(), }; sample.exactKey = `${sample.exact.pc5510e0}/${sample.exact.pc5b1120}/` + `${sample.exact.pc5b11dd}`; root.enabled = 1; root.total++; root.byPc[pcHex] = (root.byPc[pcHex] || 0) + 1; root.byStage[stageName] = (root.byStage[stageName] || 0) + 1; const key = `${pcHex}:${stageName}`; const first = root.first || (root.first = {}); if (!first[key]) { first[key] = sample; } const lastByPcStage = root.lastByPcStage || (root.lastByPcStage = {}); lastByPcStage[key] = sample; const early = root.early || (root.early = []); if (early.length < 256) { early.push(sample); } root.last = sample; root.recent.push(sample); if (root.recent.length > 256) { root.recent.shift(); } root.updatedAt = Date.now(); }
function wasm64_qemu_ldst_pc_stats_js_sync(pc_low,pc_high,ld_hit,ld_miss,st_hit,st_miss,shape_pc,wasm_size,qemu_ld_count,qemu_st_count,qemu_ld_size_mask,qemu_st_size_mask,qemu_ldst_sig_ptr,qemu_ldst_sig_len,qemu_ldst_sig_truncated) { const toHex = value => { const raw = typeof value === 'bigint' ? value : BigInt(Math.trunc(Number(value) || 0)); return "0x" + raw.toString(16); }; const memory = new DataView(HEAP8.buffer); const qemuLdstSig = []; const sigBase = qemu_ldst_sig_ptr ? bigintToI53Checked(qemu_ldst_sig_ptr) : 0; const sigLen = Math.min(Number(qemu_ldst_sig_len) >>> 0, 16); const qemuSizeNames = ['8', '16', '32', '64', '128']; for (let i = 0; i < sigLen; i++) { const raw = memory.getBigUint64(sigBase + i * 8, 1); const kind = Number(raw & 0xffn); const mop = Number((raw >> 8n) & 0xffn); const addrReg = Number((raw >> 16n) & 0xffn); const auxReg = Number((raw >> 24n) & 0xffn); const offset = Number((raw >> 32n) & 0xffffffffn); const size = mop & 7; qemuLdstSig.push({ kind: kind === 1 ? 'ld' : kind === 2 ? 'st' : `kind-${kind}`, mop, size, sizeBits: qemuSizeNames[size] || String(size), addrReg, auxReg, offset, }); } const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const totalLd = Number(ld_hit) + Number(ld_miss); const totalSt = Number(st_hit) + Number(st_miss); const total = totalLd + totalSt; stats.qemuLdstPc = { enabled: 1, pcLow: toHex(pc_low), pcHigh: toHex(pc_high), ldHit: Number(ld_hit), ldMiss: Number(ld_miss), stHit: Number(st_hit), stMiss: Number(st_miss), totalLd, totalSt, total, ldHitPct: totalLd ? Number(ld_hit) * 100 / totalLd : 0, stHitPct: totalSt ? Number(st_hit) * 100 / totalSt : 0, hitPct: total ? (Number(ld_hit) + Number(st_hit)) * 100 / total : 0, shapePc: toHex(shape_pc), wasmSize: Number(wasm_size) >>> 0, qemuLdCount: Number(qemu_ld_count) >>> 0, qemuStCount: Number(qemu_st_count) >>> 0, qemuLdSizeMask: Number(qemu_ld_size_mask) >>> 0, qemuStSizeMask: Number(qemu_st_size_mask) >>> 0, qemuLdstSig, qemuLdstSigTruncated: !!Number(qemu_ldst_sig_truncated), updatedAt: Date.now(), }; }
function wasm64_qemu_ldst_pc_split_stats_js_sync(pc_low,pc_high,pc_ptr,stats_ptr,count,max_count,overflow_count) { const toHex = value => { const raw = typeof value === 'bigint' ? value : BigInt(Math.trunc(Number(value) || 0)); return "0x" + raw.toString(16); }; const memory = new DataView(HEAP8.buffer); const pcBase = pc_ptr ? bigintToI53Checked(pc_ptr) : 0; const statsBase = stats_ptr ? bigintToI53Checked(stats_ptr) : 0; const n = Math.min(Number(count) >>> 0, Number(max_count) >>> 0); const statCount = 4; const byPc = {}; const rows = []; for (let i = 0; i < n; i++) { const pc = memory.getBigUint64(pcBase + i * 8, 1); const base = statsBase + i * statCount * 8; const ldHit = Number(memory.getBigUint64(base + 0, 1)); const ldMiss = Number(memory.getBigUint64(base + 8, 1)); const stHit = Number(memory.getBigUint64(base + 16, 1)); const stMiss = Number(memory.getBigUint64(base + 24, 1)); const totalLd = ldHit + ldMiss; const totalSt = stHit + stMiss; const total = totalLd + totalSt; const row = { pc: toHex(pc), ldHit, ldMiss, stHit, stMiss, totalLd, totalSt, total, ldHitPct: totalLd ? ldHit * 100 / totalLd : 0, stHitPct: totalSt ? stHit * 100 / totalSt : 0, hitPct: total ? (ldHit + stHit) * 100 / total : 0, }; rows.push(row); byPc[row.pc] = row; } const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); stats.qemuLdstPcSplit = { enabled: 1, pcLow: toHex(pc_low), pcHigh: toHex(pc_high), count: n, maxCount: Number(max_count) >>> 0, overflowCount: Number(overflow_count), rows, byPc, updatedAt: Date.now(), }; }
function wasm64_qemu_ldst_pc_ordinal_stats_js_sync(pc_low,pc_high,pc_ptr,stats_ptr,count,max_count,ordinal_max,overflow_count) { const toHex = value => { const raw = typeof value === 'bigint' ? value : BigInt(Math.trunc(Number(value) || 0)); return "0x" + raw.toString(16); }; const memory = new DataView(HEAP8.buffer); const pcBase = pc_ptr ? bigintToI53Checked(pc_ptr) : 0; const statsBase = stats_ptr ? bigintToI53Checked(stats_ptr) : 0; const n = Math.min(Number(count) >>> 0, Number(max_count) >>> 0); const ordinalCount = Number(ordinal_max) >>> 0; const statCount = 4; const byPc = {}; const rows = []; for (let i = 0; i < n; i++) { const pc = memory.getBigUint64(pcBase + i * 8, 1); const pcRow = { pc: toHex(pc), ordinals: [], byOrdinal: {}, ldHit: 0, ldMiss: 0, stHit: 0, stMiss: 0, }; for (let ordinal = 0; ordinal < ordinalCount; ordinal++) { const base = statsBase + ((i * ordinalCount + ordinal) * statCount) * 8; const ldHit = Number(memory.getBigUint64(base + 0, 1)); const ldMiss = Number(memory.getBigUint64(base + 8, 1)); const stHit = Number(memory.getBigUint64(base + 16, 1)); const stMiss = Number(memory.getBigUint64(base + 24, 1)); const totalLd = ldHit + ldMiss; const totalSt = stHit + stMiss; const total = totalLd + totalSt; if (!total) { continue; } const row = { ordinal, ldHit, ldMiss, stHit, stMiss, totalLd, totalSt, total, ldHitPct: totalLd ? ldHit * 100 / totalLd : 0, stHitPct: totalSt ? stHit * 100 / totalSt : 0, hitPct: total ? (ldHit + stHit) * 100 / total : 0, }; pcRow.ordinals.push(row); pcRow.byOrdinal[String(ordinal)] = row; pcRow.ldHit += ldHit; pcRow.ldMiss += ldMiss; pcRow.stHit += stHit; pcRow.stMiss += stMiss; } pcRow.totalLd = pcRow.ldHit + pcRow.ldMiss; pcRow.totalSt = pcRow.stHit + pcRow.stMiss; pcRow.total = pcRow.totalLd + pcRow.totalSt; pcRow.ldHitPct = pcRow.totalLd ? pcRow.ldHit * 100 / pcRow.totalLd : 0; pcRow.stHitPct = pcRow.totalSt ? pcRow.stHit * 100 / pcRow.totalSt : 0; pcRow.hitPct = pcRow.total ? (pcRow.ldHit + pcRow.stHit) * 100 / pcRow.total : 0; rows.push(pcRow); byPc[pcRow.pc] = pcRow; } const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); stats.qemuLdstPcOrdinal = { enabled: 1, pcLow: toHex(pc_low), pcHigh: toHex(pc_high), count: n, maxCount: Number(max_count) >>> 0, ordinalMax: ordinalCount, overflowCount: Number(overflow_count), rows, byPc, updatedAt: Date.now(), }; }
function wasm64_qemu_ldst_pc_ordinal_detail_js_sync(pc_low,pc_high,pc_ptr,stats_ptr,addr_ptr,oi_ptr,count,max_count,ordinal_max) { const toHex = value => { const raw = typeof value === 'bigint' ? value : BigInt(Math.trunc(Number(value) || 0)); return "0x" + raw.toString(16); }; const statNames = ['ldHit', 'ldMiss', 'stHit', 'stMiss']; const memory = new DataView(HEAP8.buffer); const pcBase = pc_ptr ? bigintToI53Checked(pc_ptr) : 0; const statsBase = stats_ptr ? bigintToI53Checked(stats_ptr) : 0; const addrBase = addr_ptr ? bigintToI53Checked(addr_ptr) : 0; const oiBase = oi_ptr ? bigintToI53Checked(oi_ptr) : 0; const n = Math.min(Number(count) >>> 0, Number(max_count) >>> 0); const ordinalCount = Number(ordinal_max) >>> 0; const statCount = 4; const byPc = {}; const rows = []; for (let i = 0; i < n; i++) { const pc = memory.getBigUint64(pcBase + i * 8, 1); const pcHex = toHex(pc); const pcRow = { pc: pcHex, ordinals: [], byOrdinal: {}, }; for (let ordinal = 0; ordinal < ordinalCount; ordinal++) { const ordinalRow = { ordinal, stats: {} }; let total = 0; for (let stat = 0; stat < statCount; stat++) { const statOffset = ((i * ordinalCount + ordinal) * statCount + stat) * 8; const countValue = Number(memory.getBigUint64( statsBase + statOffset, 1)); if (!countValue) { continue; } const lastAddr = memory.getBigUint64(addrBase + statOffset, 1); const lastOi = Number(memory.getBigUint64(oiBase + statOffset, 1)); ordinalRow.stats[statNames[stat]] = { count: countValue, lastGuestAddr: toHex(lastAddr), lastOi, }; total += countValue; } if (!total) { continue; } ordinalRow.total = total; pcRow.ordinals.push(ordinalRow); pcRow.byOrdinal[String(ordinal)] = ordinalRow; } rows.push(pcRow); byPc[pcHex] = pcRow; } const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); stats.qemuLdstPcOrdinalDetail = { enabled: 1, pcLow: toHex(pc_low), pcHigh: toHex(pc_high), count: n, maxCount: Number(max_count) >>> 0, ordinalMax: ordinalCount, rows, byPc, updatedAt: Date.now(), }; }
function wasm64_qemu_ldst_pc_ordinal_event_js_sync(index_ptr,pc_ptr,ordinal_ptr,stat_ptr,addr_ptr,oi_ptr,count_before_ptr,pc5510e0_ptr,pc5b1120_ptr,pc5b11dd_ptr,total_count,max_count) { const toHex = value => { const raw = typeof value === 'bigint' ? value : BigInt(Math.trunc(Number(value) || 0)); return "0x" + raw.toString(16); }; const statNames = ['ldHit', 'ldMiss', 'stHit', 'stMiss']; const memory = new DataView(HEAP8.buffer); const bases = { index: index_ptr ? bigintToI53Checked(index_ptr) : 0, pc: pc_ptr ? bigintToI53Checked(pc_ptr) : 0, ordinal: ordinal_ptr ? bigintToI53Checked(ordinal_ptr) : 0, stat: stat_ptr ? bigintToI53Checked(stat_ptr) : 0, addr: addr_ptr ? bigintToI53Checked(addr_ptr) : 0, oi: oi_ptr ? bigintToI53Checked(oi_ptr) : 0, countBefore: count_before_ptr ? bigintToI53Checked(count_before_ptr) : 0, pc5510e0: pc5510e0_ptr ? bigintToI53Checked(pc5510e0_ptr) : 0, pc5b1120: pc5b1120_ptr ? bigintToI53Checked(pc5b1120_ptr) : 0, pc5b11dd: pc5b11dd_ptr ? bigintToI53Checked(pc5b11dd_ptr) : 0, }; const read = (base, slot) => memory.getBigUint64(base + slot * 8, 1); const total = Math.max(0, Math.trunc(Number(total_count) || 0)); const maxCount = Number(max_count) >>> 0; const keep = maxCount ? Math.min(total, maxCount) : 0; const first = total - keep; const rows = []; const byOrdinal = {}; const byStat = {}; for (let seq = first; seq < total; seq++) { const slot = seq % maxCount; const ordinal = Number(read(bases.ordinal, slot)); const stat = Number(read(bases.stat, slot)); const exact = { pc5510e0: Number(read(bases.pc5510e0, slot)), pc5b1120: Number(read(bases.pc5b1120, slot)), pc5b11dd: Number(read(bases.pc5b11dd, slot)), }; const row = { seq, slot, eventIndex: Number(read(bases.index, slot)), pc: toHex(read(bases.pc, slot)), ordinal, stat, statName: statNames[stat] || String(stat), guestAddr: toHex(read(bases.addr, slot)), oi: Number(read(bases.oi, slot)), countBefore: Number(read(bases.countBefore, slot)), exact, exactKey: `${exact.pc5510e0}/${exact.pc5b1120}/${exact.pc5b11dd}`, }; rows.push(row); const ordinalKey = String(ordinal); const statKey = row.statName; (byOrdinal[ordinalKey] || (byOrdinal[ordinalKey] = [])).push(row); (byStat[statKey] || (byStat[statKey] = [])).push(row); } const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); stats.qemuLdstPcOrdinalEvents = { enabled: 1, totalCount: total, maxCount, retained: rows.length, rows, byOrdinal, byStat, updatedAt: Date.now(), }; }
function wasm64_qemu_ldst_pc_shape_js_record_raw(pc_low,pc_high,shape_pc,wasm_size,qemu_ld_count,qemu_st_count,qemu_ld_size_mask,qemu_st_size_mask,qemu_ldst_sig_ptr,qemu_ldst_sig_len,qemu_ldst_sig_truncated,import_name_vec_ptr,import_name_vec_size,op_ids_ptr,op_counts_ptr,op_name_vec_ptr,op_stats_len,op_stats_truncated,op_trace_ids_ptr,op_trace_name_vec_ptr,op_trace_len,op_trace_truncated,op_arg_trace_format_ptr,op_arg_trace_argc_ptr,op_arg_trace_args_ptr,op_arg_trace_len,op_arg_trace_arg_max,op_arg_trace_truncated) { const toHex = value => { const raw = typeof value === 'bigint' ? value : BigInt(Math.trunc(Number(value) || 0)); return "0x" + raw.toString(16); }; const memory = new DataView(HEAP8.buffer); const qemuLdstSig = []; const sigBase = qemu_ldst_sig_ptr ? bigintToI53Checked(qemu_ldst_sig_ptr) : 0; const sigLen = Math.min(Number(qemu_ldst_sig_len) >>> 0, 16); const qemuSizeNames = ['8', '16', '32', '64', '128']; for (let i = 0; i < sigLen; i++) { const raw = memory.getBigUint64(sigBase + i * 8, 1); const kind = Number(raw & 0xffn); const mop = Number((raw >> 8n) & 0xffn); const addrReg = Number((raw >> 16n) & 0xffn); const auxReg = Number((raw >> 24n) & 0xffn); const offset = Number((raw >> 32n) & 0xffffffffn); const size = mop & 7; qemuLdstSig.push({ kind: kind === 1 ? 'ld' : kind === 2 ? 'st' : `kind-${kind}`, mop, size, sizeBits: qemuSizeNames[size] || String(size), addrReg, auxReg, offset, }); } const helperNames = []; const helperNameBase = import_name_vec_ptr ? bigintToI53Checked(import_name_vec_ptr) : 0; const helperNameCount = Math.floor(Number(import_name_vec_size || 0) / 8); const helperNameLimit = Math.min(helperNameCount, 32); for (let i = 0; i < helperNameLimit; i++) { const namePtr = memory.getBigUint64(helperNameBase + i * 8, 1); helperNames.push(namePtr ? UTF8ToString(bigintToI53Checked(namePtr)) : null); } const opStats = []; const opIdsBase = op_ids_ptr ? bigintToI53Checked(op_ids_ptr) : 0; const opCountsBase = op_counts_ptr ? bigintToI53Checked(op_counts_ptr) : 0; const opNamesBase = op_name_vec_ptr ? bigintToI53Checked(op_name_vec_ptr) : 0; const opStatsLen = Math.min(Number(op_stats_len) >>> 0, 256); let opCountTotal = 0; for (let i = 0; i < opStatsLen; i++) { const op = memory.getUint8(opIdsBase + i); const count = memory.getUint32(opCountsBase + i * 4, 1); const namePtr = memory.getBigUint64(opNamesBase + i * 8, 1); opCountTotal += count; opStats.push({ op, name: namePtr ? UTF8ToString(bigintToI53Checked(namePtr)) : null, count, }); } const opTrace = []; const opTraceIdsBase = op_trace_ids_ptr ? bigintToI53Checked(op_trace_ids_ptr) : 0; const opTraceNamesBase = op_trace_name_vec_ptr ? bigintToI53Checked(op_trace_name_vec_ptr) : 0; const opTraceLen = Math.min(Number(op_trace_len) >>> 0, 512); for (let i = 0; i < opTraceLen; i++) { const op = memory.getUint8(opTraceIdsBase + i); const namePtr = memory.getBigUint64(opTraceNamesBase + i * 8, 1); opTrace.push({ index: i, op, name: namePtr ? UTF8ToString(bigintToI53Checked(namePtr)) : null, }); } const opArgFormatNames = [ 'unknown', 'l', 'p', 'r', 'v', 'ri', 'rl', 'rr', 'rrm', 'rrr', 'rrrr', 'rrrs', 'rrs', 'rrbb', 'rrrb', 'rrrbb', 'rrrc', 'rrrrrc', 'call', ]; const opArgCallModes = [ 'helper', 'inline-xmm', 'inline-gvec-no-fallback', 'inline-gvec-fallback', ]; const opArgFormatBase = op_arg_trace_format_ptr ? bigintToI53Checked(op_arg_trace_format_ptr) : 0; const opArgArgcBase = op_arg_trace_argc_ptr ? bigintToI53Checked(op_arg_trace_argc_ptr) : 0; const opArgArgsBase = op_arg_trace_args_ptr ? bigintToI53Checked(op_arg_trace_args_ptr) : 0; const opArgMax = Math.min( Math.max(Number(op_arg_trace_arg_max) >>> 0, 0), 16); const opArgTraceLen = opArgFormatBase && opArgArgcBase && opArgArgsBase && opArgMax ? Math.min(Number(op_arg_trace_len) >>> 0, opTrace.length, 512) : 0; for (let i = 0; i < opArgTraceLen; i++) { const format = memory.getUint8(opArgFormatBase + i); const argc = Math.min(memory.getUint8(opArgArgcBase + i), opArgMax); const rawArgs = []; const args = []; const argsHex = []; const formatName = opArgFormatNames[format] || `format-${format}`; for (let j = 0; j < argc; j++) { const raw = memory.getBigUint64( opArgArgsBase + (i * opArgMax + j) * 8, 1); rawArgs.push(raw); const signed = BigInt.asIntN(64, raw); args.push( signed >= -2147483648n && signed <= 2147483647n ? Number(signed) : toHex(raw)); argsHex.push(toHex(raw)); } opTrace[i].format = formatName; opTrace[i].argc = argc; opTrace[i].args = args; opTrace[i].argsHex = argsHex; if (formatName === 'call') { const rawFuncIdx = rawArgs[0] || 0n; const rawNamePtr = rawArgs[1] || 0n; const rawMode = rawArgs[2] || 0n; const funcIdxSigned = BigInt.asIntN(64, rawFuncIdx); const mode = Number(rawMode); opTrace[i].callFuncIdx = funcIdxSigned >= 0n && funcIdxSigned <= 2147483647n ? Number(funcIdxSigned) : null; opTrace[i].callHelperName = rawNamePtr ? UTF8ToString(bigintToI53Checked(rawNamePtr)) : null; opTrace[i].callMode = opArgCallModes[mode] || `mode-${mode}`; } } const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.qemuLdstPcShapes || (stats.qemuLdstPcShapes = { enabled: 1, byPc: {}, recent: [], totalCodegen: 0, }); const pcKey = toHex(shape_pc); const now = Date.now(); const entry = root.byPc[pcKey] || (root.byPc[pcKey] = { codegenCount: 0, firstAt: now, }); entry.codegenCount++; entry.wasmSize = Number(wasm_size) >>> 0; entry.qemuLdCount = Number(qemu_ld_count) >>> 0; entry.qemuStCount = Number(qemu_st_count) >>> 0; entry.qemuLdSizeMask = Number(qemu_ld_size_mask) >>> 0; entry.qemuStSizeMask = Number(qemu_st_size_mask) >>> 0; entry.qemuLdstSig = qemuLdstSig; entry.qemuLdstSigTruncated = !!Number(qemu_ldst_sig_truncated); entry.helperCount = helperNameCount; entry.helperNames = helperNames; entry.helperNamesTruncated = helperNameCount > helperNameLimit; entry.opUniqueCount = opStats.length; entry.opCountTotal = opCountTotal; entry.opStats = opStats; entry.opStatsTruncated = !!Number(op_stats_truncated); entry.opTraceLen = opTrace.length; entry.opTrace = opTrace; entry.opTraceTruncated = !!Number(op_trace_truncated); entry.opArgTraceLen = opArgTraceLen; entry.opArgTraceArgMax = opArgMax; entry.opArgTraceTruncated = !!Number(op_arg_trace_truncated); entry.updatedAt = now; root.enabled = 1; root.pcLow = toHex(pc_low); root.pcHigh = toHex(pc_high); root.totalCodegen++; root.uniquePcCount = Object.keys(root.byPc).length; root.last = { pc: pcKey, wasmSize: entry.wasmSize, qemuLdCount: entry.qemuLdCount, qemuStCount: entry.qemuStCount, helperCount: entry.helperCount, opUniqueCount: entry.opUniqueCount, opCountTotal: entry.opCountTotal, opTraceLen: entry.opTraceLen, opArgTraceLen: entry.opArgTraceLen, codegenCount: entry.codegenCount, at: now, }; root.recent.push(root.last); while (root.recent.length > 32) { root.recent.shift(); } root.updatedAt = now; }
function wasm64_get_host_event_seq() { const events = globalThis.__qemuWasm64HostEvents || {}; return (Number(events.seq) || 0) >>> 0; }
function wasm64_host_event_js_stats(seq) { const stats = globalThis.__qemuWasm64HostEventTcgStats || (globalThis.__qemuWasm64HostEventTcgStats = { exits: 0, }); stats.exits++; stats.lastSeq = Number(seq) >>> 0; stats.updatedAt = Date.now(); }
function wasm64_tcg_exit_reason_js_stats(reason) { const names = [ 'budget', 'host-event', 'timer', 'interrupt', 'helper', 'goto', 'exception', 'invalidation', ]; const name = names[Number(reason) | 0] || 'unknown'; const stats = globalThis.__qemuWasm64TcgExitReasonStats || (globalThis.__qemuWasm64TcgExitReasonStats = { total: 0, byReason: {}, recent: [], }); stats.total++; stats.byReason[name] = (stats.byReason[name] || 0) + 1; stats.last = { reason: name, at: Date.now() }; stats.recent.push(stats.last); if (stats.recent.length > 128) { stats.recent.shift(); } stats.updatedAt = Date.now(); }
function wasm64_get_post_input_runtime_tb_budget(fallback_budget) { const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); if (!until || Date.now() > until) { return Number(fallback_budget) >>> 0; } const env = globalThis.__qemuWasm64Env || {}; const hpetDeltaBudget = Number( env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_RUNTIME_TB_BUDGET || 0); if (Number.isFinite(hpetDeltaBudget) && hpetDeltaBudget > 0) { const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const thresholdRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_RUNTIME_TB_THRESHOLD || 20); const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0 ? thresholdRaw : 20; if (hpetDelta >= threshold) { const cappedBudget = Math.min(hpetDeltaBudget, 0x7fffffff) >>> 0; const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputHpetDeltaRuntimeTbBudgetActive = 1; stats.postInputHpetDeltaRuntimeTbBudgetLast = cappedBudget; stats.postInputHpetDeltaRuntimeTbBudgetThreshold = threshold; stats.postInputHpetDeltaRuntimeTbBudgetDelta = hpetDelta; stats.postInputHpetDeltaRuntimeTbBudgetUses = (stats.postInputHpetDeltaRuntimeTbBudgetUses || 0) + 1; stats.postInputHpetDeltaRuntimeTbBudgetAt = Date.now(); return cappedBudget; } } const budget = Number(globalThis.__qemuWasm64TcgPostInputRuntimeTbBudget || env.QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET || 0); if (!Number.isFinite(budget) || budget <= 0) { return Number(fallback_budget) >>> 0; } return Math.min(budget, 0x7fffffff) >>> 0; }
function wasm64_get_post_input_same_tb_loop_budget(fallback_budget) { const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); if (!until || Date.now() > until) { return Number(fallback_budget) >>> 0; } const env = globalThis.__qemuWasm64Env || {}; const hpetDeltaBudget = Number( env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_SAME_TB_LOOP_BUDGET || 0); if (Number.isFinite(hpetDeltaBudget) && hpetDeltaBudget > 0) { const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const thresholdRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_SAME_TB_LOOP_THRESHOLD || 19); const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0 ? thresholdRaw : 19; if (hpetDelta >= threshold) { const cappedBudget = Math.min(hpetDeltaBudget, 1000000) >>> 0; const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); stats.postInputHpetDeltaSameTbLoopBudgetActive = 1; stats.postInputHpetDeltaSameTbLoopBudgetLast = cappedBudget; stats.postInputHpetDeltaSameTbLoopBudgetThreshold = threshold; stats.postInputHpetDeltaSameTbLoopBudgetDelta = hpetDelta; stats.postInputHpetDeltaSameTbLoopBudgetUses = (stats.postInputHpetDeltaSameTbLoopBudgetUses || 0) + 1; stats.postInputHpetDeltaSameTbLoopBudgetAt = Date.now(); return cappedBudget; } } const budget = Number( env.QEMU_WASM64_TCG_POST_INPUT_SAME_TB_LOOP_BUDGET || 0); if (!Number.isFinite(budget) || budget <= 0) { return Number(fallback_budget) >>> 0; } return Math.min(budget, 1000000) >>> 0; }
function wasm64_get_post_input_pc_same_tb_loop_budget(fallback_budget,guest_pc) { const env = globalThis.__qemuWasm64Env || {}; const spec = env.QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_LOOP_BUDGET_RANGES || ""; const phaseEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_BUDGET || "")); const bootstrapEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP || "")); const twoStagePcGuardEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD || "")); if (!spec && !phaseEnabled && !bootstrapEnabled && !twoStagePcGuardEnabled) { return Number(fallback_budget) >>> 0; } const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); const now = Date.now(); if (!until || now > until) { return Number(fallback_budget) >>> 0; } const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const thresholdRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_LOOP_BUDGET_HPET_DELTA_THRESHOLD || 18); const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0 ? thresholdRaw : 18; const bootstrapThresholdRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_HPET_DELTA_THRESHOLD || threshold); const bootstrapThreshold = Number.isFinite(bootstrapThresholdRaw) && bootstrapThresholdRaw > 0 ? bootstrapThresholdRaw : threshold; const hpetBelowBudgetThreshold = hpetDelta < threshold; const hpetBelowBootstrapThreshold = hpetDelta < bootstrapThreshold; if (hpetBelowBudgetThreshold && (!bootstrapEnabled || hpetBelowBootstrapThreshold)) { return Number(fallback_budget) >>> 0; } const toU64 = value => { if (typeof value === 'bigint') { return BigInt.asUintN(64, value); } const n = Number(value); if (!Number.isFinite(n)) { return 0n; } return BigInt.asUintN(64, BigInt(Math.trunc(n))); }; const parseU64 = text => { const s = String(text || "").trim(); if (!s) { return null; } try { return BigInt.asUintN(64, BigInt(s)); } catch { return null; } }; if (bootstrapEnabled) { const pc = toU64(guest_pc); const target = parseU64( env.QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_PC || "0x7df4495b1120"); if (target !== null && pc === target) { const numberEnv = (name, fallback) => { const raw = Number(env[name]); return Number.isFinite(raw) ? raw : fallback; }; const budget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_BUDGET", 0)))); const minPc5510e0 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_MIN_PC5510E0", 0)); const maxPc5510e0 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_MAX_PC5510E0", 12000)); const minPc5b1120 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_MIN_PC5B1120", 30000)); const maxPc5b1120 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_MAX_PC5B1120", 160000)); const minPc5b11dd = Math.max(0, numberEnv( "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_MIN_PC5B11DD", 800)); const maxPc5b11dd = Math.max(0, numberEnv( "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_MAX_PC5B11DD", 1136)); const wasmTb = globalThis.__qemuWasm64WasmTbStats || {}; const exact = wasmTb.postdiffExactProbe || {}; const pc5510e0 = Number(exact.pc5510e0Enter || 0); const pc5b1120 = Number(exact.pc5b1120Enter || 0); const pc5b11dd = Number(exact.pc5b11ddEnter || 0); const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const root = stats.postInputPcSameTbBootstrapBudget || (stats.postInputPcSameTbBootstrapBudget = { checks: 0, hits: 0, misses: 0, byReason: {}, byBudget: {}, }); const note = reason => { root.misses++; root.lastReason = reason; root.byReason[reason] = (root.byReason[reason] || 0) + 1; }; root.checks++; root.lastGuestPc = "0x" + pc.toString(16); root.lastHpetDelta = hpetDelta; root.lastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lastConfig = { budget, minPc5510e0, maxPc5510e0, minPc5b1120, maxPc5b1120, minPc5b11dd, maxPc5b11dd, }; if (pc5510e0 < minPc5510e0) { note("pc5510e0-min"); } else if (maxPc5510e0 && pc5510e0 > maxPc5510e0) { note("pc5510e0-max"); } else if (pc5b1120 < minPc5b1120) { note("pc5b1120-min"); } else if (maxPc5b1120 && pc5b1120 > maxPc5b1120) { note("pc5b1120-max"); } else if (pc5b11dd < minPc5b11dd) { note("pc5b11dd-min"); } else if (maxPc5b11dd && pc5b11dd > maxPc5b11dd) { note("pc5b11dd-max"); } else { const budgetKey = String(budget >>> 0); root.hits++; root.active = 1; root.lastReason = "bootstrap"; root.lastBudget = budget >>> 0; root.lastAt = now; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; const pcGuardLatchEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH || "")); if (pcGuardLatchEnabled && /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD || ""))) { const latchMinPc5b1120 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH_MIN_PC5B1120", 60000)); const latchMinPc5b11dd = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH_MIN_PC5B11DD", maxPc5b11dd)); const latchMaxPc5b11dd = Math.max(latchMinPc5b11dd, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH_MAX_PC5B11DD", 1399)); if (pc5b1120 >= latchMinPc5b1120 && pc5b11dd >= latchMinPc5b11dd && pc5b11dd <= latchMaxPc5b11dd) { const phaseStats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const phaseRoot = phaseStats.pc56867d0PhaseSameTbBudget || (phaseStats.pc56867d0PhaseSameTbBudget = { checks: 0, hits: 0, misses: 0, byReason: {}, byBudget: {}, }); const guardRoot = phaseRoot.twoStageHandoffPcGuard || (phaseRoot.twoStageHandoffPcGuard = { checks: 0, hits: 0, misses: 0, byReason: {}, byBudget: {}, byPc: {}, }); const targetBasinLatchLockoutEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_LATCH_LOCKOUT || "")); const targetBasinLatchLockoutActive = targetBasinLatchLockoutEnabled && Number(guardRoot.targetBasinDrainLatchLockoutUntil || 0) > now; if (targetBasinLatchLockoutActive) { guardRoot.targetBasinDrainLatchLockoutBootstrapBlocks = (guardRoot.targetBasinDrainLatchLockoutBootstrapBlocks || 0) + 1; guardRoot.targetBasinDrainLatchLockoutLastBlockedAt = now; guardRoot.targetBasinDrainLatchLockoutLastBlockedExact = { pc5510e0, pc5b1120, pc5b11dd }; guardRoot.targetBasinDrainLatchLockoutLastBlockedReason = "bootstrap-latch"; } else { if (!phaseRoot.twoStageHandoffActive) { phaseRoot.twoStageHandoffActive = 1; phaseRoot.twoStageHandoffStage = "pcguard-bootstrap"; phaseRoot.twoStageHandoffAt = now; phaseRoot.twoStageHandoffExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffReturns = Number(phaseRoot.returns || 0); phaseRoot.twoStageHandoffPcGuardLatchHits = (phaseRoot.twoStageHandoffPcGuardLatchHits || 0) + 1; } guardRoot.latchHits = (guardRoot.latchHits || 0) + 1; guardRoot.lastLatchAt = now; guardRoot.lastLatchExact = { pc5510e0, pc5b1120, pc5b11dd }; guardRoot.lastReason = "pc5b1120-bootstrap-latch"; guardRoot.byReason["pc5b1120-bootstrap-latch"] = (guardRoot.byReason["pc5b1120-bootstrap-latch"] || 0) + 1; guardRoot.byPc["0x" + pc.toString(16)] = (guardRoot.byPc["0x" + pc.toString(16)] || 0) + 1; } } } return budget >>> 0; } } } if (hpetBelowBudgetThreshold) { return Number(fallback_budget) >>> 0; } if (twoStagePcGuardEnabled) { const pc = toU64(guest_pc); const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const pcGuardLatchEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH || "")); const phaseRoot = stats.pc56867d0PhaseSameTbBudget || (pcGuardLatchEnabled ? (stats.pc56867d0PhaseSameTbBudget = { checks: 0, hits: 0, misses: 0, byReason: {}, byBudget: {}, }) : null); if (phaseRoot && (phaseRoot.twoStageHandoffActive || pcGuardLatchEnabled)) { const numberEnv = (name, fallback, minValue, maxValue) => { const raw = Number(env[name]); const value = Number.isFinite(raw) ? raw : fallback; return Math.min(Math.max(value, minValue), maxValue); }; const guardPc5b1120 = parseU64( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PC5B1120 || "0x7df4495b1120"); const guardPc5b11dd = parseU64( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PC5B11DD || "0x7df4495b11dd"); const guardMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_MIN_PC5B11DD", 1136, 0, 0x7fffffff); const guardMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_MAX_PC5B1120", 90000, 0, 0x7fffffff); const guardMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_MAX_PC5B11DD", 1399, guardMinPc5b11dd, 0x7fffffff); const guardStopMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STOP_MIN_PC5B11DD", guardMaxPc5b11dd, guardMinPc5b11dd, 0x7fffffff); const guardLatchMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH_MIN_PC5B1120", 60000, 0, 0x7fffffff); const guardLatchMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH_MIN_PC5B11DD", guardMinPc5b11dd, 0, 0x7fffffff); const guardLatchMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH_MAX_PC5B11DD", guardStopMinPc5b11dd, guardLatchMinPc5b11dd, 0x7fffffff); const guardBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_BUDGET", 0, 0, 1000000)))); const guardReleaseWindowEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW || env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW || "")); const guardReleaseMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_MIN_PC5B1120", numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MIN_PC5B1120", 280000, 0, 0x7fffffff), 0, 0x7fffffff); const guardReleaseMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_MAX_PC5B1120", numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MAX_PC5B1120", 350000, guardReleaseMinPc5b1120, 0x7fffffff), guardReleaseMinPc5b1120, 0x7fffffff); const guardReleaseMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_MIN_PC5B11DD", numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MIN_PC5B11DD", guardStopMinPc5b11dd, guardMinPc5b11dd, 0x7fffffff), guardMinPc5b11dd, 0x7fffffff); const guardReleaseMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_MAX_PC5B11DD", numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MAX_PC5B11DD", guardMaxPc5b11dd, guardReleaseMinPc5b11dd, 0x7fffffff), guardReleaseMinPc5b11dd, 0x7fffffff); const guardReleaseMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_MIN_PC5510E0", 0, 0, 0x7fffffff); const guardReleaseMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_MAX_PC5510E0", 0, 0, 0x7fffffff); const guardReleaseWindowStateful = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_STATEFUL || "")); const guardReleaseStatefulMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_STATEFUL_MAX_PC5B1120", 650000, guardReleaseMinPc5b1120, 0x7fffffff); const guardReleaseStatefulMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_STATEFUL_MIN_PC5B11DD", guardMinPc5b11dd, guardMinPc5b11dd, 0x7fffffff); const guardReleaseStatefulMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_STATEFUL_MAX_PC5B11DD", guardReleaseMaxPc5b11dd, guardReleaseStatefulMinPc5b11dd, 0x7fffffff); const guardProgressCarryEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PROGRESS_CARRY || "")); const guardProgressCarryBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PROGRESS_CARRY_BUDGET", guardBudget || 1, 0, 1000000)))); const guardProgressCarryProgressSensitive = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PROGRESS_CARRY_PROGRESS_SENSITIVE || "")); const guardProgressCarryBurstLimit = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PROGRESS_CARRY_BURST_LIMIT", 32, 0, 1000000); const guardProgressCarryPcOnly = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PROGRESS_CARRY_PC_ONLY || "")); const guardPostStatefulReleasePulseEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE || "")); const guardPostStatefulReleasePulseBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_BUDGET", guardProgressCarryBudget || guardBudget || 1, 0, 1000000)))); const guardPostStatefulReleasePulseChecks = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_CHECKS", 64, 0, 1000000)))); const guardPostStatefulReleasePulseMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_MIN_PC5510E0", guardReleaseMinPc5510e0, 0, 0x7fffffff); const guardPostStatefulReleasePulseMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_MAX_PC5510E0", guardReleaseMaxPc5510e0 || 42000, guardPostStatefulReleasePulseMinPc5510e0, 0x7fffffff); const guardPostStatefulReleasePulseMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_MIN_PC5B1120", guardReleaseMinPc5b1120, 0, 0x7fffffff); const guardPostStatefulReleasePulseMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_MAX_PC5B1120", guardReleaseStatefulMaxPc5b1120, guardPostStatefulReleasePulseMinPc5b1120, 0x7fffffff); const guardPostStatefulReleasePulseMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_MIN_PC5B11DD", guardReleaseStatefulMinPc5b11dd, guardMinPc5b11dd, 0x7fffffff); const guardPostStatefulReleasePulseMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_MAX_PC5B11DD", guardReleaseStatefulMaxPc5b11dd, guardPostStatefulReleasePulseMinPc5b11dd, 0x7fffffff); const guardPostStatefulReleaseDrainEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN || "")); const guardPostStatefulReleaseDrainChecks = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_CHECKS", 512, 0, 1000000)))); const guardPostStatefulReleaseDrainSticky = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_STICKY || "")); const guardPostStatefulReleaseDrainMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_MIN_PC5510E0", guardReleaseMinPc5510e0, 0, 0x7fffffff); const guardPostStatefulReleaseDrainMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_MAX_PC5510E0", guardReleaseMaxPc5510e0 || 42000, guardPostStatefulReleaseDrainMinPc5510e0, 0x7fffffff); const guardPostStatefulReleaseDrainMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_MIN_PC5B1120", guardReleaseMinPc5b1120, 0, 0x7fffffff); const guardPostStatefulReleaseDrainMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_MAX_PC5B1120", 900000, guardPostStatefulReleaseDrainMinPc5b1120, 0x7fffffff); const guardPostStatefulReleaseDrainMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_MIN_PC5B11DD", guardReleaseStatefulMinPc5b11dd, guardMinPc5b11dd, 0x7fffffff); const guardPostStatefulReleaseDrainMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_MAX_PC5B11DD", 2000, guardPostStatefulReleaseDrainMinPc5b11dd, 0x7fffffff); const guardTargetBasinDrainEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN || "")); const guardTargetBasinDrainChecks = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_CHECKS", 1024, 0, 1000000)))); const guardTargetBasinDrainSticky = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_STICKY || "")); const guardTargetBasinDrainReleaseActive = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_RELEASE_ACTIVE || "")); const guardTargetBasinDrainRearmInWindow = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_REARM_IN_WINDOW || "")); const guardTargetBasinDrainLatchLockout = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_LATCH_LOCKOUT || "")); const guardTargetBasinDrainLatchLockoutMs = Math.min(600000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_LATCH_LOCKOUT_MS", 60000, 0, 600000)))); const guardTargetBasinDrainMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_MIN_PC5510E0", 20000, 0, 0x7fffffff); const guardTargetBasinDrainMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_MAX_PC5510E0", 42000, guardTargetBasinDrainMinPc5510e0, 0x7fffffff); const guardTargetBasinDrainMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_MIN_PC5B1120", 480000, 0, 0x7fffffff); const guardTargetBasinDrainMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_MAX_PC5B1120", 900000, guardTargetBasinDrainMinPc5b1120, 0x7fffffff); const guardTargetBasinDrainMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_MIN_PC5B11DD", 1136, 0, 0x7fffffff); const guardTargetBasinDrainMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_MAX_PC5B11DD", 1136, guardTargetBasinDrainMinPc5b11dd, 0x7fffffff); const guardPc5b11ddPriorityCarryEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY || "")); const guardPc5b11ddPriorityBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_BUDGET", guardProgressCarryBudget || guardBudget || 2, 0, 1000000)))); const guardPc5b11ddPriorityMaxHits = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MAX_HITS", 4096, 0, 1000000)))); const guardPc5b11ddPriorityMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MIN_PC5510E0", 0, 0, 0x7fffffff); const guardPc5b11ddPriorityMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MAX_PC5510E0", 42000, guardPc5b11ddPriorityMinPc5510e0, 0x7fffffff); const guardPc5b11ddPriorityMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MIN_PC5B1120", 240000, 0, 0x7fffffff); const guardPc5b11ddPriorityMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MAX_PC5B1120", 650000, guardPc5b11ddPriorityMinPc5b1120, 0x7fffffff); const guardPc5b11ddPriorityMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MIN_PC5B11DD", 1136, 0, 0x7fffffff); const guardPc5b11ddPriorityMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MAX_PC5B11DD", 1136, guardPc5b11ddPriorityMinPc5b11dd, 0x7fffffff); const guardPc5b11ddPriorityRequireActive = !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_REQUIRE_ACTIVE || "1")); const guardPc5b11ddTransitionAssistEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST || "")); const guardPc5b11ddTransitionAssistBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_BUDGET", guardPc5b11ddPriorityBudget || guardProgressCarryBudget || guardBudget || 4, 0, 1000000)))); const guardPc5b11ddTransitionAssistMaxHits = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MAX_HITS", 4096, 0, 1000000)))); const guardPc5b11ddTransitionAssistMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MIN_PC5510E0", 0, 0, 0x7fffffff); const guardPc5b11ddTransitionAssistMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MAX_PC5510E0", 60000, guardPc5b11ddTransitionAssistMinPc5510e0, 0x7fffffff); const guardPc5b11ddTransitionAssistMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MIN_PC5B1120", 60000, 0, 0x7fffffff); const guardPc5b11ddTransitionAssistMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MAX_PC5B1120", 900000, guardPc5b11ddTransitionAssistMinPc5b1120, 0x7fffffff); const guardPc5b11ddTransitionAssistMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MIN_PC5B11DD", 800, 0, 0x7fffffff); const guardPc5b11ddTransitionAssistMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MAX_PC5B11DD", 1398, guardPc5b11ddTransitionAssistMinPc5b11dd, 0x7fffffff); const guardPc5b11ddTransitionAssistRequireActive = !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_REQUIRE_ACTIVE || "1")); const guardPc5b11ddTransitionAssistPcOnly = !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_PC_ONLY || "1")); const guardPc5b11ddTransitionAssistSuppressStage1CapDrive = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_SUPPRESS_STAGE1_CAP_DRIVE || "")); const guardPc5b11ddTransitionAssistAllowStage1ReleaseContinue = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_ALLOW_STAGE1_RELEASE_CONTINUE || "")); const guardPc5b11ddTransitionAssistStage1ReleaseTargetDrainOnly = !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_STAGE1_RELEASE_TARGET_DRAIN_ONLY || "1")); const guardLowBasin873EntryAssistEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST || "")); const guardLowBasin873EntryAssistBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_BUDGET", guardPc5b11ddTransitionAssistBudget || guardProgressCarryBudget || guardBudget || 16, 0, 1000000)))); const guardLowBasin873EntryAssistMaxHits = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MAX_HITS", 65536, 0, 1000000)))); const guardLowBasin873EntryAssistPcOnly = !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_PC_ONLY || "1")); const guardLowBasin873EntryAssistPc = parseU64( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_PC || "0xfffff80030dd19c0"); const guardLowBasin873EntryAssistMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MIN_PC5510E0", 0, 0, 0x7fffffff); const guardLowBasin873EntryAssistMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MAX_PC5510E0", 2000, guardLowBasin873EntryAssistMinPc5510e0, 0x7fffffff); const guardLowBasin873EntryAssistMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MIN_PC5B1120", 36000, 0, 0x7fffffff); const guardLowBasin873EntryAssistMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MAX_PC5B1120", 45000, guardLowBasin873EntryAssistMinPc5b1120, 0x7fffffff); const guardLowBasin873EntryAssistMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MIN_PC5B11DD", 872, 0, 0x7fffffff); const guardLowBasin873EntryAssistMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MAX_PC5B11DD", 873, guardLowBasin873EntryAssistMinPc5b11dd, 0x7fffffff); const guardPost1136Pc5b11ddExactAssistEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST || "")); const guardPost1136Pc5b11ddExactAssistBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_BUDGET", guardPc5b11ddTransitionAssistBudget || guardPc5b11ddPriorityBudget || guardProgressCarryBudget || guardBudget || 4, 0, 1000000)))); const guardPost1136Pc5b11ddExactAssistMaxHits = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MAX_HITS", 4096, 0, 1000000)))); const guardPost1136Pc5b11ddExactAssistMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MIN_PC5510E0", 0, 0, 0x7fffffff); const guardPost1136Pc5b11ddExactAssistMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MAX_PC5510E0", 60000, guardPost1136Pc5b11ddExactAssistMinPc5510e0, 0x7fffffff); const guardPost1136Pc5b11ddExactAssistMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MIN_PC5B1120", 60000, 0, 0x7fffffff); const guardPost1136Pc5b11ddExactAssistMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MAX_PC5B1120", 500000, guardPost1136Pc5b11ddExactAssistMinPc5b1120, 0x7fffffff); const guardPost1136Pc5b11ddExactAssistMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MIN_PC5B11DD", 1136, 0, 0x7fffffff); const guardPost1136Pc5b11ddExactAssistMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MAX_PC5B11DD", 1398, guardPost1136Pc5b11ddExactAssistMinPc5b11dd, 0x7fffffff); const guardPost1136Pc5b11ddExactAssistRequireActive = !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_REQUIRE_ACTIVE || "1")); const guardPost1136Pc5b1120RouteAssistEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST || "")); const guardPost1136Pc5b1120RouteAssistBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_BUDGET", guardPost1136Pc5b11ddExactAssistBudget || guardPc5b11ddTransitionAssistBudget || guardBudget || 8, 0, 1000000)))); const guardPost1136Pc5b1120RouteAssistMaxHits = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MAX_HITS", 16384, 0, 1000000)))); const guardPost1136Pc5b1120RouteAssistMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MIN_PC5510E0", 0, 0, 0x7fffffff); const guardPost1136Pc5b1120RouteAssistMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MAX_PC5510E0", 60000, guardPost1136Pc5b1120RouteAssistMinPc5510e0, 0x7fffffff); const guardPost1136Pc5b1120RouteAssistMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MIN_PC5B1120", 60000, 0, 0x7fffffff); const guardPost1136Pc5b1120RouteAssistMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MAX_PC5B1120", 500000, guardPost1136Pc5b1120RouteAssistMinPc5b1120, 0x7fffffff); const guardPost1136Pc5b1120RouteAssistMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MIN_PC5B11DD", 1136, 0, 0x7fffffff); const guardPost1136Pc5b1120RouteAssistMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MAX_PC5B11DD", 1398, guardPost1136Pc5b1120RouteAssistMinPc5b11dd, 0x7fffffff); const guardPost1136Pc5b1120RouteAssistRequireActive = !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_REQUIRE_ACTIVE || "1")); const guardPost1136Pc5b1120RouteAssistPcOnly = !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_PC_ONLY || "1")); const handoffStage1MaxSkips = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_MAX_SKIPS", 512, 0, 0x7fffffff); const guardStage1CapDriveEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE || "")); const guardStage1CapDriveBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_BUDGET", guardBudget || 16, 0, 1000000)))); const guardStage1CapDriveMinSkips = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_MIN_SKIPS", handoffStage1MaxSkips, 0, 0x7fffffff); const guardStage1CapDriveMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_MIN_PC5B1120", guardLatchMinPc5b1120, 0, 0x7fffffff); const guardStage1CapDriveTargetPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_TARGET_PC5B1120", 650000, guardStage1CapDriveMinPc5b1120, 0x7fffffff); const guardStage1CapDriveMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_MIN_PC5B11DD", guardMinPc5b11dd, 0, 0x7fffffff); const guardStage1CapDriveMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_MAX_PC5B11DD", guardStopMinPc5b11dd - 1, guardStage1CapDriveMinPc5b11dd, 0x7fffffff); const guardStage1CapDrivePcOnly = !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_PC_ONLY || "1")); const guardStage1CapDriveAllowStage1ReleaseContinue = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_ALLOW_STAGE1_RELEASE_CONTINUE || "")); const guardStage1CapDriveStage1ReleaseTargetDrainOnly = !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_STAGE1_RELEASE_TARGET_DRAIN_ONLY || "1")); const guardPostTransitionCapDriveEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE || "")); const guardPostTransitionCapDriveBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_BUDGET", guardStage1CapDriveBudget || guardBudget || 16, 0, 1000000)))); const guardPostTransitionCapDrivePcOnly = !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_PC_ONLY || "1")); const guardPostTransitionCapDriveMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_MIN_PC5510E0", 0, 0, 0x7fffffff); const guardPostTransitionCapDriveMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_MAX_PC5510E0", 60000, guardPostTransitionCapDriveMinPc5510e0, 0x7fffffff); const guardPostTransitionCapDriveMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_MIN_PC5B1120", 240000, 0, 0x7fffffff); const guardPostTransitionCapDriveTargetPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_TARGET_PC5B1120", guardStage1CapDriveTargetPc5b1120, guardPostTransitionCapDriveMinPc5b1120, 0x7fffffff); const guardPostTransitionCapDriveMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_MIN_PC5B11DD", 1399, 0, 0x7fffffff); const guardPostTransitionCapDriveMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_MAX_PC5B11DD", 2000, guardPostTransitionCapDriveMinPc5b11dd, 0x7fffffff); const guardPost873EdgeTraceEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE || "")); const guardPost873EdgeTraceRecentMax = Math.min(256, Math.max(1, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_RECENT_MAX", 96, 1, 256)))); const guardPost873EdgeTraceMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_MIN_PC5510E0", 0, 0, 0x7fffffff); const guardPost873EdgeTraceMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_MAX_PC5510E0", 2000, guardPost873EdgeTraceMinPc5510e0, 0x7fffffff); const guardPost873EdgeTraceMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_MIN_PC5B1120", 36000, 0, 0x7fffffff); const guardPost873EdgeTraceMaxPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_MAX_PC5B1120", 0, 0, 0x7fffffff); const guardPost873EdgeTraceMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_MIN_PC5B11DD", 873, 0, 0x7fffffff); const guardPost873EdgeTraceMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_MAX_PC5B11DD", 0, 0, 0x7fffffff); const guardPost873Pc5b1120ContinueEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE || "")); const guardPost873Pc5b1120ContinueBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_BUDGET", guardBudget || 32, 0, 1000000)))); const guardPost873Pc5b1120ContinueMaxHits = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_MAX_HITS", 65536, 0, 1000000)))); const guardPost873Pc5b1120ContinueMinPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_MIN_PC5510E0", 0, 0, 0x7fffffff); const guardPost873Pc5b1120ContinueMaxPc5510e0 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_MAX_PC5510E0", 2000, guardPost873Pc5b1120ContinueMinPc5510e0, 0x7fffffff); const guardPost873Pc5b1120ContinueMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_MIN_PC5B1120", 36000, 0, 0x7fffffff); const guardPost873Pc5b1120ContinueTargetPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_TARGET_PC5B1120", 160000, guardPost873Pc5b1120ContinueMinPc5b1120, 0x7fffffff); const guardPost873Pc5b1120ContinueMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_MIN_PC5B11DD", 860, 0, 0x7fffffff); const guardPost873Pc5b1120ContinueMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_MAX_PC5B11DD", 873, guardPost873Pc5b1120ContinueMinPc5b11dd, 0x7fffffff); const guardPreLatchProgressMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PRELATCH_PROGRESS_MIN_PC5B1120", 30000, 0, 0x7fffffff); const guardPreLatchProgressTargetPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PRELATCH_PROGRESS_TARGET_PC5B1120", guardLatchMinPc5b1120, guardPreLatchProgressMinPc5b1120, 0x7fffffff); const guardPreLatchProgressMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PRELATCH_PROGRESS_MIN_PC5B11DD", 800, 0, 0x7fffffff); const guardPreLatchProgressMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PRELATCH_PROGRESS_MAX_PC5B11DD", guardLatchMaxPc5b11dd, guardPreLatchProgressMinPc5b11dd, 0x7fffffff); const guardActiveProgressMinPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_ACTIVE_PROGRESS_MIN_PC5B1120", 240000, 0, 0x7fffffff); const guardActiveProgressTargetPc5b1120 = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_ACTIVE_PROGRESS_TARGET_PC5B1120", guardReleaseMinPc5b1120, guardActiveProgressMinPc5b1120, 0x7fffffff); const guardActiveProgressMinPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_ACTIVE_PROGRESS_MIN_PC5B11DD", guardMinPc5b11dd, guardMinPc5b11dd, 0x7fffffff); const guardActiveProgressMaxPc5b11dd = numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_ACTIVE_PROGRESS_MAX_PC5B11DD", guardReleaseMaxPc5b11dd, guardActiveProgressMinPc5b11dd, 0x7fffffff); const wasmTb = globalThis.__qemuWasm64WasmTbStats || {}; const exact = wasmTb.postdiffExactProbe || {}; const pc5510e0 = Number(exact.pc5510e0Enter || 0); const pc5b1120 = Number(exact.pc5b1120Enter || 0); const pc5b11dd = Number(exact.pc5b11ddEnter || 0); const root = phaseRoot.twoStageHandoffPcGuard || (phaseRoot.twoStageHandoffPcGuard = { checks: 0, hits: 0, misses: 0, byReason: {}, byBudget: {}, byPc: {}, }); const pcKey = "0x" + pc.toString(16); const note = reason => { root.misses++; root.lastReason = reason; root.byReason[reason] = (root.byReason[reason] || 0) + 1; }; root.checks++; root.lastGuestPc = pcKey; root.lastHpetDelta = hpetDelta; root.lastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lastConfig = { guardMinPc5b11dd, guardMaxPc5b1120, guardMaxPc5b11dd, guardStopMinPc5b11dd, guardLatchMinPc5b1120, guardLatchMinPc5b11dd, guardLatchMaxPc5b11dd, guardBudget, guardReleaseWindowEnabled, guardReleaseMinPc5b1120, guardReleaseMaxPc5b1120, guardReleaseMinPc5b11dd, guardReleaseMaxPc5b11dd, guardReleaseMinPc5510e0, guardReleaseMaxPc5510e0, guardReleaseWindowStateful, guardReleaseStatefulMaxPc5b1120, guardReleaseStatefulMinPc5b11dd, guardReleaseStatefulMaxPc5b11dd, guardProgressCarryEnabled, guardProgressCarryBudget, guardProgressCarryProgressSensitive, guardProgressCarryBurstLimit, guardProgressCarryPcOnly, guardPostStatefulReleasePulseEnabled, guardPostStatefulReleasePulseBudget, guardPostStatefulReleasePulseChecks, guardPostStatefulReleasePulseMinPc5510e0, guardPostStatefulReleasePulseMaxPc5510e0, guardPostStatefulReleasePulseMinPc5b1120, guardPostStatefulReleasePulseMaxPc5b1120, guardPostStatefulReleasePulseMinPc5b11dd, guardPostStatefulReleasePulseMaxPc5b11dd, guardPostStatefulReleaseDrainEnabled, guardPostStatefulReleaseDrainChecks, guardPostStatefulReleaseDrainSticky, guardPostStatefulReleaseDrainMinPc5510e0, guardPostStatefulReleaseDrainMaxPc5510e0, guardPostStatefulReleaseDrainMinPc5b1120, guardPostStatefulReleaseDrainMaxPc5b1120, guardPostStatefulReleaseDrainMinPc5b11dd, guardPostStatefulReleaseDrainMaxPc5b11dd, guardTargetBasinDrainEnabled, guardTargetBasinDrainChecks, guardTargetBasinDrainSticky, guardTargetBasinDrainReleaseActive, guardTargetBasinDrainRearmInWindow, guardTargetBasinDrainLatchLockout, guardTargetBasinDrainLatchLockoutMs, guardTargetBasinDrainMinPc5510e0, guardTargetBasinDrainMaxPc5510e0, guardTargetBasinDrainMinPc5b1120, guardTargetBasinDrainMaxPc5b1120, guardTargetBasinDrainMinPc5b11dd, guardTargetBasinDrainMaxPc5b11dd, guardPc5b11ddPriorityCarryEnabled, guardPc5b11ddPriorityBudget, guardPc5b11ddPriorityMaxHits, guardPc5b11ddPriorityMinPc5510e0, guardPc5b11ddPriorityMaxPc5510e0, guardPc5b11ddPriorityMinPc5b1120, guardPc5b11ddPriorityMaxPc5b1120, guardPc5b11ddPriorityMinPc5b11dd, guardPc5b11ddPriorityMaxPc5b11dd, guardPc5b11ddPriorityRequireActive, guardPc5b11ddTransitionAssistEnabled, guardPc5b11ddTransitionAssistBudget, guardPc5b11ddTransitionAssistMaxHits, guardPc5b11ddTransitionAssistMinPc5510e0, guardPc5b11ddTransitionAssistMaxPc5510e0, guardPc5b11ddTransitionAssistMinPc5b1120, guardPc5b11ddTransitionAssistMaxPc5b1120, guardPc5b11ddTransitionAssistMinPc5b11dd, guardPc5b11ddTransitionAssistMaxPc5b11dd, guardPc5b11ddTransitionAssistRequireActive, guardPc5b11ddTransitionAssistPcOnly, guardPc5b11ddTransitionAssistSuppressStage1CapDrive, guardPc5b11ddTransitionAssistAllowStage1ReleaseContinue, guardPc5b11ddTransitionAssistStage1ReleaseTargetDrainOnly, guardLowBasin873EntryAssistEnabled, guardLowBasin873EntryAssistBudget, guardLowBasin873EntryAssistMaxHits, guardLowBasin873EntryAssistPcOnly, guardLowBasin873EntryAssistMinPc5510e0, guardLowBasin873EntryAssistMaxPc5510e0, guardLowBasin873EntryAssistMinPc5b1120, guardLowBasin873EntryAssistMaxPc5b1120, guardLowBasin873EntryAssistMinPc5b11dd, guardLowBasin873EntryAssistMaxPc5b11dd, guardPost1136Pc5b11ddExactAssistEnabled, guardPost1136Pc5b11ddExactAssistBudget, guardPost1136Pc5b11ddExactAssistMaxHits, guardPost1136Pc5b11ddExactAssistMinPc5510e0, guardPost1136Pc5b11ddExactAssistMaxPc5510e0, guardPost1136Pc5b11ddExactAssistMinPc5b1120, guardPost1136Pc5b11ddExactAssistMaxPc5b1120, guardPost1136Pc5b11ddExactAssistMinPc5b11dd, guardPost1136Pc5b11ddExactAssistMaxPc5b11dd, guardPost1136Pc5b11ddExactAssistRequireActive, guardPost1136Pc5b1120RouteAssistEnabled, guardPost1136Pc5b1120RouteAssistBudget, guardPost1136Pc5b1120RouteAssistMaxHits, guardPost1136Pc5b1120RouteAssistMinPc5510e0, guardPost1136Pc5b1120RouteAssistMaxPc5510e0, guardPost1136Pc5b1120RouteAssistMinPc5b1120, guardPost1136Pc5b1120RouteAssistMaxPc5b1120, guardPost1136Pc5b1120RouteAssistMinPc5b11dd, guardPost1136Pc5b1120RouteAssistMaxPc5b11dd, guardPost1136Pc5b1120RouteAssistRequireActive, guardPost1136Pc5b1120RouteAssistPcOnly, handoffStage1MaxSkips, guardStage1CapDriveEnabled, guardStage1CapDriveBudget, guardStage1CapDriveMinSkips, guardStage1CapDriveMinPc5b1120, guardStage1CapDriveTargetPc5b1120, guardStage1CapDriveMinPc5b11dd, guardStage1CapDriveMaxPc5b11dd, guardStage1CapDrivePcOnly, guardStage1CapDriveAllowStage1ReleaseContinue, guardStage1CapDriveStage1ReleaseTargetDrainOnly, guardPostTransitionCapDriveEnabled, guardPostTransitionCapDriveBudget, guardPostTransitionCapDrivePcOnly, guardPostTransitionCapDriveMinPc5510e0, guardPostTransitionCapDriveMaxPc5510e0, guardPostTransitionCapDriveMinPc5b1120, guardPostTransitionCapDriveTargetPc5b1120, guardPostTransitionCapDriveMinPc5b11dd, guardPostTransitionCapDriveMaxPc5b11dd, guardPost873EdgeTraceEnabled, guardPost873EdgeTraceRecentMax, guardPost873EdgeTraceMinPc5510e0, guardPost873EdgeTraceMaxPc5510e0, guardPost873EdgeTraceMinPc5b1120, guardPost873EdgeTraceMaxPc5b1120, guardPost873EdgeTraceMinPc5b11dd, guardPost873EdgeTraceMaxPc5b11dd, guardPost873Pc5b1120ContinueEnabled, guardPost873Pc5b1120ContinueBudget, guardPost873Pc5b1120ContinueMaxHits, guardPost873Pc5b1120ContinueMinPc5510e0, guardPost873Pc5b1120ContinueMaxPc5510e0, guardPost873Pc5b1120ContinueMinPc5b1120, guardPost873Pc5b1120ContinueTargetPc5b1120, guardPost873Pc5b1120ContinueMinPc5b11dd, guardPost873Pc5b1120ContinueMaxPc5b11dd, guardPreLatchProgressMinPc5b1120, guardPreLatchProgressTargetPc5b1120, guardPreLatchProgressMinPc5b11dd, guardPreLatchProgressMaxPc5b11dd, guardActiveProgressMinPc5b1120, guardActiveProgressTargetPc5b1120, guardActiveProgressMinPc5b11dd, guardActiveProgressMaxPc5b11dd, }; const post873TraceCounterWindow = pc5510e0 >= guardPost873EdgeTraceMinPc5510e0 && (!guardPost873EdgeTraceMaxPc5510e0 || pc5510e0 <= guardPost873EdgeTraceMaxPc5510e0) && pc5b1120 >= guardPost873EdgeTraceMinPc5b1120 && (!guardPost873EdgeTraceMaxPc5b1120 || pc5b1120 <= guardPost873EdgeTraceMaxPc5b1120) && pc5b11dd >= guardPost873EdgeTraceMinPc5b11dd && (!guardPost873EdgeTraceMaxPc5b11dd || pc5b11dd <= guardPost873EdgeTraceMaxPc5b11dd); if (guardPost873EdgeTraceEnabled) { const trace = root.post873EdgeTrace || (root.post873EdgeTrace = { checks: 0, byPc: {}, byPcUnique: 0, recent: [], }); if (post873TraceCounterWindow && !trace.armed) { trace.armed = 1; trace.armedAt = now; trace.armedExact = { pc5510e0, pc5b1120, pc5b11dd }; trace.armedGuestPc = pcKey; } if (trace.armed) { const selected = stats.selectedPcLoopStats || {}; const selectedLast = selected.last ? { key: selected.last.key, guestPc: selected.last.guestPc, route: Number(selected.last.route || 0), loops: Number(selected.last.loops || 0), exact: selected.last.exact || null, at: Number(selected.last.at || 0), } : null; const tracePc5b1120Exact = guardPc5b1120 !== null && pc === guardPc5b1120; trace.checks++; trace.lastAt = now; trace.lastExact = { pc5510e0, pc5b1120, pc5b11dd }; trace.lastGuestPc = pcKey; trace.lastSelected = selectedLast; if (trace.byPc[pcKey] !== undefined) { trace.byPc[pcKey]++; } else if (trace.byPcUnique < 256) { trace.byPc[pcKey] = 1; trace.byPcUnique++; } else { trace.byPcOverflow = (trace.byPcOverflow || 0) + 1; trace.lastOverflowGuestPc = pcKey; } if (tracePc5b1120Exact) { trace.pc5b1120Checks = (trace.pc5b1120Checks || 0) + 1; trace.lastPc5b1120At = now; trace.lastPc5b1120Exact = { pc5510e0, pc5b1120, pc5b11dd }; } else { trace.nonPc5b1120Checks = (trace.nonPc5b1120Checks || 0) + 1; if (!trace.firstNonPc5b1120) { trace.firstNonPc5b1120 = { at: now, guestPc: pcKey, exact: { pc5510e0, pc5b1120, pc5b11dd }, selectedLast, hpetDelta, }; } trace.lastNonPc5b1120 = { at: now, guestPc: pcKey, exact: { pc5510e0, pc5b1120, pc5b11dd }, selectedLast, hpetDelta, }; } const traceArmedExact = trace.armedExact || {}; if (pc5b11dd > Number(traceArmedExact.pc5b11dd || 0) && !trace.firstAboveArmedPc5b11dd) { trace.firstAboveArmedPc5b11dd = { at: now, guestPc: pcKey, exact: { pc5510e0, pc5b1120, pc5b11dd }, selectedLast, hpetDelta, }; } if (!trace.maxExact || pc5b11dd > Number(trace.maxExact.pc5b11dd || 0) || pc5b1120 > Number(trace.maxExact.pc5b1120 || 0)) { trace.maxExact = { pc5510e0, pc5b1120, pc5b11dd }; trace.maxExactAt = now; trace.maxExactGuestPc = pcKey; } const shouldRecordRecent = trace.recent.length < guardPost873EdgeTraceRecentMax || trace.lastRecentGuestPc !== pcKey || now - Number(trace.lastRecentAt || 0) >= 250; if (shouldRecordRecent) { trace.recent.push({ at: now, guestPc: pcKey, exact: { pc5510e0, pc5b1120, pc5b11dd }, selectedLast, hpetDelta, }); trace.lastRecentGuestPc = pcKey; trace.lastRecentAt = now; while (trace.recent.length > guardPost873EdgeTraceRecentMax) { trace.recent.shift(); trace.recentDropped = (trace.recentDropped || 0) + 1; } } } } const postStatefulReleasePulseInWindow = () => pc5510e0 >= guardPostStatefulReleasePulseMinPc5510e0 && pc5510e0 <= guardPostStatefulReleasePulseMaxPc5510e0 && pc5b1120 >= guardPostStatefulReleasePulseMinPc5b1120 && pc5b1120 <= guardPostStatefulReleasePulseMaxPc5b1120 && pc5b11dd >= guardPostStatefulReleasePulseMinPc5b11dd && pc5b11dd <= guardPostStatefulReleasePulseMaxPc5b11dd; const postStatefulReleaseDrainInWindow = () => pc5510e0 >= guardPostStatefulReleaseDrainMinPc5510e0 && pc5510e0 <= guardPostStatefulReleaseDrainMaxPc5510e0 && pc5b1120 >= guardPostStatefulReleaseDrainMinPc5b1120 && pc5b1120 <= guardPostStatefulReleaseDrainMaxPc5b1120 && pc5b11dd >= guardPostStatefulReleaseDrainMinPc5b11dd && pc5b11dd <= guardPostStatefulReleaseDrainMaxPc5b11dd; const targetBasinDrainInWindow = () => pc5510e0 >= guardTargetBasinDrainMinPc5510e0 && pc5510e0 <= guardTargetBasinDrainMaxPc5510e0 && pc5b1120 >= guardTargetBasinDrainMinPc5b1120 && pc5b1120 <= guardTargetBasinDrainMaxPc5b1120 && pc5b11dd >= guardTargetBasinDrainMinPc5b11dd && pc5b11dd <= guardTargetBasinDrainMaxPc5b11dd; const recordTargetBasinDrainHit = immediate => { const budgetKey = "0"; root.targetBasinDrainHits = (root.targetBasinDrainHits || 0) + 1; if (immediate) { root.targetBasinDrainImmediateHits = (root.targetBasinDrainImmediateHits || 0) + 1; } root.targetBasinDrainLastHitAt = now; root.targetBasinDrainLastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.targetBasinDrainLastHitGuestPc = pcKey; if (guardTargetBasinDrainReleaseActive) { phaseRoot.twoStageHandoffActive = 0; if (guardTargetBasinDrainLatchLockout && guardTargetBasinDrainLatchLockoutMs > 0) { root.targetBasinDrainLatchLockoutUntil = now + guardTargetBasinDrainLatchLockoutMs; root.targetBasinDrainLatchLockoutMs = guardTargetBasinDrainLatchLockoutMs; root.targetBasinDrainLatchLockoutArms = (root.targetBasinDrainLatchLockoutArms || 0) + 1; root.targetBasinDrainLatchLockoutArmedAt = now; root.targetBasinDrainLatchLockoutArmedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.targetBasinDrainLatchLockoutArmedGuestPc = pcKey; } } phaseRoot.twoStageHandoffStage = "pcguard-target-basin-drain"; phaseRoot.twoStageHandoffPcGuardTargetBasinDrainAt = now; phaseRoot.twoStageHandoffPcGuardTargetBasinDrainExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffPcGuardTargetBasinDrainGuestPc = pcKey; root.lastReason = "pcguard-target-basin-drain"; root.lastBudget = 0; root.byReason["pcguard-target-basin-drain"] = (root.byReason["pcguard-target-basin-drain"] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; return 0; }; const targetBasinDrainWindow = targetBasinDrainInWindow(); const targetBasinDrainActive = guardTargetBasinDrainEnabled && (Number(root.targetBasinDrainUntilCheck || 0) >= root.checks || (guardTargetBasinDrainSticky && !!root.targetBasinDrainStickyActive)); if (guardTargetBasinDrainEnabled && !guardTargetBasinDrainRearmInWindow && !targetBasinDrainActive && Number(root.targetBasinDrainUntilCheck || 0) > 0 && Number(root.targetBasinDrainUntilCheck || 0) < root.checks) { root.targetBasinDrainUntilCheck = 0; if (targetBasinDrainWindow) { root.targetBasinDrainSuppressUntilExit = 1; root.targetBasinDrainSuppressArms = (root.targetBasinDrainSuppressArms || 0) + 1; root.targetBasinDrainSuppressStartAt = now; root.targetBasinDrainSuppressStartExact = { pc5510e0, pc5b1120, pc5b11dd }; root.targetBasinDrainSuppressStartGuestPc = pcKey; } else { root.targetBasinDrainSuppressUntilExit = 0; } } if (root.targetBasinDrainSuppressUntilExit) { if (targetBasinDrainWindow) { root.targetBasinDrainSuppressedChecks = (root.targetBasinDrainSuppressedChecks || 0) + 1; root.targetBasinDrainLastSuppressedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.targetBasinDrainLastSuppressedGuestPc = pcKey; } else { root.targetBasinDrainSuppressUntilExit = 0; root.targetBasinDrainSuppressExits = (root.targetBasinDrainSuppressExits || 0) + 1; root.targetBasinDrainSuppressExitAt = now; root.targetBasinDrainSuppressExitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.targetBasinDrainSuppressExitGuestPc = pcKey; } } if (targetBasinDrainActive && !root.targetBasinDrainSuppressUntilExit) { root.targetBasinDrainChecks = (root.targetBasinDrainChecks || 0) + 1; root.targetBasinDrainLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.targetBasinDrainLastGuestPc = pcKey; if (targetBasinDrainWindow) { return recordTargetBasinDrainHit(0); } root.targetBasinDrainDisarms = (root.targetBasinDrainDisarms || 0) + 1; root.targetBasinDrainUntilCheck = 0; root.targetBasinDrainStickyActive = 0; root.targetBasinDrainLastExitAt = now; root.targetBasinDrainLastExitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.targetBasinDrainLastExitGuestPc = pcKey; } if (guardTargetBasinDrainEnabled && !root.targetBasinDrainSuppressUntilExit && targetBasinDrainWindow && (guardTargetBasinDrainChecks > 0 || guardTargetBasinDrainSticky)) { root.targetBasinDrainArms = (root.targetBasinDrainArms || 0) + 1; root.targetBasinDrainUntilCheck = root.checks + guardTargetBasinDrainChecks; root.targetBasinDrainStickyActive = !!guardTargetBasinDrainSticky; root.targetBasinDrainArmedAt = now; root.targetBasinDrainArmedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.targetBasinDrainArmedGuestPc = pcKey; phaseRoot.twoStageHandoffPcGuardTargetBasinDrainArmedAt = now; phaseRoot.twoStageHandoffPcGuardTargetBasinDrainArmedExact = { pc5510e0, pc5b1120, pc5b11dd }; return recordTargetBasinDrainHit(1); } const postStatefulReleaseDrainActive = guardPostStatefulReleaseDrainEnabled && (Number(root.postStatefulReleaseDrainUntilCheck || 0) >= root.checks || (guardPostStatefulReleaseDrainSticky && !!root.postStatefulReleaseDrainStickyActive)); if (postStatefulReleaseDrainActive) { root.postStatefulReleaseDrainChecks = (root.postStatefulReleaseDrainChecks || 0) + 1; root.postStatefulReleaseDrainLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postStatefulReleaseDrainLastGuestPc = pcKey; if (postStatefulReleaseDrainInWindow()) { const budgetKey = "0"; root.postStatefulReleaseDrainHits = (root.postStatefulReleaseDrainHits || 0) + 1; root.postStatefulReleaseDrainLastHitAt = now; root.postStatefulReleaseDrainLastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postStatefulReleaseDrainLastHitGuestPc = pcKey; root.lastReason = "pcguard-post-stateful-release-drain"; root.lastBudget = 0; root.byReason["pcguard-post-stateful-release-drain"] = (root.byReason["pcguard-post-stateful-release-drain"] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; return 0; } root.postStatefulReleaseDrainDisarms = (root.postStatefulReleaseDrainDisarms || 0) + 1; root.postStatefulReleaseDrainUntilCheck = 0; root.postStatefulReleaseDrainStickyActive = 0; root.postStatefulReleaseDrainLastExitAt = now; root.postStatefulReleaseDrainLastExitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postStatefulReleaseDrainLastExitGuestPc = pcKey; } const postStatefulReleasePulseActive = guardPostStatefulReleasePulseEnabled && guardPostStatefulReleasePulseBudget > 0 && Number(root.postStatefulReleasePulseUntilCheck || 0) >= root.checks; if (postStatefulReleasePulseActive) { root.postStatefulReleasePulseChecks = (root.postStatefulReleasePulseChecks || 0) + 1; root.postStatefulReleasePulseLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postStatefulReleasePulseLastGuestPc = pcKey; if (postStatefulReleasePulseInWindow()) { const budgetKey = String(guardPostStatefulReleasePulseBudget >>> 0); root.postStatefulReleasePulseHits = (root.postStatefulReleasePulseHits || 0) + 1; root.postStatefulReleasePulseLastHitAt = now; root.postStatefulReleasePulseLastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postStatefulReleasePulseLastHitGuestPc = pcKey; root.lastReason = "pcguard-post-stateful-release-pulse"; root.lastBudget = guardPostStatefulReleasePulseBudget >>> 0; root.byReason["pcguard-post-stateful-release-pulse"] = (root.byReason["pcguard-post-stateful-release-pulse"] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; return guardPostStatefulReleasePulseBudget >>> 0; } root.postStatefulReleasePulseDisarms = (root.postStatefulReleasePulseDisarms || 0) + 1; root.postStatefulReleasePulseUntilCheck = 0; root.postStatefulReleasePulseLastExitAt = now; root.postStatefulReleasePulseLastExitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postStatefulReleasePulseLastExitGuestPc = pcKey; } const targetBasinLatchLockoutActive = guardTargetBasinDrainLatchLockout && Number(root.targetBasinDrainLatchLockoutUntil || 0) > now; const canLatchByCounters = pcGuardLatchEnabled && !phaseRoot.twoStageHandoffActive && guardPc5b1120 !== null && pc === guardPc5b1120 && pc5b1120 >= guardLatchMinPc5b1120 && pc5b11dd >= guardLatchMinPc5b11dd && pc5b11dd <= guardLatchMaxPc5b11dd; if (targetBasinLatchLockoutActive && canLatchByCounters) { root.targetBasinDrainLatchLockoutBlocks = (root.targetBasinDrainLatchLockoutBlocks || 0) + 1; root.targetBasinDrainLatchLockoutLastBlockedAt = now; root.targetBasinDrainLatchLockoutLastBlockedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.targetBasinDrainLatchLockoutLastBlockedGuestPc = pcKey; root.targetBasinDrainLatchLockoutLastBlockedReason = "pcguard-latch"; } const canLatch = canLatchByCounters && !targetBasinLatchLockoutActive; if (canLatch) { phaseRoot.twoStageHandoffActive = 1; phaseRoot.twoStageHandoffStage = "pcguard-release"; phaseRoot.twoStageHandoffAt = now; phaseRoot.twoStageHandoffExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffReturns = Number(phaseRoot.returns || 0); phaseRoot.twoStageHandoffPcGuardLatchHits = (phaseRoot.twoStageHandoffPcGuardLatchHits || 0) + 1; root.latchHits = (root.latchHits || 0) + 1; root.lastLatchAt = now; root.lastLatchExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lastReason = "pc5b1120-latch"; root.byReason["pc5b1120-latch"] = (root.byReason["pc5b1120-latch"] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; } let reason = ""; if (guardPc5b1120 !== null && pc === guardPc5b1120) { if (pc5b11dd < guardMinPc5b11dd) { reason = "pc5b11dd-min"; } else if (pc5b11dd < guardStopMinPc5b11dd) { reason = phaseRoot.twoStageHandoffActive ? "pc5b1120-handoff-open" : "pc5b1120-open"; } else if (guardMaxPc5b1120 && pc5b1120 >= guardMaxPc5b1120) { reason = "pc5b1120-guard"; } else { reason = "pc5b1120-below-guard"; } } else if (guardPc5b11dd !== null && pc === guardPc5b11dd) { if (pc5b11dd >= guardMaxPc5b11dd) { reason = "pc5b11dd-guard"; } else { reason = "pc5b11dd-open"; } } else { reason = "pc-miss"; } const inReleaseCounterWindow = pc5b1120 >= guardReleaseMinPc5b1120 && pc5b1120 <= guardReleaseMaxPc5b1120 && pc5b11dd >= guardReleaseMinPc5b11dd && pc5b11dd <= guardReleaseMaxPc5b11dd; const inReleasePc5510e0Window = pc5510e0 >= guardReleaseMinPc5510e0 && (!guardReleaseMaxPc5510e0 || pc5510e0 <= guardReleaseMaxPc5510e0); const stage1ReleaseContinueForTransitionAssist = phaseRoot.twoStageHandoffStage1ReleaseContinue || null; const transitionAssistStage1ReleaseAllowed = guardPc5b11ddTransitionAssistAllowStage1ReleaseContinue && !!stage1ReleaseContinueForTransitionAssist && !!stage1ReleaseContinueForTransitionAssist.active && (!guardPc5b11ddTransitionAssistStage1ReleaseTargetDrainOnly || !!stage1ReleaseContinueForTransitionAssist.lastTargetDrainActive || !!stage1ReleaseContinueForTransitionAssist.targetDrainLatched); const post1136Pc5b11ddExactAssistPcExact = guardPc5b11dd !== null && pc === guardPc5b11dd; const post1136Pc5b11ddExactAssistReleaseObserved = phaseRoot.twoStageHandoffStage === "stage1-release-continue-1136-release" || !!phaseRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockout; const post1136Pc5b11ddExactAssistActiveAllowed = !guardPost1136Pc5b11ddExactAssistRequireActive || !!phaseRoot.twoStageHandoffActive; if (guardPost1136Pc5b11ddExactAssistEnabled && guardPost1136Pc5b11ddExactAssistBudget > 0) { root.post1136Pc5b11ddExactAssistChecks = (root.post1136Pc5b11ddExactAssistChecks || 0) + 1; root.post1136Pc5b11ddExactAssistLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.post1136Pc5b11ddExactAssistLastGuestPc = pcKey; root.post1136Pc5b11ddExactAssistLastReleaseObserved = post1136Pc5b11ddExactAssistReleaseObserved; root.post1136Pc5b11ddExactAssistLastActiveAllowed = post1136Pc5b11ddExactAssistActiveAllowed; if (post1136Pc5b11ddExactAssistPcExact) { root.post1136Pc5b11ddExactAssistExactSeen = (root.post1136Pc5b11ddExactAssistExactSeen || 0) + 1; root.post1136Pc5b11ddExactAssistLastExactSeenAt = now; root.post1136Pc5b11ddExactAssistLastExactSeenExact = { pc5510e0, pc5b1120, pc5b11dd }; if (post1136Pc5b11ddExactAssistReleaseObserved) { root.post1136Pc5b11ddExactAssistPostReleaseExactSeen = (root.post1136Pc5b11ddExactAssistPostReleaseExactSeen || 0) + 1; root.post1136Pc5b11ddExactAssistLastPostReleaseExact = { pc5510e0, pc5b1120, pc5b11dd }; } if (pc5b11dd > 1136 && !root.post1136Pc5b11ddExactAssistFirstAbove1136Exact) { root.post1136Pc5b11ddExactAssistFirstAbove1136At = now; root.post1136Pc5b11ddExactAssistFirstAbove1136Exact = { pc5510e0, pc5b1120, pc5b11dd }; } if (pc5b11dd >= 1399 && !root.post1136Pc5b11ddExactAssistFirstGe1399Exact) { root.post1136Pc5b11ddExactAssistFirstGe1399At = now; root.post1136Pc5b11ddExactAssistFirstGe1399Exact = { pc5510e0, pc5b1120, pc5b11dd }; } } const post1136Pc5b11ddExactAssistWindow = pc5510e0 >= guardPost1136Pc5b11ddExactAssistMinPc5510e0 && (!guardPost1136Pc5b11ddExactAssistMaxPc5510e0 || pc5510e0 <= guardPost1136Pc5b11ddExactAssistMaxPc5510e0) && pc5b1120 >= guardPost1136Pc5b11ddExactAssistMinPc5b1120 && (!guardPost1136Pc5b11ddExactAssistMaxPc5b1120 || pc5b1120 <= guardPost1136Pc5b11ddExactAssistMaxPc5b1120) && pc5b11dd >= guardPost1136Pc5b11ddExactAssistMinPc5b11dd && (!guardPost1136Pc5b11ddExactAssistMaxPc5b11dd || pc5b11dd <= guardPost1136Pc5b11ddExactAssistMaxPc5b11dd); const post1136Pc5b11ddExactAssistHitLimitOpen = !guardPost1136Pc5b11ddExactAssistMaxHits || Number(root.post1136Pc5b11ddExactAssistHits || 0) < guardPost1136Pc5b11ddExactAssistMaxHits; root.post1136Pc5b11ddExactAssistLastWindow = post1136Pc5b11ddExactAssistWindow; if (post1136Pc5b11ddExactAssistPcExact && post1136Pc5b11ddExactAssistReleaseObserved && post1136Pc5b11ddExactAssistActiveAllowed && post1136Pc5b11ddExactAssistWindow && post1136Pc5b11ddExactAssistHitLimitOpen) { const assistReason = "pcguard-post-1136-pc5b11dd-exact-assist"; const budgetKey = String(guardPost1136Pc5b11ddExactAssistBudget >>> 0); root.post1136Pc5b11ddExactAssistHits = (root.post1136Pc5b11ddExactAssistHits || 0) + 1; root.post1136Pc5b11ddExactAssistLastHitAt = now; root.post1136Pc5b11ddExactAssistLastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.post1136Pc5b11ddExactAssistLastHitGuestPc = pcKey; root.lastReason = assistReason; root.lastBudget = guardPost1136Pc5b11ddExactAssistBudget >>> 0; root.byReason[assistReason] = (root.byReason[assistReason] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; phaseRoot.twoStageHandoffStage = "post-1136-pc5b11dd-exact-assist"; phaseRoot.twoStageHandoffPcGuardPost1136Pc5b11ddExactAssistAt = now; phaseRoot.twoStageHandoffPcGuardPost1136Pc5b11ddExactAssistExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffPcGuardPost1136Pc5b11ddExactAssistGuestPc = pcKey; return guardPost1136Pc5b11ddExactAssistBudget >>> 0; } if (post1136Pc5b11ddExactAssistPcExact || post1136Pc5b11ddExactAssistReleaseObserved) { let blockedReason = "max-hits"; if (!post1136Pc5b11ddExactAssistPcExact) { blockedReason = "pc-miss"; } else if (!post1136Pc5b11ddExactAssistReleaseObserved) { blockedReason = "pre-release"; } else if (!post1136Pc5b11ddExactAssistActiveAllowed) { blockedReason = "inactive"; } else if (pc5510e0 < guardPost1136Pc5b11ddExactAssistMinPc5510e0) { blockedReason = "pc5510e0-min"; } else if (guardPost1136Pc5b11ddExactAssistMaxPc5510e0 && pc5510e0 > guardPost1136Pc5b11ddExactAssistMaxPc5510e0) { blockedReason = "pc5510e0-max"; } else if (pc5b1120 < guardPost1136Pc5b11ddExactAssistMinPc5b1120) { blockedReason = "pc5b1120-min"; } else if (guardPost1136Pc5b11ddExactAssistMaxPc5b1120 && pc5b1120 > guardPost1136Pc5b11ddExactAssistMaxPc5b1120) { blockedReason = "pc5b1120-max"; } else if (pc5b11dd < guardPost1136Pc5b11ddExactAssistMinPc5b11dd) { blockedReason = "pc5b11dd-min"; } else if (guardPost1136Pc5b11ddExactAssistMaxPc5b11dd && pc5b11dd > guardPost1136Pc5b11ddExactAssistMaxPc5b11dd) { blockedReason = "pc5b11dd-max"; } root.post1136Pc5b11ddExactAssistBlocked = (root.post1136Pc5b11ddExactAssistBlocked || 0) + 1; root.post1136Pc5b11ddExactAssistLastBlockedAt = now; root.post1136Pc5b11ddExactAssistLastBlockedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.post1136Pc5b11ddExactAssistLastBlockedGuestPc = pcKey; root.post1136Pc5b11ddExactAssistLastBlockedReason = blockedReason; const byBlocked = root.post1136Pc5b11ddExactAssistBlockedByReason || (root.post1136Pc5b11ddExactAssistBlockedByReason = {}); byBlocked[blockedReason] = (byBlocked[blockedReason] || 0) + 1; } } if (guardPost1136Pc5b1120RouteAssistEnabled) { const routeAssistPcExact = guardPc5b1120 !== null && pc === guardPc5b1120; const routeAssistPcAllowed = !guardPost1136Pc5b1120RouteAssistPcOnly || routeAssistPcExact; const routeAssistReleaseObserved = post1136Pc5b11ddExactAssistReleaseObserved; const routeAssistActiveAllowed = !guardPost1136Pc5b1120RouteAssistRequireActive || !!phaseRoot.twoStageHandoffActive; const routeAssistWindow = pc5510e0 >= guardPost1136Pc5b1120RouteAssistMinPc5510e0 && (!guardPost1136Pc5b1120RouteAssistMaxPc5510e0 || pc5510e0 <= guardPost1136Pc5b1120RouteAssistMaxPc5510e0) && pc5b1120 >= guardPost1136Pc5b1120RouteAssistMinPc5b1120 && (!guardPost1136Pc5b1120RouteAssistMaxPc5b1120 || pc5b1120 <= guardPost1136Pc5b1120RouteAssistMaxPc5b1120) && pc5b11dd >= guardPost1136Pc5b1120RouteAssistMinPc5b11dd && (!guardPost1136Pc5b1120RouteAssistMaxPc5b11dd || pc5b11dd <= guardPost1136Pc5b1120RouteAssistMaxPc5b11dd); const routeAssistHitLimitOpen = !guardPost1136Pc5b1120RouteAssistMaxHits || Number(root.post1136Pc5b1120RouteAssistHits || 0) < guardPost1136Pc5b1120RouteAssistMaxHits; root.post1136Pc5b1120RouteAssistChecks = (root.post1136Pc5b1120RouteAssistChecks || 0) + 1; root.post1136Pc5b1120RouteAssistLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.post1136Pc5b1120RouteAssistLastGuestPc = pcKey; root.post1136Pc5b1120RouteAssistLastPcAllowed = routeAssistPcAllowed; root.post1136Pc5b1120RouteAssistLastReleaseObserved = routeAssistReleaseObserved; root.post1136Pc5b1120RouteAssistLastActiveAllowed = routeAssistActiveAllowed; root.post1136Pc5b1120RouteAssistLastWindow = routeAssistWindow; if (routeAssistPcExact) { root.post1136Pc5b1120RouteAssistPc5b1120Seen = (root.post1136Pc5b1120RouteAssistPc5b1120Seen || 0) + 1; root.post1136Pc5b1120RouteAssistLastPc5b1120SeenAt = now; root.post1136Pc5b1120RouteAssistLastPc5b1120SeenExact = { pc5510e0, pc5b1120, pc5b11dd }; if (routeAssistReleaseObserved) { root.post1136Pc5b1120RouteAssistPostReleasePc5b1120Seen = (root.post1136Pc5b1120RouteAssistPostReleasePc5b1120Seen || 0) + 1; root.post1136Pc5b1120RouteAssistLastPostReleasePc5b1120Exact = { pc5510e0, pc5b1120, pc5b11dd }; } } if (pc5b11dd > 1136 && !root.post1136Pc5b1120RouteAssistFirstAbove1136Exact) { root.post1136Pc5b1120RouteAssistFirstAbove1136At = now; root.post1136Pc5b1120RouteAssistFirstAbove1136Exact = { pc5510e0, pc5b1120, pc5b11dd }; root.post1136Pc5b1120RouteAssistFirstAbove1136GuestPc = pcKey; } if (pc5b11dd >= 1399 && !root.post1136Pc5b1120RouteAssistFirstGe1399Exact) { root.post1136Pc5b1120RouteAssistFirstGe1399At = now; root.post1136Pc5b1120RouteAssistFirstGe1399Exact = { pc5510e0, pc5b1120, pc5b11dd }; root.post1136Pc5b1120RouteAssistFirstGe1399GuestPc = pcKey; } if (routeAssistPcAllowed && routeAssistReleaseObserved && routeAssistActiveAllowed && routeAssistWindow && routeAssistHitLimitOpen && guardPost1136Pc5b1120RouteAssistBudget > 0) { const assistReason = routeAssistPcExact ? "pcguard-post-1136-pc5b1120-route-assist" : "pcguard-post-1136-pc5b1120-route-assist-pc-any"; const budgetKey = String(guardPost1136Pc5b1120RouteAssistBudget >>> 0); root.post1136Pc5b1120RouteAssistHits = (root.post1136Pc5b1120RouteAssistHits || 0) + 1; root.post1136Pc5b1120RouteAssistLastHitAt = now; root.post1136Pc5b1120RouteAssistLastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.post1136Pc5b1120RouteAssistLastHitGuestPc = pcKey; root.lastReason = assistReason; root.lastBudget = guardPost1136Pc5b1120RouteAssistBudget >>> 0; root.byReason[assistReason] = (root.byReason[assistReason] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; phaseRoot.twoStageHandoffStage = "post-1136-pc5b1120-route-assist"; phaseRoot.twoStageHandoffPcGuardPost1136Pc5b1120RouteAssistAt = now; phaseRoot.twoStageHandoffPcGuardPost1136Pc5b1120RouteAssistExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffPcGuardPost1136Pc5b1120RouteAssistGuestPc = pcKey; return guardPost1136Pc5b1120RouteAssistBudget >>> 0; } if (routeAssistPcExact || (routeAssistReleaseObserved && routeAssistWindow)) { let blockedReason = "max-hits"; if (!routeAssistPcAllowed) { blockedReason = "pc-miss"; } else if (!routeAssistReleaseObserved) { blockedReason = "pre-release"; } else if (!routeAssistActiveAllowed) { blockedReason = "inactive"; } else if (pc5510e0 < guardPost1136Pc5b1120RouteAssistMinPc5510e0) { blockedReason = "pc5510e0-min"; } else if (guardPost1136Pc5b1120RouteAssistMaxPc5510e0 && pc5510e0 > guardPost1136Pc5b1120RouteAssistMaxPc5510e0) { blockedReason = "pc5510e0-max"; } else if (pc5b1120 < guardPost1136Pc5b1120RouteAssistMinPc5b1120) { blockedReason = "pc5b1120-min"; } else if (guardPost1136Pc5b1120RouteAssistMaxPc5b1120 && pc5b1120 > guardPost1136Pc5b1120RouteAssistMaxPc5b1120) { blockedReason = "pc5b1120-max"; } else if (pc5b11dd < guardPost1136Pc5b1120RouteAssistMinPc5b11dd) { blockedReason = "pc5b11dd-min"; } else if (guardPost1136Pc5b1120RouteAssistMaxPc5b11dd && pc5b11dd > guardPost1136Pc5b1120RouteAssistMaxPc5b11dd) { blockedReason = "pc5b11dd-max"; } else if (guardPost1136Pc5b1120RouteAssistBudget <= 0) { blockedReason = "budget-zero"; } root.post1136Pc5b1120RouteAssistBlocked = (root.post1136Pc5b1120RouteAssistBlocked || 0) + 1; root.post1136Pc5b1120RouteAssistLastBlockedAt = now; root.post1136Pc5b1120RouteAssistLastBlockedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.post1136Pc5b1120RouteAssistLastBlockedGuestPc = pcKey; root.post1136Pc5b1120RouteAssistLastBlockedReason = blockedReason; const routeAssistBlockedByReason = root.post1136Pc5b1120RouteAssistBlockedByReason || (root.post1136Pc5b1120RouteAssistBlockedByReason = {}); routeAssistBlockedByReason[blockedReason] = (routeAssistBlockedByReason[blockedReason] || 0) + 1; } } if (guardPc5b11ddTransitionAssistEnabled && guardPc5b11ddTransitionAssistBudget > 0) { root.pc5b11ddTransitionAssistChecks = (root.pc5b11ddTransitionAssistChecks || 0) + 1; root.pc5b11ddTransitionAssistLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.pc5b11ddTransitionAssistLastGuestPc = pcKey; const transitionAssistPcExact = guardPc5b11dd !== null && pc === guardPc5b11dd; const transitionAssistPcAllowed = !guardPc5b11ddTransitionAssistPcOnly || transitionAssistPcExact; const transitionAssistActiveAllowed = !guardPc5b11ddTransitionAssistRequireActive || phaseRoot.twoStageHandoffActive || transitionAssistStage1ReleaseAllowed; const transitionAssistWindow = pc5510e0 >= guardPc5b11ddTransitionAssistMinPc5510e0 && (!guardPc5b11ddTransitionAssistMaxPc5510e0 || pc5510e0 <= guardPc5b11ddTransitionAssistMaxPc5510e0) && pc5b1120 >= guardPc5b11ddTransitionAssistMinPc5b1120 && (!guardPc5b11ddTransitionAssistMaxPc5b1120 || pc5b1120 <= guardPc5b11ddTransitionAssistMaxPc5b1120) && pc5b11dd >= guardPc5b11ddTransitionAssistMinPc5b11dd && (!guardPc5b11ddTransitionAssistMaxPc5b11dd || pc5b11dd <= guardPc5b11ddTransitionAssistMaxPc5b11dd); const transitionAssistHitLimitOpen = !guardPc5b11ddTransitionAssistMaxHits || Number(root.pc5b11ddTransitionAssistHits || 0) < guardPc5b11ddTransitionAssistMaxHits; root.pc5b11ddTransitionAssistLastWindow = transitionAssistWindow; root.pc5b11ddTransitionAssistLastActiveAllowed = transitionAssistActiveAllowed; root.pc5b11ddTransitionAssistLastStage1ReleaseAllowed = transitionAssistStage1ReleaseAllowed; if (transitionAssistStage1ReleaseAllowed) { root.pc5b11ddTransitionAssistStage1ReleaseAllows = (root.pc5b11ddTransitionAssistStage1ReleaseAllows || 0) + 1; root.pc5b11ddTransitionAssistStage1ReleaseLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.pc5b11ddTransitionAssistStage1ReleaseLastGuestPc = pcKey; } if (pc5b11dd > guardPc5b11ddTransitionAssistMaxPc5b11dd && !root.pc5b11ddTransitionAssistFirstAboveWindowExact) { root.pc5b11ddTransitionAssistFirstAboveWindowAt = now; root.pc5b11ddTransitionAssistFirstAboveWindowExact = { pc5510e0, pc5b1120, pc5b11dd }; root.pc5b11ddTransitionAssistFirstAboveWindowGuestPc = pcKey; } if (transitionAssistPcAllowed && transitionAssistActiveAllowed && transitionAssistWindow && transitionAssistHitLimitOpen) { const assistReason = transitionAssistStage1ReleaseAllowed && !phaseRoot.twoStageHandoffActive ? (transitionAssistPcExact ? "pcguard-5b11dd-transition-assist-stage1-release" : "pcguard-5b11dd-transition-assist-stage1-release-pc-any") : (transitionAssistPcExact ? "pcguard-5b11dd-transition-assist" : "pcguard-5b11dd-transition-assist-pc-any"); const budgetKey = String(guardPc5b11ddTransitionAssistBudget >>> 0); root.pc5b11ddTransitionAssistHits = (root.pc5b11ddTransitionAssistHits || 0) + 1; root.pc5b11ddTransitionAssistLastHitAt = now; root.pc5b11ddTransitionAssistLastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.pc5b11ddTransitionAssistLastHitGuestPc = pcKey; root.lastReason = assistReason; root.lastBudget = guardPc5b11ddTransitionAssistBudget >>> 0; root.byReason[assistReason] = (root.byReason[assistReason] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; phaseRoot.twoStageHandoffPcGuard5b11ddTransitionAssistAt = now; phaseRoot.twoStageHandoffPcGuard5b11ddTransitionAssistExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffPcGuard5b11ddTransitionAssistGuestPc = pcKey; return guardPc5b11ddTransitionAssistBudget >>> 0; } if (transitionAssistPcExact || transitionAssistWindow) { let blockedReason = "max-hits"; if (!transitionAssistPcAllowed) { blockedReason = "pc-miss"; } else if (!transitionAssistActiveAllowed) { blockedReason = "inactive"; } else if (pc5510e0 < guardPc5b11ddTransitionAssistMinPc5510e0) { blockedReason = "pc5510e0-min"; } else if (guardPc5b11ddTransitionAssistMaxPc5510e0 && pc5510e0 > guardPc5b11ddTransitionAssistMaxPc5510e0) { blockedReason = "pc5510e0-max"; } else if (pc5b1120 < guardPc5b11ddTransitionAssistMinPc5b1120) { blockedReason = "pc5b1120-min"; } else if (guardPc5b11ddTransitionAssistMaxPc5b1120 && pc5b1120 > guardPc5b11ddTransitionAssistMaxPc5b1120) { blockedReason = "pc5b1120-max"; } else if (pc5b11dd < guardPc5b11ddTransitionAssistMinPc5b11dd) { blockedReason = "pc5b11dd-min"; } else if (guardPc5b11ddTransitionAssistMaxPc5b11dd && pc5b11dd > guardPc5b11ddTransitionAssistMaxPc5b11dd) { blockedReason = "pc5b11dd-max"; } root.pc5b11ddTransitionAssistBlocked = (root.pc5b11ddTransitionAssistBlocked || 0) + 1; root.pc5b11ddTransitionAssistLastBlockedAt = now; root.pc5b11ddTransitionAssistLastBlockedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.pc5b11ddTransitionAssistLastBlockedGuestPc = pcKey; root.pc5b11ddTransitionAssistLastBlockedReason = blockedReason; const byBlocked = root.pc5b11ddTransitionAssistBlockedByReason || (root.pc5b11ddTransitionAssistBlockedByReason = {}); byBlocked[blockedReason] = (byBlocked[blockedReason] || 0) + 1; } } if (guardPost873Pc5b1120ContinueEnabled && guardPost873Pc5b1120ContinueBudget > 0) { const continuePcExact = guardPc5b1120 !== null && pc === guardPc5b1120; const continueWindow = pc5510e0 >= guardPost873Pc5b1120ContinueMinPc5510e0 && (!guardPost873Pc5b1120ContinueMaxPc5510e0 || pc5510e0 <= guardPost873Pc5b1120ContinueMaxPc5510e0) && pc5b1120 >= guardPost873Pc5b1120ContinueMinPc5b1120 && pc5b1120 < guardPost873Pc5b1120ContinueTargetPc5b1120 && pc5b11dd >= guardPost873Pc5b1120ContinueMinPc5b11dd && pc5b11dd <= guardPost873Pc5b1120ContinueMaxPc5b11dd; const continueHitLimitOpen = !guardPost873Pc5b1120ContinueMaxHits || Number(root.post873Pc5b1120ContinueHits || 0) < guardPost873Pc5b1120ContinueMaxHits; root.post873Pc5b1120ContinueChecks = (root.post873Pc5b1120ContinueChecks || 0) + 1; root.post873Pc5b1120ContinueLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.post873Pc5b1120ContinueLastGuestPc = pcKey; root.post873Pc5b1120ContinueLastWindow = continueWindow; root.post873Pc5b1120ContinueLastPcExact = continuePcExact; if (continuePcExact) { root.post873Pc5b1120ContinuePc5b1120Seen = (root.post873Pc5b1120ContinuePc5b1120Seen || 0) + 1; root.post873Pc5b1120ContinueLastPc5b1120SeenAt = now; root.post873Pc5b1120ContinueLastPc5b1120SeenExact = { pc5510e0, pc5b1120, pc5b11dd }; } if (pc5b11dd > guardPost873Pc5b1120ContinueMaxPc5b11dd && !root.post873Pc5b1120ContinueFirstAboveWindowExact) { root.post873Pc5b1120ContinueFirstAboveWindowAt = now; root.post873Pc5b1120ContinueFirstAboveWindowExact = { pc5510e0, pc5b1120, pc5b11dd }; root.post873Pc5b1120ContinueFirstAboveWindowGuestPc = pcKey; } if (continuePcExact && continueWindow && continueHitLimitOpen) { const continueReason = "pcguard-post-873-pc5b1120-continue"; const budgetKey = String(guardPost873Pc5b1120ContinueBudget >>> 0); root.post873Pc5b1120ContinueHits = (root.post873Pc5b1120ContinueHits || 0) + 1; root.post873Pc5b1120ContinueLastHitAt = now; root.post873Pc5b1120ContinueLastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.post873Pc5b1120ContinueLastHitGuestPc = pcKey; root.lastReason = continueReason; root.lastBudget = guardPost873Pc5b1120ContinueBudget >>> 0; root.byReason[continueReason] = (root.byReason[continueReason] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; phaseRoot.twoStageHandoffPcGuardPost873Pc5b1120ContinueAt = now; phaseRoot.twoStageHandoffPcGuardPost873Pc5b1120ContinueExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffPcGuardPost873Pc5b1120ContinueGuestPc = pcKey; return guardPost873Pc5b1120ContinueBudget >>> 0; } if (continuePcExact || continueWindow) { let blockedReason = "max-hits"; if (!continuePcExact) { blockedReason = "pc-miss"; } else if (pc5510e0 < guardPost873Pc5b1120ContinueMinPc5510e0) { blockedReason = "pc5510e0-min"; } else if (guardPost873Pc5b1120ContinueMaxPc5510e0 && pc5510e0 > guardPost873Pc5b1120ContinueMaxPc5510e0) { blockedReason = "pc5510e0-max"; } else if (pc5b1120 < guardPost873Pc5b1120ContinueMinPc5b1120) { blockedReason = "pc5b1120-min"; } else if (pc5b1120 >= guardPost873Pc5b1120ContinueTargetPc5b1120) { blockedReason = "target"; } else if (pc5b11dd < guardPost873Pc5b1120ContinueMinPc5b11dd) { blockedReason = "pc5b11dd-min"; } else if (pc5b11dd > guardPost873Pc5b1120ContinueMaxPc5b11dd) { blockedReason = "pc5b11dd-max"; } root.post873Pc5b1120ContinueBlocked = (root.post873Pc5b1120ContinueBlocked || 0) + 1; root.post873Pc5b1120ContinueLastBlockedAt = now; root.post873Pc5b1120ContinueLastBlockedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.post873Pc5b1120ContinueLastBlockedGuestPc = pcKey; root.post873Pc5b1120ContinueLastBlockedReason = blockedReason; const byBlocked = root.post873Pc5b1120ContinueBlockedByReason || (root.post873Pc5b1120ContinueBlockedByReason = {}); byBlocked[blockedReason] = (byBlocked[blockedReason] || 0) + 1; } } if (guardLowBasin873EntryAssistEnabled && guardLowBasin873EntryAssistBudget > 0) { root.lowBasin873EntryAssistChecks = (root.lowBasin873EntryAssistChecks || 0) + 1; root.lowBasin873EntryAssistLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lowBasin873EntryAssistLastGuestPc = pcKey; const lowBasinWindow = pc5510e0 >= guardLowBasin873EntryAssistMinPc5510e0 && (!guardLowBasin873EntryAssistMaxPc5510e0 || pc5510e0 <= guardLowBasin873EntryAssistMaxPc5510e0) && pc5b1120 >= guardLowBasin873EntryAssistMinPc5b1120 && pc5b1120 <= guardLowBasin873EntryAssistMaxPc5b1120 && pc5b11dd >= guardLowBasin873EntryAssistMinPc5b11dd && pc5b11dd <= guardLowBasin873EntryAssistMaxPc5b11dd; const lowBasinPcExact = guardLowBasin873EntryAssistPc !== null && pc === guardLowBasin873EntryAssistPc; const lowBasinPcAllowed = !guardLowBasin873EntryAssistPcOnly || lowBasinPcExact || (guardPc5b1120 !== null && pc === guardPc5b1120) || (guardPc5b11dd !== null && pc === guardPc5b11dd); const lowBasinHitLimitOpen = !guardLowBasin873EntryAssistMaxHits || Number(root.lowBasin873EntryAssistHits || 0) < guardLowBasin873EntryAssistMaxHits; root.lowBasin873EntryAssistLastWindow = lowBasinWindow; root.lowBasin873EntryAssistLastPcAllowed = lowBasinPcAllowed; root.lowBasin873EntryAssistLastPcExact = lowBasinPcExact; if (lowBasinWindow) { root.lowBasin873EntryAssistWindowHits = (root.lowBasin873EntryAssistWindowHits || 0) + 1; root.lowBasin873EntryAssistLastWindowExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lowBasin873EntryAssistLastWindowGuestPc = pcKey; const byLowBasinPc = root.lowBasin873EntryAssistWindowByPc || (root.lowBasin873EntryAssistWindowByPc = {}); byLowBasinPc[pcKey] = (byLowBasinPc[pcKey] || 0) + 1; if (!root.lowBasin873EntryAssistFirstWindowExact) { root.lowBasin873EntryAssistFirstWindowAt = now; root.lowBasin873EntryAssistFirstWindowExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lowBasin873EntryAssistFirstWindowGuestPc = pcKey; } const maxSeenPc5b1120 = Number(root.lowBasin873EntryAssistMaxSeenPc5b1120 || 0); if (pc5b1120 > maxSeenPc5b1120) { root.lowBasin873EntryAssistMaxSeenPc5b1120 = pc5b1120; root.lowBasin873EntryAssistMaxSeenExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lowBasin873EntryAssistMaxSeenGuestPc = pcKey; } } if (pc5b11dd > guardLowBasin873EntryAssistMaxPc5b11dd && !root.lowBasin873EntryAssistFirstAboveWindowExact) { root.lowBasin873EntryAssistFirstAboveWindowAt = now; root.lowBasin873EntryAssistFirstAboveWindowExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lowBasin873EntryAssistFirstAboveWindowGuestPc = pcKey; } if (lowBasinPcAllowed && lowBasinWindow && lowBasinHitLimitOpen) { const assistReason = lowBasinPcExact ? "pcguard-low-basin-873-entry-assist" : "pcguard-low-basin-873-entry-assist-target-pc"; const budgetKey = String(guardLowBasin873EntryAssistBudget >>> 0); root.lowBasin873EntryAssistHits = (root.lowBasin873EntryAssistHits || 0) + 1; root.lowBasin873EntryAssistLastHitAt = now; root.lowBasin873EntryAssistLastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lowBasin873EntryAssistLastHitGuestPc = pcKey; root.lastReason = assistReason; root.lastBudget = guardLowBasin873EntryAssistBudget >>> 0; root.byReason[assistReason] = (root.byReason[assistReason] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; phaseRoot.twoStageHandoffPcGuardLowBasin873EntryAssistAt = now; phaseRoot.twoStageHandoffPcGuardLowBasin873EntryAssistExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffPcGuardLowBasin873EntryAssistGuestPc = pcKey; return guardLowBasin873EntryAssistBudget >>> 0; } if (lowBasinWindow || lowBasinPcAllowed) { let blockedReason = "max-hits"; if (!lowBasinPcAllowed) { blockedReason = "pc-miss"; } else if (!lowBasinWindow) { blockedReason = "window"; } root.lowBasin873EntryAssistBlocked = (root.lowBasin873EntryAssistBlocked || 0) + 1; root.lowBasin873EntryAssistLastBlockedAt = now; root.lowBasin873EntryAssistLastBlockedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lowBasin873EntryAssistLastBlockedGuestPc = pcKey; root.lowBasin873EntryAssistLastBlockedReason = blockedReason; const byBlocked = root.lowBasin873EntryAssistBlockedByReason || (root.lowBasin873EntryAssistBlockedByReason = {}); byBlocked[blockedReason] = (byBlocked[blockedReason] || 0) + 1; } } if (guardPc5b11ddPriorityCarryEnabled && guardPc5b11ddPriorityBudget > 0) { root.pc5b11ddPriorityChecks = (root.pc5b11ddPriorityChecks || 0) + 1; root.pc5b11ddPriorityLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.pc5b11ddPriorityLastGuestPc = pcKey; const pc5b11ddPriorityPcAllowed = guardPc5b11dd !== null && pc === guardPc5b11dd; const pc5b11ddPriorityActiveAllowed = !guardPc5b11ddPriorityRequireActive || phaseRoot.twoStageHandoffActive; const pc5b11ddPriorityWindow = pc5510e0 >= guardPc5b11ddPriorityMinPc5510e0 && (!guardPc5b11ddPriorityMaxPc5510e0 || pc5510e0 <= guardPc5b11ddPriorityMaxPc5510e0) && pc5b1120 >= guardPc5b11ddPriorityMinPc5b1120 && (!guardPc5b11ddPriorityMaxPc5b1120 || pc5b1120 <= guardPc5b11ddPriorityMaxPc5b1120) && pc5b11dd >= guardPc5b11ddPriorityMinPc5b11dd && (!guardPc5b11ddPriorityMaxPc5b11dd || pc5b11dd <= guardPc5b11ddPriorityMaxPc5b11dd); const pc5b11ddPriorityHitLimitOpen = !guardPc5b11ddPriorityMaxHits || Number(root.pc5b11ddPriorityHits || 0) < guardPc5b11ddPriorityMaxHits; root.pc5b11ddPriorityLastWindow = pc5b11ddPriorityWindow; root.pc5b11ddPriorityLastActiveAllowed = pc5b11ddPriorityActiveAllowed; if (pc5b11ddPriorityPcAllowed && pc5b11ddPriorityActiveAllowed && pc5b11ddPriorityWindow && pc5b11ddPriorityHitLimitOpen) { const priorityReason = "pcguard-5b11dd-priority-carry"; const budgetKey = String(guardPc5b11ddPriorityBudget >>> 0); root.pc5b11ddPriorityHits = (root.pc5b11ddPriorityHits || 0) + 1; root.pc5b11ddPriorityLastHitAt = now; root.pc5b11ddPriorityLastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.pc5b11ddPriorityLastHitGuestPc = pcKey; root.lastReason = priorityReason; root.lastBudget = guardPc5b11ddPriorityBudget >>> 0; root.byReason[priorityReason] = (root.byReason[priorityReason] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; phaseRoot.twoStageHandoffPcGuard5b11ddPriorityAt = now; phaseRoot.twoStageHandoffPcGuard5b11ddPriorityExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffPcGuard5b11ddPriorityGuestPc = pcKey; return guardPc5b11ddPriorityBudget >>> 0; } if (pc5b11ddPriorityPcAllowed || pc5b11ddPriorityWindow) { root.pc5b11ddPriorityBlocked = (root.pc5b11ddPriorityBlocked || 0) + 1; root.pc5b11ddPriorityLastBlockedAt = now; root.pc5b11ddPriorityLastBlockedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.pc5b11ddPriorityLastBlockedGuestPc = pcKey; root.pc5b11ddPriorityLastBlockedReason = !pc5b11ddPriorityPcAllowed ? "pc-miss" : !pc5b11ddPriorityActiveAllowed ? "inactive" : !pc5b11ddPriorityWindow ? "window" : "max-hits"; } } const stage1CapDrivePcAllowed = !guardStage1CapDrivePcOnly || (guardPc5b1120 !== null && pc === guardPc5b1120); const stage1CapDriveStage1ReleaseAllowed = guardStage1CapDriveAllowStage1ReleaseContinue && !!stage1ReleaseContinueForTransitionAssist && !!stage1ReleaseContinueForTransitionAssist.active && (!guardStage1CapDriveStage1ReleaseTargetDrainOnly || !!stage1ReleaseContinueForTransitionAssist.lastTargetDrainActive || !!stage1ReleaseContinueForTransitionAssist.targetDrainLatched); const postTransitionRunForCapDrive = phaseRoot.twoStageHandoffStage1ReleasePostTransitionRun; const postTransitionCapDrivePcAllowed = !guardPostTransitionCapDrivePcOnly || (guardPc5b1120 !== null && pc === guardPc5b1120); const postTransitionCapDriveAllowed = guardPostTransitionCapDriveEnabled && !!postTransitionRunForCapDrive && !!postTransitionRunForCapDrive.active && postTransitionRunForCapDrive.lastInWindow !== 0; const postTransitionCapDriveObserved = guardPostTransitionCapDriveEnabled && !!postTransitionRunForCapDrive; if (postTransitionCapDriveObserved) { root.postTransitionCapDriveChecks = (root.postTransitionCapDriveChecks || 0) + 1; root.postTransitionCapDriveLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postTransitionCapDriveLastGuestPc = pcKey; root.postTransitionCapDriveLastActive = postTransitionCapDriveAllowed; } const transitionAssistSuppressesStage1CapDrive = guardPc5b11ddTransitionAssistEnabled && guardPc5b11ddTransitionAssistSuppressStage1CapDrive && (phaseRoot.twoStageHandoffActive || transitionAssistStage1ReleaseAllowed) && pc5510e0 >= guardPc5b11ddTransitionAssistMinPc5510e0 && (!guardPc5b11ddTransitionAssistMaxPc5510e0 || pc5510e0 <= guardPc5b11ddTransitionAssistMaxPc5510e0) && pc5b1120 >= guardPc5b11ddTransitionAssistMinPc5b1120 && (!guardPc5b11ddTransitionAssistMaxPc5b1120 || pc5b1120 <= guardPc5b11ddTransitionAssistMaxPc5b1120) && pc5b11dd >= guardPc5b11ddTransitionAssistMinPc5b11dd && (!guardPc5b11ddTransitionAssistMaxPc5b11dd || pc5b11dd <= guardPc5b11ddTransitionAssistMaxPc5b11dd); if (transitionAssistSuppressesStage1CapDrive && stage1CapDrivePcAllowed) { root.stage1CapDriveSuppressedBy5b11ddTransition = (root.stage1CapDriveSuppressedBy5b11ddTransition || 0) + 1; root.stage1CapDriveSuppressedBy5b11ddTransitionExact = { pc5510e0, pc5b1120, pc5b11dd }; root.stage1CapDriveSuppressedBy5b11ddTransitionGuestPc = pcKey; } if (guardStage1CapDriveEnabled && guardStage1CapDriveBudget > 0 && !transitionAssistSuppressesStage1CapDrive && (phaseRoot.twoStageHandoffActive || stage1CapDriveStage1ReleaseAllowed) && Number(phaseRoot.twoStageHandoffStage1Skips || 0) >= guardStage1CapDriveMinSkips && stage1CapDrivePcAllowed && pc5b1120 >= guardStage1CapDriveMinPc5b1120 && pc5b1120 < guardStage1CapDriveTargetPc5b1120 && pc5b11dd >= guardStage1CapDriveMinPc5b11dd && pc5b11dd <= guardStage1CapDriveMaxPc5b11dd) { const driveReason = "pcguard-stage1-cap-drive"; const budgetKey = String(guardStage1CapDriveBudget >>> 0); root.stage1CapDriveHits = (root.stage1CapDriveHits || 0) + 1; if (stage1CapDriveStage1ReleaseAllowed && !phaseRoot.twoStageHandoffActive) { root.stage1CapDriveStage1ReleaseHits = (root.stage1CapDriveStage1ReleaseHits || 0) + 1; root.stage1CapDriveStage1ReleaseLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.stage1CapDriveStage1ReleaseLastGuestPc = pcKey; } root.stage1CapDriveLastAt = now; root.stage1CapDriveLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.stage1CapDriveLastGuestPc = pcKey; root.lastReason = driveReason; root.lastBudget = guardStage1CapDriveBudget >>> 0; root.byReason[driveReason] = (root.byReason[driveReason] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; phaseRoot.twoStageHandoffStage = driveReason; phaseRoot.twoStageHandoffPcGuardStage1CapDriveAt = now; phaseRoot.twoStageHandoffPcGuardStage1CapDriveExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffPcGuardStage1CapDriveGuestPc = pcKey; return guardStage1CapDriveBudget >>> 0; } if (guardPostTransitionCapDriveEnabled && guardPostTransitionCapDriveBudget > 0 && postTransitionCapDriveAllowed && postTransitionCapDrivePcAllowed && pc5510e0 >= guardPostTransitionCapDriveMinPc5510e0 && (!guardPostTransitionCapDriveMaxPc5510e0 || pc5510e0 <= guardPostTransitionCapDriveMaxPc5510e0) && pc5b1120 >= guardPostTransitionCapDriveMinPc5b1120 && pc5b1120 < guardPostTransitionCapDriveTargetPc5b1120 && pc5b11dd >= guardPostTransitionCapDriveMinPc5b11dd && pc5b11dd <= guardPostTransitionCapDriveMaxPc5b11dd) { const driveReason = "pcguard-post-transition-cap-drive"; const budgetKey = String(guardPostTransitionCapDriveBudget >>> 0); root.postTransitionCapDriveHits = (root.postTransitionCapDriveHits || 0) + 1; root.postTransitionCapDriveLastAt = now; root.postTransitionCapDriveLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postTransitionCapDriveLastGuestPc = pcKey; root.lastReason = driveReason; root.lastBudget = guardPostTransitionCapDriveBudget >>> 0; root.byReason[driveReason] = (root.byReason[driveReason] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; phaseRoot.twoStageHandoffStage = driveReason; phaseRoot.twoStageHandoffPcGuardPostTransitionCapDriveAt = now; phaseRoot.twoStageHandoffPcGuardPostTransitionCapDriveExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffPcGuardPostTransitionCapDriveGuestPc = pcKey; return guardPostTransitionCapDriveBudget >>> 0; } else if (postTransitionCapDriveObserved && (postTransitionCapDriveAllowed || postTransitionCapDrivePcAllowed)) { root.postTransitionCapDriveBlocked = (root.postTransitionCapDriveBlocked || 0) + 1; root.postTransitionCapDriveLastBlockedAt = now; root.postTransitionCapDriveLastBlockedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postTransitionCapDriveLastBlockedGuestPc = pcKey; root.postTransitionCapDriveLastBlockedReason = !postTransitionCapDriveAllowed ? "inactive" : !postTransitionCapDrivePcAllowed ? "pc-miss" : pc5510e0 < guardPostTransitionCapDriveMinPc5510e0 ? "pc5510e0-min" : (guardPostTransitionCapDriveMaxPc5510e0 && pc5510e0 > guardPostTransitionCapDriveMaxPc5510e0) ? "pc5510e0-max" : pc5b1120 < guardPostTransitionCapDriveMinPc5b1120 ? "pc5b1120-min" : pc5b1120 >= guardPostTransitionCapDriveTargetPc5b1120 ? "target" : pc5b11dd < guardPostTransitionCapDriveMinPc5b11dd ? "pc5b11dd-min" : pc5b11dd > guardPostTransitionCapDriveMaxPc5b11dd ? "pc5b11dd-max" : "window"; } if (guardProgressCarryEnabled && guardProgressCarryBudget > 0) { root.progressCarryChecks = (root.progressCarryChecks || 0) + 1; root.progressCarryLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.progressCarryLastReason = reason; const preLatchProgress = !phaseRoot.twoStageHandoffActive && pc5b1120 >= guardPreLatchProgressMinPc5b1120 && pc5b1120 < guardPreLatchProgressTargetPc5b1120 && pc5b11dd >= guardPreLatchProgressMinPc5b11dd && pc5b11dd <= guardPreLatchProgressMaxPc5b11dd; const activeProgress = phaseRoot.twoStageHandoffActive && pc5b1120 >= guardActiveProgressMinPc5b1120 && pc5b1120 < guardActiveProgressTargetPc5b1120 && pc5b11dd >= guardActiveProgressMinPc5b11dd && pc5b11dd <= guardActiveProgressMaxPc5b11dd; const carryPcAllowed = !guardProgressCarryPcOnly || (guardPc5b1120 !== null && pc === guardPc5b1120) || (guardPc5b11dd !== null && pc === guardPc5b11dd); if ((preLatchProgress || activeProgress) && carryPcAllowed) { const progressReason = preLatchProgress ? "pcguard-prelatch-progress-carry" : "pcguard-active-progress-carry"; let carryAllowedByFiniteState = 1; if (guardProgressCarryProgressSensitive) { const stateKey = preLatchProgress ? "progressCarryPreLatchState" : "progressCarryActiveState"; const state = root[stateKey] || (root[stateKey] = { remaining: 0, }); const lastExact = state.lastExact || null; const progressed = !lastExact || pc5b1120 > Number(lastExact.pc5b1120 || 0) || pc5b11dd > Number(lastExact.pc5b11dd || 0); if (progressed) { state.progressHits = (state.progressHits || 0) + 1; state.remaining = Math.max(0, guardProgressCarryBurstLimit - 1); state.lastProgressAt = now; state.lastProgressExact = { pc5510e0, pc5b1120, pc5b11dd }; } else if (Number(state.remaining || 0) > 0) { state.remaining = Number(state.remaining || 0) - 1; state.repeatCarryHits = (state.repeatCarryHits || 0) + 1; } else { carryAllowedByFiniteState = 0; state.blockedHits = (state.blockedHits || 0) + 1; state.lastBlockedAt = now; state.lastBlockedExact = { pc5510e0, pc5b1120, pc5b11dd }; state.lastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.progressCarryFiniteBlocked = (root.progressCarryFiniteBlocked || 0) + 1; root.progressCarryFiniteLastBlockedReason = progressReason; root.progressCarryFiniteLastBlockedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.progressCarryFiniteLastBlockedGuestPc = pcKey; } state.lastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.progressCarryFiniteLastState = { phase: preLatchProgress ? "pre-latch" : "active", progressed, remaining: Number(state.remaining || 0), exact: { pc5510e0, pc5b1120, pc5b11dd }, }; } if (!carryAllowedByFiniteState) { root.progressCarryFiniteBypass = (root.progressCarryFiniteBypass || 0) + 1; } else { const budgetKey = String(guardProgressCarryBudget >>> 0); root.progressCarryHits = (root.progressCarryHits || 0) + 1; if (preLatchProgress) { root.preLatchProgressCarryHits = (root.preLatchProgressCarryHits || 0) + 1; } else { root.activeProgressCarryHits = (root.activeProgressCarryHits || 0) + 1; } root.lastReason = progressReason; root.lastBudget = guardProgressCarryBudget >>> 0; root.progressCarryLastHitAt = now; root.progressCarryLastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.progressCarryLastHitGuestPc = pcKey; root.progressCarryLastHitReason = reason; root.byReason[progressReason] = (root.byReason[progressReason] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; phaseRoot.twoStageHandoffPcGuardProgressCarryAt = now; phaseRoot.twoStageHandoffPcGuardProgressCarryExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffPcGuardProgressCarryReason = progressReason; phaseRoot.twoStageHandoffPcGuardProgressCarryGuestPc = pcKey; return guardProgressCarryBudget >>> 0; } } } if (phaseRoot.twoStageHandoffActive && guardReleaseWindowEnabled && guardReleaseWindowStateful) { root.releaseWindowStatefulChecks = (root.releaseWindowStatefulChecks || 0) + 1; if (inReleaseCounterWindow && !root.releaseWindowStatefulArmed) { root.releaseWindowStatefulArmed = 1; root.releaseWindowStatefulArmedAt = now; root.releaseWindowStatefulArmedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.releaseWindowStatefulArmedGuestPc = pcKey; root.releaseWindowStatefulArmedReason = reason; phaseRoot.twoStageHandoffPcGuardStatefulReleaseArmedAt = now; phaseRoot.twoStageHandoffPcGuardStatefulReleaseArmedExact = { pc5510e0, pc5b1120, pc5b11dd }; } else if (inReleaseCounterWindow) { root.releaseWindowStatefulLastArmedWindowAt = now; root.releaseWindowStatefulLastArmedWindowExact = { pc5510e0, pc5b1120, pc5b11dd }; } const armedExact = root.releaseWindowStatefulArmedExact || null; const armedPc5b1120 = armedExact ? Number(armedExact.pc5b1120 || 0) : guardReleaseMinPc5b1120; const statefulCanRelease = root.releaseWindowStatefulArmed && inReleasePc5510e0Window && pc5b1120 >= armedPc5b1120 && pc5b1120 <= guardReleaseStatefulMaxPc5b1120 && pc5b11dd >= guardReleaseStatefulMinPc5b11dd && pc5b11dd <= guardReleaseStatefulMaxPc5b11dd; if (statefulCanRelease) { root.releaseWindowStatefulHits = (root.releaseWindowStatefulHits || 0) + 1; root.releaseWindowStatefulAt = now; root.releaseWindowStatefulExact = { pc5510e0, pc5b1120, pc5b11dd }; root.releaseWindowStatefulGuestPc = pcKey; root.releaseWindowStatefulReason = reason; root.releaseWindowStatefulReleasedFromExact = armedExact; root.lastReason = "pcguard-stateful-release-window"; root.byReason["pcguard-stateful-release-window"] = (root.byReason["pcguard-stateful-release-window"] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; phaseRoot.twoStageHandoffActive = 0; phaseRoot.twoStageHandoffStage = "pcguard-stateful-release-window"; phaseRoot.twoStageHandoffPcGuardStatefulReleaseWindowAt = now; phaseRoot.twoStageHandoffPcGuardStatefulReleaseWindowExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffPcGuardStatefulReleaseWindowFromExact = armedExact; phaseRoot.twoStageHandoffPcGuardStatefulReleaseWindowReason = reason; phaseRoot.twoStageHandoffPcGuardStatefulReleaseWindowGuestPc = pcKey; if (guardPostStatefulReleaseDrainEnabled && (guardPostStatefulReleaseDrainChecks > 0 || guardPostStatefulReleaseDrainSticky)) { root.postStatefulReleaseDrainArms = (root.postStatefulReleaseDrainArms || 0) + 1; root.postStatefulReleaseDrainUntilCheck = root.checks + guardPostStatefulReleaseDrainChecks; root.postStatefulReleaseDrainStickyActive = !!guardPostStatefulReleaseDrainSticky; root.postStatefulReleaseDrainArmedAt = now; root.postStatefulReleaseDrainArmedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postStatefulReleaseDrainArmedGuestPc = pcKey; root.postStatefulReleaseDrainReleasedFromExact = armedExact; phaseRoot.twoStageHandoffPcGuardPostStatefulReleaseDrainArmedAt = now; phaseRoot.twoStageHandoffPcGuardPostStatefulReleaseDrainArmedExact = { pc5510e0, pc5b1120, pc5b11dd }; if (postStatefulReleaseDrainInWindow()) { const budgetKey = "0"; root.postStatefulReleaseDrainHits = (root.postStatefulReleaseDrainHits || 0) + 1; root.postStatefulReleaseDrainImmediateHits = (root.postStatefulReleaseDrainImmediateHits || 0) + 1; root.postStatefulReleaseDrainLastHitAt = now; root.postStatefulReleaseDrainLastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postStatefulReleaseDrainLastHitGuestPc = pcKey; root.lastReason = "pcguard-post-stateful-release-drain"; root.lastBudget = 0; root.byReason["pcguard-post-stateful-release-drain"] = (root.byReason["pcguard-post-stateful-release-drain"] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; return 0; } } if (guardPostStatefulReleasePulseEnabled && guardPostStatefulReleasePulseBudget > 0 && guardPostStatefulReleasePulseChecks > 0) { root.postStatefulReleasePulseArms = (root.postStatefulReleasePulseArms || 0) + 1; root.postStatefulReleasePulseUntilCheck = root.checks + guardPostStatefulReleasePulseChecks; root.postStatefulReleasePulseArmedAt = now; root.postStatefulReleasePulseArmedExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postStatefulReleasePulseArmedGuestPc = pcKey; root.postStatefulReleasePulseReleasedFromExact = armedExact; phaseRoot.twoStageHandoffPcGuardPostStatefulReleasePulseArmedAt = now; phaseRoot.twoStageHandoffPcGuardPostStatefulReleasePulseArmedExact = { pc5510e0, pc5b1120, pc5b11dd }; if (postStatefulReleasePulseInWindow()) { const budgetKey = String(guardPostStatefulReleasePulseBudget >>> 0); root.postStatefulReleasePulseHits = (root.postStatefulReleasePulseHits || 0) + 1; root.postStatefulReleasePulseImmediateHits = (root.postStatefulReleasePulseImmediateHits || 0) + 1; root.postStatefulReleasePulseLastHitAt = now; root.postStatefulReleasePulseLastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.postStatefulReleasePulseLastHitGuestPc = pcKey; root.lastReason = "pcguard-post-stateful-release-pulse"; root.lastBudget = guardPostStatefulReleasePulseBudget >>> 0; root.byReason["pcguard-post-stateful-release-pulse"] = (root.byReason["pcguard-post-stateful-release-pulse"] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; return guardPostStatefulReleasePulseBudget >>> 0; } } return 0; } root.releaseWindowStatefulLastMissAt = now; root.releaseWindowStatefulLastMissExact = { pc5510e0, pc5b1120, pc5b11dd }; root.releaseWindowStatefulLastMissReason = reason; } if (phaseRoot.twoStageHandoffActive && guardReleaseWindowEnabled && inReleasePc5510e0Window && inReleaseCounterWindow) { root.releaseWindowChecks = (root.releaseWindowChecks || 0) + 1; root.releaseWindowHits = (root.releaseWindowHits || 0) + 1; root.releaseWindowAt = now; root.releaseWindowExact = { pc5510e0, pc5b1120, pc5b11dd }; root.releaseWindowGuestPc = pcKey; root.releaseWindowReason = reason; root.lastReason = "pcguard-release-window"; root.byReason["pcguard-release-window"] = (root.byReason["pcguard-release-window"] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; phaseRoot.twoStageHandoffActive = 0; phaseRoot.twoStageHandoffStage = "pcguard-release-window"; phaseRoot.twoStageHandoffPcGuardReleaseWindowAt = now; phaseRoot.twoStageHandoffPcGuardReleaseWindowExact = { pc5510e0, pc5b1120, pc5b11dd }; phaseRoot.twoStageHandoffPcGuardReleaseWindowReason = reason; phaseRoot.twoStageHandoffPcGuardReleaseWindowGuestPc = pcKey; return 0; } else if (guardReleaseWindowEnabled) { root.releaseWindowChecks = (root.releaseWindowChecks || 0) + 1; root.releaseWindowLastMissAt = now; root.releaseWindowLastMissExact = { pc5510e0, pc5b1120, pc5b11dd }; root.releaseWindowLastMissReason = reason; } if (phaseRoot.twoStageHandoffActive && (reason === "pc5b1120-guard" || reason === "pc5b11dd-guard")) { const budgetKey = String(guardBudget >>> 0); root.hits++; root.lastReason = reason; root.lastBudget = guardBudget >>> 0; root.lastAt = now; root.lastHitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.byReason[reason] = (root.byReason[reason] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1; return guardBudget >>> 0; } note(reason); } } if (phaseEnabled) { const pc = toU64(guest_pc); const target = parseU64( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PC || "0x7ff8856867d0"); const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const root = stats.pc56867d0PhaseSameTbBudget || (stats.pc56867d0PhaseSameTbBudget = { checks: 0, hits: 0, misses: 0, byReason: {}, byBudget: {}, }); const note = reason => { root.misses++; root.lastReason = reason; root.byReason[reason] = (root.byReason[reason] || 0) + 1; }; if (target !== null && pc === target) { const numberEnv = (name, fallback) => { const raw = Number(env[name]); return Number.isFinite(raw) ? raw : fallback; }; const minReturns = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MIN_RETURNS", 2048)); const maxReturns = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MAX_RETURNS", 4096)); const minPc5510e0 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MIN_PC5510E0", 0)); const maxPc5510e0 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MAX_PC5510E0", 0)); const minPc5b1120 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MIN_PC5B1120", 30000)); const maxPc5b1120 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MAX_PC5B1120", 0)); const minPc5b11dd = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MIN_PC5B11DD", 800)); const maxPc5b11dd = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MAX_PC5B11DD", 1398)); const phaseThreshold = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_HPET_DELTA_THRESHOLD", threshold)); const phaseBudget = Math.min(1000000, Math.max(0, Math.trunc( numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_BUDGET", 1)))); const releaseBudget = Math.min(1000000, Math.max(0, Math.trunc( numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_BUDGET", 0)))); const releaseMinReturns = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MIN_RETURNS", 4096)); const releaseMinPc5510e0 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MIN_PC5510E0", 0)); const releaseMaxPc5510e0 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MAX_PC5510E0", 42000)); const releaseMinPc5b1120 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MIN_PC5B1120", 60000)); const releaseMaxPc5b1120 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MAX_PC5B1120", 0)); const releaseMinPc5b11dd = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MIN_PC5B11DD", 1136)); const releaseMaxPc5b11dd = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MAX_PC5B11DD", 1399)); const releaseCooldownChecks = Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_COOLDOWN_CHECKS", 0))); const releaseCooldownMs = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_COOLDOWN_MS", 0)); const releaseCooldownBudget = Math.min(1000000, Math.max(0, Math.trunc( numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_COOLDOWN_BUDGET", phaseBudget)))); const releaseCooldownRecheckWindow = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_COOLDOWN_RECHECK_WINDOW || "")); const releaseCooldownExitBudget = Math.min(1000000, Math.max(0, Math.trunc( numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_COOLDOWN_EXIT_BUDGET", 0)))); const progressBandEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_BAND || "")); const progressMinPc5510e0 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_MIN_PC5510E0", 0)); const progressMaxPc5510e0 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_MAX_PC5510E0", releaseMaxPc5510e0)); const progressMinPc5b1120 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_MIN_PC5B1120", 350000)); const progressTargetPc5b1120 = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_PC5B1120", 650000)); const progressMinPc5b11dd = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_MIN_PC5B11DD", releaseMaxPc5b11dd)); const progressMaxPc5b11dd = Math.max(0, numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_MAX_PC5B11DD", releaseMaxPc5b11dd)); const progressBudget = Math.min(1000000, Math.max(0, Math.trunc( numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_BUDGET", releaseBudget)))); const progressCooldownBudget = Math.min(1000000, Math.max(0, Math.trunc( numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_COOLDOWN_BUDGET", progressBudget || releaseCooldownBudget)))); const progressCooldownChecks = Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_COOLDOWN_CHECKS", releaseCooldownChecks))); const progressTargetClampEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_CLAMP || "")); const progressTargetHoldEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_HOLD || "")); const twoStageHandoffEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF || "")); const twoStageHandoffOnRelease = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_ON_RELEASE || "")); const progressTargetClampBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv( "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_CLAMP_BUDGET", Number(fallback_budget) >>> 0)))); const wasmTb = globalThis.__qemuWasm64WasmTbStats || {}; const exact = wasmTb.postdiffExactProbe || {}; const selected = stats.selectedPcLoopStats || {}; const byPc = selected.byPc || {}; const pc56 = byPc.pc56867d0 || {}; const returns = Number(pc56.returns || 0); const pc5510e0 = Number(exact.pc5510e0Enter || 0); const pc5b1120 = Number(exact.pc5b1120Enter || 0); const pc5b11dd = Number(exact.pc5b11ddEnter || 0); root.checks++; root.lastGuestPc = "0x" + pc.toString(16); root.lastHpetDelta = hpetDelta; root.lastReturns = returns; root.lastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lastConfig = { minReturns, maxReturns, minPc5510e0, maxPc5510e0, minPc5b1120, maxPc5b1120, minPc5b11dd, maxPc5b11dd, phaseThreshold, phaseBudget, releaseBudget, releaseMinReturns, releaseMinPc5510e0, releaseMaxPc5510e0, releaseMinPc5b1120, releaseMaxPc5b1120, releaseMinPc5b11dd, releaseMaxPc5b11dd, releaseCooldownChecks, releaseCooldownMs, releaseCooldownBudget, releaseCooldownRecheckWindow, releaseCooldownExitBudget, progressBandEnabled, progressMinPc5510e0, progressMaxPc5510e0, progressMinPc5b1120, progressTargetPc5b1120, progressMinPc5b11dd, progressMaxPc5b11dd, progressBudget, progressCooldownBudget, progressCooldownChecks, progressTargetClampEnabled, progressTargetHoldEnabled, twoStageHandoffEnabled, twoStageHandoffOnRelease, progressTargetClampBudget, }; const releaseWindowExitReason = () => { if (returns < releaseMinReturns) { return "returns-min"; } if (pc5510e0 < releaseMinPc5510e0) { return "pc5510e0-min"; } if (releaseMaxPc5510e0 && pc5510e0 > releaseMaxPc5510e0) { return "pc5510e0-max"; } if (pc5b1120 < releaseMinPc5b1120) { return "pc5b1120-min"; } if (releaseMaxPc5b1120 && pc5b1120 > releaseMaxPc5b1120) { return "pc5b1120-max"; } if (pc5b11dd < releaseMinPc5b11dd) { return "pc5b11dd-min"; } if (releaseMaxPc5b11dd && pc5b11dd > releaseMaxPc5b11dd) { return "pc5b11dd-max"; } return ""; }; const releaseExitReason = releaseWindowExitReason(); const boundaryWindowSync = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_BOUNDARY_WINDOW_SYNC || "")); const boundaryReleaseBlocked = boundaryWindowSync && !!root.boundaryReleaseBlocked; const effectiveReleaseExitReason = boundaryReleaseBlocked ? `boundary-${String(root.boundaryReleaseBlockedReason || "blocked")}` : releaseExitReason; root.boundaryWindowSync = boundaryWindowSync; root.lastBoundaryReleaseBlocked = boundaryReleaseBlocked; const progressBandActive = progressBandEnabled && !effectiveReleaseExitReason && pc5510e0 >= progressMinPc5510e0 && (!progressMaxPc5510e0 || pc5510e0 <= progressMaxPc5510e0) && pc5b1120 >= progressMinPc5b1120 && (!progressTargetPc5b1120 || pc5b1120 < progressTargetPc5b1120) && pc5b11dd >= progressMinPc5b11dd && (!progressMaxPc5b11dd || pc5b11dd <= progressMaxPc5b11dd); const progressTargetClampActive = progressTargetClampEnabled && !effectiveReleaseExitReason && progressTargetPc5b1120 > 0 && pc5510e0 >= progressMinPc5510e0 && (!progressMaxPc5510e0 || pc5510e0 <= progressMaxPc5510e0) && pc5b1120 >= progressTargetPc5b1120 && pc5b11dd >= progressMinPc5b11dd && (!progressMaxPc5b11dd || pc5b11dd <= progressMaxPc5b11dd); if (progressBandEnabled) { root.progressBandChecks = (root.progressBandChecks || 0) + 1; root.progressBandLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.progressBandLastReturns = returns; root.progressBandLastActive = progressBandActive; if (progressBandActive) { root.progressBandActive = (root.progressBandActive || 0) + 1; } } if (progressTargetClampEnabled) { root.progressTargetClampChecks = (root.progressTargetClampChecks || 0) + 1; root.progressTargetClampLastExact = { pc5510e0, pc5b1120, pc5b11dd }; root.progressTargetClampLastReturns = returns; root.progressTargetClampLastActive = progressTargetClampActive; } if (progressTargetClampActive) { const budgetKey = String(progressTargetClampBudget >>> 0); root.progressTargetClampHits = (root.progressTargetClampHits || 0) + 1; root.releaseCooldownUntilCheck = 0; root.releaseCooldownUntilMs = 0; root.progressTargetClampDisarms = (root.progressTargetClampDisarms || 0) + 1; root.active = 1; root.lastReason = "progress-target-clamp"; root.lastBudget = progressTargetClampBudget >>> 0; root.lastAt = now; root.lastProgressTargetClampExact = { pc5510e0, pc5b1120, pc5b11dd }; if (progressTargetHoldEnabled) { root.progressTargetHoldActive = 1; root.progressTargetHoldAt = now; root.progressTargetHoldExact = { pc5510e0, pc5b1120, pc5b11dd }; root.progressTargetHoldReturns = returns; root.progressTargetHoldHits = (root.progressTargetHoldHits || 0) + 1; } if (twoStageHandoffEnabled) { root.twoStageHandoffActive = 1; root.twoStageHandoffStage = "target"; root.twoStageHandoffAt = now; root.twoStageHandoffExact = { pc5510e0, pc5b1120, pc5b11dd }; root.twoStageHandoffReturns = returns; root.twoStageHandoffTargetHits = (root.twoStageHandoffTargetHits || 0) + 1; } root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; return progressTargetClampBudget >>> 0; } const cooldownActive = releaseBudget > 0 && releaseCooldownBudget > 0 && ((Number(root.releaseCooldownUntilCheck || 0) >= root.checks) || (Number(root.releaseCooldownUntilMs || 0) > now)); if (cooldownActive) { if (releaseCooldownRecheckWindow && effectiveReleaseExitReason) { root.releaseCooldownDisarms = (root.releaseCooldownDisarms || 0) + 1; root.releaseCooldownUntilCheck = 0; root.releaseCooldownUntilMs = 0; root.lastReason = "release-cooldown-window-exit"; root.lastCooldownExitReason = effectiveReleaseExitReason; root.lastCooldownExitExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lastAt = now; if (releaseCooldownExitBudget > 0) { const budgetKey = String(releaseCooldownExitBudget >>> 0); root.cooldownExitBudgetHits = (root.cooldownExitBudgetHits || 0) + 1; root.active = 1; root.lastBudget = releaseCooldownExitBudget >>> 0; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; return releaseCooldownExitBudget >>> 0; } } else { const cooldownBudget = progressBandActive && progressCooldownBudget > 0 ? progressCooldownBudget : releaseCooldownBudget; const budgetKey = String(cooldownBudget >>> 0); root.cooldownHits = (root.cooldownHits || 0) + 1; root.active = 1; root.lastReason = progressBandActive ? "progress-band-cooldown" : "release-cooldown"; root.lastBudget = cooldownBudget >>> 0; root.lastAt = now; root.lastCooldownExact = { pc5510e0, pc5b1120, pc5b11dd }; root.lastCooldownUntilCheck = Number(root.releaseCooldownUntilCheck || 0); root.lastCooldownUntilMs = Number(root.releaseCooldownUntilMs || 0); if (progressBandActive) { root.progressBandCooldownHits = (root.progressBandCooldownHits || 0) + 1; root.lastProgressBandCooldownExact = { pc5510e0, pc5b1120, pc5b11dd }; } root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; return cooldownBudget >>> 0; } } const releaseEnabled = releaseBudget > 0 && !effectiveReleaseExitReason; if (releaseEnabled) { const activeReleaseBudget = progressBandActive && progressBudget > 0 ? progressBudget : releaseBudget; const budgetKey = String(activeReleaseBudget >>> 0); root.releaseHits = (root.releaseHits || 0) + 1; root.active = 1; root.lastReason = progressBandActive ? "progress-band" : "release"; root.lastBudget = activeReleaseBudget >>> 0; root.lastAt = now; root.lastReleaseExact = { pc5510e0, pc5b1120, pc5b11dd }; if (twoStageHandoffEnabled && twoStageHandoffOnRelease && !root.twoStageHandoffActive) { root.twoStageHandoffActive = 1; root.twoStageHandoffStage = progressBandActive ? "progress-band-release" : "release"; root.twoStageHandoffAt = now; root.twoStageHandoffExact = { pc5510e0, pc5b1120, pc5b11dd }; root.twoStageHandoffReturns = returns; root.twoStageHandoffReleaseHits = (root.twoStageHandoffReleaseHits || 0) + 1; } if (progressBandActive) { root.progressBandHits = (root.progressBandHits || 0) + 1; root.lastProgressBandExact = { pc5510e0, pc5b1120, pc5b11dd }; } const activeCooldownChecks = progressBandActive && progressCooldownChecks > 0 ? progressCooldownChecks : releaseCooldownChecks; if (activeCooldownChecks > 0) { root.releaseCooldownUntilCheck = root.checks + activeCooldownChecks; } if (releaseCooldownMs > 0) { root.releaseCooldownUntilMs = now + releaseCooldownMs; } if (activeCooldownChecks > 0 || releaseCooldownMs > 0) { root.releaseCooldownArms = (root.releaseCooldownArms || 0) + 1; } root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; return activeReleaseBudget >>> 0; } if (!phaseBudget) { note("budget-zero"); } else if (hpetDelta < phaseThreshold) { note("hpet"); } else if (returns < minReturns) { note("returns-min"); } else if (maxReturns && returns > maxReturns) { note("returns-max"); } else if (pc5510e0 < minPc5510e0) { note("pc5510e0-min"); } else if (maxPc5510e0 && pc5510e0 > maxPc5510e0) { note("pc5510e0-max"); } else if (pc5b1120 < minPc5b1120) { note("pc5b1120-min"); } else if (maxPc5b1120 && pc5b1120 > maxPc5b1120) { note("pc5b1120-max"); } else if (pc5b11dd < minPc5b11dd) { note("pc5b11dd-min"); } else if (maxPc5b11dd && pc5b11dd > maxPc5b11dd) { note("pc5b11dd-max"); } else { const budgetKey = String(phaseBudget >>> 0); root.hits++; root.active = 1; root.lastReason = "hit"; root.lastBudget = phaseBudget >>> 0; root.lastAt = now; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; return phaseBudget >>> 0; } } } if (!spec) { return Number(fallback_budget) >>> 0; } let ranges = globalThis.__qemuWasm64TcgPcSameTbLoopBudgetRanges; if (!ranges || ranges.spec !== String(spec)) { const parsed = []; for (const token of String(spec).split(/[;,]/)) { const part = token.trim(); if (!part) { continue; } const pieces = part.split(":"); if (pieces.length !== 2) { continue; } const rangeText = pieces[0].trim(); const budgetNum = Number(pieces[1].trim()); if (!Number.isFinite(budgetNum) || budgetNum < 0 || budgetNum > 1000000) { continue; } const dots = rangeText.split(".."); const low = parseU64(dots[0]); const high = parseU64(dots.length > 1 ? dots[1] : dots[0]); if (low === null || high === null || high < low) { continue; } parsed.push({ low, high, budget: Math.trunc(budgetNum) >>> 0, label: `${dots[0].trim()}..${(dots.length > 1 ? dots[1] : dots[0]).trim()}`, }); } ranges = { spec: String(spec), parsed }; globalThis.__qemuWasm64TcgPcSameTbLoopBudgetRanges = ranges; } if (!ranges.parsed.length) { return Number(fallback_budget) >>> 0; } const pc = toU64(guest_pc); for (const range of ranges.parsed) { if (pc < range.low || pc > range.high) { continue; } const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const root = stats.postInputPcSameTbLoopBudget || (stats.postInputPcSameTbLoopBudget = { hits: 0, byRange: {}, byBudget: {}, }); const budgetKey = String(range.budget >>> 0); root.hits++; root.active = 1; root.threshold = threshold; root.lastHpetDelta = hpetDelta; root.lastGuestPc = "0x" + pc.toString(16); root.lastBudget = range.budget >>> 0; root.lastRange = range.label; root.lastAt = now; root.byRange[range.label] = (root.byRange[range.label] || 0) + 1; root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1; return range.budget >>> 0; } return Number(fallback_budget) >>> 0; }
function wasm64_post_input_pc_force_tci_active(guest_pc) { const env = globalThis.__qemuWasm64Env || {}; const spec = env.QEMU_WASM64_TCG_POST_INPUT_PC_FORCE_TCI_RANGES || ""; if (!spec) { return 0; } const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); const now = Date.now(); if (!until || now > until) { return 0; } const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const thresholdRaw = Number( env.QEMU_WASM64_TCG_POST_INPUT_PC_FORCE_TCI_HPET_DELTA_THRESHOLD || 18); const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0 ? thresholdRaw : 18; if (hpetDelta < threshold) { return 0; } const toU64 = value => { if (typeof value === 'bigint') { return BigInt.asUintN(64, value); } const n = Number(value); if (!Number.isFinite(n)) { return 0n; } return BigInt.asUintN(64, BigInt(Math.trunc(n))); }; const parseU64 = text => { const s = String(text || "").trim(); if (!s) { return null; } try { return BigInt.asUintN(64, BigInt(s)); } catch { return null; } }; let ranges = globalThis.__qemuWasm64TcgPostInputPcForceTciRanges; if (!ranges || ranges.spec !== String(spec)) { const parsed = []; for (const token of String(spec).split(/[;,]/)) { const part = token.trim(); if (!part) { continue; } const dots = part.split(".."); const low = parseU64(dots[0]); const high = parseU64(dots.length > 1 ? dots[1] : dots[0]); if (low === null || high === null || high < low) { continue; } parsed.push({ low, high, label: `${dots[0].trim()}..${(dots.length > 1 ? dots[1] : dots[0]).trim()}`, }); } ranges = { spec: String(spec), parsed }; globalThis.__qemuWasm64TcgPostInputPcForceTciRanges = ranges; } if (!ranges.parsed.length) { return 0; } const pc = toU64(guest_pc); for (const range of ranges.parsed) { if (pc < range.low || pc > range.high) { continue; } const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const root = stats.postInputPcForceTci || (stats.postInputPcForceTci = { hits: 0, byRange: {}, }); root.hits++; root.active = 1; root.threshold = threshold; root.lastHpetDelta = hpetDelta; root.lastGuestPc = "0x" + pc.toString(16); root.lastRange = range.label; root.lastAt = now; root.byRange[range.label] = (root.byRange[range.label] || 0) + 1; return 1; } return 0; }
function wasm64_late_route_bucket_js_stats(tb_ptr,guest_pc,route,header_flags,helper_flags,counter,has_instance,observed_count,sample_stride) { let enabled = globalThis.__qemuWasm64TcgLateRouteBucketsEnabled; if (enabled === undefined) { const env = globalThis.__qemuWasm64Env || {}; enabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS || "")); globalThis.__qemuWasm64TcgLateRouteBucketsEnabled = !!enabled; const thresholdRaw = Number( env.QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS_HPET_DELTA_THRESHOLD || 18); globalThis.__qemuWasm64TcgLateRouteBucketsThreshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0 ? thresholdRaw : 18; const pageBitsRaw = Number( env.QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS_PAGE_BITS || 12); globalThis.__qemuWasm64TcgLateRouteBucketsPageBits = Number.isFinite(pageBitsRaw) && pageBitsRaw >= 8 && pageBitsRaw <= 20 ? pageBitsRaw | 0 : 12; const limitRaw = Number( env.QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS_LIMIT || 256); globalThis.__qemuWasm64TcgLateRouteBucketsLimit = Number.isFinite(limitRaw) && limitRaw > 0 ? Math.min(limitRaw | 0, 4096) : 256; const recentLimitRaw = Number( env.QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS_RECENT_LIMIT || 96); globalThis.__qemuWasm64TcgLateRouteBucketsRecentLimit = Number.isFinite(recentLimitRaw) && recentLimitRaw >= 0 ? Math.min(recentLimitRaw | 0, 2048) : 96; } if (!enabled) { return; } const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); const now = Date.now(); if (!until || now > until) { return; } const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const threshold = Number(globalThis.__qemuWasm64TcgLateRouteBucketsThreshold || 18); if (hpetDelta < threshold) { return; } const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const root = stats.lateRouteBuckets || (stats.lateRouteBuckets = { enabled: 1, observed: 0, sampled: 0, byRoute: {}, byGuestPage: {}, byRoutePage: {}, byGuestPc: {}, byRouteGuestPc: {}, byHelperClass: {}, byRouteHelperClass: {}, byHeaderFlags: {}, byCounterBucket: {}, byHasInstance: {}, byHpetDelta: {}, recent: [], }); const routeNames = [ 'unknown', 'force-tci', 'wasm-instance', 'tci-counter', 'tci-gc', 'instantiate-wasm', 'superblock', 'trace-runtime', 'tci-inner-force', 'tci-inner-counter', 'tci-inner-wasm-exit', 'tci-inner-trace-exit', ]; const helperAccessClassFromFlags = flags => { const value = Number(flags) >>> 0; if (!value) { return 'helper-free'; } const hasLoad = (value & 2) !== 0; const hasStore = (value & 4) !== 0; const hasOther = (value & 8) !== 0; if (hasLoad && !hasStore && !hasOther) { return 'load-mmu-only'; } if (hasStore && !hasLoad && !hasOther) { return 'store-mmu-only'; } if ((hasLoad || hasStore) && !hasOther) { return 'load-store-mmu-only'; } return 'mixed-or-other'; }; const toRawU64 = value => { if (typeof value === 'bigint') { return BigInt.asUintN(64, value); } const n = Number(value); if (!Number.isFinite(n)) { return 0n; } return BigInt.asUintN(64, BigInt(Math.trunc(n))); }; const toHex = value => '0x' + toRawU64(value).toString(16); const pageBits = Number(globalThis.__qemuWasm64TcgLateRouteBucketsPageBits || 12) | 0; const pageMaskBits = BigInt(pageBits); const pageHex = value => { const raw = toRawU64(value); return '0x' + ((raw >> pageMaskBits) << pageMaskBits).toString(16); }; const inc = (obj, key, limit) => { if (obj[key] === undefined && Object.keys(obj).length >= limit) { obj.__other__ = (obj.__other__ || 0) + 1; return; } obj[key] = (obj[key] || 0) + 1; }; const counterBucket = value => { const n = Number(value) | 0; if (n < 0) { return 'negative'; } if (n < 16) { return '0-15'; } if (n < 64) { return '16-63'; } if (n < 256) { return '64-255'; } return '256+'; }; const limit = Number(globalThis.__qemuWasm64TcgLateRouteBucketsLimit || 256) | 0; const observedRaw = typeof observed_count === 'bigint' ? Number(observed_count) : Number(observed_count); const stride = Number(sample_stride) >>> 0 || 1; const routeId = Number(route) >>> 0; const routeName = routeNames[routeId] || `route-${routeId}`; const pcHex = toHex(guest_pc); const page = pageHex(guest_pc); const helperClass = helperAccessClassFromFlags(helper_flags); const headerKey = String(Number(header_flags) >>> 0); const counterKey = counterBucket(counter); const instanceKey = has_instance ? 'instance-present' : 'no-instance'; root.observed = Number.isFinite(observedRaw) ? Math.max(Number(root.observed || 0), observedRaw) : Number(root.observed || 0); root.sampled++; root.threshold = threshold; root.pageBits = pageBits; root.stride = stride; root.lastAt = now; root.lastHpetDelta = hpetDelta; inc(root.byRoute, routeName, limit); inc(root.byGuestPage, page, limit); inc(root.byRoutePage, `${routeName}|${page}`, limit); inc(root.byGuestPc, pcHex, limit); inc(root.byRouteGuestPc, `${routeName}|${pcHex}`, limit); inc(root.byHelperClass, helperClass, limit); inc(root.byRouteHelperClass, `${routeName}|${helperClass}`, limit); inc(root.byHeaderFlags, headerKey, limit); inc(root.byCounterBucket, counterKey, limit); inc(root.byHasInstance, instanceKey, limit); inc(root.byHpetDelta, String(hpetDelta), limit); root.last = { route: routeName, routeId, guestPc: pcHex, guestPage: page, tbPtr: toHex(tb_ptr), helperAccessFlags: Number(helper_flags) >>> 0, helperAccessClass: helperClass, headerFlags: Number(header_flags) >>> 0, counter: Number(counter) | 0, hasInstance: !!has_instance, hpetDelta, at: now, }; const recentLimit = Number(globalThis.__qemuWasm64TcgLateRouteBucketsRecentLimit || 96) | 0; if (recentLimit > 0) { const tcg = globalThis.__qemuWasm64TcgStats || {}; root.recent.push({ ...root.last, entries: Number(tcg.entries || 0), exits: Number(tcg.exits || 0), schedules: Number(tcg.schedules || 0), timerProgress: Number(tcg.timerProgress || 0), guestTimerProgress: Number(tcg.guestTimerProgress || 0), }); while (root.recent.length > recentLimit) { root.recent.shift(); } } root.updatedAt = now; }
function wasm64_late_route_cstats_js_active(observed_count) { let enabled = globalThis.__qemuWasm64TcgLateRouteCStatsEnabled; if (enabled === undefined) { const env = globalThis.__qemuWasm64Env || {}; enabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_LATE_ROUTE_CSTATS || "")); globalThis.__qemuWasm64TcgLateRouteCStatsEnabled = !!enabled; const thresholdRaw = Number( env.QEMU_WASM64_TCG_LATE_ROUTE_CSTATS_HPET_DELTA_THRESHOLD || 18); globalThis.__qemuWasm64TcgLateRouteCStatsThreshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0 ? thresholdRaw : 18; } if (!enabled) { return 0; } const observedRaw = typeof observed_count === 'bigint' ? Number(observed_count) : Number(observed_count); const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const root = stats.lateRouteCStats || (stats.lateRouteCStats = { enabled: 1, observed: 0, activeRecords: 0, flushedRecords: 0, flushes: 0, checks: 0, byRoute: {}, byRouteHelperClass: {}, byHasInstance: {}, byCounterBucket: {}, byHpetDelta: {}, }); const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const threshold = Number(globalThis.__qemuWasm64TcgLateRouteCStatsThreshold || 18); const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); const now = Date.now(); const active = !!until && now <= until && hpetDelta >= threshold; root.enabled = 1; root.observed = Number.isFinite(observedRaw) ? Math.max(Number(root.observed || 0), observedRaw) : Number(root.observed || 0); root.checks = Number(root.checks || 0) + 1; root.threshold = threshold; root.lastHpetDelta = hpetDelta; root.active = active; root.lastCheckAt = now; return active ? 1 : 0; }
function wasm64_late_route_cstats_js_flush(observed_count,active_records,flush_count,flush_interval,counts_ptr) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const root = stats.lateRouteCStats || (stats.lateRouteCStats = { enabled: 1, observed: 0, activeRecords: 0, flushedRecords: 0, flushes: 0, checks: 0, byRoute: {}, byRouteHelperClass: {}, byHasInstance: {}, byCounterBucket: {}, byHpetDelta: {}, }); const routeNames = [ 'unknown', 'force-tci', 'wasm-instance', 'tci-counter', 'tci-gc', 'instantiate-wasm', 'superblock', 'trace-runtime', 'tci-inner-force', 'tci-inner-counter', 'tci-inner-wasm-exit', 'tci-inner-trace-exit', ]; const helperNames = [ 'helper-free', 'load-mmu-only', 'store-mmu-only', 'load-store-mmu-only', 'mixed-or-other', ]; const counterNames = [ 'negative', '0-15', '16-63', '64-255', '256+', ]; const add = (obj, key, value) => { const n = Number(value) >>> 0; if (!n) { return; } obj[key] = (obj[key] || 0) + n; }; const observedRaw = typeof observed_count === 'bigint' ? Number(observed_count) : Number(observed_count); const activeRaw = typeof active_records === 'bigint' ? Number(active_records) : Number(active_records); const flushRaw = typeof flush_count === 'bigint' ? Number(flush_count) : Number(flush_count); const base = Number(counts_ptr) >>> 2; const routeCount = routeNames.length; const helperCount = helperNames.length; let cursor = base; const version = HEAPU32[cursor++]; let flushed = 0; for (let route = 0; route < routeCount; route++) { const count = HEAPU32[cursor++]; flushed += count; add(root.byRoute, routeNames[route] || `route-${route}`, count); } for (let route = 0; route < routeCount; route++) { for (let helper = 0; helper < helperCount; helper++) { const count = HEAPU32[cursor++]; add(root.byRouteHelperClass, `${routeNames[route] || `route-${route}`}|${helperNames[helper]}`, count); } } add(root.byHasInstance, 'no-instance', HEAPU32[cursor++]); add(root.byHasInstance, 'instance-present', HEAPU32[cursor++]); for (let i = 0; i < counterNames.length; i++) { add(root.byCounterBucket, counterNames[i], HEAPU32[cursor++]); } const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); add(root.byHpetDelta, String(hpetDelta), flushed); root.enabled = 1; root.version = version; root.observed = Number.isFinite(observedRaw) ? Math.max(Number(root.observed || 0), observedRaw) : Number(root.observed || 0); root.activeRecords = Number.isFinite(activeRaw) ? Math.max(Number(root.activeRecords || 0), activeRaw) : Number(root.activeRecords || 0); root.flushedRecords = Number(root.flushedRecords || 0) + flushed; root.flushes = Number.isFinite(flushRaw) ? Math.max(Number(root.flushes || 0), flushRaw) : Number(root.flushes || 0) + 1; root.flushInterval = Number(flush_interval) >>> 0; root.lastFlushed = flushed; root.lastHpetDelta = hpetDelta; root.lastFlushAt = Date.now(); }
function wasm64_late_route_top_tb_js_stats(tb_ptr,guest_pc,count,route,helper_class,helper_flags,counter,requires_wasm,load_count,store_count,other_count,first_kind,last_kind,active_records,records,flush_count,capacity,import_name_ptr,import_name_size,wasm_size,qemu_ld_count,qemu_st_count,qemu_ld_size_mask,qemu_st_size_mask,qemu_ldst_sig_ptr,qemu_ldst_sig_len,qemu_ldst_sig_truncated) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const root = stats.lateRouteTopTB || (stats.lateRouteTopTB = { enabled: 1, byTb: {}, byPc: {}, recent: [], }); const ptrHex = value => { const raw = typeof value === 'bigint' ? value : BigInt(Math.trunc(Number(value) || 0)); return `0x${BigInt.asUintN(64, raw).toString(16)}`; }; const routeNames = [ 'unknown', 'force-tci', 'wasm-instance', 'tci-counter', 'tci-gc', 'instantiate-wasm', 'superblock', 'trace-runtime', 'tci-inner-force', 'tci-inner-counter', 'tci-inner-wasm-exit', 'tci-inner-trace-exit', ]; const helperNames = [ 'helper-free', 'load-mmu-only', 'store-mmu-only', 'load-store-mmu-only', 'mixed-or-other', ]; const helperKindNames = [ 'none', 'load-mmu', 'store-mmu', 'other', ]; const memory = new DataView(HEAP8.buffer); const nameBase = import_name_ptr ? bigintToI53Checked(import_name_ptr) : 0; const nameCount = import_name_ptr ? Math.max(0, Math.floor((Number(import_name_size) >>> 0) / 8)) : 0; const helperImportNames = []; const nameLimit = Math.min(nameCount, 16); for (let i = 0; i < nameLimit; i++) { const namePtr = memory.getBigInt64(nameBase + i * 8, 1); helperImportNames.push(namePtr ? UTF8ToString(bigintToI53Checked(namePtr)) : ""); } const helperNameSignature = helperImportNames.join('+') + (nameCount > nameLimit ? `+...${nameCount - nameLimit}` : ""); const qemuLdstSig = []; const sigBase = qemu_ldst_sig_ptr ? bigintToI53Checked(qemu_ldst_sig_ptr) : 0; const sigLen = Math.min(Number(qemu_ldst_sig_len) >>> 0, 16); const qemuSizeNames = ['8', '16', '32', '64', '128']; for (let i = 0; i < sigLen; i++) { const raw = memory.getBigUint64(sigBase + i * 8, 1); const kind = Number(raw & 0xffn); const mop = Number((raw >> 8n) & 0xffn); const addrReg = Number((raw >> 16n) & 0xffn); const auxReg = Number((raw >> 24n) & 0xffn); const offset = Number((raw >> 32n) & 0xffffffffn); const size = mop & 7; qemuLdstSig.push({ kind: kind === 1 ? 'ld' : kind === 2 ? 'st' : `kind-${kind}`, mop, size, sizeBits: qemuSizeNames[size] || String(size), addrReg, auxReg, offset, }); } const tbKey = ptrHex(tb_ptr); const pcKey = ptrHex(guest_pc); const hits = Number(count) >>> 0; const now = Date.now(); const routeName = routeNames[Number(route) >>> 0] || `route-${Number(route) >>> 0}`; const helperName = helperNames[Number(helper_class) >>> 0] || `helper-${Number(helper_class) >>> 0}`; const update = (map, key) => { const entry = map[key] || (map[key] = { count: 0, route: routeName, helperClass: helperName, helperAccessFlags: Number(helper_flags) >>> 0, requiresWasm: !!Number(requires_wasm), loadHelpers: Number(load_count) >>> 0, storeHelpers: Number(store_count) >>> 0, otherHelpers: Number(other_count) >>> 0, firstHelperKind: helperKindNames[Number(first_kind) >>> 0] || `kind-${Number(first_kind) >>> 0}`, lastHelperKind: helperKindNames[Number(last_kind) >>> 0] || `kind-${Number(last_kind) >>> 0}`, helperNameCount: nameCount, helperNames: helperImportNames, helperNameSignature, wasmSize: Number(wasm_size) >>> 0, qemuLdCount: Number(qemu_ld_count) >>> 0, qemuStCount: Number(qemu_st_count) >>> 0, qemuLdSizeMask: Number(qemu_ld_size_mask) >>> 0, qemuStSizeMask: Number(qemu_st_size_mask) >>> 0, qemuLdstSig, qemuLdstSigTruncated: !!Number(qemu_ldst_sig_truncated), }); entry.count += hits; entry.lastCount = hits; entry.helperNameCount = nameCount; entry.helperNames = helperImportNames; entry.helperNameSignature = helperNameSignature; entry.wasmSize = Number(wasm_size) >>> 0; entry.qemuLdCount = Number(qemu_ld_count) >>> 0; entry.qemuStCount = Number(qemu_st_count) >>> 0; entry.qemuLdSizeMask = Number(qemu_ld_size_mask) >>> 0; entry.qemuStSizeMask = Number(qemu_st_size_mask) >>> 0; entry.qemuLdstSig = qemuLdstSig; entry.qemuLdstSigTruncated = !!Number(qemu_ldst_sig_truncated); entry.counter = Number(counter) | 0; entry.updatedAt = now; return entry; }; const tbEntry = update(root.byTb, tbKey); const pcEntry = update(root.byPc, pcKey); root.enabled = 1; root.route = routeName; root.helperClass = helperName; root.capacity = Number(capacity) >>> 0; root.records = typeof records === 'bigint' ? Number(records) : Number(records); root.activeRecords = typeof active_records === 'bigint' ? Number(active_records) : Number(active_records); root.flushes = typeof flush_count === 'bigint' ? Number(flush_count) : Number(flush_count); root.last = { tb: tbKey, pc: pcKey, count: hits, route: routeName, helperClass: helperName, requiresWasm: !!Number(requires_wasm), loadHelpers: Number(load_count) >>> 0, storeHelpers: Number(store_count) >>> 0, otherHelpers: Number(other_count) >>> 0, firstHelperKind: tbEntry.firstHelperKind, lastHelperKind: pcEntry.lastHelperKind, helperNameCount: nameCount, helperNames: helperImportNames, helperNameSignature, wasmSize: Number(wasm_size) >>> 0, qemuLdCount: Number(qemu_ld_count) >>> 0, qemuStCount: Number(qemu_st_count) >>> 0, qemuLdSizeMask: Number(qemu_ld_size_mask) >>> 0, qemuStSizeMask: Number(qemu_st_size_mask) >>> 0, qemuLdstSig, qemuLdstSigTruncated: !!Number(qemu_ldst_sig_truncated), activeRecords: root.activeRecords, at: now, }; root.recent.push(root.last); while (root.recent.length > 64) { root.recent.shift(); } root.updatedAt = now; }
function wasm64_late_route_control_js_stats(route,helper_class,active_records,exits,min_active_records,exit_interval) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const root = stats.lateRouteControl || (stats.lateRouteControl = { enabled: 1, exits: 0, byRoute: {}, byHelperClass: {}, recent: [], }); const routeNames = [ 'unknown', 'force-tci', 'wasm-instance', 'tci-counter', 'tci-gc', 'instantiate-wasm', 'superblock', 'trace-runtime', 'tci-inner-force', 'tci-inner-counter', 'tci-inner-wasm-exit', 'tci-inner-trace-exit', ]; const helperNames = [ 'helper-free', 'load-mmu-only', 'store-mmu-only', 'load-store-mmu-only', 'mixed-or-other', ]; const routeName = routeNames[Number(route) >>> 0] || `route-${Number(route) >>> 0}`; const helperName = helperNames[Number(helper_class) >>> 0] || `helper-${Number(helper_class) >>> 0}`; const activeRaw = typeof active_records === 'bigint' ? Number(active_records) : Number(active_records); const exitsRaw = typeof exits === 'bigint' ? Number(exits) : Number(exits); const now = Date.now(); root.enabled = 1; root.exits++; root.totalExits = Number.isFinite(exitsRaw) ? Math.max(Number(root.totalExits || 0), exitsRaw) : Number(root.totalExits || 0); root.byRoute[routeName] = (root.byRoute[routeName] || 0) + 1; root.byHelperClass[helperName] = (root.byHelperClass[helperName] || 0) + 1; root.minActiveRecords = Number(min_active_records) >>> 0; root.exitInterval = Number(exit_interval) >>> 0; root.last = { route: routeName, helperClass: helperName, activeRecords: activeRaw, exits: exitsRaw, at: now, }; root.recent.push(root.last); while (root.recent.length > 64) { root.recent.shift(); } root.updatedAt = now; }
function wasm64_same_tb_loop_js_stats(tb_ptr,count,route,guest_pc,helper_flags) { const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const loops = Number(count) >>> 0; stats.sameTbLoopReturns = (stats.sameTbLoopReturns || 0) + 1; stats.sameTbLoopIterations = (stats.sameTbLoopIterations || 0) + loops; stats.sameTbLoopLast = loops; stats.sameTbLoopAt = Date.now(); const env = globalThis.__qemuWasm64Env || {}; if (!Number(env.QEMU_WASM64_TCG_SAME_TB_LOOP_PC_STATS || 0)) { return; } const ptrHex = value => { const raw = typeof value === 'bigint' ? value : BigInt(Math.trunc(Number(value) || 0)); const bigint = BigInt.asUintN(64, raw); return `0x${bigint.toString(16)}`; }; const helperAccessClassFromFlags = flags => { const value = Number(flags) >>> 0; if (!value) { return 'helper-free'; } const hasLoad = (value & 2) !== 0; const hasStore = (value & 4) !== 0; const hasOther = (value & 8) !== 0; if (hasLoad && !hasStore && !hasOther) { return 'load-mmu-only'; } if (hasStore && !hasLoad && !hasOther) { return 'store-mmu-only'; } if ((hasLoad || hasStore) && !hasOther) { return 'load-store-mmu-only'; } return 'mixed-or-other'; }; const root = stats.sameTbLoopPcStats || (stats.sameTbLoopPcStats = { enabled: 1, samples: 0, returns: 0, iterations: 0, unique: 0, droppedNewPc: 0, byGuestPc: {}, recent: [], }); const limitRaw = Number( env.QEMU_WASM64_TCG_SAME_TB_LOOP_PC_STATS_LIMIT || 64); const limit = Number.isFinite(limitRaw) && limitRaw > 0 ? limitRaw : 64; const guestPcHex = ptrHex(guest_pc); let entry = root.byGuestPc[guestPcHex]; if (!entry) { if (root.unique >= limit) { root.droppedNewPc = (root.droppedNewPc || 0) + 1; } else { entry = root.byGuestPc[guestPcHex] = { returns: 0, iterations: 0, maxLoops: 0, helperAccessFlags: Number(helper_flags) >>> 0, helperAccessClass: helperAccessClassFromFlags(helper_flags), tbPtr: ptrHex(tb_ptr), route: Number(route) >>> 0, }; root.unique++; } } root.samples++; root.returns++; root.iterations += loops; root.last = { guestPc: guestPcHex, tbPtr: ptrHex(tb_ptr), route: Number(route) >>> 0, loops, helperAccessFlags: Number(helper_flags) >>> 0, helperAccessClass: helperAccessClassFromFlags(helper_flags), at: Date.now(), }; if (entry) { entry.returns++; entry.iterations += loops; entry.maxLoops = Math.max(entry.maxLoops || 0, loops); entry.lastRoute = Number(route) >>> 0; entry.lastAt = root.last.at; entry.lastLoops = loops; } const hpet = globalThis.__qemuWasm64HpetStats || {}; const tcg = globalThis.__qemuWasm64TcgStats || {}; root.recent.push({ guestPc: guestPcHex, route: Number(route) >>> 0, loops, hpetDelta: Number(hpet.minPeriodOverrideCallbackDelta || 0), entries: Number(tcg.entries || 0), schedules: Number(tcg.schedules || 0), guestTimerProgress: Number(tcg.guestTimerProgress || 0), at: root.last.at, }); if (root.recent.length > 128) { root.recent.shift(); } root.updatedAt = root.last.at; }
function wasm64_selected_pc_loop_js_stats(count,route,guest_pc,helper_flags,tb_ptr,header_flags,counter,wasm_size,import_size,import_name_ptr,import_name_size,trace_exec_count,trace_direct_goto_count,trace_hot_count,trace_last_next_pc,superblock_chain_len,superblock_helper_flags,superblock_entry_call_count,load_imports,store_imports,other_imports,first_import_kind,last_import_kind) { const pcRaw = typeof guest_pc === 'bigint' ? guest_pc : BigInt(Math.trunc(Number(guest_pc) || 0)); const pc = BigInt.asUintN(64, pcRaw); let key = null; let hex = null; if (pc === 0x7df4495510e0n) { key = 'pc5510e0'; hex = '0x7df4495510e0'; } else if (pc === 0x7df4495b1120n) { key = 'pc5b1120'; hex = '0x7df4495b1120'; } else if (pc === 0x7df4495b11ban) { key = 'pc5b11ba'; hex = '0x7df4495b11ba'; } else if (pc === 0x7df4495b11cfn) { key = 'pc5b11cf'; hex = '0x7df4495b11cf'; } else if (pc === 0x7df4495b11ddn) { key = 'pc5b11dd'; hex = '0x7df4495b11dd'; } else if (pc === 0x7df4495b1210n) { key = 'pc5b1210'; hex = '0x7df4495b1210'; } else if (pc === 0x7df4495b1265n) { key = 'pc5b1265'; hex = '0x7df4495b1265'; } else if (pc === 0xfffff80030dd19c0n) { key = 'pc30dd19c0'; hex = '0xfffff80030dd19c0'; } else if (pc === 0x7ff8856867d0n) { key = 'pc56867d0'; hex = '0x7ff8856867d0'; } if (!key) { return; } const stats = globalThis.__qemuWasm64TcgStats || (globalThis.__qemuWasm64TcgStats = {}); const env = globalThis.__qemuWasm64Env || {}; const ptrHex = value => { const raw = typeof value === 'bigint' ? value : BigInt(Math.trunc(Number(value) || 0)); return '0x' + BigInt.asUintN(64, raw).toString(16); }; const helperAccessClassFromFlags = flags => { const value = Number(flags) >>> 0; if (!value) { return 'helper-free'; } const hasLoad = (value & 2) !== 0; const hasStore = (value & 4) !== 0; const hasOther = (value & 8) !== 0; if (hasLoad && !hasStore && !hasOther) { return 'load-mmu-only'; } if (hasStore && !hasLoad && !hasOther) { return 'store-mmu-only'; } if ((hasLoad || hasStore) && !hasOther) { return 'load-store-mmu-only'; } return 'mixed-or-other'; }; const importKindName = kind => { switch (Number(kind) >>> 0) { case 0: return 'none'; case 1: return 'load-mmu'; case 2: return 'store-mmu'; case 3: return 'other'; default: return `kind-${Number(kind) >>> 0}`; } }; const tbFingerprintEnabled = /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_SELECTED_PC_TB_FINGERPRINT || "")); const readImportNamesSample = () => { if (!tbFingerprintEnabled) { return undefined; } const bytes = Number(import_name_size) >>> 0; if (!import_name_ptr || !bytes) { return []; } const memory = new DataView(HEAP8.buffer); const count = Math.min(Math.floor(bytes / 8), 8); const base = bigintToI53Checked(import_name_ptr); const names = []; for (let i = 0; i < count; i++) { const namePtr = memory.getBigInt64(base + i * 8, 1); names.push(namePtr ? UTF8ToString(bigintToI53Checked(namePtr)) : null); } return names; }; const makeTbFingerprint = () => { if (!tbFingerprintEnabled) { return null; } return { tbPtr: ptrHex(tb_ptr), headerFlags: Number(header_flags) >>> 0, counter: Number(counter) | 0, wasmSize: Number(wasm_size) >>> 0, importSize: Number(import_size) >>> 0, importNameSize: Number(import_name_size) >>> 0, helperAccessClass: helperAccessClassFromFlags(helper_flags), importCounts: { loadMmu: Number(load_imports) >>> 0, storeMmu: Number(store_imports) >>> 0, other: Number(other_imports) >>> 0, }, importKinds: { first: importKindName(first_import_kind), last: importKindName(last_import_kind), }, importNamesSample: readImportNamesSample(), trace: { execCount: Number(trace_exec_count) >>> 0, directGotoCount: Number(trace_direct_goto_count) >>> 0, hotCount: Number(trace_hot_count) >>> 0, lastNextPc: ptrHex(trace_last_next_pc), }, superblock: { chainLen: Number(superblock_chain_len) >>> 0, helperAccessFlags: Number(superblock_helper_flags) >>> 0, helperAccessClass: helperAccessClassFromFlags(superblock_helper_flags), entryCallCount: Number(superblock_entry_call_count) >>> 0, }, }; }; const makeExactSnapshot = () => { const wasmTb = globalThis.__qemuWasm64WasmTbStats || {}; const exact = wasmTb.postdiffExactProbe || {}; return { pc5510e0: Number(exact.pc5510e0Enter || 0), pc5b1120: Number(exact.pc5b1120Enter || 0), pc5b11dd: Number(exact.pc5b11ddEnter || 0), }; }; const loops = Number(count) >>> 0; const now = Date.now(); const tbFingerprint = makeTbFingerprint(); const exactSnapshot = makeExactSnapshot(); const root = stats.selectedPcLoopStats || (stats.selectedPcLoopStats = { enabled: 1, samples: 0, returns: 0, iterations: 0, byPc: {}, trackedPcs: [], trail: [], }); if (!root.trackedPcs) { root.trackedPcs = []; } if (root.trackedPcs.indexOf(key) < 0) { root.trackedPcs.push(key); } let entry = root.byPc[key]; if (!entry) { entry = root.byPc[key] = { guestPc: hex, returns: 0, iterations: 0, maxLoops: 0, }; } if (!root.firstAt) { root.firstAt = now; } if (!entry.firstAt) { entry.firstAt = now; entry.firstRoute = Number(route) >>> 0; entry.firstLoops = loops; entry.firstExact = exactSnapshot; if (tbFingerprint) { entry.firstTb = tbFingerprint; } } root.samples++; root.returns++; root.iterations += loops; root.last = { key, guestPc: hex, route: Number(route) >>> 0, loops, helperAccessFlags: Number(helper_flags) >>> 0, exact: exactSnapshot, at: now, }; if (tbFingerprint) { root.last.tb = tbFingerprint; } root.updatedAt = now; root.lastAt = now; entry.returns++; entry.iterations += loops; entry.maxLoops = Math.max(entry.maxLoops || 0, loops); entry.lastRoute = Number(route) >>> 0; entry.lastLoops = loops; entry.lastAt = now; entry.lastExact = exactSnapshot; entry.helperAccessFlags = Number(helper_flags) >>> 0; if (tbFingerprint) { entry.lastTb = tbFingerprint; root.tbFingerprintEnabled = 1; } if (key === 'pc56867d0' && /^(1|1|on|yes)$/i.test(String( env.QEMU_WASM64_TCG_SELECTED_PC56867D0_CROSSING_STATS || ""))) { const parseThresholds = value => { const raw = String(value || "512,1024,1536,2048,4096"); const out = []; for (const part of raw.split(',')) { const item = Number(part.trim()); if (Number.isFinite(item) && item > 0) { out.push(Math.min(item, 0x7fffffff) >>> 0); } } return out.length ? [...new Set(out)].sort((a, b) => a - b) : [512, 1024, 1536, 2048, 4096]; }; const crossings = root.pc56867d0Crossings || (root.pc56867d0Crossings = {}); const thresholds = parseThresholds( env.QEMU_WASM64_TCG_SELECTED_PC56867D0_CROSSING_THRESHOLDS); const wasmTb = globalThis.__qemuWasm64WasmTbStats || {}; const exact = wasmTb.postdiffExactProbe || {}; const state = wasmTb.postdiffStateContract || {}; const hpet = globalThis.__qemuWasm64HpetStats || {}; const selectedLastAt = Number(root.lastAt || 0); const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0); const tailLastAt = Math.max(selectedLastAt, stateLastAt); const adaptive = globalThis.__qemuWasm64StateBoundaryAdaptiveBurst || {}; for (const threshold of thresholds) { const thresholdKey = String(threshold); if (entry.returns >= threshold && !crossings[thresholdKey]) { crossings[thresholdKey] = { at: now, threshold, returns: entry.returns, iterations: entry.iterations, route: Number(route) >>> 0, loops, helperAccessFlags: Number(helper_flags) >>> 0, entries: Number(stats.entries || 0), schedules: Number(stats.schedules || 0), guestTimerProgress: Number(stats.guestTimerProgress || 0), hpetDelta: Number(hpet.minPeriodOverrideCallbackDelta || 0), exact: { pc5510e0Enter: Number(exact.pc5510e0Enter || 0), pc5b1120Enter: Number(exact.pc5b1120Enter || 0), pc5b11ddEnter: Number(exact.pc5b11ddEnter || 0), }, tb: tbFingerprint, tail: { selectedLastAt, stateLastAt, tailLastAt, tailIdleMs: tailLastAt > 0 ? now - tailLastAt : 0, }, adaptive: { phase: String(adaptive.phase || ""), used: Number(adaptive.used || 0), totalUsed: Number(adaptive.totalUsed || 0), cooldown: Number(adaptive.cooldown || 0), cycles: Number(adaptive.cycles || 0), seenWindow: !!adaptive.seenWindow, firstPc5510e0: Number(adaptive.firstPc5510e0 || 0), firstPc5b1120: Number(adaptive.firstPc5b1120 || 0), firstPc5b11dd: Number(adaptive.firstPc5b11dd || 0), }, }; root.pc56867d0CrossingLast = crossings[thresholdKey]; } } } const intervalRaw = Number( env.QEMU_WASM64_TCG_SELECTED_PC_LOOP_TRAIL_INTERVAL_MS || 1000); const trailIntervalMs = Number.isFinite(intervalRaw) && intervalRaw >= 0 ? intervalRaw : 1000; const maxRaw = Number( env.QEMU_WASM64_TCG_SELECTED_PC_LOOP_TRAIL_MAX || 96); const trailMax = Math.max(1, Math.min(512, Number.isFinite(maxRaw) ? maxRaw : 96)); if (!root.lastTrailAt || now - root.lastTrailAt >= trailIntervalMs) { const compact = name => { const item = root.byPc[name]; return item ? { returns: item.returns, iterations: item.iterations, lastAt: item.lastAt, lastLoops: item.lastLoops, firstExact: item.firstExact, lastExact: item.lastExact, lastTb: item.lastTb ? { tbPtr: item.lastTb.tbPtr, counter: item.lastTb.counter, helperAccessClass: item.lastTb.helperAccessClass, importCounts: item.lastTb.importCounts, trace: item.lastTb.trace, } : undefined, } : null; }; const trailByPc = {}; for (const name of [ 'pc5510e0', 'pc5b1120', 'pc5b11ba', 'pc5b11cf', 'pc5b11dd', 'pc5b1210', 'pc5b1265', 'pc30dd19c0', 'pc56867d0' ]) { trailByPc[name] = compact(name); } root.trail.push({ at: now, key, route: Number(route) >>> 0, loops, returns: root.returns, iterations: root.iterations, entries: Number(stats.entries || 0), schedules: Number(stats.schedules || 0), guestTimerProgress: Number(stats.guestTimerProgress || 0), exact: exactSnapshot, byPc: trailByPc, }); root.lastTrailAt = now; while (root.trail.length > trailMax) { root.trail.shift(); root.trailDropped = (root.trailDropped || 0) + 1; } } }
function wasm64_trace_js_stats(from_tb,to_tb,source,hits,exec_count,direct_count,flags,min_hits) { const env = globalThis.__qemuWasm64Env || {}; const sourceNames = [ 'unknown', 'tci-goto-tb', 'tci-goto-ptr', 'wasm-next', ]; const ptrHex = value => { const bigint = typeof value === 'bigint' ? value : BigInt(Math.trunc(Number(value) || 0)); return '0x' + bigint.toString(16); }; const maxChains = Math.max(16, Math.min(4096, Number(env.QEMU_WASM64_TRACE_STATS_MAX_CHAINS || 256) || 256)); const sourceName = sourceNames[Number(source) >>> 0] || 'unknown'; const fromHex = ptrHex(from_tb); const toHex = ptrHex(to_tb); const stats = globalThis.__qemuWasm64TraceStats || (globalThis.__qemuWasm64TraceStats = { enabled: 1, samples: 0, hotSamples: 0, droppedChains: 0, maxHotCount: 0, minHits: Number(min_hits) >>> 0, bySource: {}, chains: {}, chainKeys: [], recent: [], }); const sample = { from: fromHex, to: toHex, source: sourceName, hits: Number(hits) >>> 0, execCount: Number(exec_count) >>> 0, directGotoCount: Number(direct_count) >>> 0, flags: Number(flags) >>> 0, helperBoundary: !!((Number(flags) >>> 0) & 2), at: Date.now(), }; const key = fromHex + '>' + toHex; let chain = stats.chains[key]; stats.samples++; stats.minHits = Number(min_hits) >>> 0; stats.bySource[sourceName] = (stats.bySource[sourceName] || 0) + 1; if (sample.hits >= stats.minHits) { stats.hotSamples++; } stats.maxHotCount = Math.max(stats.maxHotCount || 0, sample.hits); if (!chain) { if (stats.chainKeys.length < maxChains) { chain = stats.chains[key] = { from: fromHex, to: toHex, source: sourceName, samples: 0, }; stats.chainKeys.push(key); } else { stats.droppedChains++; } } if (chain) { chain.samples++; chain.hits = sample.hits; chain.execCount = sample.execCount; chain.directGotoCount = sample.directGotoCount; chain.flags = sample.flags; chain.helperBoundary = sample.helperBoundary; chain.updatedAt = sample.at; } stats.last = sample; stats.recent.push(sample); if (stats.recent.length > 128) { stats.recent.shift(); } stats.updatedAt = sample.at; }
function wasm64_trace_dispatch_js_stats(tbs,reason) { const reasonNames = [ 'unknown', 'max-tbs', 'no-instance', 'helper-boundary', 'host-event', 'exit', 'cold-chain', 'max-us', ]; const stats = globalThis.__qemuWasm64TraceStats || (globalThis.__qemuWasm64TraceStats = { enabled: 1, samples: 0, hotSamples: 0, droppedChains: 0, maxHotCount: 0, bySource: {}, chains: {}, chainKeys: [], recent: [], }); const name = reasonNames[Number(reason) >>> 0] || 'unknown'; const count = Number(tbs) >>> 0; stats.dispatches = (stats.dispatches || 0) + 1; stats.dispatchedTbs = (stats.dispatchedTbs || 0) + count; stats.maxDispatchTbs = Math.max(stats.maxDispatchTbs || 0, count); stats.dispatchByReason = stats.dispatchByReason || {}; stats.dispatchByReason[name] = (stats.dispatchByReason[name] || 0) + 1; stats.lastDispatch = { tbs: count, reason: name, at: Date.now() }; stats.updatedAt = stats.lastDispatch.at; }
function wasm64_trace_runtime_probe_js_stats(reason,flags,hits,has_instance) { const reasonNames = [ 'unknown', 'disabled', 'no-tb', 'helper-boundary-entry', 'cold-entry', 'no-next-entry', 'max-tbs-disabled', 'no-instance-entry', 'start', 'instantiated', 'post-input-disabled', ]; const stats = globalThis.__qemuWasm64TraceStats || (globalThis.__qemuWasm64TraceStats = { enabled: 1, samples: 0, hotSamples: 0, droppedChains: 0, maxHotCount: 0, bySource: {}, chains: {}, chainKeys: [], recent: [], }); const name = reasonNames[Number(reason) >>> 0] || 'unknown'; stats.runtimeProbeTotal = (stats.runtimeProbeTotal || 0) + 1; stats.runtimeProbeByReason = stats.runtimeProbeByReason || {}; stats.runtimeProbeByReason[name] = (stats.runtimeProbeByReason[name] || 0) + 1; stats.runtimeLastProbe = { reason: name, flags: Number(flags) >>> 0, hits: Number(hits) >>> 0, hasInstance: !!Number(has_instance), at: Date.now(), }; stats.updatedAt = stats.runtimeLastProbe.at; }
function wasm64_superblock_candidate_js_stats(reason,source,chain_len,helper_tb_count,import_tb_count,instantiated_tb_count,missing_instance_count,total_imports,unique_helpers,helper_overflow,wasm_bytes,entry_hits,min_hits,flags_mask) { const reasonNames = [ 'unknown', 'max-tbs', 'no-next', 'cold-chain', 'cycle', 'no-tb', ]; const sourceNames = [ 'unknown', 'tci-goto-tb', 'tci-goto-ptr', 'wasm-next', ]; const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.superblockCandidates || (stats.superblockCandidates = { enabled: 1, samples: 0, totalTbs: 0, totalWasmBytes: 0, totalImports: 0, totalUniqueHelpers: 0, totalHelperBoundaryTbs: 0, totalImportTbs: 0, totalInstantiatedTbs: 0, totalMissingInstanceTbs: 0, maxTbs: 0, maxUniqueHelpers: 0, maxImports: 0, byReason: {}, bySource: {}, byLength: {}, byUniqueHelpers: {}, byHelperTbCount: {}, byImportTbCount: {}, recent: [], }); const reasonName = reasonNames[Number(reason) >>> 0] || 'unknown'; const sourceName = sourceNames[Number(source) >>> 0] || 'unknown'; const len = Number(chain_len) >>> 0; const imports = Number(total_imports) >>> 0; const unique = Number(unique_helpers) >>> 0; const helperTbs = Number(helper_tb_count) >>> 0; const importTbs = Number(import_tb_count) >>> 0; const sample = { reason: reasonName, source: sourceName, tbs: len, helperTbs, noHelperTbs: len >= helperTbs ? len - helperTbs : 0, importTbs, noImportTbs: len >= importTbs ? len - importTbs : 0, instantiatedTbs: Number(instantiated_tb_count) >>> 0, missingInstanceTbs: Number(missing_instance_count) >>> 0, imports, uniqueHelpers: unique, helperOverflow: Number(helper_overflow) >>> 0, wasmBytes: Number(wasm_bytes) >>> 0, entryHits: Number(entry_hits) >>> 0, minHits: Number(min_hits) >>> 0, flagsMask: Number(flags_mask) >>> 0, at: Date.now(), }; const lengthKey = String(len); const uniqueKey = unique <= 4 ? String(unique) : unique <= 8 ? '5-8' : unique <= 16 ? '9-16' : unique <= 32 ? '17-32' : '33+'; const helperKey = String(helperTbs); const importTbKey = String(importTbs); const lengthEntry = root.byLength[lengthKey] || (root.byLength[lengthKey] = { samples: 0 }); const uniqueEntry = root.byUniqueHelpers[uniqueKey] || (root.byUniqueHelpers[uniqueKey] = { samples: 0 }); const helperEntry = root.byHelperTbCount[helperKey] || (root.byHelperTbCount[helperKey] = { samples: 0 }); const importTbEntry = root.byImportTbCount[importTbKey] || (root.byImportTbCount[importTbKey] = { samples: 0 }); root.samples++; root.totalTbs += len; root.totalWasmBytes += sample.wasmBytes; root.totalImports += imports; root.totalUniqueHelpers += unique; root.totalHelperBoundaryTbs += helperTbs; root.totalImportTbs += importTbs; root.totalInstantiatedTbs += sample.instantiatedTbs; root.totalMissingInstanceTbs += sample.missingInstanceTbs; root.maxTbs = Math.max(root.maxTbs || 0, len); root.maxUniqueHelpers = Math.max(root.maxUniqueHelpers || 0, unique); root.maxImports = Math.max(root.maxImports || 0, imports); root.byReason[reasonName] = (root.byReason[reasonName] || 0) + 1; root.bySource[sourceName] = (root.bySource[sourceName] || 0) + 1; lengthEntry.samples++; lengthEntry.imports = (lengthEntry.imports || 0) + imports; lengthEntry.uniqueHelpers = (lengthEntry.uniqueHelpers || 0) + unique; lengthEntry.wasmBytes = (lengthEntry.wasmBytes || 0) + sample.wasmBytes; uniqueEntry.samples++; uniqueEntry.tbs = (uniqueEntry.tbs || 0) + len; uniqueEntry.imports = (uniqueEntry.imports || 0) + imports; helperEntry.samples++; helperEntry.tbs = (helperEntry.tbs || 0) + len; helperEntry.uniqueHelpers = (helperEntry.uniqueHelpers || 0) + unique; importTbEntry.samples++; importTbEntry.tbs = (importTbEntry.tbs || 0) + len; importTbEntry.uniqueHelpers = (importTbEntry.uniqueHelpers || 0) + unique; importTbEntry.imports = (importTbEntry.imports || 0) + imports; root.last = sample; root.recent.push(sample); if (root.recent.length > 64) { root.recent.shift(); } root.updatedAt = sample.at; }
function wasm64_superblock_plan_js_stats(reason,source,chain_len,import_tb_count,instantiated_tb_count,missing_instance_count,total_imports,unique_helpers,helper_overflow,wasm_bytes,entry_hits,min_hits,max_tbs,max_unique_helpers,max_missing_tbs,max_imports,max_wasm_bytes) { const reasonNames = [ 'unknown', 'max-tbs', 'no-next', 'cold-chain', 'cycle', 'no-tb', 'unique-limit', 'missing-limit', 'import-limit', 'bytes-limit', 'store-helper-split', 'unknown-missing-helper-split', 'non-store-helper-split', 'store-helper-needs-checkpoint', 'store-helper-chain-limit', ]; const sourceNames = [ 'unknown', 'tci-goto-tb', 'tci-goto-ptr', 'wasm-next', ]; const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.superblockPlans || (stats.superblockPlans = { enabled: 1, samples: 0, multiTbSamples: 0, singleTbSamples: 0, emptySamples: 0, totalTbs: 0, totalWasmBytes: 0, totalImports: 0, totalUniqueHelpers: 0, totalImportTbs: 0, totalInstantiatedTbs: 0, totalMissingInstanceTbs: 0, maxObservedTbs: 0, maxObservedUniqueHelpers: 0, maxObservedImports: 0, byReason: {}, bySource: {}, byLength: {}, byUniqueHelpers: {}, byMissingTbs: {}, byImportTbCount: {}, recent: [], }); const reasonName = reasonNames[Number(reason) >>> 0] || 'unknown'; const sourceName = sourceNames[Number(source) >>> 0] || 'unknown'; const len = Number(chain_len) >>> 0; const imports = Number(total_imports) >>> 0; const unique = Number(unique_helpers) >>> 0; const missing = Number(missing_instance_count) >>> 0; const importTbs = Number(import_tb_count) >>> 0; const sample = { reason: reasonName, source: sourceName, tbs: len, importTbs, noImportTbs: len >= importTbs ? len - importTbs : 0, instantiatedTbs: Number(instantiated_tb_count) >>> 0, missingInstanceTbs: missing, imports, uniqueHelpers: unique, helperOverflow: Number(helper_overflow) >>> 0, wasmBytes: Number(wasm_bytes) >>> 0, entryHits: Number(entry_hits) >>> 0, minHits: Number(min_hits) >>> 0, limits: { maxTbs: Number(max_tbs) >>> 0, maxUniqueHelpers: Number(max_unique_helpers) >>> 0, maxMissingTbs: Number(max_missing_tbs) >>> 0, maxImports: Number(max_imports) >>> 0, maxWasmBytes: Number(max_wasm_bytes) >>> 0, }, at: Date.now(), }; const lengthKey = String(len); const uniqueKey = unique <= 4 ? String(unique) : unique <= 8 ? '5-8' : unique <= 16 ? '9-16' : unique <= 32 ? '17-32' : '33+'; const missingKey = String(missing); const importTbKey = String(importTbs); const lengthEntry = root.byLength[lengthKey] || (root.byLength[lengthKey] = { samples: 0 }); const uniqueEntry = root.byUniqueHelpers[uniqueKey] || (root.byUniqueHelpers[uniqueKey] = { samples: 0 }); const missingEntry = root.byMissingTbs[missingKey] || (root.byMissingTbs[missingKey] = { samples: 0 }); const importTbEntry = root.byImportTbCount[importTbKey] || (root.byImportTbCount[importTbKey] = { samples: 0 }); root.samples++; if (len >= 2) { root.multiTbSamples++; } else if (len === 1) { root.singleTbSamples++; } else { root.emptySamples++; } root.totalTbs += len; root.totalWasmBytes += sample.wasmBytes; root.totalImports += imports; root.totalUniqueHelpers += unique; root.totalImportTbs += importTbs; root.totalInstantiatedTbs += sample.instantiatedTbs; root.totalMissingInstanceTbs += missing; root.maxObservedTbs = Math.max(root.maxObservedTbs || 0, len); root.maxObservedUniqueHelpers = Math.max(root.maxObservedUniqueHelpers || 0, unique); root.maxObservedImports = Math.max(root.maxObservedImports || 0, imports); root.byReason[reasonName] = (root.byReason[reasonName] || 0) + 1; root.bySource[sourceName] = (root.bySource[sourceName] || 0) + 1; lengthEntry.samples++; lengthEntry.imports = (lengthEntry.imports || 0) + imports; lengthEntry.uniqueHelpers = (lengthEntry.uniqueHelpers || 0) + unique; lengthEntry.missingTbs = (lengthEntry.missingTbs || 0) + missing; lengthEntry.wasmBytes = (lengthEntry.wasmBytes || 0) + sample.wasmBytes; uniqueEntry.samples++; uniqueEntry.tbs = (uniqueEntry.tbs || 0) + len; uniqueEntry.imports = (uniqueEntry.imports || 0) + imports; uniqueEntry.missingTbs = (uniqueEntry.missingTbs || 0) + missing; missingEntry.samples++; missingEntry.tbs = (missingEntry.tbs || 0) + len; missingEntry.imports = (missingEntry.imports || 0) + imports; importTbEntry.samples++; importTbEntry.tbs = (importTbEntry.tbs || 0) + len; importTbEntry.uniqueHelpers = (importTbEntry.uniqueHelpers || 0) + unique; root.last = sample; root.recent.push(sample); if (root.recent.length > 64) { root.recent.shift(); } root.updatedAt = sample.at; }
function wasm64_superblock_build_js(reason,source,chain_len,tb_ptrs_begin,wasm_ptrs_begin,wasm_sizes_begin,guest_pcs_begin,import_ptrs_begin,import_sizes_begin,import_name_ptrs_begin,import_name_sizes_begin,missing_instance_count,total_imports,unique_helpers,wasm_bytes,entry_hits,min_hits,lookup_only,run_tbs_offset) { const reasonNames = [ 'unknown', 'max-tbs', 'no-next', 'cold-chain', 'cycle', 'no-tb', 'unique-limit', 'missing-limit', 'import-limit', 'bytes-limit', 'store-helper-split', 'unknown-missing-helper-split', 'non-store-helper-split', 'store-helper-needs-checkpoint', 'store-helper-chain-limit', ]; const sourceNames = [ 'unknown', 'tci-goto-tb', 'tci-goto-ptr', 'wasm-next', ]; const env = globalThis.__qemuWasm64Env || {}; const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.superblockBuilds || (stats.superblockBuilds = { enabled: 1, candidates: 0, attempted: 0, cacheHits: 0, skippedTooShort: 0, skippedAttemptLimit: 0, parseFail: 0, validateOk: 0, validateFail: 0, compileOk: 0, compileFail: 0, instantiateOk: 0, instantiateFail: 0, totalTbs: 0, totalInputWasmBytes: 0, totalFusedBytes: 0, totalValidateMs: 0, totalCompileMs: 0, totalInstantiateMs: 0, maxFusedBytes: 0, byOutcome: {}, byReason: {}, byLength: {}, recent: [], }); if (!root._cache) { Object.defineProperty(root, '_cache', { value: new Map(), enumerable: 0, }); } if (!root._funcMeta) { Object.defineProperty(root, '_funcMeta', { value: new Map(), enumerable: 0, }); } function asBool(value, fallback) { if (value === undefined || value === null || value === "") { return fallback; } return !/^(0|0|off|no)$/i.test(String(value)); } function parsePcRanges(raw) { const ranges = []; if (raw === undefined || raw === null || String(raw).trim() === "") { return ranges; } for (const part of String(raw).split(/[;,]/)) { const text = part.trim(); if (!text) { continue; } let pieces = text.split(".."); if (pieces.length !== 2) { pieces = text.split("-"); } if (pieces.length !== 2) { continue; } let low; let high; try { low = BigInt(pieces[0].trim()); high = BigInt(pieces[1].trim()); } catch { continue; } if (low <= high) { ranges.push({ low, high, text }); } } return ranges; } function findPcRangeMatch(pc, ranges) { if (!pc || !ranges.length) { return null; } let value; try { value = BigInt(pc); } catch { return null; } for (const range of ranges) { if (value >= range.low && value <= range.high) { return range; } } return null; } function normalizeGuestPcText(pc) { if (pc === undefined || pc === null || String(pc).trim() === "") { return "0x0"; } try { return `0x${BigInt(String(pc).trim()).toString(16)}`; } catch { return String(pc).trim().toLowerCase(); } } function moduleGuestPcSignature(pcs) { return (pcs || []).map(normalizeGuestPcText).join(">"); } function parseChainSignatures(raw) { const signatures = new Set(); if (raw === undefined || raw === null || String(raw).trim() === "") { return signatures; } for (const part of String(raw).split(";")) { const text = part.trim(); if (!text) { continue; } const pcs = text.split(/[>|,]/).map(item => item.trim()) .filter(Boolean); const signature = moduleGuestPcSignature(pcs); if (signature) { signatures.add(signature); } } return signatures; } const helperWeightStats = asBool( env.QEMU_WASM64_SUPERBLOCK_BUILD_HELPER_STATS, 0); const helperTraceEnabled = asBool( env.QEMU_WASM64_SUPERBLOCK_HELPER_TRACE, 0); const inlineCheckpointStatsEnabled = asBool( env.QEMU_WASM64_SUPERBLOCK_INLINE_CHECKPOINT_STATS, 0); const storeSafeOnly = asBool( env.QEMU_WASM64_SUPERBLOCK_EXEC_STORE_SAFE_ONLY, 0); const allowLoadMmuOnlyHelpers = asBool( env.QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_LOAD_MMU_ONLY_HELPERS, 0); const userLoadMmuOnlyCallLimit = Math.max(0, Math.min(1000000, Number(env.QEMU_WASM64_SUPERBLOCK_EXEC_USER_LOAD_MMU_ONLY_CALL_LIMIT || 0) || 0)); const denyModulePcRanges = parsePcRanges( env.QEMU_WASM64_SUPERBLOCK_EXEC_DENY_MODULE_PC_RANGES); const allowChainSignatures = parseChainSignatures( env.QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_CHAIN_SIGNATURES); const storeHelperCheckpoint = asBool(env.QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL, 0) || asBool(env.QEMU_WASM64_TCG_EXIT_AFTER_HELPER_CALL, 0); const disableAfterStoreHelper = asBool( env.QEMU_WASM64_SUPERBLOCK_DISABLE_AFTER_STORE_HELPER, 0); const exitAfterStoreHelper = asBool( env.QEMU_WASM64_SUPERBLOCK_EXIT_AFTER_STORE_HELPER, 0); function limitedKey(rootObj, key) { const maxKeys = Math.max(1, Math.min(2048, Number(env.QEMU_WASM64_SUPERBLOCK_BUILD_HELPER_STATS_MAX_KEYS || 256) || 256)); if (rootObj[key] || Object.keys(rootObj).length < maxKeys) { return key; } return '__overflow__'; } function bumpWeighted(rootObj, key, sample) { key = limitedKey(rootObj, key || 'unknown'); const entry = rootObj[key] || (rootObj[key] = { samples: 0, totalTbs: 0, totalImports: 0, totalUniqueHelpers: 0, totalWasmBytes: 0, totalEntryHits: 0, byOutcome: {}, byLength: {}, }); const outcome = sample.outcome || 'unknown'; const lengthKey = String(sample.tbs || 0); entry.samples++; entry.totalTbs += sample.tbs || 0; entry.totalImports += sample.imports || 0; entry.totalUniqueHelpers += sample.uniqueHelpers || 0; entry.totalWasmBytes += sample.wasmBytes || 0; entry.totalEntryHits += sample.entryHits || 0; entry.byOutcome[outcome] = (entry.byOutcome[outcome] || 0) + 1; entry.byLength[lengthKey] = (entry.byLength[lengthKey] || 0) + 1; entry.last = { outcome, tbs: sample.tbs || 0, imports: sample.imports || 0, uniqueHelpers: sample.uniqueHelpers || 0, entryHits: sample.entryHits || 0, at: sample.at, }; } function summarizeHelpers(modules) { const unique = new Map(); let totalHelperImports = 0; let helperTbCount = 0; let mmu = 0; let cc = 0; let simd = 0; let loadMmu = 0; let storeMmu = 0; let nonStore = 0; for (const mod of modules) { let tbHasHelper = 0; for (const rawName of mod.helperNames || []) { const name = rawName || 'unknown'; if (!name) { continue; } totalHelperImports++; tbHasHelper = 1; unique.set(name, (unique.get(name) || 0) + 1); const isStoreMmu = /^helper_st.*_mmu$/.test(name); const isLoadMmu = /^helper_ld.*_mmu$/.test(name); if (isStoreMmu) { storeMmu++; } else { nonStore++; } if (isLoadMmu) { loadMmu++; } if (/_mmu$|_mmu_|mmu/i.test(name)) { mmu++; } else if (/^cc_|cc_compute/i.test(name)) { cc++; } else if (/gvec|xmm|sse|mmx|pshuf|pack|punpck/i.test(name)) { simd++; } } if (tbHasHelper) { helperTbCount++; } } const names = Array.from(unique.keys()).sort(); const classes = []; if (mmu) { classes.push('mmu'); } if (cc) { classes.push('cc'); } if (simd) { classes.push('simd'); } if (classes.length === 0 && names.length) { classes.push('helper'); } let helperAccessClass = 'none'; if (names.length) { if (storeMmu && !nonStore) { helperAccessClass = 'store-mmu-only'; } else if (loadMmu && !storeMmu && nonStore === loadMmu) { helperAccessClass = 'load-mmu-only'; } else if (loadMmu && storeMmu) { helperAccessClass = 'load+store-mmu'; } else if (storeMmu) { helperAccessClass = 'store-mixed'; } else if (loadMmu) { helperAccessClass = 'load-mixed'; } else { helperAccessClass = classes.join('+') || 'helper'; } } return { helperClass: classes.join('+') || 'none', helperAccessClass, helperTbCount, totalHelperImports, mmuHelpers: mmu, loadMmuHelpers: loadMmu, storeMmuHelpers: storeMmu, nonStoreHelpers: nonStore, ccHelpers: cc, simdHelpers: simd, helperNames: names.slice(0, 8), helperNameOverflow: Math.max(0, names.length - 8), helperChainKey: names.slice(0, 8).join('|') || 'none', }; } function recordHelperWeights(sample) { if (!helperWeightStats || !sample.helperNames) { return; } const weights = root.helperWeights || (root.helperWeights = { byClass: {}, byHelper: {}, byChain: {}, }); bumpWeighted(weights.byClass, sample.helperClass || 'none', sample); bumpWeighted(weights.byChain, sample.helperChainKey || 'none', sample); for (const name of sample.helperNames) { bumpWeighted(weights.byHelper, name || 'unknown', sample); } if (sample.helperNameOverflow) { bumpWeighted(weights.byHelper, '__helper_name_overflow__', sample); } } function timingAggregate(map, key, totalMs, phases) { const entry = map[key] || (map[key] = { samples: 0, totalMs: 0, maxMs: 0, phases: {}, }); entry.samples++; entry.totalMs += totalMs; entry.maxMs = Math.max(entry.maxMs || 0, totalMs); for (const [name, ms] of Object.entries(phases)) { entry.phases[name] = (entry.phases[name] || 0) + ms; } return entry; } function recordTimingDetail(sample) { if (!timingDetailEnabled) { return; } timingMark('finalize'); const totalMs = performance.now() - timingStart; const phases = {}; for (const [name, ms] of Object.entries(timingPhases)) { phases[name] = Math.round(ms * 1000) / 1000; } sample.timingTotalMs = Math.round(totalMs * 1000) / 1000; sample.timingDetailMs = phases; const detail = root.timingDetail || (root.timingDetail = { enabled: 1, samples: 0, totalMs: 0, maxMs: 0, phases: {}, byOutcome: {}, byReason: {}, byLength: {}, recent: [], }); detail.samples++; detail.totalMs += totalMs; detail.maxMs = Math.max(detail.maxMs || 0, totalMs); for (const [name, ms] of Object.entries(timingPhases)) { detail.phases[name] = (detail.phases[name] || 0) + ms; } timingAggregate(detail.byOutcome, sample.outcome || 'unknown', totalMs, timingPhases); timingAggregate(detail.byReason, sample.reason || 'unknown', totalMs, timingPhases); timingAggregate(detail.byLength, String(sample.tbs || 0), totalMs, timingPhases); detail.last = { outcome: sample.outcome || 'unknown', reason: sample.reason || 'unknown', tbs: sample.tbs || 0, totalMs: sample.timingTotalMs, phases, at: sample.at, }; detail.recent.push(detail.last); if (detail.recent.length > 32) { detail.recent.shift(); } } function asyncifyStateName(state) { if (state === Asyncify.State.Normal) { return 'normal'; } if (state === Asyncify.State.Unwinding) { return 'unwinding'; } if (state === Asyncify.State.Rewinding) { return 'rewinding'; } return String(state); } function bumpCount(map, key) { map[key] = (map[key] || 0) + 1; } function createHelperTrace(sample) { if (!helperTraceEnabled) { return null; } return { key: sample.key || null, calls: 0, throws: 0, uChecks: 0, uZero: 0, uNonZero: 0, helperStopChecks: 0, helperStopHits: 0, retaddrMapped: 0, retaddrUnmapped: 0, ctxSnapshots: 0, ctxMissing: 0, ctxTbPtrChanged: 0, ctxDoInitChanged: 0, ctxRunTbsChanged: 0, byName: {}, asyncBefore: {}, asyncAfter: {}, byRetaddrTb: {}, byRetaddrWasmTb: {}, byCtxDoInitBefore: {}, byCtxDoInitAfter: {}, recent: [], }; } function traceHelperEvent(trace, event) { if (!trace) { return; } trace.recent.push(event); if (trace.recent.length > 32) { trace.recent.shift(); } trace.updatedAt = Date.now(); } function snapshotHelperTrace(trace) { if (!trace) { return null; } return { key: trace.key, calls: trace.calls, throws: trace.throws, uChecks: trace.uChecks, uZero: trace.uZero, uNonZero: trace.uNonZero, helperStopChecks: trace.helperStopChecks || 0, helperStopHits: trace.helperStopHits || 0, retaddrMapped: trace.retaddrMapped || 0, retaddrUnmapped: trace.retaddrUnmapped || 0, ctxSnapshots: trace.ctxSnapshots || 0, ctxMissing: trace.ctxMissing || 0, ctxTbPtrChanged: trace.ctxTbPtrChanged || 0, ctxDoInitChanged: trace.ctxDoInitChanged || 0, ctxRunTbsChanged: trace.ctxRunTbsChanged || 0, byName: { ...trace.byName }, asyncBefore: { ...trace.asyncBefore }, asyncAfter: { ...trace.asyncAfter }, byRetaddrTb: { ...trace.byRetaddrTb }, byRetaddrWasmTb: { ...trace.byRetaddrWasmTb }, byCtxDoInitBefore: { ...trace.byCtxDoInitBefore }, byCtxDoInitAfter: { ...trace.byCtxDoInitAfter }, recent: trace.recent.slice(-16), updatedAt: trace.updatedAt || null, }; } function u32(value) { const out = []; let v = Number(value) >>> 0; do { let b = v & 0x7f; v >>>= 7; if (v) { b |= 0x80; } out.push(b); } while (v); return out; } function i64(value) { const out = []; let v = BigInt(value); for (;;) { let b = Number(v & 0x7fn); v >>= 7n; const sign = (b & 0x40) !== 0; const done = (v === 0n && !sign) || (v === -1n && sign); if (!done) { b |= 0x80; } out.push(b); if (done) { return out; } } } function str(value) { const out = []; value = String(value); for (let i = 0; i < value.length; i++) { const c = value.charCodeAt(i); if (c < 0x80) { out.push(c); } else if (c < 0x800) { out.push(0xc0 | (c >> 6), 0x80 | (c & 0x3f)); } else { out.push(0xe0 | (c >> 12), 0x80 | ((c >> 6) & 0x3f), 0x80 | (c & 0x3f)); } } return [...u32(out.length), ...out]; } function section(id, payload) { return [id, ...u32(payload.length), ...payload]; } function vec(items) { const out = [...u32(items.length)]; for (const item of items) { out.push(...item); } return out; } function readU32(bytes, offset) { let value = 0; let shift = 0; let pos = offset; for (;;) { if (pos >= bytes.length) { throw new Error('truncated leb'); } const b = bytes[pos++]; value += (b & 0x7f) * Math.pow(2, shift); if ((b & 0x80) === 0) { return { value: value >>> 0, offset: pos }; } shift += 7; } } function copyLeb(body, state, out) { for (;;) { if (state.pos >= body.length) { throw new Error('truncated immediate'); } const b = body[state.pos++]; out.push(b); if ((b & 0x80) === 0) { return; } } } function copyMemarg(body, state, out) { copyLeb(body, state, out); copyLeb(body, state, out); } function typeKey(type) { return type.join(','); } function readAscii(bytes, start, size) { let out = ""; for (let i = 0; i < size; i++) { out += String.fromCharCode(bytes[start + i]); } return out; } function parseTypeEntry(bytes, offset) { let pos = offset; if (bytes[pos++] !== 0x60) { throw new Error('unsupported type form'); } let r = readU32(bytes, pos); pos = r.offset + r.value; r = readU32(bytes, pos); pos = r.offset + r.value; return pos; } function parseImportEntry(bytes, offset) { let pos = offset; let r = readU32(bytes, pos); const moduleStart = r.offset; pos = moduleStart + r.value; const module = readAscii(bytes, moduleStart, r.value); r = readU32(bytes, pos); const nameStart = r.offset; pos = nameStart + r.value; const name = readAscii(bytes, nameStart, r.value); const kind = bytes[pos++]; let typeIndex = null; if (kind === 0) { r = readU32(bytes, pos); typeIndex = r.value; pos = r.offset; } else if (kind === 2) { r = readU32(bytes, pos); const flags = r.value; pos = r.offset; r = readU32(bytes, pos); pos = r.offset; if (flags & 1) { r = readU32(bytes, pos); pos = r.offset; } } else { throw new Error(`unsupported import kind ${kind}`); } return { offset: pos, module, name, kind, typeIndex }; } function skipConstExpr(bytes, offset) { const state = { pos: offset }; for (;;) { if (state.pos >= bytes.length) { throw new Error('truncated const expr'); } const op = bytes[state.pos++]; if (op === 0x0b) { return state.pos; } else if (op === 0x23 || op === 0x41 || op === 0x42 || op === 0xd0) { const tmp = []; copyLeb(bytes, state, tmp); } else if (op === 0x43) { state.pos += 4; } else if (op === 0x44) { state.pos += 8; } else { throw new Error(`unsupported const expr opcode ${op}`); } } } function parseGlobalEntry(bytes, offset) { let pos = offset; pos += 2; return skipConstExpr(bytes, pos); } function parseModule(bytes) { const b = Array.from(bytes, byte => byte & 0xff); if (b.slice(0, 8).join(',') !== '0,97,115,109,1,0,0,0') { throw new Error('not a wasm module'); } const sections = new Map(); let pos = 8; while (pos < b.length) { const id = b[pos++]; const size = readU32(b, pos); const start = size.offset; const end = start + size.value; if (end > b.length) { throw new Error('section exceeds module'); } if (id !== 0) { sections.set(id, b.slice(start, end)); } pos = end; } if (!sections.has(1) || !sections.has(2) || !sections.has(3) || !sections.has(10)) { throw new Error('missing required section'); } const typePayload = sections.get(1); let r = readU32(typePayload, 0); pos = r.offset; const types = []; for (let i = 0; i < r.value; i++) { const start = pos; pos = parseTypeEntry(typePayload, pos); types.push(typePayload.slice(start, pos)); } const importPayload = sections.get(2); r = readU32(importPayload, 0); pos = r.offset; const imports = []; let funcIndex = 0; let helperOrdinal = 0; for (let i = 0; i < r.value; i++) { const start = pos; const parsed = parseImportEntry(importPayload, pos); pos = parsed.offset; const entry = { ...parsed, raw: importPayload.slice(start, pos) }; if (entry.kind === 0) { entry.funcIndex = funcIndex++; if (!(entry.module === 'helper' && entry.name === 'u')) { entry.helperOrdinal = helperOrdinal++; } } imports.push(entry); } const functionPayload = sections.get(3); r = readU32(functionPayload, 0); pos = r.offset; const functions = []; for (let i = 0; i < r.value; i++) { const typeIndex = readU32(functionPayload, pos); functions.push(typeIndex.value); pos = typeIndex.offset; } const codePayload = sections.get(10); r = readU32(codePayload, 0); pos = r.offset; const codes = []; for (let i = 0; i < r.value; i++) { const bodySize = readU32(codePayload, pos); const start = bodySize.offset; const end = start + bodySize.value; if (end > codePayload.length) { throw new Error('code body exceeds section'); } codes.push(codePayload.slice(start, end)); pos = end; } if (functions.length !== codes.length) { throw new Error('function/code count mismatch'); } const globals = []; if (sections.has(6)) { const globalPayload = sections.get(6); r = readU32(globalPayload, 0); pos = r.offset; for (let i = 0; i < r.value; i++) { const start = pos; pos = parseGlobalEntry(globalPayload, pos); globals.push(globalPayload.slice(start, pos)); } } return { types, imports, functions, codes, globals, funcImportCount: funcIndex, }; } function rewriteCodeBody(body, mapCall, mapGlobal) { const out = []; let pos = 0; let r = readU32(body, pos); out.push(...u32(r.value)); pos = r.offset; for (let i = 0; i < r.value; i++) { const count = readU32(body, pos); out.push(...body.slice(pos, count.offset)); out.push(body[count.offset]); pos = count.offset + 1; } const state = { pos }; while (state.pos < body.length) { const op = body[state.pos++]; out.push(op); if (op === 0x02 || op === 0x03 || op === 0x04) { out.push(body[state.pos++]); } else if (op === 0x0c || op === 0x0d) { copyLeb(body, state, out); } else if (op === 0x0e) { const count = readU32(body, state.pos); out.push(...u32(count.value)); state.pos = count.offset; for (let i = 0; i <= count.value; i++) { copyLeb(body, state, out); } } else if (op === 0x10 || op === 0x12) { const old = readU32(body, state.pos); out.push(...u32(mapCall(old.value))); state.pos = old.offset; } else if (op === 0x11 || op === 0x13) { copyLeb(body, state, out); copyLeb(body, state, out); } else if (op >= 0x20 && op <= 0x22) { copyLeb(body, state, out); } else if (op === 0x23 || op === 0x24) { const old = readU32(body, state.pos); out.push(...u32(mapGlobal(old.value))); state.pos = old.offset; } else if (op === 0x25 || op === 0x26) { copyLeb(body, state, out); } else if (op >= 0x28 && op <= 0x3e) { copyMemarg(body, state, out); } else if (op === 0x3f || op === 0x40) { copyLeb(body, state, out); } else if (op === 0x41 || op === 0x42) { copyLeb(body, state, out); } else if (op === 0x43) { out.push(...body.slice(state.pos, state.pos + 4)); state.pos += 4; } else if (op === 0x44) { out.push(...body.slice(state.pos, state.pos + 8)); state.pos += 8; } else if (op === 0xd0) { copyLeb(body, state, out); } else if (op === 0xd2) { const old = readU32(body, state.pos); out.push(...u32(mapCall(old.value))); state.pos = old.offset; } else if (op === 0xfc) { const sub = readU32(body, state.pos); out.push(...u32(sub.value)); state.pos = sub.offset; if (sub.value === 8 || sub.value === 10) { copyLeb(body, state, out); copyLeb(body, state, out); } else if (sub.value === 9 || sub.value === 11 || (sub.value >= 15 && sub.value <= 17)) { copyLeb(body, state, out); } else if (sub.value === 12 || sub.value === 14) { copyLeb(body, state, out); copyLeb(body, state, out); } else if (sub.value === 13) { copyLeb(body, state, out); } } else if (op === 0xfd) { const sub = readU32(body, state.pos); out.push(...u32(sub.value)); state.pos = sub.offset; if (sub.value <= 11 || sub.value === 92 || sub.value === 93) { copyMemarg(body, state, out); } else if (sub.value >= 84 && sub.value <= 91) { copyMemarg(body, state, out); out.push(body[state.pos++]); } else if (sub.value === 12) { out.push(...body.slice(state.pos, state.pos + 16)); state.pos += 16; } else if (sub.value === 13) { out.push(...body.slice(state.pos, state.pos + 16)); state.pos += 16; } else if ((sub.value >= 21 && sub.value <= 34) || (sub.value >= 94 && sub.value <= 98)) { out.push(body[state.pos++]); } } else if (op === 0xfe) { const sub = readU32(body, state.pos); out.push(...u32(sub.value)); state.pos = sub.offset; copyMemarg(body, state, out); } } return out; } function parseBodyLocals(body) { let pos = 0; const localCount = readU32(body, pos); pos = localCount.offset; const groups = []; let total = 0; for (let i = 0; i < localCount.value; i++) { const count = readU32(body, pos); const type = body[count.offset]; if (type === undefined) { throw new Error('truncated local decl'); } groups.push({ count: count.value, type }); total += count.value; pos = count.offset + 1; } if (body[body.length - 1] !== 0x0b) { throw new Error('missing function end'); } return { groups, total, codeStart: pos, codeEnd: body.length - 1 }; } function localGroupsKey(groups) { return groups.map(group => `${group.count}:${group.type}`).join(','); } function encodeLocalGroups(groups) { const out = [...u32(groups.length)]; for (const group of groups) { out.push(...u32(group.count), group.type); } return out; } function rewriteInlineBodyCode(body, mapCall, mapGlobal, resultLocalIndex) { const locals = parseBodyLocals(body); const out = []; const state = { pos: locals.codeStart }; let depth = 0; while (state.pos < locals.codeEnd) { const opPos = state.pos; const op = body[state.pos++]; if (op === 0x0f) { out.push(0x21, ...u32(resultLocalIndex), 0x0c, ...u32(depth)); continue; } out.push(op); if (op === 0x02 || op === 0x03 || op === 0x04) { out.push(body[state.pos++]); depth++; } else if (op === 0x05) { } else if (op === 0x0b) { if (depth === 0) { throw new Error(`unbalanced inline end pos ${opPos}`); } depth--; } else if (op === 0x0c || op === 0x0d) { copyLeb(body, state, out); } else if (op === 0x0e) { const count = readU32(body, state.pos); out.push(...u32(count.value)); state.pos = count.offset; for (let i = 0; i <= count.value; i++) { copyLeb(body, state, out); } } else if (op === 0x10) { const old = readU32(body, state.pos); out.push(...u32(mapCall(old.value))); state.pos = old.offset; } else if (op === 0x12 || op === 0xd2) { throw new Error(`unsupported inline opcode ${op} pos ${opPos}`); } else if (op === 0x11 || op === 0x13) { copyLeb(body, state, out); copyLeb(body, state, out); } else if (op >= 0x20 && op <= 0x22) { copyLeb(body, state, out); } else if (op === 0x23 || op === 0x24) { const old = readU32(body, state.pos); out.push(...u32(mapGlobal(old.value))); state.pos = old.offset; } else if (op === 0x25 || op === 0x26) { copyLeb(body, state, out); } else if (op >= 0x28 && op <= 0x3e) { copyMemarg(body, state, out); } else if (op === 0x3f || op === 0x40) { copyLeb(body, state, out); } else if (op === 0x41 || op === 0x42) { copyLeb(body, state, out); } else if (op === 0x43) { out.push(...body.slice(state.pos, state.pos + 4)); state.pos += 4; } else if (op === 0x44) { out.push(...body.slice(state.pos, state.pos + 8)); state.pos += 8; } else if (op === 0xd0) { copyLeb(body, state, out); } else if (op === 0xfc) { const sub = readU32(body, state.pos); out.push(...u32(sub.value)); state.pos = sub.offset; if (sub.value === 8 || sub.value === 10) { copyLeb(body, state, out); copyLeb(body, state, out); } else if (sub.value === 9 || sub.value === 11 || (sub.value >= 15 && sub.value <= 17)) { copyLeb(body, state, out); } else if (sub.value === 12 || sub.value === 14) { copyLeb(body, state, out); copyLeb(body, state, out); } else if (sub.value === 13) { copyLeb(body, state, out); } } else if (op === 0xfd) { const sub = readU32(body, state.pos); out.push(...u32(sub.value)); state.pos = sub.offset; if (sub.value <= 11 || sub.value === 92 || sub.value === 93) { copyMemarg(body, state, out); } else if (sub.value >= 84 && sub.value <= 91) { copyMemarg(body, state, out); out.push(body[state.pos++]); } else if (sub.value === 12 || sub.value === 13) { out.push(...body.slice(state.pos, state.pos + 16)); state.pos += 16; } else if ((sub.value >= 21 && sub.value <= 34) || (sub.value >= 94 && sub.value <= 98)) { out.push(body[state.pos++]); } } else if (op === 0xfe) { const sub = readU32(body, state.pos); out.push(...u32(sub.value)); state.pos = sub.offset; copyMemarg(body, state, out); } } if (depth !== 0) { throw new Error(`unbalanced inline body depth ${depth}`); } return out; } function bodyWithSize(body) { return [...u32(body.length), ...body]; } function makeDispatcherBody(functionIndices, expectedNextPtrs, ctxDoInitOffset, ctxRunTbsOffset, dispatcherOptions) { const directBlockInit = dispatcherOptions.directBlockInit === 1; const blockGlobalIndices = dispatcherOptions.blockGlobalIndices || []; const helperCheckIndex = dispatcherOptions.helperCheckIndex ?? null; const ctxCaptureIndex = dispatcherOptions.ctxCaptureIndex ?? null; const body = [0x01, 0x01, 0x7e]; const storeDoInit = value => { if (!ctxDoInitOffset) { return; } body.push( 0x20, 0x00, 0x41, Number(value) & 1, 0x36, 0x02, ...u32(ctxDoInitOffset), ); }; if (directBlockInit && blockGlobalIndices.length !== functionIndices.length) { throw new Error('missing block global indices'); } if (directBlockInit) { storeDoInit(0); } if (ctxCaptureIndex !== null) { body.push(0x20, 0x00, 0x10, ...u32(ctxCaptureIndex)); } for (let i = 0; i < functionIndices.length; i++) { if (directBlockInit) { body.push(0x42, 0x00, 0x24, ...u32(blockGlobalIndices[i])); } body.push(0x20, 0x00, 0x10, ...u32(functionIndices[i]), 0x21, 0x01); if (ctxRunTbsOffset) { body.push( 0x20, 0x00, 0x20, 0x00, 0x28, 0x02, ...u32(ctxRunTbsOffset), 0x41, 0x01, 0x6a, 0x36, 0x02, ...u32(ctxRunTbsOffset), ); } if (ctxCaptureIndex !== null) { body.push(0x20, 0x00, 0x10, ...u32(ctxCaptureIndex)); } if (helperCheckIndex !== null) { body.push( 0x10, ...u32(helperCheckIndex), 0x04, 0x40, 0x20, 0x01, 0x0f, 0x0b, ); } if (i + 1 < functionIndices.length) { body.push( 0x20, 0x00, 0x29, 0x00, 0x00, 0x42, ...i64(expectedNextPtrs[i]), 0x52, 0x04, 0x40, ...(directBlockInit ? [ 0x20, 0x00, 0x41, 0x01, 0x36, 0x02, ...u32(ctxDoInitOffset), ] : []), 0x20, 0x01, 0x0f, 0x0b, ); if (!directBlockInit) { storeDoInit(1); } } } if (directBlockInit) { storeDoInit(1); } body.push(0x20, 0x01, 0x0b); return body; } function makeInlineDispatcherBody(inlineCodes, localGroups, resultLocalIndex, expectedNextPtrs, ctxDoInitOffset, ctxRunTbsOffset, dispatcherOptions) { const directBlockInit = dispatcherOptions.directBlockInit === 1; const blockGlobalIndices = dispatcherOptions.blockGlobalIndices || []; const helperCheckIndex = dispatcherOptions.helperCheckIndex ?? null; const ctxCaptureIndex = dispatcherOptions.ctxCaptureIndex ?? null; const returnOnResumeCurrent = dispatcherOptions.returnOnResumeCurrent === 1; const checkpointStatsIndex = dispatcherOptions.checkpointStatsIndex ?? null; const advanceResumeCurrentToNextTb = returnOnResumeCurrent && dispatcherOptions.advanceResumeCurrentToNextTb === 1; const advanceResumeCurrentClearResult = advanceResumeCurrentToNextTb && dispatcherOptions.advanceResumeCurrentClearResult === 1; const consumeResumeCurrent = dispatcherOptions.consumeResumeCurrent === 1; const consumeResumeCurrentMax = Math.max(1, Math.min(64, Number(dispatcherOptions.consumeResumeCurrentMax || 8) || 8)); const consumeResumeCurrentRequireSameTb = consumeResumeCurrent && dispatcherOptions.consumeResumeCurrentRequireSameTb === 1; const consumeResumeCurrentResetDoInit = consumeResumeCurrent && dispatcherOptions.consumeResumeCurrentResetDoInit === 1; const currentTbPtrs = dispatcherOptions.currentTbPtrs || []; const resumeCountLocalIndex = resultLocalIndex + 1; const extraLocals = [{ count: 1, type: 0x7e }]; if (consumeResumeCurrent) { extraLocals.push({ count: 1, type: 0x7f }); } const body = encodeLocalGroups([...localGroups, ...extraLocals]); const storeDoInit = value => { if (!ctxDoInitOffset) { return; } body.push( 0x20, 0x00, 0x41, Number(value) & 1, 0x36, 0x02, ...u32(ctxDoInitOffset), ); }; const bumpRunTbs = () => { if (!ctxRunTbsOffset) { return; } body.push( 0x20, 0x00, 0x20, 0x00, 0x28, 0x02, ...u32(ctxRunTbsOffset), 0x41, 0x01, 0x6a, 0x36, 0x02, ...u32(ctxRunTbsOffset), ); }; const returnIfResumeCurrent = expectedNextPtr => { if (!returnOnResumeCurrent) { return; } body.push( 0x20, ...u32(resultLocalIndex), 0x42, ...i64(-1n), 0x51, 0x04, 0x40, ...(advanceResumeCurrentToNextTb && expectedNextPtr !== null ? [ 0x20, 0x00, 0x29, 0x00, 0x00, 0x42, ...i64(expectedNextPtr), 0x52, 0x04, 0x40, ] : []), 0x20, ...u32(resultLocalIndex), 0x0f, ...(advanceResumeCurrentToNextTb && expectedNextPtr !== null ? [ 0x0b, ...(advanceResumeCurrentClearResult ? [ 0x42, 0x00, 0x21, ...u32(resultLocalIndex), ] : []), ] : []), 0x0b, ); }; const reportResumeCheckpoint = moduleIndex => { if (checkpointStatsIndex === null) { return; } const currentPtr = currentTbPtrs[moduleIndex] || 0n; const nextPtr = moduleIndex + 1 < currentTbPtrs.length ? currentTbPtrs[moduleIndex + 1] : 0n; body.push( 0x20, ...u32(resultLocalIndex), 0x42, ...i64(-1n), 0x51, 0x04, 0x40, 0x20, 0x00, 0x41, ...u32(moduleIndex), 0x42, ...i64(currentPtr), 0x42, ...i64(nextPtr), 0x23, ...u32(blockGlobalIndices[moduleIndex]), 0x20, ...u32(resultLocalIndex), 0x10, ...u32(checkpointStatsIndex), 0x0b, ); }; const emitInlineBody = inlineCode => { body.push(0x02, 0x40, ...inlineCode, 0x0b); }; const emitInlineBodyWithResumeConsume = (inlineCode, currentTbPtr) => { if (!consumeResumeCurrent) { emitInlineBody(inlineCode); return; } body.push( 0x41, 0x00, 0x21, ...u32(resumeCountLocalIndex), 0x02, 0x40, 0x03, 0x40, ); emitInlineBody(inlineCode); body.push( 0x20, ...u32(resultLocalIndex), 0x42, ...i64(-1n), 0x51, 0x04, 0x40, ...(consumeResumeCurrentRequireSameTb ? [ 0x20, 0x00, 0x29, 0x00, 0x00, 0x42, ...i64(currentTbPtr), 0x52, 0x04, 0x40, 0x0c, ...u32(3), 0x0b, ] : []), 0x20, ...u32(resumeCountLocalIndex), 0x41, 0x01, 0x6a, 0x22, ...u32(resumeCountLocalIndex), 0x41, ...u32(consumeResumeCurrentMax), 0x4f, 0x04, 0x40, 0x0c, ...u32(3), 0x0b, ...(consumeResumeCurrentResetDoInit ? [ 0x20, 0x00, 0x41, 0x01, 0x36, 0x02, ...u32(ctxDoInitOffset), ] : []), 0x0c, ...u32(1), 0x0b, 0x0c, ...u32(1), 0x0b, 0x0b, ); }; if (directBlockInit && blockGlobalIndices.length !== inlineCodes.length) { throw new Error('missing inline block global indices'); } if (checkpointStatsIndex !== null && blockGlobalIndices.length !== inlineCodes.length) { throw new Error('missing checkpoint block global indices'); } if (consumeResumeCurrentRequireSameTb && currentTbPtrs.length !== inlineCodes.length) { throw new Error('missing inline current TB pointers'); } if (directBlockInit) { storeDoInit(0); } if (ctxCaptureIndex !== null) { body.push(0x20, 0x00, 0x10, ...u32(ctxCaptureIndex)); } for (let i = 0; i < inlineCodes.length; i++) { if (directBlockInit) { body.push(0x42, 0x00, 0x24, ...u32(blockGlobalIndices[i])); } emitInlineBodyWithResumeConsume(inlineCodes[i], currentTbPtrs[i]); reportResumeCheckpoint(i); returnIfResumeCurrent( i + 1 < inlineCodes.length ? expectedNextPtrs[i] : null); bumpRunTbs(); if (ctxCaptureIndex !== null) { body.push(0x20, 0x00, 0x10, ...u32(ctxCaptureIndex)); } if (helperCheckIndex !== null) { body.push( 0x10, ...u32(helperCheckIndex), 0x04, 0x40, 0x20, ...u32(resultLocalIndex), 0x0f, 0x0b, ); } if (i + 1 < inlineCodes.length) { body.push( 0x20, 0x00, 0x29, 0x00, 0x00, 0x42, ...i64(expectedNextPtrs[i]), 0x52, 0x04, 0x40, ...(directBlockInit ? [ 0x20, 0x00, 0x41, 0x01, 0x36, 0x02, ...u32(ctxDoInitOffset), ] : []), 0x20, ...u32(resultLocalIndex), 0x0f, 0x0b, ); if (!directBlockInit) { storeDoInit(1); } } } if (directBlockInit) { storeDoInit(1); } body.push(0x20, ...u32(resultLocalIndex), 0x0b); return body; } function importFuncRaw(module, name, typeIndex) { return [...str(module), ...str(name), 0x00, ...u32(typeIndex)]; } function fuseModules(modules, options) { const types = []; const typeMap = new Map(); const imports = []; const globals = []; const globalOffsets = []; const helperImportMap = new Map(); const importMaps = modules.map(() => new Map()); const fusedHelperPtrs = []; const fusedHelperNames = []; const dedupeHelpers = options.dedupeHelpers; let memoryAdded = 0; let importFunctionCount = 0; let helperImportCount = 0; let dedupedHelperImports = 0; function addType(raw) { const key = typeKey(raw); if (typeMap.has(key)) { return typeMap.get(key); } const idx = types.length; types.push(raw); typeMap.set(key, idx); return idx; } for (const mod of modules) { const memoryImport = mod.parsed.imports.find(item => item.kind === 2); if (memoryImport && !memoryAdded) { imports.push(memoryImport.raw); memoryAdded = 1; } } if (!memoryAdded) { throw new Error('no memory import'); } for (let moduleIndex = 0; moduleIndex < modules.length; moduleIndex++) { const mod = modules[moduleIndex]; for (const imp of mod.parsed.imports) { if (imp.kind !== 0) { continue; } const rawType = mod.parsed.types[imp.typeIndex]; const mappedType = addType(rawType); const tKey = typeKey(rawType); let key; let importName; let helperPtr = null; let helperName = null; if (imp.module === 'helper' && imp.name === 'u') { key = `u:${tKey}`; importName = 'u'; } else { const ordinal = Number(imp.helperOrdinal || 0); helperPtr = mod.helperPtrs[ordinal] || 'missing'; helperName = mod.helperNames[ordinal] || `helper#${ordinal}`; key = dedupeHelpers ? `h:${helperPtr}:${tKey}` : `h:${moduleIndex}:${imp.funcIndex}:${helperPtr}:${tKey}`; importName = String(helperImportCount); } if (helperImportMap.has(key)) { importMaps[moduleIndex].set(imp.funcIndex, helperImportMap.get(key)); if (!(imp.module === 'helper' && imp.name === 'u')) { dedupedHelperImports++; } continue; } const fusedIndex = importFunctionCount++; helperImportMap.set(key, fusedIndex); importMaps[moduleIndex].set(imp.funcIndex, fusedIndex); imports.push(importFuncRaw('helper', importName, mappedType)); if (!(imp.module === 'helper' && imp.name === 'u')) { fusedHelperPtrs.push(helperPtr); fusedHelperNames.push(helperName || importName); helperImportCount++; } } } for (let moduleIndex = 0; moduleIndex < modules.length; moduleIndex++) { globalOffsets[moduleIndex] = globals.length; globals.push(...modules[moduleIndex].parsed.globals); } const functionTypes = []; const remappedBodies = []; const moduleStartIndices = []; const dispatcherType = addType( modules[0].parsed.types[modules[0].parsed.functions[0]]); const expectedNextPtrs = modules.slice(1).map(mod => BigInt(mod.tbPtr)); const currentTbPtrs = modules.map(mod => BigInt(mod.tbPtr)); const ctxDoInitOffset = Number( (globalThis.__qemuWasm64CtxOffsets || {}).doInit || 40); const ctxRunTbsOffset = Number(options.ctxRunTbsOffset || 0) >>> 0; const directBlockInit = options.directBlockInit === 1; const stopAfterHelper = options.stopAfterHelper === 1; const inlineBody = options.inlineBody === 1; const traceCtx = options.traceCtx === 1; const inlineCheckpointStats = options.inlineCheckpointStats === 1; const returnOnResumeCurrent = options.returnOnResumeCurrent === 1; const advanceResumeCurrentToNextTb = inlineBody && returnOnResumeCurrent && options.advanceResumeCurrentToNextTb === 1; const advanceResumeCurrentClearResult = advanceResumeCurrentToNextTb && options.advanceResumeCurrentClearResult === 1; const consumeResumeCurrent = inlineBody && options.consumeResumeCurrent === 1; const consumeResumeCurrentMax = Math.max(1, Math.min(64, Number(options.consumeResumeCurrentMax || 8) || 8)); const consumeResumeCurrentRequireSameTb = consumeResumeCurrent && options.consumeResumeCurrentRequireSameTb === 1; const consumeResumeCurrentResetDoInit = consumeResumeCurrent && options.consumeResumeCurrentResetDoInit === 1; let helperCheckIndex = null; let ctxCaptureIndex = null; let checkpointStatsIndex = null; if (traceCtx) { const ctxCaptureType = addType([0x60, 0x01, 0x7e, 0x00]); ctxCaptureIndex = importFunctionCount++; imports.push(importFuncRaw('helper', 'c', ctxCaptureType)); } if (inlineCheckpointStats) { const checkpointStatsType = addType([ 0x60, 0x06, 0x7e, 0x7f, 0x7e, 0x7e, 0x7e, 0x7e, 0x00, ]); checkpointStatsIndex = importFunctionCount++; imports.push(importFuncRaw('helper', 'p', checkpointStatsType)); } if (stopAfterHelper) { const helperCheckType = addType([0x60, 0x00, 0x01, 0x7f]); helperCheckIndex = importFunctionCount++; imports.push(importFuncRaw('helper', 'h', helperCheckType)); } const blockGlobalIndices = modules.map((mod, index) => { if (directBlockInit && mod.parsed.globals.length <= 16) { throw new Error('missing BLOCK_IDX global'); } return globalOffsets[index] + 16; }); let dispatcherIndex; if (inlineBody) { let localGroups = null; let localKey = null; let resultLocalIndex = 0; const inlineCodes = []; for (let moduleIndex = 0; moduleIndex < modules.length; moduleIndex++) { const mod = modules[moduleIndex]; if (mod.parsed.functions.length !== 1 || mod.parsed.codes.length !== 1) { throw new Error('inline body requires single-function TB modules'); } const oldIndex = mod.parsed.funcImportCount; const locals = parseBodyLocals(mod.parsed.codes[0]); const key = localGroupsKey(locals.groups); if (!localGroups) { localGroups = locals.groups; localKey = key; resultLocalIndex = 1 + locals.total; } else if (key !== localKey) { throw new Error('inline body local layout mismatch'); } importMaps[moduleIndex].set(oldIndex, null); inlineCodes.push(rewriteInlineBodyCode(mod.parsed.codes[0], callIndex => { const mapped = importMaps[moduleIndex].get(callIndex); if (mapped === undefined || mapped === null) { throw new Error(`unsupported inline call ${callIndex}`); } return mapped; }, oldGlobalIndex => { if (oldGlobalIndex >= mod.parsed.globals.length) { throw new Error(`unmapped global ${oldGlobalIndex}`); } return globalOffsets[moduleIndex] + oldGlobalIndex; }, resultLocalIndex)); } functionTypes.push(dispatcherType); dispatcherIndex = importFunctionCount + functionTypes.length - 1; remappedBodies.push(makeInlineDispatcherBody( inlineCodes, localGroups || [], resultLocalIndex, expectedNextPtrs, ctxDoInitOffset, ctxRunTbsOffset, { directBlockInit, blockGlobalIndices, helperCheckIndex, ctxCaptureIndex, checkpointStatsIndex, returnOnResumeCurrent, advanceResumeCurrentToNextTb, advanceResumeCurrentClearResult, consumeResumeCurrent, consumeResumeCurrentMax, consumeResumeCurrentRequireSameTb, consumeResumeCurrentResetDoInit, currentTbPtrs, })); } else { for (let moduleIndex = 0; moduleIndex < modules.length; moduleIndex++) { const mod = modules[moduleIndex]; moduleStartIndices[moduleIndex] = null; for (let i = 0; i < mod.parsed.functions.length; i++) { const oldIndex = mod.parsed.funcImportCount + i; const mappedType = addType(mod.parsed.types[mod.parsed.functions[i]]); const newIndex = importFunctionCount + functionTypes.length; importMaps[moduleIndex].set(oldIndex, newIndex); functionTypes.push(mappedType); if (i === 0) { moduleStartIndices[moduleIndex] = newIndex; } } } for (let moduleIndex = 0; moduleIndex < modules.length; moduleIndex++) { const mod = modules[moduleIndex]; for (const body of mod.parsed.codes) { remappedBodies.push(rewriteCodeBody(body, oldIndex => { const mapped = importMaps[moduleIndex].get(oldIndex); if (mapped === undefined) { throw new Error(`unmapped call ${oldIndex}`); } return mapped; }, oldIndex => { if (oldIndex >= mod.parsed.globals.length) { throw new Error(`unmapped global ${oldIndex}`); } return globalOffsets[moduleIndex] + oldIndex; })); } } if (!functionTypes.length) { throw new Error('no defined function'); } if (moduleStartIndices.some(index => index === null)) { throw new Error('missing module start function'); } dispatcherIndex = importFunctionCount + functionTypes.length; functionTypes.push(dispatcherType); remappedBodies.push(makeDispatcherBody(moduleStartIndices, expectedNextPtrs, ctxDoInitOffset, ctxRunTbsOffset, { directBlockInit, blockGlobalIndices, helperCheckIndex, ctxCaptureIndex, })); } const fused = [ 0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, ...section(1, vec(types)), ...section(2, vec(imports)), ...section(3, vec(functionTypes.map(typeIndex => u32(typeIndex)))), ...(globals.length ? section(6, vec(globals)) : []), ...section(7, vec([[...str('start'), 0x00, ...u32(dispatcherIndex)]])), ...section(10, vec(remappedBodies.map(bodyWithSize))), ]; const moduleHelperSummaries = modules.map(mod => summarizeHelpers([mod])); options.metadata.helperImportCount = helperImportCount; options.metadata.dedupedHelperImports = dedupedHelperImports; options.metadata.typeCount = types.length; options.metadata.globalCount = globals.length; options.metadata.functionCount = functionTypes.length; options.metadata.helperPtrs = fusedHelperPtrs; options.metadata.helperImportNames = fusedHelperNames; options.metadata.moduleTbPtrs = modules.map(mod => String(mod.tbPtr)); options.metadata.moduleGuestPcs = modules.map(mod => String(mod.guestPc || '0x0')); options.metadata.moduleWasmSizes = modules.map(mod => Number(mod.wasmSize || 0) >>> 0); options.metadata.moduleHelperClasses = moduleHelperSummaries.map(summary => summary.helperClass || 'none'); options.metadata.moduleHelperAccessClasses = moduleHelperSummaries.map(summary => summary.helperAccessClass || 'none'); options.metadata.moduleHelperNames = modules.map(mod => (mod.helperNames || []).slice(0, 8)); options.metadata.moduleHelperNameOverflows = modules.map(mod => Math.max(0, (mod.helperNames || []).length - 8)); options.metadata.ctxDoInitOffset = ctxDoInitOffset; options.metadata.ctxRunTbsOffset = ctxRunTbsOffset; options.metadata.directBlockInit = directBlockInit; options.metadata.stopAfterHelper = stopAfterHelper; options.metadata.inlineBody = inlineBody; options.metadata.traceCtx = traceCtx; options.metadata.inlineCheckpointStats = inlineCheckpointStats; options.metadata.returnOnResumeCurrent = returnOnResumeCurrent; options.metadata.advanceResumeCurrentToNextTb = advanceResumeCurrentToNextTb; options.metadata.advanceResumeCurrentClearResult = advanceResumeCurrentClearResult; options.metadata.consumeResumeCurrent = consumeResumeCurrent; options.metadata.consumeResumeCurrentMax = consumeResumeCurrentMax; options.metadata.consumeResumeCurrentRequireSameTb = consumeResumeCurrentRequireSameTb; options.metadata.consumeResumeCurrentResetDoInit = consumeResumeCurrentResetDoInit; options.metadata.dispatcher = !inlineBody; return new Uint8Array(fused); } function record(sample) { const outcome = sample.outcome || 'unknown'; const reasonName = sample.reason || 'unknown'; const lengthKey = String(sample.tbs || 0); const lengthEntry = root.byLength[lengthKey] || (root.byLength[lengthKey] = { samples: 0 }); recordTimingDetail(sample); root.candidates++; root.totalTbs += sample.tbs || 0; root.totalInputWasmBytes += sample.wasmBytes || 0; root.totalFusedBytes += sample.fusedBytes || 0; root.totalValidateMs += sample.validateMs || 0; root.totalCompileMs += sample.compileMs || 0; root.totalInstantiateMs += sample.instantiateMs || 0; root.maxFusedBytes = Math.max(root.maxFusedBytes || 0, sample.fusedBytes || 0); root.byOutcome[outcome] = (root.byOutcome[outcome] || 0) + 1; root.byReason[reasonName] = (root.byReason[reasonName] || 0) + 1; lengthEntry.samples++; lengthEntry[outcome] = (lengthEntry[outcome] || 0) + 1; recordHelperWeights(sample); if (outcome === 'parse-fail' || outcome === 'validate-fail' || outcome === 'compile-fail' || outcome === 'instantiate-fail') { root.lastFailure = sample; root.failureRecent = root.failureRecent || []; root.failureRecent.push(sample); if (root.failureRecent.length > 32) { root.failureRecent.shift(); } } root.last = sample; root.recent.push(sample); if (root.recent.length > 64) { root.recent.shift(); } root.updatedAt = sample.at; stats.updatedAt = sample.at; } const timingDetailEnabled = asBool( env.QEMU_WASM64_SUPERBLOCK_BUILD_TIMING_DETAIL, 0); const timingStart = timingDetailEnabled ? performance.now() : 0; let timingLast = timingStart; const timingPhases = {}; function timingMark(name) { if (!timingDetailEnabled) { return; } const now = performance.now(); const delta = now - timingLast; if (delta >= 0) { timingPhases[name] = (timingPhases[name] || 0) + delta; } timingLast = now; } const memory = new DataView(HEAP8.buffer); const len = Number(chain_len) >>> 0; const reasonName = reasonNames[Number(reason) >>> 0] || 'unknown'; const sourceName = sourceNames[Number(source) >>> 0] || 'unknown'; const maxAttempts = Math.max(1, Math.min(10000, Number(env.QEMU_WASM64_SUPERBLOCK_BUILD_MAX_ATTEMPTS || 512) || 512)); const dedupeHelpers = asBool( env.QEMU_WASM64_SUPERBLOCK_BUILD_DEDUPE_HELPERS, 1); const instantiateFused = asBool( env.QEMU_WASM64_SUPERBLOCK_BUILD_INSTANTIATE, 0) || asBool(env.QEMU_WASM64_SUPERBLOCK_EXEC, 0); const executeFused = asBool(env.QEMU_WASM64_SUPERBLOCK_EXEC, 0); const directBlockInit = asBool( env.QEMU_WASM64_SUPERBLOCK_DIRECT_BLOCK_INIT, 0); const stopAfterHelper = asBool( env.QEMU_WASM64_SUPERBLOCK_STOP_AFTER_HELPER, 0); const inlineBody = asBool( env.QEMU_WASM64_SUPERBLOCK_INLINE_BODY, 0); const returnOnResumeCurrent = asBool( env.QEMU_WASM64_SUPERBLOCK_RETURN_ON_RESUME_CURRENT, asBool(env.QEMU_WASM64_TCG_EXIT_AFTER_HELPER_CALL, 0) || asBool(env.QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL, 0) || asBool(env.QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL_IN_MISS, 0) || asBool(env.QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL, 0)); const advanceResumeCurrentToNextTb = inlineBody && returnOnResumeCurrent && asBool(env.QEMU_WASM64_SUPERBLOCK_INLINE_RESUME_CURRENT_ADVANCE_NEXT_TB, 0); const advanceResumeCurrentClearResult = advanceResumeCurrentToNextTb && asBool( env.QEMU_WASM64_SUPERBLOCK_INLINE_RESUME_CURRENT_ADVANCE_CLEAR_RESULT, 0); const consumeResumeCurrent = inlineBody && asBool( env.QEMU_WASM64_SUPERBLOCK_INLINE_CONSUME_RESUME_CURRENT, 0); const consumeResumeCurrentMax = Math.max(1, Math.min(64, Number(env.QEMU_WASM64_SUPERBLOCK_INLINE_CONSUME_RESUME_CURRENT_MAX || 8) || 8)); const consumeResumeCurrentRequireSameTb = consumeResumeCurrent && asBool( env.QEMU_WASM64_SUPERBLOCK_INLINE_CONSUME_RESUME_CURRENT_REQUIRE_SAME_TB, 0); const consumeResumeCurrentResetDoInit = consumeResumeCurrent && asBool( env.QEMU_WASM64_SUPERBLOCK_INLINE_CONSUME_RESUME_CURRENT_RESET_DO_INIT, 0); const inlineCheckpointStats = inlineBody && asBool( env.QEMU_WASM64_SUPERBLOCK_INLINE_CHECKPOINT_STATS, 0); const rejectUnknownSourceHelpers = asBool( env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REJECT_UNKNOWN_SOURCE, 0); const rejectUnknownMissingSourceHelpers = asBool( env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REJECT_UNKNOWN_MISSING_SOURCE, 0); const rejectUnknownMissingSourceHelpersUntilBudget = asBool( env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REJECT_UNKNOWN_MISSING_SOURCE_UNTIL_BUDGET, 0); const rejectUnknownAllMissingLdqHelpers = asBool( env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REJECT_UNKNOWN_ALL_MISSING_LDQ, 0); const inlineHelperUnknownMissingBudget = Math.max(0, Math.min(1000000, Number( env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_UNKNOWN_MISSING_CALL_BUDGET || 0) || 0)); const allowSingleton = asBool( env.QEMU_WASM64_SUPERBLOCK_BUILD_ALLOW_SINGLETON, 0); const allowLoadMmuOnlySingleton = asBool( env.QEMU_WASM64_SUPERBLOCK_BUILD_ALLOW_LOAD_MMU_ONLY_SINGLETON, 0); const lookupOnly = Number(lookup_only) !== 0; const sample = { reason: reasonName, source: sourceName, tbs: len, missingInstanceTbs: Number(missing_instance_count) >>> 0, imports: Number(total_imports) >>> 0, uniqueHelpers: Number(unique_helpers) >>> 0, wasmBytes: Number(wasm_bytes) >>> 0, entryHits: Number(entry_hits) >>> 0, minHits: Number(min_hits) >>> 0, maxAttempts, dedupeHelpers, instantiateFused, directBlockInit, stopAfterHelper, inlineBody, returnOnResumeCurrent, advanceResumeCurrentToNextTb, advanceResumeCurrentClearResult, consumeResumeCurrent, consumeResumeCurrentMax, consumeResumeCurrentRequireSameTb, consumeResumeCurrentResetDoInit, inlineCheckpointStats, allowSingleton, allowLoadMmuOnlySingleton, lookupOnly, at: Date.now(), }; timingMark('setup'); if (len < 2 && !allowSingleton && !allowLoadMmuOnlySingleton) { root.skippedTooShort++; sample.outcome = 'skipped-too-short'; timingMark('too-short'); record(sample); return BigInt(0); } const ptrSize = 8; const tbBase = bigintToI53Checked(tb_ptrs_begin); const wasmPtrBase = bigintToI53Checked(wasm_ptrs_begin); const wasmSizeBase = bigintToI53Checked(wasm_sizes_begin); const guestPcBase = bigintToI53Checked(guest_pcs_begin); const importPtrBase = bigintToI53Checked(import_ptrs_begin); const importSizeBase = bigintToI53Checked(import_sizes_begin); const importNamePtrBase = bigintToI53Checked(import_name_ptrs_begin); const importNameSizeBase = bigintToI53Checked(import_name_sizes_begin); const modules = []; const keyParts = []; try { for (let i = 0; i < len; i++) { const tbPtr = memory.getBigInt64(tbBase + i * ptrSize, 1); const wasmPtr = memory.getBigInt64(wasmPtrBase + i * ptrSize, 1); const wasmSize = memory.getUint32(wasmSizeBase + i * 4, 1); const guestPc = memory.getBigUint64(guestPcBase + i * 8, 1); const importPtr = memory.getBigInt64(importPtrBase + i * ptrSize, 1); const importSize = memory.getUint32(importSizeBase + i * 4, 1); const importNamePtr = memory.getBigInt64(importNamePtrBase + i * ptrSize, 1); const importNameSize = memory.getUint32(importNameSizeBase + i * 4, 1); const helperPtrs = []; const helperNames = []; const importCount = Math.floor(importSize / ptrSize); const importBase = importPtr ? bigintToI53Checked(importPtr) : 0; for (let j = 0; j < importCount; j++) { helperPtrs.push(memory.getBigInt64(importBase + j * ptrSize, 1) .toString()); } const nameCount = Math.floor(importNameSize / ptrSize); const nameBase = importNamePtr ? bigintToI53Checked(importNamePtr) : 0; for (let j = 0; j < nameCount; j++) { const namePtr = memory.getBigInt64(nameBase + j * ptrSize, 1); helperNames.push(namePtr ? UTF8ToString(bigintToI53Checked(namePtr)) : ""); } const wasmBytes = HEAP8.subarray(bigintToI53Checked(wasmPtr), bigintToI53Checked(wasmPtr) + wasmSize); modules.push({ tbPtr: tbPtr.toString(), guestPc: `0x${guestPc.toString(16)}`, wasmPtr: wasmPtr.toString(), wasmSize, helperPtrs, helperNames, wasmBytes, }); keyParts.push(`${tbPtr.toString(16)}:${wasmSize}`); } sample.key = `${inlineBody ? 'inline-body' : 'dispatcher'}|` + `${directBlockInit ? 'direct-block-init' : 'do-init'}|` + `${stopAfterHelper ? 'stop-after-helper' : 'continue-helper'}|` + `${helperTraceEnabled ? 'trace-ctx' : 'no-trace-ctx'}|` + `${inlineCheckpointStats ? 'checkpoint-stats' : 'no-checkpoint-stats'}|` + keyParts.join('|'); timingMark('read-modules'); Object.assign(sample, summarizeHelpers(modules)); sample.moduleGuestPcs = modules.map(mod => String(mod.guestPc || '0x0')); sample.moduleGuestPcSignature = moduleGuestPcSignature(sample.moduleGuestPcs); timingMark('summarize-helpers'); } catch (e) { root.parseFail++; sample.outcome = 'parse-fail'; sample.error = String(e && e.message || e).slice(0, 400); timingMark('read-modules'); record(sample); return BigInt(0); } if (denyModulePcRanges.length) { for (const pc of sample.moduleGuestPcs || []) { const range = findPcRangeMatch(pc, denyModulePcRanges); if (range) { root.deniedModulePcRangeRejects = (root.deniedModulePcRangeRejects || 0) + 1; sample.outcome = 'denied-module-pc-range'; sample.deniedModulePc = pc; sample.deniedModulePcRange = range.text; timingMark('deny-module-pc-range'); record(sample); return BigInt(0); } } } if (allowChainSignatures.size && !allowChainSignatures.has(sample.moduleGuestPcSignature)) { root.allowChainSignatureRejects = (root.allowChainSignatureRejects || 0) + 1; sample.outcome = 'chain-signature-not-allowed'; timingMark('chain-signature-allowlist'); record(sample); return BigInt(0); } if (len < 2 && !allowSingleton && !(allowLoadMmuOnlySingleton && sample.helperAccessClass === 'load-mmu-only')) { root.skippedTooShort++; sample.outcome = 'skipped-too-short'; timingMark('too-short'); record(sample); return BigInt(0); } if (storeSafeOnly && sample.helperAccessClass !== 'none') { const loadMmuOnlyAllowed = allowLoadMmuOnlyHelpers && sample.helperAccessClass === 'load-mmu-only'; if (sample.helperAccessClass !== 'store-mmu-only' && !loadMmuOnlyAllowed) { root.inlineHelperNonStoreSafeRejects = (root.inlineHelperNonStoreSafeRejects || 0) + 1; sample.outcome = 'inline-helper-non-store-safe'; record(sample); return BigInt(0); } if (sample.helperAccessClass === 'store-mmu-only' && !storeHelperCheckpoint) { root.inlineStoreHelperNeedsCheckpointRejects = (root.inlineStoreHelperNeedsCheckpointRejects || 0) + 1; sample.outcome = 'inline-store-helper-needs-checkpoint'; record(sample); return BigInt(0); } } if (userLoadMmuOnlyCallLimit > 0 && sample.helperAccessClass === 'load-mmu-only') { const execRoot = stats.superblockExec || {}; const byPc = execRoot.byModuleGuestPc || {}; const userPcs = (sample.moduleGuestPcs || []).filter(pc => /^0x[0-7]/i.test(String(pc || ""))); let userCalls = 0; for (const pc of userPcs) { userCalls += Number((byPc[pc] && byPc[pc].calls) || 0) || 0; } sample.userLoadMmuOnlyCallLimit = userLoadMmuOnlyCallLimit; sample.userLoadMmuOnlyCallsBefore = userCalls; if (userPcs.length && userCalls >= userLoadMmuOnlyCallLimit) { root.userLoadMmuOnlyPcBudgetRejects = (root.userLoadMmuOnlyPcBudgetRejects || 0) + 1; sample.outcome = 'load-mmu-user-pc-budget'; record(sample); return BigInt(0); } } if (sample.inlineBody && sample.source === 'unknown' && sample.helperClass && sample.helperClass !== 'none') { const execRoot = stats.superblockExec || {}; const missingSource = sample.missingInstanceTbs > 0; const budgetSeen = Boolean(execRoot.inlineHelperBudgetLast || execRoot.inlineHelperBudgetRearms); const rejectUnknownMissingUntilBudget = rejectUnknownMissingSourceHelpersUntilBudget && missingSource && !budgetSeen; const rejectUnknownMissing = rejectUnknownMissingSourceHelpers && missingSource; const rejectUnknownAllMissingLdq = rejectUnknownAllMissingLdqHelpers && missingSource && sample.missingInstanceTbs === sample.tbs && sample.helperChainKey === 'helper_ldq_mmu'; const shouldReject = rejectUnknownSourceHelpers || rejectUnknownMissing || rejectUnknownMissingUntilBudget || rejectUnknownAllMissingLdq; if (shouldReject) { const outcome = rejectUnknownSourceHelpers ? 'inline-helper-unknown-source' : (rejectUnknownMissingUntilBudget ? 'inline-helper-unknown-missing-prebudget' : (rejectUnknownAllMissingLdq ? 'inline-helper-unknown-all-missing-ldq' : 'inline-helper-unknown-missing-source')); if (rejectUnknownSourceHelpers) { root.inlineHelperUnknownSourceRejects = (root.inlineHelperUnknownSourceRejects || 0) + 1; } else if (rejectUnknownMissingUntilBudget) { root.inlineHelperUnknownMissingPreBudgetRejects = (root.inlineHelperUnknownMissingPreBudgetRejects || 0) + 1; } else if (rejectUnknownAllMissingLdq) { root.inlineHelperUnknownAllMissingLdqRejects = (root.inlineHelperUnknownAllMissingLdqRejects || 0) + 1; } else { root.inlineHelperUnknownMissingSourceRejects = (root.inlineHelperUnknownMissingSourceRejects || 0) + 1; } sample.outcome = outcome; record(sample); return BigInt(0); } } if (inlineHelperUnknownMissingBudget > 0 && sample.inlineBody && sample.source === 'unknown' && sample.missingInstanceTbs > 0 && sample.helperClass && sample.helperClass !== 'none') { const execRoot = stats.superblockExec || {}; if (execRoot.inlineHelperUnknownMissingBudgetExhausted) { root.inlineHelperUnknownMissingBudgetRejects = (root.inlineHelperUnknownMissingBudgetRejects || 0) + 1; sample.outcome = 'inline-helper-unknown-missing-budget'; sample.inlineHelperUnknownMissingBudget = execRoot.inlineHelperUnknownMissingBudgetConfigured || 0; sample.inlineHelperUnknownMissingChainCalls = execRoot.inlineHelperUnknownMissingChainCalls || 0; record(sample); return BigInt(0); } } if (inlineHelperUnknownMissingBudget > 0 && asBool( env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_BLOCK_ANY_MISSING_AFTER_UNKNOWN_BUDGET, 0) && sample.inlineBody && sample.source !== 'unknown' && sample.missingInstanceTbs > 0 && sample.helperClass && sample.helperClass !== 'none') { const execRoot = stats.superblockExec || {}; if (execRoot.inlineHelperUnknownMissingBudgetExhausted) { root.inlineHelperMissingAfterUnknownBudgetRejects = (root.inlineHelperMissingAfterUnknownBudgetRejects || 0) + 1; sample.outcome = 'inline-helper-missing-after-unknown-budget'; sample.inlineHelperUnknownMissingBudget = execRoot.inlineHelperUnknownMissingBudgetConfigured || 0; sample.inlineHelperUnknownMissingChainCalls = execRoot.inlineHelperUnknownMissingChainCalls || 0; record(sample); return BigInt(0); } } if (sample.inlineBody && sample.helperClass && sample.helperClass !== 'none') { const execRoot = stats.superblockExec || {}; if (execRoot.inlineHelperBudgetExhausted) { const rearmRejects = Math.max(0, Math.min(1000000, Number(env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_REJECTS || 0) || 0)); let rearmed = 0; if (rearmRejects > 0) { execRoot.inlineHelperBudgetRearmRejects = (execRoot.inlineHelperBudgetRearmRejects || 0) + 1; sample.inlineHelperBudgetRearmRejects = execRoot.inlineHelperBudgetRearmRejects; sample.inlineHelperBudgetRearmRejectLimit = rearmRejects; if (execRoot.inlineHelperBudgetRearmRejects >= rearmRejects) { const rearmBudget = Math.max(0, Math.min(1000000, Number(env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_BUDGET || execRoot.inlineHelperBudgetConfigured || 0) || 0)); execRoot.inlineHelperBudgetExhausted = 0; execRoot.inlineHelperChainCalls = 0; execRoot.inlineHelperBudgetRearmRejects = 0; if (rearmBudget > 0) { execRoot.inlineHelperBudgetCurrentLimit = rearmBudget; } execRoot.inlineHelperBudgetRearms = (execRoot.inlineHelperBudgetRearms || 0) + 1; execRoot.inlineHelperBudgetLastRearm = { at: sample.at, helperClass: sample.helperClass, key: sample.key || null, rearmRejects, rearmBudget, rearms: execRoot.inlineHelperBudgetRearms, }; sample.inlineHelperBudgetRearmed = 1; rearmed = 1; } } if (!rearmed) { root.inlineHelperBudgetRejects = (root.inlineHelperBudgetRejects || 0) + 1; sample.outcome = 'inline-helper-budget'; sample.inlineHelperBudget = execRoot.inlineHelperBudgetConfigured || 0; sample.inlineHelperChainCalls = execRoot.inlineHelperChainCalls || 0; record(sample); return BigInt(0); } } } timingMark('admission'); const cacheHit = root._cache.has(sample.key); const cached = cacheHit ? root._cache.get(sample.key) : null; timingMark('cache-lookup'); if (cacheHit) { root.cacheHits++; sample.outcome = 'cache-hit'; record(sample); return BigInt(executeFused && cached.funcPtr ? cached.funcPtr : 0); } if (lookupOnly) { root.lookupMisses = (root.lookupMisses || 0) + 1; sample.outcome = 'lookup-miss'; timingMark('lookup-only'); if (asBool(env.QEMU_WASM64_SUPERBLOCK_BUILD_RECORD_LOOKUP_MISS, 0)) { record(sample); } return BigInt(0); } if (root.attempted >= maxAttempts) { root.skippedAttemptLimit++; sample.outcome = 'skipped-attempt-limit'; timingMark('attempt-limit'); record(sample); return BigInt(0); } try { for (const mod of modules) { mod.parsed = parseModule(mod.wasmBytes); delete mod.wasmBytes; } timingMark('parse-modules'); } catch (e) { root.parseFail++; sample.outcome = 'parse-fail'; sample.error = String(e && e.message || e).slice(0, 400); timingMark('parse-modules'); record(sample); return BigInt(0); } root.attempted++; let fused; const metadata = {}; let helperPtrs = []; let helperImportNames = []; try { fused = fuseModules(modules, { dedupeHelpers, metadata, ctxRunTbsOffset: Number(run_tbs_offset) >>> 0, directBlockInit, stopAfterHelper, inlineBody, returnOnResumeCurrent, advanceResumeCurrentToNextTb, advanceResumeCurrentClearResult, consumeResumeCurrent, consumeResumeCurrentMax, consumeResumeCurrentRequireSameTb, consumeResumeCurrentResetDoInit, inlineCheckpointStats, traceCtx: helperTraceEnabled, }); sample.fusedBytes = fused.length; sample.helperImports = metadata.helperImportCount || 0; sample.dedupedHelperImports = metadata.dedupedHelperImports || 0; sample.typeCount = metadata.typeCount || 0; sample.globalCount = metadata.globalCount || 0; sample.functionCount = metadata.functionCount || 0; sample.ctxDoInitOffset = metadata.ctxDoInitOffset || 0; sample.ctxRunTbsOffset = metadata.ctxRunTbsOffset || 0; sample.directBlockInit = metadata.directBlockInit === 1; sample.stopAfterHelper = metadata.stopAfterHelper === 1; sample.inlineBody = metadata.inlineBody === 1; sample.traceCtx = metadata.traceCtx === 1; sample.inlineCheckpointStats = metadata.inlineCheckpointStats === 1; sample.returnOnResumeCurrent = metadata.returnOnResumeCurrent === 1; sample.advanceResumeCurrentToNextTb = metadata.advanceResumeCurrentToNextTb === 1; sample.advanceResumeCurrentClearResult = metadata.advanceResumeCurrentClearResult === 1; sample.consumeResumeCurrent = metadata.consumeResumeCurrent === 1; sample.consumeResumeCurrentMax = metadata.consumeResumeCurrentMax || 0; sample.consumeResumeCurrentRequireSameTb = metadata.consumeResumeCurrentRequireSameTb === 1; sample.consumeResumeCurrentResetDoInit = metadata.consumeResumeCurrentResetDoInit === 1; sample.dispatcher = metadata.dispatcher === 1; helperPtrs = metadata.helperPtrs || []; helperImportNames = metadata.helperImportNames || []; sample.helperImportNames = helperImportNames.slice(0, 8); sample.helperImportNameOverflow = Math.max(0, helperImportNames.length - sample.helperImportNames.length); sample.moduleTbPtrs = metadata.moduleTbPtrs || []; sample.moduleGuestPcs = metadata.moduleGuestPcs || []; sample.moduleGuestPcSignature = metadata.moduleGuestPcSignature || moduleGuestPcSignature( sample.moduleGuestPcs); sample.moduleWasmSizes = metadata.moduleWasmSizes || []; sample.moduleHelperClasses = metadata.moduleHelperClasses || []; sample.moduleHelperAccessClasses = metadata.moduleHelperAccessClasses || []; sample.moduleHelperNames = metadata.moduleHelperNames || []; sample.moduleHelperNameOverflows = metadata.moduleHelperNameOverflows || []; timingMark('fuse'); } catch (e) { root.parseFail++; sample.outcome = 'parse-fail'; sample.error = String(e && e.message || e).slice(0, 400); timingMark('fuse'); record(sample); return BigInt(0); } const validateStarted = performance.now(); const valid = WebAssembly.validate(fused); sample.validateMs = performance.now() - validateStarted; timingMark('validate'); if (!valid) { root.validateFail++; sample.outcome = 'validate-fail'; try { new WebAssembly.Module(fused); } catch (e) { sample.error = String(e && e.message || e).slice(0, 200); } record(sample); return BigInt(0); } root.validateOk++; const compileStarted = performance.now(); try { const module = new WebAssembly.Module(fused); sample.compileMs = performance.now() - compileStarted; timingMark('compile'); root.compileOk++; sample.outcome = 'compile-ok'; const cacheEntry = { module, bytes: fused.length, helperImports: sample.helperImports, tbs: len, }; let cacheable = 1; if (instantiateFused) { const instantiateStarted = performance.now(); try { const helperTrace = createHelperTrace(sample); let helperCalled = 0; let currentCtxPtr = 0; const ptrToBigInt = value => { if (typeof value === 'bigint') { return BigInt.asUintN(64, value); } return BigInt(Number(value) >>> 0); }; const low32 = value => Number(ptrToBigInt(value) & 0xffffffffn) >>> 0; const ctxDoInitOffset = Number(sample.ctxDoInitOffset || 40) >>> 0; const ctxRunTbsOffset = Number(sample.ctxRunTbsOffset || 0) >>> 0; const mapCtxTbPtr = tbPtr => { for (let modIndex = 0; modIndex < modules.length; modIndex++) { if (tbPtr === BigInt(modules[modIndex].tbPtr)) { return modIndex; } } return null; }; const readCtxSnapshot = () => { if (!helperTrace || !currentCtxPtr) { return null; } try { const base = bigintToI53Checked(currentCtxPtr); const tbPtr = memory.getBigInt64(base, 1); const out = { ctxPtrLow: low32(currentCtxPtr), tbPtrLow: low32(tbPtr), }; const tbIndex = mapCtxTbPtr(tbPtr); if (tbIndex !== null) { out.tbIndex = tbIndex; } if (ctxDoInitOffset) { out.doInit = memory.getUint32(base + ctxDoInitOffset, 1); } if (ctxRunTbsOffset) { out.runTbs = memory.getUint32(base + ctxRunTbsOffset, 1); } return out; } catch (e) { return { error: String(e && e.message || e).slice(0, 80), }; } }; const recordCtxSnapshot = (beforeCtx, afterCtx) => { if (!helperTrace) { return; } if (!beforeCtx || !afterCtx || beforeCtx.error || afterCtx.error) { helperTrace.ctxMissing++; return; } helperTrace.ctxSnapshots++; if (beforeCtx.tbPtrLow !== afterCtx.tbPtrLow) { helperTrace.ctxTbPtrChanged++; } if (beforeCtx.doInit !== afterCtx.doInit) { helperTrace.ctxDoInitChanged++; } if (beforeCtx.runTbs !== afterCtx.runTbs) { helperTrace.ctxRunTbsChanged++; } if (beforeCtx.doInit !== undefined) { bumpCount(helperTrace.byCtxDoInitBefore, String(beforeCtx.doInit)); } if (afterCtx.doInit !== undefined) { bumpCount(helperTrace.byCtxDoInitAfter, String(afterCtx.doInit)); } }; const helperUsesRetaddr = name => /(^helper_(ld|st).*_mmu$)|(_mmu$)/.test(String(name || "")); const mapHelperRetaddr = (name, args) => { if (!args.length) { return { retaddrKind: 'mmu', retaddrLow: 0, mapped: 0 }; } const retaddr = ptrToBigInt(args[args.length - 1]); const retaddrLow = Number(retaddr & 0xffffffffn) >>> 0; const info = { retaddrKind: 'mmu', retaddrLow, mapped: 0 }; const isStore = /^helper_st/.test(String(name || "")); if (args.length > 1) { info.addrLow = low32(args[1]); } const oiIndex = isStore ? 3 : 2; if (args.length > oiIndex) { info.oi = low32(args[oiIndex]); } if (isStore && args.length > 2) { const value = ptrToBigInt(args[2]); info.valueLow = Number(value & 0xffffffffn) >>> 0; info.valueHigh = Number((value >> 32n) & 0xffffffffn) >>> 0; } for (let modIndex = 0; modIndex < modules.length; modIndex++) { const mod = modules[modIndex]; const tbPtr = BigInt(mod.tbPtr); const wasmPtr = BigInt(mod.wasmPtr); const wasmEnd = wasmPtr + BigInt(mod.wasmSize || 0); const nextTbPtr = modIndex + 1 < modules.length ? BigInt(modules[modIndex + 1].tbPtr) : null; if (info.tbIndex === undefined && retaddr >= tbPtr && (!nextTbPtr || retaddr < nextTbPtr)) { info.tbIndex = modIndex; info.offsetFromTb = Number(retaddr - tbPtr); info.mapped = 1; } if (info.wasmTbIndex === undefined && retaddr >= wasmPtr && retaddr < wasmEnd) { info.wasmTbIndex = modIndex; info.offsetFromWasm = Number(retaddr - wasmPtr); info.mapped = 1; } } return info; }; const helper = { c: ctxPtr => { currentCtxPtr = ctxPtr; if (helperTrace) { traceHelperEvent(helperTrace, { type: 'ctx-capture', ctx: readCtxSnapshot(), }); } }, u: () => { const state = asyncifyStateName(Asyncify.state); const ok = (Asyncify.state != Asyncify.State.Unwinding) ? 1 : 0; if (helperTrace) { helperTrace.uChecks++; if (ok) { helperTrace.uNonZero++; } else { helperTrace.uZero++; } traceHelperEvent(helperTrace, { type: 'u', state, ok }); } return ok; }, h: () => { const called = helperCalled ? 1 : 0; helperCalled = 0; if (helperTrace) { helperTrace.helperStopChecks++; if (called) { helperTrace.helperStopHits++; } traceHelperEvent(helperTrace, { type: 'helper-stop-check', called, }); } return called; }, p: (ctxPtr, moduleIndex, currentTbPtr, expectedNextPtr, blockIdx, result) => { if (!inlineCheckpointStatsEnabled) { return; } const rootStats = stats.superblockInlineCheckpoints || (stats.superblockInlineCheckpoints = { enabled: 1, samples: 0, byModuleIndex: {}, byCtxRelation: {}, byModuleHelperAccessClass: {}, byBlockIndex: {}, recent: [], }); const at = Date.now(); const moduleIdx = Number(moduleIndex) >>> 0; const current = ptrToBigInt(currentTbPtr); const expected = ptrToBigInt(expectedNextPtr); const resultValue = ptrToBigInt(result); let ctxTbPtr = 0n; let doInit = null; let runTbs = null; try { const base = bigintToI53Checked(ctxPtr); ctxTbPtr = memory.getBigInt64(base, 1); if (ctxDoInitOffset) { doInit = memory.getUint32(base + ctxDoInitOffset, 1); } if (ctxRunTbsOffset) { runTbs = memory.getUint32(base + ctxRunTbsOffset, 1); } } catch (e) { ctxTbPtr = 0n; } let relation = 'other'; if (ctxTbPtr === 0n) { relation = 'none'; } else if (ctxTbPtr === current) { relation = 'current'; } else if (expected !== 0n && ctxTbPtr === expected) { relation = 'expected-next'; } const moduleHelperAccessClass = (sample.moduleHelperAccessClasses || [])[moduleIdx] || 'unknown'; const blockKey = String(Number(blockIdx) >>> 0); const moduleKey = String(moduleIdx); rootStats.samples++; rootStats.byModuleIndex[moduleKey] = (rootStats.byModuleIndex[moduleKey] || 0) + 1; rootStats.byCtxRelation[relation] = (rootStats.byCtxRelation[relation] || 0) + 1; rootStats.byModuleHelperAccessClass[moduleHelperAccessClass] = (rootStats.byModuleHelperAccessClass[moduleHelperAccessClass] || 0) + 1; rootStats.byBlockIndex[blockKey] = (rootStats.byBlockIndex[blockKey] || 0) + 1; const checkpointSample = { key: sample.key || null, moduleIndex: moduleIdx, moduleHelperAccessClass, relation, blockIndex: Number(blockIdx) >>> 0, ctxTbPtrLow: low32(ctxTbPtr), currentTbPtrLow: low32(current), expectedNextTbPtrLow: low32(expected), resultLow: low32(resultValue), doInit, runTbs, at, }; rootStats.last = checkpointSample; rootStats.recent.push(checkpointSample); if (rootStats.recent.length > 64) { rootStats.recent.shift(); } rootStats.updatedAt = at; stats.updatedAt = at; }, }; for (let i = 0; i < helperPtrs.length; i++) { const target = wasmTable.get(BigInt(helperPtrs[i])); if (!helperTrace && !stopAfterHelper && !disableAfterStoreHelper && !exitAfterStoreHelper) { helper[String(i)] = target; continue; } const name = helperImportNames[i] || `helper#${i}`; helper[String(i)] = (...args) => { const before = asyncifyStateName(Asyncify.state); helperCalled = 1; if (helperTrace) { helperTrace.calls++; bumpCount(helperTrace.byName, name); bumpCount(helperTrace.asyncBefore, before); } try { const retaddrInfo = (helperTrace || disableAfterStoreHelper || exitAfterStoreHelper) && helperUsesRetaddr(name) ? mapHelperRetaddr(name, args) : { retaddrKind: 'not-applicable' }; const ctxBefore = helperTrace ? readCtxSnapshot() : null; const ret = target(...args); const after = asyncifyStateName(Asyncify.state); const ctxAfter = helperTrace ? readCtxSnapshot() : null; if ((disableAfterStoreHelper || exitAfterStoreHelper) && /^helper_st.*_mmu$/.test(String(name || ""))) { const execRoot = stats.superblockExec || (stats.superblockExec = { enabled: 1, samples: 0, calls: 0, totalTbs: 0, totalActualTbs: 0, byOutcome: {}, byLength: {}, byActualLength: {}, byResult: {}, byState: {}, recent: [], }); const storeHelperLast = { name, key: sample.key || null, retaddrLow: retaddrInfo.retaddrLow, addrLow: retaddrInfo.addrLow, oi: retaddrInfo.oi, valueLow: retaddrInfo.valueLow, tbIndex: retaddrInfo.tbIndex, wasmTbIndex: retaddrInfo.wasmTbIndex, offsetFromTb: retaddrInfo.offsetFromTb, offsetFromWasm: retaddrInfo.offsetFromWasm, moduleHelperAccessClasses: sample.moduleHelperAccessClasses || [], moduleHelperNames: sample.moduleHelperNames || [], moduleWasmSizes: sample.moduleWasmSizes || [], at: Date.now(), }; execRoot.storeHelperLast = storeHelperLast; if (disableAfterStoreHelper) { execRoot.disableAfterStoreHelperTriggered = 1; execRoot.disableAfterStoreHelperLast = storeHelperLast; } if (exitAfterStoreHelper) { execRoot.exitAfterStoreHelperTriggered = 1; execRoot.exitAfterStoreHelperPending = 1; execRoot.exitAfterStoreHelperLast = storeHelperLast; } } if (helperTrace) { recordCtxSnapshot(ctxBefore, ctxAfter); bumpCount(helperTrace.asyncAfter, after); if (retaddrInfo.retaddrKind === 'mmu') { if (retaddrInfo.mapped) { helperTrace.retaddrMapped++; } else { helperTrace.retaddrUnmapped++; } if (retaddrInfo.tbIndex !== undefined) { bumpCount(helperTrace.byRetaddrTb, String(retaddrInfo.tbIndex)); } if (retaddrInfo.wasmTbIndex !== undefined) { bumpCount(helperTrace.byRetaddrWasmTb, String(retaddrInfo.wasmTbIndex)); } } traceHelperEvent(helperTrace, { type: 'helper', name, before, after, argc: args.length, ctxBefore, ctxAfter, ...retaddrInfo, }); } return ret; } catch (e) { const after = asyncifyStateName(Asyncify.state); if (helperTrace) { const retaddrInfo = helperUsesRetaddr(name) ? mapHelperRetaddr(name, args) : { retaddrKind: 'not-applicable' }; const ctxAfter = readCtxSnapshot(); recordCtxSnapshot(null, ctxAfter); helperTrace.throws++; bumpCount(helperTrace.asyncAfter, after); traceHelperEvent(helperTrace, { type: 'throw', name, before, after, ctxAfter, ...retaddrInfo, message: String(e && e.message || e).slice(0, 120), }); } throw e; } }; } const inst = new WebAssembly.Instance(module, { env: { memory: wasmMemory }, helper, }); sample.instantiateMs = performance.now() - instantiateStarted; timingMark('instantiate'); root.instantiateOk++; cacheEntry.instance = inst; cacheEntry.helperTrace = helperTrace; cacheEntry.funcPtr = addFunction(inst.exports.start, 'ii'); root._funcMeta.set(String(cacheEntry.funcPtr), { key: sample.key, reason: sample.reason, source: sample.source, tbs: sample.tbs, missingInstanceTbs: sample.missingInstanceTbs, imports: sample.imports, uniqueHelpers: sample.uniqueHelpers, helperImports: sample.helperImports, wasmBytes: sample.wasmBytes, fusedBytes: sample.fusedBytes, directBlockInit: sample.directBlockInit, stopAfterHelper: sample.stopAfterHelper, inlineBody: sample.inlineBody, inlineCheckpointStats: sample.inlineCheckpointStats, returnOnResumeCurrent: sample.returnOnResumeCurrent, advanceResumeCurrentToNextTb: sample.advanceResumeCurrentToNextTb, advanceResumeCurrentClearResult: sample.advanceResumeCurrentClearResult, consumeResumeCurrent: sample.consumeResumeCurrent, consumeResumeCurrentMax: sample.consumeResumeCurrentMax, consumeResumeCurrentRequireSameTb: sample.consumeResumeCurrentRequireSameTb, consumeResumeCurrentResetDoInit: sample.consumeResumeCurrentResetDoInit, dispatcher: sample.dispatcher, helperClass: sample.helperClass || null, helperAccessClass: sample.helperAccessClass || null, helperNames: sample.helperNames || null, helperChainKey: sample.helperChainKey || null, helperImportNames: sample.helperImportNames || null, helperImportNameOverflow: sample.helperImportNameOverflow || 0, moduleTbPtrs: sample.moduleTbPtrs || [], moduleGuestPcs: sample.moduleGuestPcs || [], moduleGuestPcSignature: sample.moduleGuestPcSignature || null, moduleWasmSizes: sample.moduleWasmSizes || [], moduleHelperClasses: sample.moduleHelperClasses || [], moduleHelperAccessClasses: sample.moduleHelperAccessClasses || [], moduleHelperNames: sample.moduleHelperNames || [], moduleHelperNameOverflows: sample.moduleHelperNameOverflows || [], helperTrace, }); Module.__wasm_tb.inst_gc_registry.register(inst, "tbinstance"); } catch (e) { sample.instantiateMs = performance.now() - instantiateStarted; timingMark('instantiate'); root.instantiateFail++; sample.outcome = 'instantiate-fail'; sample.error = String(e && e.message || e).slice(0, 200); cacheable = 0; } } if (cacheable) { root._cache.set(sample.key, cacheEntry); } } catch (e) { sample.compileMs = performance.now() - compileStarted; timingMark('compile'); root.compileFail++; sample.outcome = 'compile-fail'; sample.error = String(e && e.message || e).slice(0, 160); } timingMark('cache-store'); record(sample); return BigInt(executeFused && root._cache.has(sample.key) ? (root._cache.get(sample.key).funcPtr || 0) : 0); }
function wasm64_superblock_store_helper_disable_triggered() { const stats = globalThis.__qemuWasm64WasmTbStats || {}; const root = stats.superblockExec || {}; return root.disableAfterStoreHelperTriggered ? 1 : 0; }
function wasm64_superblock_helper_chain_disable_triggered() { const stats = globalThis.__qemuWasm64WasmTbStats || {}; const root = stats.superblockExec || {}; return root.disableAfterHelperChainTriggered ? 1 : 0; }
function wasm64_superblock_helper_chain_skip_consume() { const stats = globalThis.__qemuWasm64WasmTbStats || {}; const root = stats.superblockExec || {}; const pending = Number(root.skipAfterHelperChainPending || 0); if (pending <= 0) { return 0; } root.skipAfterHelperChainPending = pending - 1; root.skipAfterHelperChainSkips = (root.skipAfterHelperChainSkips || 0) + 1; root.updatedAt = Date.now(); stats.updatedAt = root.updatedAt; return 1; }
function wasm64_superblock_store_helper_exit_triggered() { const stats = globalThis.__qemuWasm64WasmTbStats || {}; const root = stats.superblockExec || {}; if (!root.exitAfterStoreHelperPending) { return 0; } root.exitAfterStoreHelperPending = 0; return 1; }
function wasm64_superblock_background_build_guard_js_stats(probes,skips,max_probes) { const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.superblockBackgroundBuildGuard || (stats.superblockBackgroundBuildGuard = { enabled: 1, reports: 0, }); const at = Date.now(); root.reports++; root.probes = Number(probes) >>> 0; root.skips = Number(skips) >>> 0; root.maxProbes = Number(max_probes) >>> 0; root.last = { probes: root.probes, skips: root.skips, maxProbes: root.maxProbes, at, }; root.updatedAt = at; stats.updatedAt = at; }
function wasm64_partial_resume_js_stats(route,from_tb,to_tb,func_ptr,primary,secondary,calls,max_calls,res_low,state_flags,helper_flags) { const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.partialResume || (stats.partialResume = { enabled: 1, samples: 0, byRoute: {}, byState: {}, byTransition: {}, byResult: {}, byHelperAccessClass: {}, recent: [], }); const routeNames = [ 'unknown', 'superblock', 'trace-runtime', 'normal-force-tci', 'normal-wasm-instance', 'normal-tci-counter', 'normal-tci-gc', 'normal-instantiate', ]; const ptrHex = value => { const bigint = typeof value === 'bigint' ? value : BigInt(Math.trunc(Number(value) || 0)); return '0x' + bigint.toString(16); }; const flags = Number(state_flags) >>> 0; const helperFlags = Number(helper_flags) >>> 0; const stateNames = []; if (flags & 1) { stateNames.push('tb-null'); } if (flags & 2) { stateNames.push('same-tb'); } if (flags & 4) { stateNames.push('changed-tb'); } if (flags & 8) { stateNames.push('resume-current'); } if (flags & 16) { stateNames.push('do-init'); } if (flags & 32) { stateNames.push('store-helper-exit'); } if (flags & 64) { stateNames.push('called-wasm'); } if (flags & 128) { stateNames.push('resume-next-match'); } if (flags & 256) { stateNames.push('resume-next-miss'); } const fromHex = ptrHex(from_tb); const toHex = ptrHex(to_tb); const funcKey = String(func_ptr || 0); const routeName = routeNames[Number(route) >>> 0] || 'unknown'; const stateKey = stateNames.join('+') || 'none'; const helperAccessClassFromFlags = flags => { const any = (flags & 1) !== 0; const loadMmu = (flags & 2) !== 0; const storeMmu = (flags & 4) !== 0; const other = (flags & 8) !== 0; if (!any) { return 'none'; } if (storeMmu && !loadMmu && !other) { return 'store-mmu-only'; } if (loadMmu && !storeMmu && !other) { return 'load-mmu-only'; } if (loadMmu && storeMmu) { return 'load+store-mmu'; } if (storeMmu) { return 'store-mixed'; } if (loadMmu) { return 'load-mixed'; } return 'helper'; }; const tbHelperAccessClass = helperAccessClassFromFlags(helperFlags); const transitionKey = !to_tb ? 'tb-null' : (fromHex === toHex ? 'same-tb' : 'changed-tb'); const sample = { route: routeName, from: fromHex, to: toHex, transition: transitionKey, primary: Number(primary) >>> 0, secondary: Number(secondary) >>> 0, calls: Number(calls) >>> 0, maxCalls: Number(max_calls) >>> 0, funcPtr: funcKey, resLow: Number(res_low) >>> 0, stateFlags: flags, state: stateKey, helperAccessFlags: helperFlags, tbHelperAccessClass, at: Date.now(), }; const buildRoot = stats.superblockBuilds || {}; const funcMeta = buildRoot._funcMeta ? buildRoot._funcMeta.get(funcKey) || null : null; if (funcMeta) { sample.buildReason = funcMeta.reason; sample.buildSource = funcMeta.source; sample.buildKey = funcMeta.key; sample.tbs = funcMeta.tbs; sample.missingInstanceTbs = funcMeta.missingInstanceTbs; sample.helperClass = funcMeta.helperClass; sample.helperAccessClass = funcMeta.helperAccessClass; sample.helperChainKey = funcMeta.helperChainKey; sample.helperImportNames = funcMeta.helperImportNames || []; sample.inlineBody = funcMeta.inlineBody; sample.inlineCheckpointStats = funcMeta.inlineCheckpointStats; sample.returnOnResumeCurrent = funcMeta.returnOnResumeCurrent; sample.advanceResumeCurrentToNextTb = funcMeta.advanceResumeCurrentToNextTb; sample.advanceResumeCurrentClearResult = funcMeta.advanceResumeCurrentClearResult; sample.consumeResumeCurrent = funcMeta.consumeResumeCurrent; sample.consumeResumeCurrentMax = funcMeta.consumeResumeCurrentMax; sample.consumeResumeCurrentRequireSameTb = funcMeta.consumeResumeCurrentRequireSameTb; sample.consumeResumeCurrentResetDoInit = funcMeta.consumeResumeCurrentResetDoInit; } if (!sample.helperAccessClass) { sample.helperAccessClass = tbHelperAccessClass; } root.samples++; root.byRoute[routeName] = (root.byRoute[routeName] || 0) + 1; root.byState[stateKey] = (root.byState[stateKey] || 0) + 1; root.byTransition[transitionKey] = (root.byTransition[transitionKey] || 0) + 1; root.byResult[String(sample.resLow)] = (root.byResult[String(sample.resLow)] || 0) + 1; root.byHelperAccessClass[sample.helperAccessClass] = (root.byHelperAccessClass[sample.helperAccessClass] || 0) + 1; root.last = sample; root.recent.push(sample); if (root.recent.length > 128) { root.recent.shift(); } root.updatedAt = sample.at; stats.updatedAt = sample.at; }
function wasm64_tcg_boundary_trace_js_stats(route,route_flags,from_tb,to_tb,expected_next_tb,func_ptr,res_low,state_flags,helper_flags,to_helper_flags,entry_pc,to_pc,expected_next_pc,final_pc) { const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.tcgBoundaryTrace || (stats.tcgBoundaryTrace = { enabled: 1, samples: 0, byRoute: {}, byState: {}, byTransition: {}, byHelperAccessClass: {}, byToHelperAccessClass: {}, byRouteAndState: {}, byExpectedNext: {}, byEntryPc: {}, byToPc: {}, byFinalPc: {}, byPcEdge: {}, byHpetDelta: {}, recent: [], }); const routeNames = [ 'unknown', 'superblock', 'trace-runtime', 'normal-force-tci', 'normal-wasm-instance', 'normal-tci-counter', 'normal-tci-gc', 'normal-instantiate', 'runtime-budget', 'instantiate-budget', ]; const ptrBig = value => typeof value === 'bigint' ? BigInt.asUintN(64, value) : BigInt(Math.trunc(Number(value) || 0)); const ptrHex = value => '0x' + ptrBig(value).toString(16); const ptrZero = value => ptrBig(value) === 0n; const ptrEq = (a, b) => ptrBig(a) === ptrBig(b); const u64Hex = value => { const raw = typeof value === 'bigint' ? BigInt.asUintN(64, value) : BigInt(Math.trunc(Number(value) || 0)); return '0x' + raw.toString(16); }; const bump = (obj, key) => { obj[key] = (obj[key] || 0) + 1; }; const helperAccessClassFromFlags = flags => { flags = Number(flags) >>> 0; const any = (flags & 1) !== 0; const loadMmu = (flags & 2) !== 0; const storeMmu = (flags & 4) !== 0; const other = (flags & 8) !== 0; if (!any) { return 'none'; } if (storeMmu && !loadMmu && !other) { return 'store-mmu-only'; } if (loadMmu && !storeMmu && !other) { return 'load-mmu-only'; } if (loadMmu && storeMmu) { return 'load+store-mmu'; } if (storeMmu) { return 'store-mixed'; } if (loadMmu) { return 'load-mixed'; } return 'helper'; }; const stateKeyFromFlags = flags => { const names = []; flags = Number(flags) >>> 0; if (flags & 1) { names.push('tb-null'); } if (flags & 2) { names.push('same-tb'); } if (flags & 4) { names.push('changed-tb'); } if (flags & 8) { names.push('resume-current'); } if (flags & 16) { names.push('do-init'); } if (flags & 32) { names.push('store-helper-exit'); } if (flags & 64) { names.push('called-wasm'); } if (flags & 128) { names.push('resume-next-match'); } if (flags & 256) { names.push('resume-next-miss'); } return names.join('+') || 'none'; }; const routeId = Number(route) >>> 0; const routeName = routeNames[routeId] || 'unknown'; const stateKey = stateKeyFromFlags(state_flags); const helperClass = helperAccessClassFromFlags(helper_flags); const toHelperClass = helperAccessClassFromFlags(to_helper_flags); let transition = 'tb-null'; let expectedNext = 'none'; if (!ptrZero(to_tb)) { if (ptrEq(to_tb, from_tb)) { transition = 'same-tb'; } else if (!ptrZero(expected_next_tb) && ptrEq(to_tb, expected_next_tb)) { transition = 'expected-next'; } else { transition = 'changed-tb'; } } if (!ptrZero(expected_next_tb)) { expectedNext = ptrEq(to_tb, expected_next_tb) ? 'match' : 'miss'; } const entryPcHex = u64Hex(entry_pc); const toPcHex = u64Hex(to_pc); const expectedNextPcHex = u64Hex(expected_next_pc); const finalPcHex = u64Hex(final_pc); const hpet = globalThis.__qemuWasm64HpetStats || {}; const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0); const tcg = globalThis.__qemuWasm64TcgStats || {}; const sample = { route: routeName, routeId, routeFlags: Number(route_flags) >>> 0, traceDispatched: (Number(route_flags) & 2) !== 0, superblockDispatched: (Number(route_flags) & 4) !== 0, normalTbExecuted: (Number(route_flags) & 8) !== 0, calledWasm: (Number(route_flags) & 16) !== 0, transition, expectedNext, from: ptrHex(from_tb), to: ptrHex(to_tb), expectedNextTb: ptrHex(expected_next_tb), funcPtr: ptrHex(func_ptr), entryPc: entryPcHex, toPc: toPcHex, expectedNextPc: expectedNextPcHex, finalPc: finalPcHex, resLow: Number(res_low) >>> 0, stateFlags: Number(state_flags) >>> 0, state: stateKey, helperAccessFlags: Number(helper_flags) >>> 0, helperAccessClass: helperClass, toHelperAccessFlags: Number(to_helper_flags) >>> 0, toHelperAccessClass: toHelperClass, hpetDelta, entries: Number(tcg.entries || 0), exits: Number(tcg.exits || 0), schedules: Number(tcg.schedules || 0), guestTimerProgress: Number(tcg.guestTimerProgress || 0), at: Date.now(), }; root.samples++; bump(root.byRoute, routeName); bump(root.byState, stateKey); bump(root.byTransition, transition); bump(root.byHelperAccessClass, helperClass); bump(root.byToHelperAccessClass, toHelperClass); bump(root.byRouteAndState, `${routeName}|${stateKey}`); bump(root.byExpectedNext, expectedNext); bump(root.byEntryPc, entryPcHex); bump(root.byToPc, toPcHex); bump(root.byFinalPc, finalPcHex); bump(root.byPcEdge, `${entryPcHex}>${toPcHex}`); bump(root.byHpetDelta, String(hpetDelta)); root.last = sample; root.recent.push(sample); let limit = 512; const env = globalThis.__qemuWasm64Env || {}; const limitRaw = Number(env.QEMU_WASM64_TCG_BOUNDARY_TRACE_LIMIT || 512); if (Number.isFinite(limitRaw) && limitRaw > 0) { limit = Math.min(Math.trunc(limitRaw), 32768); } while (root.recent.length > limit) { root.recent.shift(); } root.updatedAt = sample.at; stats.updatedAt = sample.at; }
function wasm64_post873_tb_exit_edge_js_stats(route,route_flags,from_tb,to_tb,expected_next_tb,func_ptr,res_low,loop_count,loop_budget,helper_flags,to_helper_flags,from_counter,to_counter,from_wasm_size,to_wasm_size,entry_pc,to_pc,expected_next_pc,final_pc) { const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const env = globalThis.__qemuWasm64Env || {}; const exactRoot = stats.postdiffExactProbe || {}; const pc5510e0 = Number(exactRoot.pc5510e0Enter || 0); const pc5b1120 = Number(exactRoot.pc5b1120Enter || 0); const pc5b11dd = Number(exactRoot.pc5b11ddEnter || 0); const cfg = (name, fallback) => { const raw = Number(env[name]); return Number.isFinite(raw) ? Math.trunc(raw) : fallback; }; const minPc5510e0 = cfg( 'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_MIN_PC5510E0', 0); const maxPc5510e0 = cfg( 'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_MAX_PC5510E0', 2000); const minPc5b1120 = cfg( 'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_MIN_PC5B1120', 36000); const maxPc5b1120 = cfg( 'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_MAX_PC5B1120', 0); const minPc5b11dd = cfg( 'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_MIN_PC5B11DD', 860); const maxPc5b11dd = cfg( 'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_MAX_PC5B11DD', 900); const inWindow = pc5510e0 >= minPc5510e0 && (!maxPc5510e0 || pc5510e0 <= maxPc5510e0) && pc5b1120 >= minPc5b1120 && (!maxPc5b1120 || pc5b1120 <= maxPc5b1120) && pc5b11dd >= minPc5b11dd && (!maxPc5b11dd || pc5b11dd <= maxPc5b11dd); const root = stats.post873TbExitEdgeTrace || (stats.post873TbExitEdgeTrace = { enabled: 1, considered: 0, samples: 0, outsideWindow: 0, byFromPc: {}, byToPc: {}, byFinalPc: {}, byEdge: {}, byExact: {}, byTransition: {}, byExpectedNext: {}, byHelperAccessClass: {}, recent: [], }); const ptrBig = value => typeof value === 'bigint' ? BigInt.asUintN(64, value) : BigInt.asUintN(64, BigInt(Math.trunc(Number(value) || 0))); const ptrHex = value => '0x' + ptrBig(value).toString(16); const pcHex = value => ptrHex(value); const pcName = value => { const pc = ptrBig(value); if (pc === 0x7df4495510e0n) { return 'pc5510e0'; } if (pc === 0x7df4495b10ebn) { return 'pc5b10eb'; } if (pc === 0x7df4495b1120n) { return 'pc5b1120'; } if (pc === 0x7df4495b11ban) { return 'pc5b11ba'; } if (pc === 0x7df4495b11ddn) { return 'pc5b11dd'; } if (pc === 0x7df4495b1210n) { return 'pc5b1210'; } if (pc === 0xfffff80030dd19c0n) { return 'pc30dd19c0'; } if (pc === 0xfffff8002e2dc455n) { return 'pc2e2dc455'; } if (pc === 0n) { return 'zero'; } return pcHex(value); }; const bump = (obj, key) => { obj[key] = (obj[key] || 0) + 1; }; const helperAccessClassFromFlags = flags => { flags = Number(flags) >>> 0; const any = (flags & 1) !== 0; const loadMmu = (flags & 2) !== 0; const storeMmu = (flags & 4) !== 0; const other = (flags & 8) !== 0; if (!any) { return 'none'; } if (storeMmu && !loadMmu && !other) { return 'store-mmu-only'; } if (loadMmu && !storeMmu && !other) { return 'load-mmu-only'; } if (loadMmu && storeMmu && !other) { return 'load-store-mmu-only'; } return 'mixed-or-other'; }; const routeNames = [ 'unknown', 'superblock', 'trace-runtime', 'normal-force-tci', 'normal-wasm-instance', 'normal-tci-counter', 'normal-tci-gc', 'normal-instantiate', 'runtime-budget', 'instantiate-budget', ]; const routeName = routeNames[Number(route) >>> 0] || 'unknown'; const fromPcName = pcName(entry_pc); const toPcName = pcName(to_pc); const finalPcName = pcName(final_pc); const expectedNextPcName = pcName(expected_next_pc); const fromPtr = ptrHex(from_tb); const toPtr = ptrHex(to_tb); const expectedPtr = ptrHex(expected_next_tb); const transition = ptrBig(to_tb) === 0n ? 'tb-null' : (ptrBig(from_tb) === ptrBig(to_tb) ? 'same-tb' : (ptrBig(expected_next_tb) !== 0n && ptrBig(to_tb) === ptrBig(expected_next_tb) ? 'expected-next' : 'changed-tb')); const expectedNext = ptrBig(expected_next_tb) === 0n ? 'none' : (ptrBig(to_tb) === ptrBig(expected_next_tb) ? 'match' : 'miss'); const hpet = globalThis.__qemuWasm64HpetStats || {}; const tcg = globalThis.__qemuWasm64TcgStats || {}; const selected = tcg.selectedPcLoopStats || {}; const selectedLast = selected.last ? { key: selected.last.key || null, guestPc: selected.last.guestPc || null, loops: Number(selected.last.loops || 0), route: Number(selected.last.route || 0), helperAccessClass: selected.last.helperAccessClass || null, } : null; const exact = { pc5510e0, pc5b1120, pc5b11dd }; const exactKey = `${pc5510e0}/${pc5b1120}/${pc5b11dd}`; const now = Date.now(); root.considered++; if (!inWindow) { root.outsideWindow++; root.lastOutside = { exact, fromPc: fromPcName, toPc: toPcName, finalPc: finalPcName, at: now, }; root.updatedAt = now; stats.updatedAt = now; return; } const sample = { route: routeName, routeId: Number(route) >>> 0, routeFlags: Number(route_flags) >>> 0, traceDispatched: (Number(route_flags) & 2) !== 0, superblockDispatched: (Number(route_flags) & 4) !== 0, normalTbExecuted: (Number(route_flags) & 8) !== 0, calledWasm: (Number(route_flags) & 16) !== 0, transition, expectedNext, from: fromPtr, to: toPtr, expectedNextTb: expectedPtr, funcPtr: ptrHex(func_ptr), fromPc: fromPcName, toPc: toPcName, expectedNextPc: expectedNextPcName, finalPc: finalPcName, entryPc: pcHex(entry_pc), toPcHex: pcHex(to_pc), expectedNextPcHex: pcHex(expected_next_pc), finalPcHex: pcHex(final_pc), resLow: Number(res_low) >>> 0, loopCount: Number(loop_count) >>> 0, loopBudget: Number(loop_budget) >>> 0, fromCounter: Number(from_counter) | 0, toCounter: Number(to_counter) | 0, fromWasmSize: Number(from_wasm_size) >>> 0, toWasmSize: Number(to_wasm_size) >>> 0, helperAccessFlags: Number(helper_flags) >>> 0, helperAccessClass: helperAccessClassFromFlags(helper_flags), toHelperAccessFlags: Number(to_helper_flags) >>> 0, toHelperAccessClass: helperAccessClassFromFlags(to_helper_flags), exact, exactKey, hpetDelta: Number(hpet.minPeriodOverrideCallbackDelta || 0), entries: Number(tcg.entries || 0), exits: Number(tcg.exits || 0), schedules: Number(tcg.schedules || 0), guestTimerProgress: Number(tcg.guestTimerProgress || 0), selectedLast, at: now, }; root.samples++; bump(root.byFromPc, fromPcName); bump(root.byToPc, toPcName); bump(root.byFinalPc, finalPcName); bump(root.byEdge, `${fromPcName}>${toPcName}`); bump(root.byExact, exactKey); bump(root.byTransition, transition); bump(root.byExpectedNext, expectedNext); bump(root.byHelperAccessClass, sample.helperAccessClass); root.last = sample; if (pc5b11dd < 873 && fromPcName === 'pc5b1120') { root.lastBefore873Pc5b1120Exit = sample; } if (pc5b11dd >= 873 && fromPcName === 'pc5b1120') { root.lastAtOrAfter873Pc5b1120Exit = sample; if (!root.firstAtOrAfter873Pc5b1120Exit) { root.firstAtOrAfter873Pc5b1120Exit = sample; } } if (pc5b11dd >= 873 && fromPcName !== 'pc5b1120') { root.lastAtOrAfter873NonPc5b1120Exit = sample; if (!root.firstAtOrAfter873NonPc5b1120Exit) { root.firstAtOrAfter873NonPc5b1120Exit = sample; } } if (pc5b11dd >= 872 && finalPcName === 'pc5b11ba') { root.lastFinalPc5b11ba = sample; if (!root.firstFinalPc5b11ba) { root.firstFinalPc5b11ba = sample; } } if (pc5b11dd >= 873 && fromPcName === 'pc5b11ba') { root.lastAtOrAfter873Pc5b11baExit = sample; if (!root.firstAtOrAfter873Pc5b11baExit) { root.firstAtOrAfter873Pc5b11baExit = sample; } } if (pc5b11dd >= 873 && finalPcName === 'pc5b1210') { root.lastFinalPc5b1210 = sample; if (!root.firstFinalPc5b1210) { root.firstFinalPc5b1210 = sample; } } if (pc5b11dd >= 873 && fromPcName === 'pc5b1210') { root.lastAtOrAfter873Pc5b1210Exit = sample; if (!root.firstAtOrAfter873Pc5b1210Exit) { root.firstAtOrAfter873Pc5b1210Exit = sample; } } root.recent.push(sample); let limit = cfg( 'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_RECENT_MAX', 192); if (!Number.isFinite(limit) || limit <= 0) { limit = 192; } limit = Math.min(limit, 4096); while (root.recent.length > limit) { root.recent.shift(); } root.updatedAt = now; stats.updatedAt = now; }
function wasm64_superblock_resume_followup_js_stats(prev_from_tb,resume_tb,entry_tb,to_tb,func_ptr,route,route_flags,prev_chain_len,prev_actual_tbs,res_low,state_flags,prev_state_flags,prev_helper_flags,entry_helper_flags,entry_next_tb,entry_instance_func,entry_superblock_func,entry_trace_hot_count,entry_counter,entry_header_flags,entry_superblock_chain_len,entry_superblock_helper_flags,entry_superblock_negative_until_hot_count,entry_min_hits,entry_min_exec_tbs,entry_next_next_tb,entry_next_instance_func,entry_next_trace_hot_count,entry_next_header_flags,entry_next_helper_flags,entry_next_load_helper_count,entry_next_store_helper_count,entry_next_other_helper_count,entry_next_first_helper_kind,entry_next_last_helper_kind,entry_pc,final_pc) { const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.superblockResumeFollowups || (stats.superblockResumeFollowups = { enabled: 1, samples: 0, byRoute: {}, byEntryRelation: {}, byFinalRelation: {}, byState: {}, byPrevState: {}, byPrevHelperAccessClass: {}, byEntryHelperAccessClass: {}, byEntryHasNextTb: {}, byEntryHotEnough: {}, byEntryHasInstance: {}, byEntryHasSuperblockFunc: {}, byEntrySuperblockChainLen: {}, byEntryNegativeCacheActive: {}, byEntryNextHotEnough: {}, byEntryNextHelperAccessClass: {}, byEntryNextFirstHelperKind: {}, byEntryNextLastHelperKind: {}, byEntryNextHelperShape: {}, byEntryPc: {}, byFinalPc: {}, recent: [], }); const routeNames = [ 'unknown', 'superblock', 'trace-runtime', 'normal-force-tci', 'normal-wasm-instance', 'normal-tci-counter', 'normal-tci-gc', 'normal-instantiate', 'runtime-budget', 'instantiate-budget', ]; const ptrBig = value => typeof value === 'bigint' ? BigInt.asUintN(64, value) : BigInt(Math.trunc(Number(value) || 0)); const ptrHex = value => '0x' + ptrBig(value).toString(16); const ptrLow = value => Number(ptrBig(value) & 0xffffffffn) >>> 0; const ptrEq = (a, b) => ptrBig(a) === ptrBig(b); const ptrZero = value => ptrBig(value) === 0n; const stateKeyFromFlags = flags => { const names = []; flags = Number(flags) >>> 0; if (flags & 1) { names.push('tb-null'); } if (flags & 2) { names.push('same-tb'); } if (flags & 4) { names.push('changed-tb'); } if (flags & 8) { names.push('resume-current'); } if (flags & 16) { names.push('do-init'); } if (flags & 32) { names.push('store-helper-exit'); } if (flags & 64) { names.push('called-wasm'); } if (flags & 128) { names.push('resume-next-match'); } if (flags & 256) { names.push('resume-next-miss'); } return names.join('+') || 'none'; }; const helperAccessClassFromFlags = flags => { flags = Number(flags) >>> 0; const any = (flags & 1) !== 0; const loadMmu = (flags & 2) !== 0; const storeMmu = (flags & 4) !== 0; const other = (flags & 8) !== 0; if (!any) { return 'none'; } if (storeMmu && !loadMmu && !other) { return 'store-mmu-only'; } if (loadMmu && !storeMmu && !other) { return 'load-mmu-only'; } if (loadMmu && storeMmu) { return 'load+store-mmu'; } if (storeMmu) { return 'store-mixed'; } if (loadMmu) { return 'load-mixed'; } return 'helper'; }; const helperKindName = kind => { switch (Number(kind) >>> 0) { case 1: return 'load-mmu'; case 2: return 'store-mmu'; case 3: return 'other'; default: return 'none'; } }; const routeId = Number(route) >>> 0; const routeName = routeNames[routeId] || 'unknown'; const flags = Number(route_flags) >>> 0; const entryRelation = ptrEq(entry_tb, resume_tb) ? 'resume-entry' : 'other-entry'; let finalRelation = 'tb-null'; if (!ptrZero(to_tb)) { if (ptrEq(to_tb, entry_tb)) { finalRelation = 'same-entry'; } else if (ptrEq(to_tb, resume_tb)) { finalRelation = 'same-resume'; } else { finalRelation = 'changed'; } } const stateKey = stateKeyFromFlags(state_flags); const prevStateKey = stateKeyFromFlags(prev_state_flags); const prevHelperAccessClass = helperAccessClassFromFlags(prev_helper_flags); const entryHelperAccessClass = helperAccessClassFromFlags(entry_helper_flags); const at = Date.now(); const sample = { route: routeName, routeId, entryRelation, finalRelation, prevFrom: ptrHex(prev_from_tb), resumeTb: ptrHex(resume_tb), entryTb: ptrHex(entry_tb), toTb: ptrHex(to_tb), funcPtr: ptrHex(func_ptr), entryNextTb: ptrHex(entry_next_tb), entryNextNextTb: ptrHex(entry_next_next_tb), entryInstanceFunc: ptrHex(entry_instance_func), entryNextInstanceFunc: ptrHex(entry_next_instance_func), entrySuperblockFunc: ptrHex(entry_superblock_func), prevFromLow: ptrLow(prev_from_tb), resumeTbLow: ptrLow(resume_tb), entryTbLow: ptrLow(entry_tb), toTbLow: ptrLow(to_tb), entryNextTbLow: ptrLow(entry_next_tb), entryNextNextTbLow: ptrLow(entry_next_next_tb), prevChainLen: Number(prev_chain_len) >>> 0, prevActualTbs: Number(prev_actual_tbs) >>> 0, resLow: Number(res_low) >>> 0, stateFlags: Number(state_flags) >>> 0, state: stateKey, prevStateFlags: Number(prev_state_flags) >>> 0, prevState: prevStateKey, prevHelperAccessClass, entryHelperAccessClass, routeFlags: flags, matchedEntry: (flags & 1) !== 0, traceDispatched: (flags & 2) !== 0, superblockDispatched: (flags & 4) !== 0, normalTbExecuted: (flags & 8) !== 0, calledWasm: (flags & 16) !== 0, entryTraceHotCount: Number(entry_trace_hot_count) >>> 0, entryCounter: Number(entry_counter) | 0, entryHeaderFlags: Number(entry_header_flags) >>> 0, entryHasCall: ((Number(entry_header_flags) >>> 0) & 1) !== 0, entryHelperBoundary: ((Number(entry_header_flags) >>> 0) & 2) !== 0, entryHasNextTb: !ptrZero(entry_next_tb), entryNextHasNextTb: !ptrZero(entry_next_next_tb), entryHasInstance: !ptrZero(entry_instance_func), entryNextHasInstance: !ptrZero(entry_next_instance_func), entryHasSuperblockFunc: !ptrZero(entry_superblock_func), entrySuperblockChainLen: Number(entry_superblock_chain_len) >>> 0, entrySuperblockHelperAccessClass: helperAccessClassFromFlags(entry_superblock_helper_flags), entrySuperblockNegativeUntilHotCount: Number(entry_superblock_negative_until_hot_count) >>> 0, entryMinHits: Number(entry_min_hits) >>> 0, entryMinExecTbs: Number(entry_min_exec_tbs) >>> 0, entryHotEnough: (Number(entry_trace_hot_count) >>> 0) >= (Number(entry_min_hits) >>> 0), entryNegativeCacheActive: (Number(entry_superblock_negative_until_hot_count) >>> 0) > (Number(entry_trace_hot_count) >>> 0), entryNextTraceHotCount: Number(entry_next_trace_hot_count) >>> 0, entryNextHeaderFlags: Number(entry_next_header_flags) >>> 0, entryNextHelperBoundary: ((Number(entry_next_header_flags) >>> 0) & 2) !== 0, entryNextHelperAccessClass: helperAccessClassFromFlags(entry_next_helper_flags), entryNextLoadHelperCount: Number(entry_next_load_helper_count) >>> 0, entryNextStoreHelperCount: Number(entry_next_store_helper_count) >>> 0, entryNextOtherHelperCount: Number(entry_next_other_helper_count) >>> 0, entryNextFirstHelperKind: helperKindName(entry_next_first_helper_kind), entryNextLastHelperKind: helperKindName(entry_next_last_helper_kind), entryNextHotEnough: (Number(entry_next_trace_hot_count) >>> 0) >= (Number(entry_min_hits) >>> 0), entryPc: ptrLow(entry_pc), finalPc: ptrLow(final_pc), at, }; sample.entryPcHex = ptrHex(entry_pc); sample.finalPcHex = ptrHex(final_pc); sample.entryNextHelperShape = `${sample.entryNextFirstHelperKind}->${sample.entryNextLastHelperKind}` + `|ld${sample.entryNextLoadHelperCount}` + `|st${sample.entryNextStoreHelperCount}` + `|oth${sample.entryNextOtherHelperCount}`; root.samples++; root.byRoute[routeName] = (root.byRoute[routeName] || 0) + 1; root.byEntryRelation[entryRelation] = (root.byEntryRelation[entryRelation] || 0) + 1; root.byFinalRelation[finalRelation] = (root.byFinalRelation[finalRelation] || 0) + 1; root.byState[stateKey] = (root.byState[stateKey] || 0) + 1; root.byPrevState[prevStateKey] = (root.byPrevState[prevStateKey] || 0) + 1; root.byPrevHelperAccessClass[prevHelperAccessClass] = (root.byPrevHelperAccessClass[prevHelperAccessClass] || 0) + 1; root.byEntryHelperAccessClass[entryHelperAccessClass] = (root.byEntryHelperAccessClass[entryHelperAccessClass] || 0) + 1; const countBool = (map, value) => { const key = value ? 'true' : 'false'; map[key] = (map[key] || 0) + 1; }; countBool(root.byEntryHasNextTb, sample.entryHasNextTb); countBool(root.byEntryHotEnough, sample.entryHotEnough); countBool(root.byEntryHasInstance, sample.entryHasInstance); countBool(root.byEntryHasSuperblockFunc, sample.entryHasSuperblockFunc); countBool(root.byEntryNegativeCacheActive, sample.entryNegativeCacheActive); countBool(root.byEntryNextHotEnough, sample.entryNextHotEnough); root.byEntrySuperblockChainLen[sample.entrySuperblockChainLen] = (root.byEntrySuperblockChainLen[sample.entrySuperblockChainLen] || 0) + 1; root.byEntryNextHelperAccessClass[sample.entryNextHelperAccessClass] = (root.byEntryNextHelperAccessClass[sample.entryNextHelperAccessClass] || 0) + 1; root.byEntryNextFirstHelperKind[sample.entryNextFirstHelperKind] = (root.byEntryNextFirstHelperKind[sample.entryNextFirstHelperKind] || 0) + 1; root.byEntryNextLastHelperKind[sample.entryNextLastHelperKind] = (root.byEntryNextLastHelperKind[sample.entryNextLastHelperKind] || 0) + 1; root.byEntryNextHelperShape[sample.entryNextHelperShape] = (root.byEntryNextHelperShape[sample.entryNextHelperShape] || 0) + 1; root.byEntryPc[sample.entryPcHex] = (root.byEntryPc[sample.entryPcHex] || 0) + 1; root.byFinalPc[sample.finalPcHex] = (root.byFinalPc[sample.finalPcHex] || 0) + 1; root.last = sample; root.recent.push(sample); if (root.recent.length > 128) { root.recent.shift(); } root.updatedAt = at; stats.updatedAt = at; }
function wasm64_superblock_entry_pc_call_limit_js_stats(entry_pc,range_low,range_high,limit,call_count,skip_count,helper_flags,phase,pre_progress_seen,pre_progress_disabled,pre_progress_calls,pre_progress_actual_tbs,pre_progress_cap_progress_actual_tbs,calls_at_progress) { const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.superblockExec || (stats.superblockExec = { enabled: 1, samples: 0, calls: 0, totalTbs: 0, totalActualTbs: 0, byOutcome: {}, byLength: {}, byActualLength: {}, byResult: {}, byState: {}, byHelperAccessClass: {}, byStateAndHelperAccessClass: {}, byFinalTbIndex: {}, byStateAndFinalTbIndex: {}, byFinalTbModuleHelperAccessClass: {}, byFinalTbModuleGuestPc: {}, byChainSignature: {}, byModuleGuestPc: {}, recent: [], }); const ptrBig = value => typeof value === 'bigint' ? BigInt.asUintN(64, value) : BigInt(Math.trunc(Number(value) || 0)); const ptrHex = value => '0x' + ptrBig(value).toString(16); const helperAccessClassFromFlags = flags => { flags = Number(flags) >>> 0; const any = (flags & 1) !== 0; const loadMmu = (flags & 2) !== 0; const storeMmu = (flags & 4) !== 0; const other = (flags & 8) !== 0; if (!any) { return 'none'; } if (storeMmu && !loadMmu && !other) { return 'store-mmu-only'; } if (loadMmu && !storeMmu && !other) { return 'load-mmu-only'; } if (loadMmu && storeMmu) { return 'load+store-mmu'; } if (storeMmu) { return 'store-mixed'; } if (loadMmu) { return 'load-mixed'; } return 'helper'; }; const rangeKey = `${ptrHex(range_low)}..${ptrHex(range_high)}:${Number(limit) >>> 0}`; const pcKey = ptrHex(entry_pc); const helperKey = helperAccessClassFromFlags(helper_flags); const phaseNames = ['none', 'pre-progress', 'post-progress', 'disabled', 'post-input-pre-interrupt']; const phaseId = Number(phase) >>> 0; const phaseName = phaseNames[phaseId] || `unknown-${phaseId}`; const progressSample = { phase: phaseName, preProgressSeen: (Number(pre_progress_seen) >>> 0) !== 0, preProgressDisabled: (Number(pre_progress_disabled) >>> 0) !== 0, preProgressCalls: Number(pre_progress_calls) >>> 0, preProgressActualTbs: Number(pre_progress_actual_tbs) >>> 0, preProgressCapProgressActualTbs: Number(pre_progress_cap_progress_actual_tbs) >>> 0, callsAtLastProgress: Number(calls_at_progress) >>> 0, }; const rangeRoot = root.byEntryPcCallLimitRange || (root.byEntryPcCallLimitRange = {}); const pcRoot = root.byEntryPcCallLimitPc || (root.byEntryPcCallLimitPc = {}); const rangeEntry = rangeRoot[rangeKey] || (rangeRoot[rangeKey] = { reports: 0, rawSkips: 0, allowedCalls: 0, limit: Number(limit) >>> 0, byHelperAccessClass: {}, byPhase: {}, byEntryPc: {}, }); const pcEntry = pcRoot[pcKey] || (pcRoot[pcKey] = { reports: 0, range: rangeKey, rawSkips: 0, byHelperAccessClass: {}, byPhase: {}, }); const rawSkips = Number(skip_count) >>> 0; const allowedCalls = Number(call_count) >>> 0; rangeEntry.reports++; rangeEntry.rawSkips = Math.max(Number(rangeEntry.rawSkips || 0), rawSkips); rangeEntry.allowedCalls = Math.max(Number(rangeEntry.allowedCalls || 0), allowedCalls); rangeEntry.byHelperAccessClass[helperKey] = (rangeEntry.byHelperAccessClass[helperKey] || 0) + 1; rangeEntry.byPhase[phaseName] = (rangeEntry.byPhase[phaseName] || 0) + 1; rangeEntry.byEntryPc[pcKey] = (rangeEntry.byEntryPc[pcKey] || 0) + 1; rangeEntry.maxPreProgressCalls = Math.max( Number(rangeEntry.maxPreProgressCalls || 0), progressSample.preProgressCalls); rangeEntry.maxPreProgressActualTbs = Math.max( Number(rangeEntry.maxPreProgressActualTbs || 0), progressSample.preProgressActualTbs); rangeEntry.maxPreProgressCapProgressActualTbs = Math.max( Number(rangeEntry.maxPreProgressCapProgressActualTbs || 0), progressSample.preProgressCapProgressActualTbs); rangeEntry.maxCallsAtLastProgress = Math.max( Number(rangeEntry.maxCallsAtLastProgress || 0), progressSample.callsAtLastProgress); pcEntry.reports++; pcEntry.rawSkips = Math.max(Number(pcEntry.rawSkips || 0), rawSkips); pcEntry.byHelperAccessClass[helperKey] = (pcEntry.byHelperAccessClass[helperKey] || 0) + 1; pcEntry.byPhase[phaseName] = (pcEntry.byPhase[phaseName] || 0) + 1; pcEntry.maxPreProgressCalls = Math.max( Number(pcEntry.maxPreProgressCalls || 0), progressSample.preProgressCalls); pcEntry.maxPreProgressActualTbs = Math.max( Number(pcEntry.maxPreProgressActualTbs || 0), progressSample.preProgressActualTbs); pcEntry.maxPreProgressCapProgressActualTbs = Math.max( Number(pcEntry.maxPreProgressCapProgressActualTbs || 0), progressSample.preProgressCapProgressActualTbs); pcEntry.maxCallsAtLastProgress = Math.max( Number(pcEntry.maxCallsAtLastProgress || 0), progressSample.callsAtLastProgress); root.lastEntryPcCallLimit = { range: rangeKey, entryPc: pcKey, helperAccessClass: helperKey, limit: Number(limit) >>> 0, allowedCalls, rawSkips, progress: progressSample, at: Date.now(), }; stats.updatedAt = root.lastEntryPcCallLimit.at; }
function wasm64_superblock_exec_js_stats(tbs,actual_tbs,outcome,calls,max_calls,func_ptr,final_tb_ptr,res_low,state_flags) { const outcomeNames = [ 'unknown', 'called', 'disabled', 'not-hot', 'no-func', 'call-limit', 'host-event', 'too-short', 'actual-tb-limit', 'helper-free-actual-tb-limit', 'store-mmu-actual-tb-limit', 'entry-pc-call-limit', 'entry-pc-call-limit-cooldown', 'helper-free-store-ratio-limit', ]; const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.superblockExec || (stats.superblockExec = { enabled: 1, samples: 0, calls: 0, totalTbs: 0, totalActualTbs: 0, byOutcome: {}, byLength: {}, byActualLength: {}, byResult: {}, byState: {}, byHelperAccessClass: {}, byStateAndHelperAccessClass: {}, byFinalTbIndex: {}, byStateAndFinalTbIndex: {}, byFinalTbModuleHelperAccessClass: {}, byFinalTbModuleGuestPc: {}, byChainSignature: {}, byModuleGuestPc: {}, recent: [], }); root.byHelperAccessClass = root.byHelperAccessClass || {}; root.byStateAndHelperAccessClass = root.byStateAndHelperAccessClass || {}; root.byFinalTbIndex = root.byFinalTbIndex || {}; root.byStateAndFinalTbIndex = root.byStateAndFinalTbIndex || {}; root.byFinalTbModuleHelperAccessClass = root.byFinalTbModuleHelperAccessClass || {}; root.byFinalTbModuleGuestPc = root.byFinalTbModuleGuestPc || {}; root.byChainSignature = root.byChainSignature || {}; root.byModuleGuestPc = root.byModuleGuestPc || {}; const outcomeName = outcomeNames[Number(outcome) >>> 0] || 'unknown'; const len = Number(tbs) >>> 0; const actualLen = Number(actual_tbs) >>> 0; const funcKey = String(func_ptr || 0); const finalTbPtrKey = String(final_tb_ptr || 0); const buildRoot = stats.superblockBuilds || {}; const funcMeta = buildRoot._funcMeta ? buildRoot._funcMeta.get(funcKey) || null : null; const resultKey = String(Number(res_low) >>> 0); const stateNames = []; const flags = Number(state_flags) >>> 0; function snapshotHelperTrace(trace) { if (!trace) { return null; } return { key: trace.key, calls: trace.calls, throws: trace.throws, uChecks: trace.uChecks, uZero: trace.uZero, uNonZero: trace.uNonZero, helperStopChecks: trace.helperStopChecks || 0, helperStopHits: trace.helperStopHits || 0, retaddrMapped: trace.retaddrMapped || 0, retaddrUnmapped: trace.retaddrUnmapped || 0, ctxSnapshots: trace.ctxSnapshots || 0, ctxMissing: trace.ctxMissing || 0, ctxTbPtrChanged: trace.ctxTbPtrChanged || 0, ctxDoInitChanged: trace.ctxDoInitChanged || 0, ctxRunTbsChanged: trace.ctxRunTbsChanged || 0, byName: { ...trace.byName }, asyncBefore: { ...trace.asyncBefore }, asyncAfter: { ...trace.asyncAfter }, byRetaddrTb: { ...trace.byRetaddrTb }, byRetaddrWasmTb: { ...trace.byRetaddrWasmTb }, byCtxDoInitBefore: { ...trace.byCtxDoInitBefore }, byCtxDoInitAfter: { ...trace.byCtxDoInitAfter }, recent: trace.recent.slice(-16), updatedAt: trace.updatedAt || null, }; } if (flags & 1) { stateNames.push('tb-null'); } if (flags & 2) { stateNames.push('same-tb'); } if (flags & 4) { stateNames.push('changed-tb'); } if (flags & 8) { stateNames.push('resume-current'); } if (flags & 16) { stateNames.push('do-init'); } if (flags & 32) { stateNames.push('store-helper-exit'); } if (flags & 128) { stateNames.push('resume-next-match'); } if (flags & 256) { stateNames.push('resume-next-miss'); } const stateKey = stateNames.join('+') || 'none'; const sample = { outcome: outcomeName, tbs: len, actualTbs: actualLen, calls: Number(calls) >>> 0, maxCalls: Number(max_calls) >>> 0, funcPtr: funcKey, resLow: Number(res_low) >>> 0, stateFlags: flags, state: stateKey, at: Date.now(), }; if (funcMeta) { sample.buildReason = funcMeta.reason; sample.buildSource = funcMeta.source; sample.buildKey = funcMeta.key; sample.missingInstanceTbs = funcMeta.missingInstanceTbs; sample.imports = funcMeta.imports; sample.uniqueHelpers = funcMeta.uniqueHelpers; sample.helperImports = funcMeta.helperImports; sample.wasmBytes = funcMeta.wasmBytes; sample.fusedBytes = funcMeta.fusedBytes; sample.directBlockInit = funcMeta.directBlockInit; sample.stopAfterHelper = funcMeta.stopAfterHelper; sample.inlineBody = funcMeta.inlineBody; sample.inlineCheckpointStats = funcMeta.inlineCheckpointStats; sample.returnOnResumeCurrent = funcMeta.returnOnResumeCurrent; sample.advanceResumeCurrentToNextTb = funcMeta.advanceResumeCurrentToNextTb; sample.advanceResumeCurrentClearResult = funcMeta.advanceResumeCurrentClearResult; sample.consumeResumeCurrent = funcMeta.consumeResumeCurrent; sample.consumeResumeCurrentMax = funcMeta.consumeResumeCurrentMax; sample.consumeResumeCurrentRequireSameTb = funcMeta.consumeResumeCurrentRequireSameTb; sample.consumeResumeCurrentResetDoInit = funcMeta.consumeResumeCurrentResetDoInit; sample.dispatcher = funcMeta.dispatcher; sample.helperClass = funcMeta.helperClass; sample.helperAccessClass = funcMeta.helperAccessClass; sample.helperNames = funcMeta.helperNames; sample.helperChainKey = funcMeta.helperChainKey; sample.helperImportNames = funcMeta.helperImportNames; sample.helperImportNameOverflow = funcMeta.helperImportNameOverflow; sample.moduleTbPtrs = funcMeta.moduleTbPtrs || []; sample.moduleGuestPcs = funcMeta.moduleGuestPcs || []; sample.moduleGuestPcSignature = funcMeta.moduleGuestPcSignature || (sample.moduleGuestPcs || []).join('>'); sample.moduleWasmSizes = funcMeta.moduleWasmSizes || []; sample.moduleHelperClasses = funcMeta.moduleHelperClasses || []; sample.moduleHelperAccessClasses = funcMeta.moduleHelperAccessClasses || []; sample.moduleHelperNames = funcMeta.moduleHelperNames || []; sample.moduleHelperNameOverflows = funcMeta.moduleHelperNameOverflows || []; sample.helperTrace = snapshotHelperTrace(funcMeta.helperTrace); } sample.helperAccessClass = sample.helperAccessClass || 'unknown'; let finalTbIndexKey = finalTbPtrKey === '0' ? 'none' : 'external'; if (finalTbPtrKey !== '0') { sample.finalTbPtr = finalTbPtrKey; } if (funcMeta && Array.isArray(funcMeta.moduleTbPtrs)) { const finalTbIndex = funcMeta.moduleTbPtrs.indexOf(finalTbPtrKey); if (finalTbIndex >= 0) { finalTbIndexKey = String(finalTbIndex); sample.finalTbIndex = finalTbIndex; sample.finalTbModuleWasmSize = (funcMeta.moduleWasmSizes || [])[finalTbIndex] || 0; sample.finalTbModuleHelperClass = (funcMeta.moduleHelperClasses || [])[finalTbIndex] || 'none'; sample.finalTbModuleHelperAccessClass = (funcMeta.moduleHelperAccessClasses || [])[finalTbIndex] || 'none'; sample.finalTbModuleGuestPc = (funcMeta.moduleGuestPcs || [])[finalTbIndex] || null; sample.finalTbModuleHelperNames = (funcMeta.moduleHelperNames || [])[finalTbIndex] || []; sample.finalTbModuleHelperNameOverflow = (funcMeta.moduleHelperNameOverflows || [])[finalTbIndex] || 0; } } sample.finalTbIndexKey = finalTbIndexKey; const lengthKey = String(len); const actualLengthKey = String(actualLen); const lengthEntry = root.byLength[lengthKey] || (root.byLength[lengthKey] = { samples: 0 }); const actualLengthEntry = root.byActualLength[actualLengthKey] || (root.byActualLength[actualLengthKey] = { samples: 0 }); const helperAccessKey = sample.helperAccessClass; const helperAccessEntry = root.byHelperAccessClass[helperAccessKey] || (root.byHelperAccessClass[helperAccessKey] = { samples: 0, calls: 0, totalTbs: 0, totalActualTbs: 0, byOutcome: {}, byState: {}, byLength: {}, byActualLength: {}, byFinalTbIndex: {}, byFinalTbModuleHelperAccessClass: {}, }); helperAccessEntry.byFinalTbIndex = helperAccessEntry.byFinalTbIndex || {}; helperAccessEntry.byFinalTbModuleHelperAccessClass = helperAccessEntry.byFinalTbModuleHelperAccessClass || {}; const stateHelperKey = `${stateKey}|${helperAccessKey}`; const stateFinalTbKey = `${stateKey}|${finalTbIndexKey}`; const finalModuleHelperAccessKey = sample.finalTbModuleHelperAccessClass || 'none'; const finalModuleGuestPcKey = sample.finalTbModuleGuestPc || 'none'; root.samples++; root.byOutcome[outcomeName] = (root.byOutcome[outcomeName] || 0) + 1; root.byResult[resultKey] = (root.byResult[resultKey] || 0) + 1; root.byState[stateKey] = (root.byState[stateKey] || 0) + 1; root.byStateAndHelperAccessClass[stateHelperKey] = (root.byStateAndHelperAccessClass[stateHelperKey] || 0) + 1; root.byFinalTbIndex[finalTbIndexKey] = (root.byFinalTbIndex[finalTbIndexKey] || 0) + 1; root.byStateAndFinalTbIndex[stateFinalTbKey] = (root.byStateAndFinalTbIndex[stateFinalTbKey] || 0) + 1; root.byFinalTbModuleHelperAccessClass[finalModuleHelperAccessKey] = (root.byFinalTbModuleHelperAccessClass[finalModuleHelperAccessKey] || 0) + 1; root.byFinalTbModuleGuestPc[finalModuleGuestPcKey] = (root.byFinalTbModuleGuestPc[finalModuleGuestPcKey] || 0) + 1; lengthEntry.samples++; lengthEntry[outcomeName] = (lengthEntry[outcomeName] || 0) + 1; actualLengthEntry.samples++; actualLengthEntry[outcomeName] = (actualLengthEntry[outcomeName] || 0) + 1; helperAccessEntry.samples++; helperAccessEntry.byOutcome[outcomeName] = (helperAccessEntry.byOutcome[outcomeName] || 0) + 1; helperAccessEntry.byState[stateKey] = (helperAccessEntry.byState[stateKey] || 0) + 1; helperAccessEntry.byLength[lengthKey] = (helperAccessEntry.byLength[lengthKey] || 0) + 1; helperAccessEntry.byActualLength[actualLengthKey] = (helperAccessEntry.byActualLength[actualLengthKey] || 0) + 1; helperAccessEntry.byFinalTbIndex[finalTbIndexKey] = (helperAccessEntry.byFinalTbIndex[finalTbIndexKey] || 0) + 1; helperAccessEntry.byFinalTbModuleHelperAccessClass[ finalModuleHelperAccessKey] = (helperAccessEntry.byFinalTbModuleHelperAccessClass[ finalModuleHelperAccessKey] || 0) + 1; if (outcomeName === 'called') { root.calls++; root.totalTbs += len; root.totalActualTbs += actualLen; helperAccessEntry.calls++; helperAccessEntry.totalTbs += len; helperAccessEntry.totalActualTbs += actualLen; const moduleGuestPcs = sample.moduleGuestPcs || []; const moduleTbPtrs = sample.moduleTbPtrs || []; const moduleHelperAccessClasses = sample.moduleHelperAccessClasses || []; const moduleHelperNames = sample.moduleHelperNames || []; const chainSignatureKey = sample.moduleGuestPcSignature || 'none'; const chainEntry = root.byChainSignature[chainSignatureKey] || (root.byChainSignature[chainSignatureKey] = { calls: 0, totalTbs: 0, totalActualTbs: 0, byHelperAccessClass: {}, byOutcome: {}, }); chainEntry.calls++; chainEntry.totalTbs += len; chainEntry.totalActualTbs += actualLen; chainEntry.byHelperAccessClass[helperAccessKey] = (chainEntry.byHelperAccessClass[helperAccessKey] || 0) + 1; chainEntry.byOutcome[outcomeName] = (chainEntry.byOutcome[outcomeName] || 0) + 1; for (let i = 0; i < moduleGuestPcs.length; i++) { const pcKey = moduleGuestPcs[i] || 'unknown'; const moduleEntry = root.byModuleGuestPc[pcKey] || (root.byModuleGuestPc[pcKey] = { calls: 0, byHelperAccessClass: {}, byModuleHelperAccessClass: {}, byTbPtr: {}, byHelperNames: {}, }); const moduleAccessKey = moduleHelperAccessClasses[i] || helperAccessKey || 'unknown'; const tbKey = moduleTbPtrs[i] || 'unknown'; const helperNames = Array.isArray(moduleHelperNames[i]) ? moduleHelperNames[i] : []; const helperNamesKey = helperNames.length ? helperNames.join('+') : (sample.helperChainKey || 'none'); moduleEntry.calls++; moduleEntry.byHelperAccessClass[helperAccessKey] = (moduleEntry.byHelperAccessClass[helperAccessKey] || 0) + 1; moduleEntry.byModuleHelperAccessClass[moduleAccessKey] = (moduleEntry.byModuleHelperAccessClass[moduleAccessKey] || 0) + 1; moduleEntry.byTbPtr[tbKey] = (moduleEntry.byTbPtr[tbKey] || 0) + 1; moduleEntry.byHelperNames[helperNamesKey] = (moduleEntry.byHelperNames[helperNamesKey] || 0) + 1; } const env = globalThis.__qemuWasm64Env || {}; const disableAfterHelperChain = env.QEMU_WASM64_SUPERBLOCK_DISABLE_AFTER_HELPER_CHAIN && !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_SUPERBLOCK_DISABLE_AFTER_HELPER_CHAIN)); const skipAfterHelperChain = env.QEMU_WASM64_SUPERBLOCK_SKIP_AFTER_HELPER_CHAIN && !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_SUPERBLOCK_SKIP_AFTER_HELPER_CHAIN)); const skipAfterHelperChainCount = Math.max(1, Math.min(1024, Number(env.QEMU_WASM64_SUPERBLOCK_SKIP_AFTER_HELPER_CHAIN_COUNT || 2) || 2)); const inlineHelperBudget = Math.max(0, Math.min(1000000, Number(env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_CALL_BUDGET || 0) || 0)); const inlineHelperUnknownMissingBudget = Math.max(0, Math.min(1000000, Number( env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_UNKNOWN_MISSING_CALL_BUDGET || 0) || 0)); function epochSnapshot() { const ml = globalThis.__qemuWasm64MainLoopEpoch || {}; const host = globalThis.__qemuWasm64HostEvents || {}; return { mainLoopSeq: Number(ml.seq || 0) || 0, timerSeq: Number(ml.timerSeq || 0) || 0, hostEventSeq: Number(host.seq || 0) || 0, at: Date.now(), }; } if (disableAfterHelperChain && sample.helperClass && sample.helperClass !== 'none') { const helperChainLast = { calls: Number(calls) >>> 0, helperClass: sample.helperClass, helperImportNames: sample.helperImportNames || [], key: sample.buildKey || null, tbs: len, actualTbs: actualLen, at: sample.at, }; root.helperChainLast = helperChainLast; root.disableAfterHelperChainTriggered = 1; root.disableAfterHelperChainLast = helperChainLast; } if (skipAfterHelperChain && sample.helperClass && sample.helperClass !== 'none') { const helperChainLast = { calls: Number(calls) >>> 0, helperClass: sample.helperClass, helperImportNames: sample.helperImportNames || [], key: sample.buildKey || null, tbs: len, actualTbs: actualLen, at: sample.at, }; root.helperChainLast = helperChainLast; root.skipAfterHelperChainPending = Math.max( Number(root.skipAfterHelperChainPending || 0), skipAfterHelperChainCount); root.skipAfterHelperChainLast = helperChainLast; root.skipAfterHelperChainConfiguredSkips = skipAfterHelperChainCount; root.skipAfterHelperChainTriggers = (root.skipAfterHelperChainTriggers || 0) + 1; } if (sample.inlineBody && sample.helperClass && sample.helperClass !== 'none') { if (inlineHelperUnknownMissingBudget > 0 && sample.buildSource === 'unknown' && Number(sample.missingInstanceTbs || 0) > 0) { root.inlineHelperUnknownMissingBudgetConfigured = inlineHelperUnknownMissingBudget; root.inlineHelperUnknownMissingChainCalls = (root.inlineHelperUnknownMissingChainCalls || 0) + 1; sample.inlineHelperUnknownMissingChainCalls = root.inlineHelperUnknownMissingChainCalls; sample.inlineHelperUnknownMissingBudget = inlineHelperUnknownMissingBudget; if (root.inlineHelperUnknownMissingChainCalls >= inlineHelperUnknownMissingBudget) { root.inlineHelperUnknownMissingBudgetExhausted = 1; root.inlineHelperUnknownMissingBudgetLast = { calls: Number(calls) >>> 0, helperClass: sample.helperClass, helperImportNames: sample.helperImportNames || [], key: sample.buildKey || null, tbs: len, actualTbs: actualLen, missingInstanceTbs: sample.missingInstanceTbs || 0, budget: inlineHelperUnknownMissingBudget, at: sample.at, }; } } root.inlineHelperChainCalls = (root.inlineHelperChainCalls || 0) + 1; sample.inlineHelperChainCalls = root.inlineHelperChainCalls; if (inlineHelperBudget > 0) { root.inlineHelperBudgetConfigured = inlineHelperBudget; const inlineHelperCurrentLimit = Math.max(1, Math.min(1000000, Number(root.inlineHelperBudgetCurrentLimit || inlineHelperBudget) || inlineHelperBudget)); root.inlineHelperBudgetCurrentLimit = inlineHelperCurrentLimit; sample.inlineHelperBudgetCurrentLimit = inlineHelperCurrentLimit; if (root.inlineHelperChainCalls >= inlineHelperCurrentLimit) { const inlineHelperLast = { calls: Number(calls) >>> 0, helperClass: sample.helperClass, helperImportNames: sample.helperImportNames || [], key: sample.buildKey || null, tbs: len, actualTbs: actualLen, budget: inlineHelperCurrentLimit, at: sample.at, }; root.inlineHelperBudgetExhausted = 1; root.inlineHelperBudgetEpochBaseline = epochSnapshot(); inlineHelperLast.epochBaseline = root.inlineHelperBudgetEpochBaseline; root.inlineHelperBudgetLast = inlineHelperLast; } } } } root.last = sample; root.recent.push(sample); if (root.recent.length > 64) { root.recent.shift(); } root.updatedAt = sample.at; stats.updatedAt = sample.at; }
function wasm64_superblock_boundary_epoch_js_stats(phase,state_flags,helper_flags,calls,max_calls,chain_len,actual_tbs,from_tb,final_tb,func_ptr) { const stats = globalThis.__qemuWasm64WasmTbStats || (globalThis.__qemuWasm64WasmTbStats = {}); const root = stats.superblockBoundaryEpochs || (stats.superblockBoundaryEpochs = { enabled: 1, samples: 0, byPhase: {}, byState: {}, byHelperAccessClass: {}, byPrevPhase: {}, recent: [], }); function ptrHex(value) { const bigint = typeof value === 'bigint' ? value : BigInt(Math.trunc(Number(value) || 0)); return '0x' + bigint.toString(16); } function helperAccessClassFromFlags(flags) { const any = (flags & 1) !== 0; const loadMmu = (flags & 2) !== 0; const storeMmu = (flags & 4) !== 0; const other = (flags & 8) !== 0; if (!any) { return 'none'; } if (storeMmu && !loadMmu && !other) { return 'store-mmu-only'; } if (loadMmu && !storeMmu && !other) { return 'load-mmu-only'; } if (loadMmu && storeMmu) { return 'load+store-mmu'; } if (storeMmu) { return 'store-mixed'; } if (loadMmu) { return 'load-mixed'; } return 'helper'; } function epochSnapshot() { const ml = globalThis.__qemuWasm64MainLoopEpoch || {}; const host = globalThis.__qemuWasm64HostEvents || {}; return { mainLoopSeq: Number(ml.seq || 0) || 0, timerSeq: Number(ml.timerSeq || 0) || 0, hostEventSeq: Number(host.seq || 0) || 0, at: Date.now(), }; } function epochDelta(prev, current) { if (!prev) { return { mainLoopSeq: 0, timerSeq: 0, hostEventSeq: 0 }; } return { mainLoopSeq: Math.max(0, current.mainLoopSeq - prev.mainLoopSeq), timerSeq: Math.max(0, current.timerSeq - prev.timerSeq), hostEventSeq: Math.max(0, current.hostEventSeq - prev.hostEventSeq), }; } function bumpDelta(agg, delta) { agg.samples = (agg.samples || 0) + 1; agg.mainLoopSeq = (agg.mainLoopSeq || 0) + delta.mainLoopSeq; agg.timerSeq = (agg.timerSeq || 0) + delta.timerSeq; agg.hostEventSeq = (agg.hostEventSeq || 0) + delta.hostEventSeq; if (delta.mainLoopSeq || delta.timerSeq || delta.hostEventSeq) { agg.nonzero = (agg.nonzero || 0) + 1; } else { agg.zero = (agg.zero || 0) + 1; } const timerKey = delta.timerSeq <= 4 ? String(delta.timerSeq) : '5+'; const mainKey = delta.mainLoopSeq <= 4 ? String(delta.mainLoopSeq) : '5+'; const hostKey = delta.hostEventSeq <= 4 ? String(delta.hostEventSeq) : '5+'; agg.byTimerDelta = agg.byTimerDelta || {}; agg.byMainLoopDelta = agg.byMainLoopDelta || {}; agg.byHostEventDelta = agg.byHostEventDelta || {}; agg.byTimerDelta[timerKey] = (agg.byTimerDelta[timerKey] || 0) + 1; agg.byMainLoopDelta[mainKey] = (agg.byMainLoopDelta[mainKey] || 0) + 1; agg.byHostEventDelta[hostKey] = (agg.byHostEventDelta[hostKey] || 0) + 1; } const phaseNames = ['unknown', 'entry', 'exit']; const phaseName = phaseNames[Number(phase) >>> 0] || 'unknown'; const flags = Number(state_flags) >>> 0; const stateNames = []; if (flags & 1) { stateNames.push('tb-null'); } if (flags & 2) { stateNames.push('same-tb'); } if (flags & 4) { stateNames.push('changed-tb'); } if (flags & 8) { stateNames.push('resume-current'); } if (flags & 16) { stateNames.push('do-init'); } if (flags & 32) { stateNames.push('store-helper-exit'); } if (flags & 128) { stateNames.push('resume-next-match'); } if (flags & 256) { stateNames.push('resume-next-miss'); } const stateKey = stateNames.join('+') || 'none'; const funcKey = String(func_ptr || 0); const buildRoot = stats.superblockBuilds || {}; const meta = buildRoot._funcMeta ? buildRoot._funcMeta.get(funcKey) || null : null; const helperAccessClass = meta && meta.helperAccessClass ? meta.helperAccessClass : helperAccessClassFromFlags(Number(helper_flags) >>> 0); const epoch = epochSnapshot(); const prevEpoch = root._lastEpoch || null; const delta = epochDelta(prevEpoch, epoch); const prevPhase = root._lastPhase || 'none'; const prevWasStoreCheckpoint = !!root._lastWasStoreCheckpoint; const isStoreCheckpointExit = phaseName === 'exit' && (flags & 8) && helperAccessClass === 'store-mmu-only'; const sample = { phase: phaseName, prevPhase, prevWasStoreCheckpoint, state: stateKey, helperAccessClass, calls: Number(calls) >>> 0, maxCalls: Number(max_calls) >>> 0, tbs: Number(chain_len) >>> 0, actualTbs: Number(actual_tbs) >>> 0, from: ptrHex(from_tb), finalTb: ptrHex(final_tb), funcPtr: funcKey, epoch, delta, storeCheckpointExit: !!isStoreCheckpointExit, }; if (meta) { sample.buildReason = meta.reason; sample.buildSource = meta.source; sample.buildKey = meta.key; sample.inlineBody = meta.inlineBody; sample.moduleHelperAccessClasses = meta.moduleHelperAccessClasses || []; sample.moduleHelperNames = meta.moduleHelperNames || []; } root.samples++; root.byPhase[phaseName] = (root.byPhase[phaseName] || 0) + 1; root.byState[stateKey] = (root.byState[stateKey] || 0) + 1; root.byHelperAccessClass[helperAccessClass] = (root.byHelperAccessClass[helperAccessClass] || 0) + 1; root.byPrevPhase[prevPhase] = (root.byPrevPhase[prevPhase] || 0) + 1; root.deltaByPhase = root.deltaByPhase || {}; bumpDelta(root.deltaByPhase[phaseName] || (root.deltaByPhase[phaseName] = {}), delta); if (prevWasStoreCheckpoint && phaseName === 'entry') { root.afterStoreCheckpointEntries = (root.afterStoreCheckpointEntries || 0) + 1; root.afterStoreCheckpointEntryDelta = root.afterStoreCheckpointEntryDelta || {}; bumpDelta(root.afterStoreCheckpointEntryDelta, delta); } if (isStoreCheckpointExit) { root.storeCheckpointExits = (root.storeCheckpointExits || 0) + 1; root.storeCheckpointExitDelta = root.storeCheckpointExitDelta || {}; bumpDelta(root.storeCheckpointExitDelta, delta); } root.last = sample; root.recent.push(sample); if (root.recent.length > 128) { root.recent.shift(); } root._lastEpoch = epoch; root._lastPhase = phaseName; root._lastWasStoreCheckpoint = !!isStoreCheckpointExit; root.updatedAt = epoch.at; stats.updatedAt = epoch.at; }
function wasm64_superblock_unknown_missing_budget_admission_blocked(func_ptr) { const stats = globalThis.__qemuWasm64WasmTbStats || {}; const execRoot = stats.superblockExec || {}; if (!execRoot.inlineHelperUnknownMissingBudgetExhausted) { return 0; } const env = globalThis.__qemuWasm64Env || {}; const blockAnyMissing = env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_BLOCK_ANY_MISSING_AFTER_UNKNOWN_BUDGET && !/^(0|0|off|no)$/i.test(String( env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_BLOCK_ANY_MISSING_AFTER_UNKNOWN_BUDGET)); const funcKey = String(func_ptr || 0); const buildRoot = stats.superblockBuilds || {}; const meta = buildRoot._funcMeta ? buildRoot._funcMeta.get(funcKey) || null : null; if (!meta || !meta.inlineBody || !(Number(meta.missingInstanceTbs || 0) > 0) || !meta.helperClass || meta.helperClass === 'none') { return 0; } const unknownMissing = meta.source === 'unknown'; if (!unknownMissing && !blockAnyMissing) { return 0; } const at = Date.now(); const counterName = unknownMissing ? 'inlineHelperUnknownMissingBudgetExecSkips' : 'inlineHelperMissingAfterUnknownBudgetExecSkips'; const lastName = unknownMissing ? 'inlineHelperUnknownMissingBudgetExecSkipLast' : 'inlineHelperMissingAfterUnknownBudgetExecSkipLast'; execRoot[counterName] = (execRoot[counterName] || 0) + 1; execRoot[lastName] = { funcPtr: funcKey, key: meta.key || null, source: meta.source || null, helperClass: meta.helperClass || null, helperImportNames: meta.helperImportNames || [], missingInstanceTbs: Number(meta.missingInstanceTbs || 0) || 0, at, }; execRoot.updatedAt = at; stats.updatedAt = at; return 1; }
function wasm64_superblock_inline_helper_budget_admission_blocked(func_ptr) { const stats = globalThis.__qemuWasm64WasmTbStats || {}; const execRoot = stats.superblockExec || {}; if (!execRoot.inlineHelperBudgetExhausted) { return 0; } const funcKey = String(func_ptr || 0); const buildRoot = stats.superblockBuilds || {}; const meta = buildRoot._funcMeta ? buildRoot._funcMeta.get(funcKey) || null : null; if (!meta || !meta.inlineBody || !meta.helperClass || meta.helperClass === 'none') { return 0; } const at = Date.now(); execRoot.inlineHelperBudgetExecSkips = (execRoot.inlineHelperBudgetExecSkips || 0) + 1; execRoot.inlineHelperBudgetExecSkipLast = { funcPtr: funcKey, key: meta.key || null, source: meta.source || null, helperClass: meta.helperClass || null, helperAccessClass: meta.helperAccessClass || null, helperImportNames: meta.helperImportNames || [], budget: execRoot.inlineHelperBudgetConfigured || 0, chainCalls: execRoot.inlineHelperChainCalls || 0, at, }; execRoot.updatedAt = at; stats.updatedAt = at; return 1; }
function wasm64_superblock_unknown_missing_budget_exhausted() { const stats = globalThis.__qemuWasm64WasmTbStats || {}; const execRoot = stats.superblockExec || {}; return execRoot.inlineHelperUnknownMissingBudgetExhausted ? 1 : 0; }
function wasm64_superblock_inline_helper_revalidation_boundary(kind,state_flags) { const env = globalThis.__qemuWasm64Env || {}; const normalTbTarget = Math.max(0, Math.min(1000000, Number(env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_NORMAL_TBS || 0) || 0)); const normalExitTarget = Math.max(0, Math.min(1000000, Number( env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_NORMAL_EXITS || 0) || 0)); const mainLoopTarget = Math.max(0, Math.min(1000000, Number( env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_MAINLOOP_EPOCHS || 0) || 0)); const timerTarget = Math.max(0, Math.min(1000000, Number( env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_TIMER_EPOCHS || 0) || 0)); const hostEventTarget = Math.max(0, Math.min(1000000, Number( env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_HOST_EVENT_EPOCHS || 0) || 0)); if (normalTbTarget <= 0 && normalExitTarget <= 0 && mainLoopTarget <= 0 && timerTarget <= 0 && hostEventTarget <= 0) { return; } const stats = globalThis.__qemuWasm64WasmTbStats || {}; const root = stats.superblockExec || null; if (!root || !root.inlineHelperBudgetExhausted) { return; } const at = Date.now(); const flags = Number(state_flags) >>> 0; let rearmReason = null; let rearmTarget = 0; const epochTargeted = mainLoopTarget > 0 || timerTarget > 0 || hostEventTarget > 0; function epochSnapshot() { const ml = globalThis.__qemuWasm64MainLoopEpoch || {}; const host = globalThis.__qemuWasm64HostEvents || {}; return { mainLoopSeq: Number(ml.seq || 0) || 0, timerSeq: Number(ml.timerSeq || 0) || 0, hostEventSeq: Number(host.seq || 0) || 0, at: Date.now(), }; } function epochDeltas(base, current) { return { mainLoopSeq: Math.max(0, (Number(current.mainLoopSeq) || 0) - (Number(base.mainLoopSeq) || 0)), timerSeq: Math.max(0, (Number(current.timerSeq) || 0) - (Number(base.timerSeq) || 0)), hostEventSeq: Math.max(0, (Number(current.hostEventSeq) || 0) - (Number(base.hostEventSeq) || 0)), }; } const epochCurrent = epochTargeted ? epochSnapshot() : null; const epochBaseline = epochTargeted ? (root.inlineHelperBudgetEpochBaseline || epochCurrent) : null; const epochDelta = epochTargeted ? epochDeltas(epochBaseline, epochCurrent) : null; root.inlineHelperBudgetNormalTbLast = { kind: Number(kind) >>> 0, stateFlags: flags, at, }; if (normalTbTarget > 0) { root.inlineHelperBudgetNormalTbBoundaries = (root.inlineHelperBudgetNormalTbBoundaries || 0) + 1; root.inlineHelperBudgetNormalTbBoundaryTarget = normalTbTarget; if (!epochTargeted && root.inlineHelperBudgetNormalTbBoundaries >= normalTbTarget) { rearmReason = 'normal-tb'; rearmTarget = normalTbTarget; } } if (!rearmReason && normalExitTarget > 0 && (flags & 1)) { root.inlineHelperBudgetNormalExitBoundaries = (root.inlineHelperBudgetNormalExitBoundaries || 0) + 1; root.inlineHelperBudgetNormalExitBoundaryTarget = normalExitTarget; root.inlineHelperBudgetNormalExitLast = { kind: Number(kind) >>> 0, stateFlags: flags, at, }; if (!epochTargeted && root.inlineHelperBudgetNormalExitBoundaries >= normalExitTarget) { rearmReason = 'normal-exit'; rearmTarget = normalExitTarget; } } if (!rearmReason && epochTargeted) { root.inlineHelperBudgetEpochLast = { kind: Number(kind) >>> 0, stateFlags: flags, baseline: epochBaseline, current: epochCurrent, deltas: epochDelta, targets: { mainLoopSeq: mainLoopTarget, timerSeq: timerTarget, hostEventSeq: hostEventTarget, }, at, }; if ((mainLoopTarget <= 0 || epochDelta.mainLoopSeq >= mainLoopTarget) && (timerTarget <= 0 || epochDelta.timerSeq >= timerTarget) && (hostEventTarget <= 0 || epochDelta.hostEventSeq >= hostEventTarget)) { rearmReason = 'epoch'; } } if (rearmReason) { const rearmBudget = Math.max(0, Math.min(1000000, Number(env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_BUDGET || root.inlineHelperBudgetConfigured || 0) || 0)); root.inlineHelperBudgetExhausted = 0; root.inlineHelperChainCalls = 0; root.inlineHelperBudgetNormalTbBoundaries = 0; root.inlineHelperBudgetNormalExitBoundaries = 0; root.inlineHelperBudgetEpochBaseline = null; root.inlineHelperBudgetRearmRejects = 0; if (rearmBudget > 0) { root.inlineHelperBudgetCurrentLimit = rearmBudget; } root.inlineHelperBudgetRearms = (root.inlineHelperBudgetRearms || 0) + 1; root.inlineHelperBudgetLastRearm = { at, kind: Number(kind) >>> 0, stateFlags: flags, reason: rearmReason, target: rearmTarget, rearmNormalTbs: normalTbTarget, rearmNormalExits: normalExitTarget, epochTargets: { mainLoopSeq: mainLoopTarget, timerSeq: timerTarget, hostEventSeq: hostEventTarget, }, epochBaseline, epochCurrent, epochDeltas: epochDelta, rearmBudget, rearms: root.inlineHelperBudgetRearms, }; } root.updatedAt = at; stats.updatedAt = at; }
function wasm64_post_input_force_tci_active(cpl) { const until = Number(globalThis.__qemuWasm64TcgPostInputTciUntil || 0); if (until && Date.now() <= until) { return 1; } const cpl3Until = Number(globalThis.__qemuWasm64TcgPostInputTciCpl3Until || 0); return (Number(cpl) | 0) === 3 && cpl3Until && Date.now() <= cpl3Until ? 1 : 0; }
function wasm64_trace_post_input_active() { const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); return until && Date.now() <= until ? 1 : 0; }
function wasm64_superblock_post_input_block_active(block_ms) { const blockMs = Number(block_ms) >>> 0; if (!blockMs) { return 0; } const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); const now = Date.now(); if (!until || now > until) { return 0; } if (globalThis.__qemuWasm64SuperblockPostInputBlockBoostUntil !== until) { globalThis.__qemuWasm64SuperblockPostInputBlockBoostUntil = until; globalThis.__qemuWasm64SuperblockPostInputBlockUntil = now + Math.min(blockMs, 120000); } const blockUntil = Number(globalThis.__qemuWasm64SuperblockPostInputBlockUntil || 0); return blockUntil && now <= blockUntil ? 1 : 0; }
function wasm64_superblock_post_input_interrupt_pending(max_ms) { const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0); const now = Date.now(); if (!until || now > until) { return 0; } const stats = globalThis.__qemuWasm64TcgInterruptStats || {}; if (globalThis.__qemuWasm64SuperblockPreInterruptGateBoostUntil !== until) { globalThis.__qemuWasm64SuperblockPreInterruptGateBoostUntil = until; globalThis.__qemuWasm64SuperblockPreInterruptGateStartedAt = now; globalThis.__qemuWasm64SuperblockPreInterruptGateBaseline = Number(stats.targetHandled || 0) >>> 0; globalThis.__qemuWasm64SuperblockPreInterruptGateEpoch = (Number(globalThis.__qemuWasm64SuperblockPreInterruptGateEpoch || 0) + 1) >>> 0; } const maxMs = Number(max_ms) >>> 0; if (maxMs) { const startedAt = Number( globalThis.__qemuWasm64SuperblockPreInterruptGateStartedAt || now); if (now > startedAt + maxMs) { return 0; } } const baseline = Number( globalThis.__qemuWasm64SuperblockPreInterruptGateBaseline || 0) >>> 0; const handled = Number(stats.targetHandled || 0) >>> 0; return handled <= baseline ? 1 : 0; }
function wasm64_superblock_post_input_interrupt_epoch() { return Number( globalThis.__qemuWasm64SuperblockPreInterruptGateEpoch || 0) >>> 0; }
function wasm64_tci_yield_js_stats() { const stats = globalThis.__qemuWasm64TciYieldStats || (globalThis.__qemuWasm64TciYieldStats = { yields: 0 }); stats.yields++; stats.lastAt = Date.now(); }
function init_wasm_js(instance_done_gc) { Module.__wasm_tb = { inst_gc_registry: new FinalizationRegistry((i) => { if (i == "tbinstance") { const memory_v = new DataView(HEAP8.buffer); let v = memory_v.getInt32(bigintToI53Checked(instance_done_gc), 1); memory_v.setInt32(bigintToI53Checked(instance_done_gc), v + 1, 1); } }) }; }
function __asyncjs__qio_channel_browser_http_fetch_range_async(url_ptr,offset,length,dst,actual_out,latency_out,size_out,cache_hit_out) { return Asyncify.handleAsync(async () => { const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value; const url = UTF8ToString(ptrToNumber(url_ptr)); const from = Number(offset); const len = Number(length); const dstNum = ptrToNumber(dst); const actualOut = ptrToNumber(actual_out); const latencyOut = ptrToNumber(latency_out); const sizeOut = ptrToNumber(size_out); const cacheHitOut = ptrToNumber(cache_hit_out); const to = from + len - 1; const startedAt = performance.now(); const root = globalThis.__qemuWasm64MigrationWorkerStats || (globalThis.__qemuWasm64MigrationWorkerStats = { incoming: {} }); const incoming = root.incoming[url] || (root.incoming[url] = { url, backend: 'browser-http', readOnly: true, reads: 0, readBytes: 0, rangeFetches: 0, rangeBytes: 0, cacheHits: 0, cacheMisses: 0, cacheReadBytes: 0, cacheWrites: 0, cacheWriteBytes: 0, cacheErrors: 0, pendingWrites: 0, inflight: 0, errors: [], recentRanges: [], }); const env = globalThis.__qemuWasm64Env || {}; const flag = value => /^(1|on|true|yes|idb|indexeddb)$/i.test(String(value || "")); const cacheEnabled = flag(env.QEMU_WASM64_MIGRATION_CACHE) || flag(env.QEMU_WASM64_BROWSER_HTTP_MIGRATION_CACHE); const cacheWriteThrough = flag(env.QEMU_WASM64_MIGRATION_CACHE_WRITE_THROUGH); const cacheWriteMode = String(env.QEMU_WASM64_MIGRATION_CACHE_WRITE_MODE || env.QEMU_WASM64_MIGRATION_CACHE_MODE || "inline").toLowerCase(); const postRestoreCache = /^(post-restore|postrestore|defer|warm)$/i.test(cacheWriteMode); const warmDelayMs = Math.max(0, Math.min(120000, Number(env.QEMU_WASM64_MIGRATION_CACHE_WARM_DELAY_MS || 0) || 0)); const cacheNamespace = String(env.QEMU_WASM64_MIGRATION_CACHE_ID || env.QEMU_WASM64_MIGRATION_CACHE_MANIFEST || new URL(url, location.href).href); const makeCacheKey = (rangeFrom, rangeLen) => cacheNamespace + ':' + rangeFrom + ':' + rangeLen; const cacheKey = makeCacheKey(from, len); const queueKey = cacheNamespace + '|' + url; const pushRecent = entry => { incoming.recentRanges.push(entry); if (incoming.recentRanges.length > 64) { incoming.recentRanges.shift(); } }; const pushError = err => { incoming.errors.push(String(err)); if (incoming.errors.length > 16) { incoming.errors.shift(); } }; const idbRequest = request => new Promise((resolve, reject) => { request.onsuccess = () => resolve(request.result); request.onerror = () => reject(request.error || new Error('IndexedDB request failed')); }); const openCacheDb = () => { if (!cacheEnabled || !('indexedDB' in globalThis)) { return null; } if (!globalThis.__qemuWasm64MigrationCacheDbPromise) { globalThis.__qemuWasm64MigrationCacheDbPromise = new Promise((resolve, reject) => { const request = indexedDB.open('qemu-wasm64-browser2-migration-cache-v1', 1); request.onupgradeneeded = () => { const db = request.result; if (!db.objectStoreNames.contains('ranges')) { db.createObjectStore('ranges', { keyPath: 'key' }); } }; request.onsuccess = () => resolve(request.result); request.onerror = () => reject(request.error || new Error('IndexedDB open failed')); }); } return globalThis.__qemuWasm64MigrationCacheDbPromise; }; const readCacheKey = async key => { const db = await openCacheDb(); if (!db) { return null; } const tx = db.transaction('ranges', 'readonly'); return idbRequest(tx.objectStore('ranges').get(key)); }; const readCache = async () => readCacheKey(cacheKey); const writeCacheEntry = async (key, rangeFrom, rangeLen, bytes, totalSize) => { const db = await openCacheDb(); if (!db) { return; } const arrayBuffer = bytes.buffer.slice( bytes.byteOffset, bytes.byteOffset + bytes.byteLength); const tx = db.transaction('ranges', 'readwrite'); await idbRequest(tx.objectStore('ranges').put({ key, namespace: cacheNamespace, url, from: rangeFrom, to: rangeFrom + Math.max(0, bytes.byteLength - 1), requestedLength: rangeLen, bytes: arrayBuffer, size: Number.isFinite(totalSize) ? totalSize : -1, updatedAt: Date.now(), })); }; const writeCache = async (bytes, totalSize) => writeCacheEntry(cacheKey, from, len, bytes, totalSize); const queuePostRestoreWarm = (rangeFrom, rangeLen, totalSize) => { if (!cacheEnabled || !postRestoreCache) { return null; } const queues = globalThis.__qemuWasm64MigrationCacheWarmQueues || (globalThis.__qemuWasm64MigrationCacheWarmQueues = new Map()); const queue = queues.get(queueKey) || { url, namespace: cacheNamespace, ranges: new Map(), totalSize: Number.isFinite(totalSize) ? totalSize : -1, scheduled: false, }; queue.totalSize = Number.isFinite(totalSize) ? totalSize : queue.totalSize; queue.ranges.set(makeCacheKey(rangeFrom, rangeLen), { from: rangeFrom, length: rangeLen, }); queues.set(queueKey, queue); incoming.cacheWriteMode = cacheWriteMode; incoming.cacheWarmQueuedRanges = queue.ranges.size; return queue; }; const schedulePostRestoreWarm = queue => { if (!queue || queue.scheduled) { return; } queue.scheduled = true; const warmers = globalThis.__qemuWasm64MigrationCacheWarmers || (globalThis.__qemuWasm64MigrationCacheWarmers = new Set()); setTimeout(async () => { if (warmers.has(queueKey)) { return; } warmers.add(queueKey); incoming.cacheWarmStatus = 'running'; incoming.cacheWarmStartedAt = Date.now(); try { const ranges = Array.from(queue.ranges.values()) .sort((a, b) => a.from - b.from); for (const range of ranges) { const key = makeCacheKey(range.from, range.length); const existing = await readCacheKey(key); if (existing?.bytes) { incoming.cacheWarmExisting = (incoming.cacheWarmExisting || 0) + 1; continue; } const warmStartedAt = performance.now(); const rangeTo = range.from + range.length - 1; const response = await fetch(url, { headers: { Range: 'bytes=' + range.from + '-' + rangeTo }, cache: 'no-store', }); if (response.status !== 206) { throw new Error('warm range failed: status=' + response.status + ' range=' + range.from + '-' + rangeTo); } const warmBytes = new Uint8Array(await response.arrayBuffer()); if (warmBytes.byteLength > range.length) { throw new Error('oversized warm range: got=' + warmBytes.byteLength + ' want<=' + range.length); } incoming.cacheWarmFetches = (incoming.cacheWarmFetches || 0) + 1; incoming.cacheWarmBytes = (incoming.cacheWarmBytes || 0) + warmBytes.byteLength; incoming.pendingWrites++; try { await writeCacheEntry(key, range.from, range.length, warmBytes, queue.totalSize); incoming.cacheWrites++; incoming.cacheWarmWrites = (incoming.cacheWarmWrites || 0) + 1; incoming.cacheWriteBytes += warmBytes.byteLength; incoming.lastCacheWriteMs = performance.now() - warmStartedAt; incoming.maxCacheWriteMs = Math.max( incoming.maxCacheWriteMs || 0, incoming.lastCacheWriteMs); } finally { incoming.pendingWrites = Math.max(0, incoming.pendingWrites - 1); } } incoming.cacheWarmStatus = 'complete'; incoming.cacheWarmCompletedAt = Date.now(); } catch (err) { incoming.cacheErrors++; incoming.cacheWarmStatus = 'error'; pushError('migration cache warm: ' + String(err)); } finally { warmers.delete(queueKey); incoming.updatedAt = Date.now(); } }, warmDelayMs); }; if (cacheHitOut) { HEAP32[cacheHitOut >> 2] = 0; } incoming.inflight++; try { if (cacheEnabled) { incoming.cacheEnabled = true; incoming.cacheBackend = 'indexeddb'; incoming.cacheNamespace = cacheNamespace; try { const row = await readCache(); if (row?.bytes) { const bytes = row.bytes instanceof Uint8Array ? row.bytes : new Uint8Array(row.bytes); if (bytes.byteLength > len) { throw new Error('oversized cache range: got=' + bytes.byteLength + ' want<=' + len); } HEAPU8.set(bytes, dstNum); const elapsed = performance.now() - startedAt; HEAPF64[actualOut >> 3] = bytes.byteLength; HEAPF64[latencyOut >> 3] = elapsed; HEAPF64[sizeOut >> 3] = Number.isFinite(row.size) ? row.size : -1; if (cacheHitOut) { HEAP32[cacheHitOut >> 2] = 1; } incoming.reads++; incoming.readBytes += bytes.byteLength; incoming.cacheHits++; incoming.cacheReadBytes += bytes.byteLength; incoming.lastLatencyMs = elapsed; incoming.maxLatencyMs = Math.max(incoming.maxLatencyMs || 0, elapsed); pushRecent({ kind: 'idb-cache-hit', from, to: from + Math.max(0, bytes.byteLength - 1), bytes: bytes.byteLength, durationMs: elapsed, at: Date.now(), }); return 0; } incoming.cacheMisses++; } catch (err) { incoming.cacheErrors++; pushError('migration cache read: ' + String(err)); } } const response = await fetch(url, { headers: { Range: 'bytes=' + from + '-' + to }, cache: 'no-store', }); const contentRange = response.headers.get('Content-Range') || ""; const slash = contentRange.lastIndexOf('/'); const total = slash >= 0 ? Number(contentRange.slice(slash + 1)) : NaN; HEAPF64[sizeOut >> 3] = Number.isFinite(total) ? total : -1; if (response.status === 416) { HEAPF64[actualOut >> 3] = 0; HEAPF64[latencyOut >> 3] = performance.now() - startedAt; return 0; } if (response.status !== 206) { throw new Error('range failed: status=' + response.status + ' range=' + from + '-' + to); } const bytes = new Uint8Array(await response.arrayBuffer()); if (bytes.byteLength > len) { throw new Error('oversized range: got=' + bytes.byteLength + ' want<=' + len); } HEAPU8.set(bytes, dstNum); const elapsed = performance.now() - startedAt; HEAPF64[actualOut >> 3] = bytes.byteLength; HEAPF64[latencyOut >> 3] = elapsed; incoming.reads++; incoming.readBytes += bytes.byteLength; incoming.rangeFetches++; incoming.rangeBytes += bytes.byteLength; incoming.lastLatencyMs = elapsed; incoming.maxLatencyMs = Math.max(incoming.maxLatencyMs || 0, elapsed); pushRecent({ kind: 'async-worker', from, to: from + Math.max(0, bytes.byteLength - 1), bytes: bytes.byteLength, durationMs: elapsed, at: Date.now(), }); if (cacheEnabled && postRestoreCache && bytes.byteLength > 0) { const queue = queuePostRestoreWarm(from, len, total); if ((Number.isFinite(total) && from + bytes.byteLength >= total) || bytes.byteLength < len) { schedulePostRestoreWarm(queue); } } else if (cacheEnabled && bytes.byteLength > 0) { const writeStartedAt = performance.now(); const write = writeCache(bytes, total).then(() => { incoming.cacheWrites++; incoming.cacheWriteBytes += bytes.byteLength; incoming.lastCacheWriteMs = performance.now() - writeStartedAt; incoming.maxCacheWriteMs = Math.max( incoming.maxCacheWriteMs || 0, incoming.lastCacheWriteMs); incoming.updatedAt = Date.now(); }).catch(err => { incoming.cacheErrors++; pushError('migration cache write: ' + String(err)); }).finally(() => { incoming.pendingWrites = Math.max(0, incoming.pendingWrites - 1); incoming.updatedAt = Date.now(); }); incoming.pendingWrites++; if (cacheWriteThrough) { await write; } } return 0; } catch (err) { pushError(err); return -5; } finally { incoming.inflight = Math.max(0, incoming.inflight - 1); } }); }
function __asyncjs__browser_http_fetch_range_async(url_ptr,offset,length,dst,latency_out) { return Asyncify.handleAsync(async () => { const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value; const url = UTF8ToString(ptrToNumber(url_ptr)); const from = Number(offset); const len = Number(length); const dstNum = ptrToNumber(dst); const latencyOut = ptrToNumber(latency_out); const to = from + len - 1; const startedAt = performance.now(); const root = globalThis.__qemuWasm64BlockWorkerStats || (globalThis.__qemuWasm64BlockWorkerStats = { backends: {} }); const backend = root.backends[url] || (root.backends[url] = { url, backend: 'browser-http', readOnly: true, reads: 0, readBytes: 0, rangeFetches: 0, rangeBytes: 0, inflight: 0, errors: [], recentRanges: [], }); backend.inflight++; try { const response = await fetch(url, { headers: { Range: 'bytes=' + from + '-' + to }, cache: 'no-store', }); if (response.status !== 206 && !(from === 0 && response.status >= 200 && response.status < 300)) { throw new Error('range failed: status=' + response.status + ' range=' + from + '-' + to); } const bytes = new Uint8Array(await response.arrayBuffer()); if (bytes.byteLength !== len) { throw new Error('short range: got=' + bytes.byteLength + ' want=' + len); } HEAPU8.set(bytes, dstNum); const elapsed = performance.now() - startedAt; HEAPF64[latencyOut >> 3] = elapsed; backend.reads++; backend.readBytes += len; backend.rangeFetches++; backend.rangeBytes += len; backend.lastLatencyMs = elapsed; backend.maxLatencyMs = Math.max(backend.maxLatencyMs || 0, elapsed); backend.recentRanges.push({ kind: 'async-worker', from, to, bytes: len, durationMs: elapsed, at: Date.now(), }); if (backend.recentRanges.length > 64) { backend.recentRanges.shift(); } return Math.max(1, Math.round(elapsed * 1000)); } catch (err) { backend.errors.push(String(err)); if (backend.errors.length > 16) { backend.errors.shift(); } return -5; } finally { backend.inflight = Math.max(0, backend.inflight - 1); } }); }
function __asyncjs__browser_overlay_fetch_range_async(url_ptr,offset,length,dst,latency_out) { return Asyncify.handleAsync(async () => { const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value; const url = UTF8ToString(ptrToNumber(url_ptr)); const from = Number(offset); const len = Number(length); const dstNum = ptrToNumber(dst); const latencyOut = ptrToNumber(latency_out); const to = from + len - 1; const startedAt = performance.now(); try { const response = await fetch(url, { headers: { Range: 'bytes=' + from + '-' + to }, cache: 'no-store', }); if (response.status !== 206 && !(from === 0 && response.status >= 200 && response.status < 300)) { throw new Error('range failed: status=' + response.status + ' range=' + from + '-' + to); } const bytes = new Uint8Array(await response.arrayBuffer()); if (bytes.byteLength !== len) { throw new Error('short range: got=' + bytes.byteLength + ' want=' + len); } HEAPU8.set(bytes, dstNum); const elapsed = performance.now() - startedAt; HEAPF64[latencyOut >> 3] = elapsed; return Math.max(1, Math.round(elapsed * 1000)); } catch (err) { const root = globalThis.__qemuWasm64BlockWorkerStats || (globalThis.__qemuWasm64BlockWorkerStats = { backends: {} }); const backend = root.backends[url] || (root.backends[url] = { errors: [] }); backend.errors = backend.errors || []; backend.errors.push(String(err)); if (backend.errors.length > 16) { backend.errors.shift(); } return -5; } }); }
function browser_chardev_js_read(id_ptr,buf_ptr,max_len) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const id = UTF8ToString(pn(id_ptr)); const queues = globalThis.__qemuWasm64CharInput || {}; const queue = queues[id] || queues.default || []; const buf = pn(buf_ptr); const max = Number(max_len) | 0; let written = 0; while (written < max && queue.length) { let item = queue[0]; if (typeof item === 'string') { if (!item.length) { queue.shift(); continue; } HEAPU8[buf + written++] = item.charCodeAt(0) & 0xff; item = item.slice(1); if (item.length) { queue[0] = item; } else { queue.shift(); } } else if (item && item.length !== undefined) { if (!item.length) { queue.shift(); continue; } HEAPU8[buf + written++] = item[0] & 0xff; queue[0] = item.slice ? item.slice(1) : Array.from(item).slice(1); } else { queue.shift(); } } const stats = globalThis.__qemuWasm64CharStats || (globalThis.__qemuWasm64CharStats = {}); const entry = stats[id] || (stats[id] = { inBytes: 0, outBytes: 0 }); entry.inBytes += written; entry.queued = queue.length; entry.updatedAt = Date.now(); return written; }
function browser_chardev_js_write(id_ptr,buf_ptr,len) { const pn = value => typeof value === 'bigint' ? Number(value) : value; const id = UTF8ToString(pn(id_ptr)); const buf = pn(buf_ptr); const size = Number(len) | 0; let text = ""; for (let i = 0; i < size; i++) { text += String.fromCharCode(HEAPU8[buf + i]); } const stats = globalThis.__qemuWasm64CharStats || (globalThis.__qemuWasm64CharStats = {}); const entry = stats[id] || (stats[id] = { inBytes: 0, outBytes: 0 }); entry.outBytes += size; entry.updatedAt = Date.now(); if (typeof postMessage === 'function') { const type = id.indexOf('qmp') >= 0 ? 'qmp.out' : 'serial.out'; postMessage({ type, id, text }); postMessage({ type: 'stats', stats: { chardev: stats } }); } }
function main_loop_wasm64_epoch_stats_enabled_js() { const env = globalThis.__qemuWasm64Env || {}; const enabled = value => value !== undefined && value !== null && String(value).length > 0 && !/^(0|false|off|no)$/i.test(String(value)); return enabled(env.QEMU_WASM64_MAIN_LOOP_EPOCH_STATS) || enabled(env.QEMU_WASM64_SUPERBLOCK_BOUNDARY_EPOCH_STATS) || enabled(env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_MAINLOOP_EPOCHS) || enabled(env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_TIMER_EPOCHS) ? 1 : 0; }
function main_loop_wasm64_epoch_js_stats(nonblocking,poll_ret,timer_progress) { const stats = globalThis.__qemuWasm64MainLoopEpoch || (globalThis.__qemuWasm64MainLoopEpoch = { seq: 0, timerSeq: 0, waits: 0, timerProgresses: 0, }); const at = Date.now(); stats.seq++; stats.waits++; if (timer_progress) { stats.timerSeq++; stats.timerProgresses++; } stats.last = { nonblocking: !!nonblocking, pollRet: Number(poll_ret) | 0, timerProgress: !!timer_progress, seq: stats.seq, timerSeq: stats.timerSeq, at, }; stats.updatedAt = at; }
function __asyncjs__qemu_js_sleep(ms) { return Asyncify.handleAsync(async () => { await new Promise(resolve => setTimeout(resolve, Number(ms))); }); }
function qemu_js_host_tick_hz() { const env = globalThis.__qemuWasm64Env || {}; const raw = env.QEMU_WASM64_HOST_TICK_HZ; if (raw === undefined || raw === null || String(raw).length === 0) { return 0; } const value = Number(raw); return Number.isFinite(value) ? value : 0; }
function unbox_small_structs(type_ptr) { type_ptr = bigintToI53Checked(type_ptr); var type_id = HEAPU16[(type_ptr + 10 >> 1) + 0]; while (type_id === 13) { if (bigintToI53Checked(HEAPU64[(type_ptr >> 3) + 0]) > 16) { break; } var elements = bigintToI53Checked(HEAPU64[(type_ptr + 16 >> 3) + 0]); var first_element = bigintToI53Checked(HEAPU64[(elements >> 3) + 0]); if (first_element === 0) { type_id = 0; break; } else if (bigintToI53Checked(HEAPU64[(elements >> 3) + 1]) === 0) { type_ptr = first_element; type_id = HEAPU16[(first_element + 10 >> 1) + 0]; } else { break; } } return [type_ptr, type_id]; }
function ffi_call_js(cif,fn,rvalue,avalue) { cif = bigintToI53Checked(cif); fn = bigintToI53Checked(fn); rvalue = bigintToI53Checked(rvalue); avalue = bigintToI53Checked(avalue); var abi = HEAPU32[(cif >> 2) + 0]; var nargs = HEAPU32[(cif + 4 >> 2) + 0]; var nfixedargs = HEAPU32[(cif + 32 >> 2) + 0]; var arg_types_ptr = bigintToI53Checked(HEAPU64[(cif + 8 >> 3) + 0]); var flags = HEAPU32[(cif + 28 >> 2) + 0]; var rtype_unboxed = unbox_small_structs(HEAPU64[(cif + 16 >> 3) + 0]); var rtype_ptr = rtype_unboxed[0]; var rtype_id = rtype_unboxed[1]; var orig_stack_ptr = stackSave(); var cur_stack_ptr = orig_stack_ptr; var args = []; var ret_by_arg = (!!0); if (rtype_id === 15) { throw new Error('complex ret marshalling nyi'); } if (rtype_id < 0 || rtype_id > 15) { throw new Error('Unexpected rtype ' + rtype_id); } if (rtype_id === 4 || rtype_id === 13) { args.push(BigInt(rvalue)); ret_by_arg = (!!1); } for (var i = 0; i < nfixedargs; i++) { var arg_ptr = bigintToI53Checked(HEAPU64[(avalue >> 3) + i]); var arg_unboxed = unbox_small_structs(HEAPU64[(arg_types_ptr >> 3) + i]); var arg_type_ptr = arg_unboxed[0]; var arg_type_id = arg_unboxed[1]; switch (arg_type_id) { case 1: case 10: case 9: args.push(HEAPU32[(arg_ptr >> 2) + 0]); break; case 2: args.push(HEAPF32[(arg_ptr >> 2) + 0]); break; case 3: args.push(HEAPF64[(arg_ptr >> 3) + 0]); break; case 5: args.push(HEAPU8[arg_ptr + 0]); break; case 6: args.push(HEAP8[arg_ptr + 0]); break; case 7: args.push(HEAPU16[(arg_ptr >> 1) + 0]); break; case 8: args.push(HEAP16[(arg_ptr >> 1) + 0]); break; case 11: case 12: args.push(HEAPU64[(arg_ptr >> 3) + 0]); break; case 4: args.push(HEAPU64[(arg_ptr >> 3) + 0]); args.push(HEAPU64[(arg_ptr >> 3) + 1]); break; case 13: var size = bigintToI53Checked(HEAPU64[(arg_type_ptr >> 3) + 0]); var align = HEAPU16[(arg_type_ptr + 8 >> 1) + 0]; ((cur_stack_ptr -= (size)), (cur_stack_ptr &= (~((align) - 1)))); HEAP8.subarray(cur_stack_ptr, cur_stack_ptr+size).set(HEAP8.subarray(arg_ptr, arg_ptr + size)); args.push(BigInt(cur_stack_ptr)); break; case 14: args.push(HEAPU64[(arg_ptr >> 3) + 0]); break; case 15: throw new Error('complex marshalling nyi'); default: throw new Error('Unexpected type ' + arg_type_id); } } if (flags & 1) { var struct_arg_info = []; for (var i = nargs - 1; i >= nfixedargs; i--) { var arg_ptr = bigintToI53Checked(HEAPU64[(avalue >> 3) + i]); var arg_unboxed = unbox_small_structs(HEAPU64[(arg_types_ptr >> 3) + i]); var arg_type_ptr = arg_unboxed[0]; var arg_type_id = arg_unboxed[1]; switch (arg_type_id) { case 5: case 6: ((cur_stack_ptr -= (1)), (cur_stack_ptr &= (~((1) - 1)))); HEAPU8[cur_stack_ptr + 0] = HEAPU8[arg_ptr + 0]; break; case 7: case 8: ((cur_stack_ptr -= (2)), (cur_stack_ptr &= (~((2) - 1)))); HEAPU16[(cur_stack_ptr >> 1) + 0] = HEAPU16[(arg_ptr >> 1) + 0]; break; case 1: case 9: case 10: case 2: ((cur_stack_ptr -= (4)), (cur_stack_ptr &= (~((4) - 1)))); HEAPU32[(cur_stack_ptr >> 2) + 0] = HEAPU32[(arg_ptr >> 2) + 0]; break; case 3: case 11: case 12: ((cur_stack_ptr -= (8)), (cur_stack_ptr &= (~((8) - 1)))); HEAPU32[(cur_stack_ptr >> 2) + 0] = HEAPU32[(arg_ptr >> 2) + 0]; HEAPU32[(cur_stack_ptr >> 2) + 1] = HEAPU32[(arg_ptr >> 2) + 1]; break; case 4: ((cur_stack_ptr -= (16)), (cur_stack_ptr &= (~((8) - 1)))); HEAPU32[(cur_stack_ptr >> 2) + 0] = HEAPU32[(arg_ptr >> 2) + 0]; HEAPU32[(cur_stack_ptr >> 2) + 1] = HEAPU32[(arg_ptr >> 2) + 1]; HEAPU32[(cur_stack_ptr >> 2) + 2] = HEAPU32[(arg_ptr >> 2) + 2]; HEAPU32[(cur_stack_ptr >> 2) + 3] = HEAPU32[(arg_ptr >> 2) + 3]; break; case 13: ((cur_stack_ptr -= (8)), (cur_stack_ptr &= (~((8) - 1)))); struct_arg_info.push([cur_stack_ptr, arg_ptr, bigintToI53Checked(HEAPU64[(arg_type_ptr >> 3) + 0]), HEAPU16[(arg_type_ptr + 8 >> 1) + 0]]); break; case 14: ((cur_stack_ptr -= (8)), (cur_stack_ptr &= (~((8) - 1)))); HEAPU64[(cur_stack_ptr >> 3) + 0] = HEAPU64[(arg_ptr >> 3) + 0]; break; case 15: throw new Error('complex arg marshalling nyi'); default: throw new Error('Unexpected argtype ' + arg_type_id); } } args.push(BigInt(cur_stack_ptr)); for (var i = 0; i < struct_arg_info.length; i++) { var struct_info = struct_arg_info[i]; var arg_target = struct_info[0]; var arg_ptr = struct_info[1]; var size = struct_info[2]; var align = struct_info[3]; ((cur_stack_ptr -= (size)), (cur_stack_ptr &= (~((align) - 1)))); HEAP8.subarray(cur_stack_ptr, cur_stack_ptr+size).set(HEAP8.subarray(arg_ptr, arg_ptr + size)); HEAPU64[(arg_target >> 3) + 0] = BigInt(cur_stack_ptr); } } stackRestore(cur_stack_ptr); stackAlloc(0); 0; var result = getWasmTableEntry(fn).apply(null, args); stackRestore(orig_stack_ptr); if (ret_by_arg) { return; } switch (rtype_id) { case 0: break; case 1: case 9: case 10: HEAPU32[(rvalue >> 2) + 0] = result; break; case 2: HEAPF32[(rvalue >> 2) + 0] = result; break; case 3: HEAPF64[(rvalue >> 3) + 0] = result; break; case 5: case 6: HEAPU8[rvalue + 0] = result; break; case 7: case 8: HEAPU16[(rvalue >> 1) + 0] = result; break; case 11: case 12: HEAPU64[(rvalue >> 3) + 0] = result; break; case 14: HEAPU64[(rvalue >> 3) + 0] = result; break; case 15: throw new Error('complex ret marshalling nyi'); default: throw new Error('Unexpected rtype ' + rtype_id); } }
function ffi_closure_alloc_js(size,code) { size = bigintToI53Checked(size); code = bigintToI53Checked(code); var closure = _malloc(size); var index = getEmptyTableSlot(); HEAPU64[(code >> 3) + 0] = BigInt(index); HEAPU64[(closure >> 3) + 0] = BigInt(index); return BigInt(closure); }
function ffi_closure_free_js(closure) { closure = bigintToI53Checked(closure); var index = bigintToI53Checked(HEAPU64[(closure >> 3) + 0]); freeTableIndexes.push(index); _free(closure); }
function ffi_prep_closure_loc_js(closure,cif,fun,user_data,codeloc) { closure = bigintToI53Checked(closure); cif = bigintToI53Checked(cif); fun = bigintToI53Checked(fun); user_data = bigintToI53Checked(user_data); codeloc = bigintToI53Checked(codeloc); var abi = HEAPU32[(cif >> 2) + 0]; var nargs = HEAPU32[(cif + 4 >> 2) + 0]; var nfixedargs = HEAPU32[(cif + 32 >> 2) + 0]; var arg_types_ptr = bigintToI53Checked(HEAPU64[(cif + 8 >> 3) + 0]); var rtype_unboxed = unbox_small_structs(HEAPU64[(cif + 16 >> 3) + 0]); var rtype_ptr = rtype_unboxed[0]; var rtype_id = rtype_unboxed[1]; var sig; var ret_by_arg = (!!0); switch (rtype_id) { case 0: sig = 'v'; break; case 13: case 4: sig = 'v' + 'j'; ret_by_arg = (!!1); break; case 1: case 5: case 6: case 7: case 8: case 9: case 10: sig = 'i'; break; case 2: sig = 'f'; break; case 3: sig = 'd'; break; case 11: case 12: sig = 'j'; break; case 14: sig = 'j'; break; case 15: throw new Error('complex ret marshalling nyi'); default: throw new Error('Unexpected rtype ' + rtype_id); } var unboxed_arg_type_id_list = []; var unboxed_arg_type_info_list = []; for (var i = 0; i < nargs; i++) { var arg_unboxed = unbox_small_structs(HEAPU64[(arg_types_ptr >> 3) + i]); var arg_type_ptr = arg_unboxed[0]; var arg_type_id = arg_unboxed[1]; unboxed_arg_type_id_list.push(arg_type_id); unboxed_arg_type_info_list.push([bigintToI53Checked(HEAPU64[(arg_type_ptr >> 3) + 0]), HEAPU16[(arg_type_ptr + 8 >> 1) + 0]]); } for (var i = 0; i < nfixedargs; i++) { switch (unboxed_arg_type_id_list[i]) { case 1: case 5: case 6: case 7: case 8: case 9: case 10: sig += 'i'; break; case 2: sig += 'f'; break; case 3: sig += 'd'; break; case 4: sig += 'jj'; break; case 11: case 12: sig += 'j'; break; case 13: case 14: sig += 'j'; break; case 15: throw new Error('complex marshalling nyi'); default: throw new Error('Unexpected argtype ' + arg_type_id); } } if (nfixedargs < nargs) { sig += 'j'; } 0; function trampoline() { var args = Array.prototype.slice.call(arguments); var size = 0; var orig_stack_ptr = stackSave(); var cur_ptr = orig_stack_ptr; var ret_ptr; var jsarg_idx = 0; if (ret_by_arg) { ret_ptr = args[jsarg_idx++]; } else { ((cur_ptr -= (8)), (cur_ptr &= (~((8) - 1)))); ret_ptr = cur_ptr; } cur_ptr -= 8 * nargs; var args_ptr = cur_ptr; var carg_idx = 0; for (; carg_idx < nfixedargs; carg_idx++) { var cur_arg = args[jsarg_idx++]; var arg_type_info = unboxed_arg_type_info_list[carg_idx]; var arg_size = arg_type_info[0]; var arg_align = arg_type_info[1]; var arg_type_id = unboxed_arg_type_id_list[carg_idx]; switch (arg_type_id) { case 5: case 6: ((cur_ptr -= (1)), (cur_ptr &= (~((4) - 1)))); HEAPU64[(args_ptr >> 3) + carg_idx] = BigInt(cur_ptr); HEAPU8[cur_ptr + 0] = cur_arg; break; case 7: case 8: ((cur_ptr -= (2)), (cur_ptr &= (~((4) - 1)))); HEAPU64[(args_ptr >> 3) + carg_idx] = BigInt(cur_ptr); HEAPU16[(cur_ptr >> 1) + 0] = cur_arg; break; case 1: case 9: case 10: ((cur_ptr -= (4)), (cur_ptr &= (~((4) - 1)))); HEAPU64[(args_ptr >> 3) + carg_idx] = BigInt(cur_ptr); HEAPU32[(cur_ptr >> 2) + 0] = cur_arg; break; case 13: ((cur_ptr -= (arg_size)), (cur_ptr &= (~((arg_align) - 1)))); HEAP8.subarray(cur_ptr, cur_ptr + arg_size).set(HEAP8.subarray(bigintToI53Checked(cur_arg), bigintToI53Checked(cur_arg) + arg_size)); HEAPU64[(args_ptr >> 3) + carg_idx] = BigInt(cur_ptr); break; case 2: ((cur_ptr -= (4)), (cur_ptr &= (~((4) - 1)))); HEAPU64[(args_ptr >> 3) + carg_idx] = BigInt(cur_ptr); HEAPF32[(cur_ptr >> 2) + 0] = cur_arg; break; case 3: ((cur_ptr -= (8)), (cur_ptr &= (~((8) - 1)))); HEAPU64[(args_ptr >> 3) + carg_idx] = BigInt(cur_ptr); HEAPF64[(cur_ptr >> 3) + 0] = cur_arg; break; case 11: case 12: ((cur_ptr -= (8)), (cur_ptr &= (~((8) - 1)))); HEAPU64[(args_ptr >> 3) + carg_idx] = BigInt(cur_ptr); HEAPU64[(cur_ptr >> 3) + 0] = cur_arg; break; case 4: ((cur_ptr -= (16)), (cur_ptr &= (~((8) - 1)))); HEAPU64[(args_ptr >> 3) + carg_idx] = BigInt(cur_ptr); HEAPU64[(cur_ptr >> 3) + 0] = cur_arg; cur_arg = args[jsarg_idx++]; HEAPU64[(cur_ptr >> 3) + 1] = cur_arg; break; case 14: ((cur_ptr -= (8)), (cur_ptr &= (~((8) - 1)))); HEAPU64[(args_ptr >> 3) + carg_idx] = BigInt(cur_ptr); HEAPU64[(cur_ptr >> 3) + 0] = cur_arg; break; } } var varargs = bigintToI53Checked(args[args.length - 1]); for (; carg_idx < nargs; carg_idx++) { var arg_type_id = unboxed_arg_type_id_list[carg_idx]; var arg_type_info = unboxed_arg_type_info_list[carg_idx]; var arg_size = arg_type_info[0]; var arg_align = arg_type_info[1]; if (arg_type_id === 13) { var struct_ptr = bigintToI53Checked(HEAPU64[(varargs >> 3) + 0]); ((cur_ptr -= (arg_size)), (cur_ptr &= (~((arg_align) - 1)))); HEAP8.subarray(cur_ptr, cur_ptr + arg_size).set(HEAP8.subarray(struct_ptr, struct_ptr + arg_size)); HEAPU64[(args_ptr >> 3) + carg_idx] = BigInt(cur_ptr); } else { HEAPU64[(args_ptr >> 3) + carg_idx] = BigInt(varargs); } varargs += 8; } stackRestore(cur_ptr); stackAlloc(0); 0; getWasmTableEntry(HEAPU64[(closure >> 3) + 2])( HEAPU64[(closure >> 3) + 1], BigInt(ret_ptr), BigInt(args_ptr), HEAPU64[(closure >> 3) + 3] ); stackRestore(orig_stack_ptr); if (!ret_by_arg) { switch (sig[0]) { case 'i': return HEAPU32[(ret_ptr >> 2) + 0]; case 'j': return HEAPU64[(ret_ptr >> 3) + 0]; case 'd': return HEAPF64[(ret_ptr >> 3) + 0]; case 'f': return HEAPF32[(ret_ptr >> 2) + 0]; } } } try { var wasm_trampoline = convertJsFunctionToWasm(trampoline, sig); } catch(e) { return 1; } setWasmTableEntry(codeloc, wasm_trampoline); HEAPU64[(closure >> 3) + 1] = BigInt(cif); HEAPU64[(closure >> 3) + 2] = BigInt(fun); HEAPU64[(closure >> 3) + 3] = BigInt(user_data); return 0; }

// end include: preamble.js


  class ExitStatus {
      name = 'ExitStatus';
      constructor(status) {
        this.message = `Program terminated with exit(${status})`;
        this.status = status;
      }
    }

  var callRuntimeCallbacks = (callbacks) => {
      while (callbacks.length > 0) {
        // Pass the module as the first argument.
        callbacks.shift()(Module);
      }
    };

  
    /**
     * @param {number} ptr
     * @param {string} type
     */
  function getValue(ptr, type = 'i8') {
    if (type.endsWith('*')) type = '*';
    switch (type) {
      case 'i1': return HEAP8[ptr];
      case 'i8': return HEAP8[ptr];
      case 'i16': return HEAP16[((ptr)/2)];
      case 'i32': return HEAP32[((ptr)/4)];
      case 'i64': return HEAP64[((ptr)/8)];
      case 'float': return HEAPF32[((ptr)/4)];
      case 'double': return HEAPF64[((ptr)/8)];
      case '*': return Number(HEAPU64[((ptr)/8)]);
      default: abort(`invalid type for getValue: ${type}`);
    }
  }

  var noExitRuntime = Module['noExitRuntime'] || true;

  var ptrToString = (ptr) => {
      assert(typeof ptr === 'number');
      return '0x' + ptr.toString(16).padStart(8, '0');
    };

  
    /**
     * @param {number} ptr
     * @param {number} value
     * @param {string} type
     */
  function setValue(ptr, value, type = 'i8') {
    if (type.endsWith('*')) type = '*';
    switch (type) {
      case 'i1': HEAP8[ptr] = value; break;
      case 'i8': HEAP8[ptr] = value; break;
      case 'i16': HEAP16[((ptr)/2)] = value; break;
      case 'i32': HEAP32[((ptr)/4)] = value; break;
      case 'i64': HEAP64[((ptr)/8)] = BigInt(value); break;
      case 'float': HEAPF32[((ptr)/4)] = value; break;
      case 'double': HEAPF64[((ptr)/8)] = value; break;
      case '*': HEAPU64[((ptr)/8)] = BigInt(value); break;
      default: abort(`invalid type for setValue: ${type}`);
    }
  }

  var stackRestore = (val) => __emscripten_stack_restore(val);

  var stackSave = () => _emscripten_stack_get_current();

  var warnOnce = (text) => {
      warnOnce.shown ||= {};
      if (!warnOnce.shown[text]) {
        warnOnce.shown[text] = 1;
        err(text);
      }
    };

  var INT53_MAX = 9007199254740992;
  
  var INT53_MIN = -9007199254740992;
  var bigintToI53Checked = (num) => (num < INT53_MIN || num > INT53_MAX) ? NaN : Number(num);
  
  var UTF8Decoder = typeof TextDecoder != 'undefined' ? new TextDecoder() : undefined;
  
    /**
     * Given a pointer 'idx' to a null-terminated UTF8-encoded string in the given
     * array that contains uint8 values, returns a copy of that string as a
     * Javascript String object.
     * heapOrArray is either a regular array, or a JavaScript typed array view.
     * @param {number=} idx
     * @param {number=} maxBytesToRead
     * @return {string}
     */
  var UTF8ArrayToString = (heapOrArray, idx = 0, maxBytesToRead = NaN) => {
      var endIdx = idx + maxBytesToRead;
      var endPtr = idx;
      // TextDecoder needs to know the byte length in advance, it doesn't stop on
      // null terminator by itself.  Also, use the length info to avoid running tiny
      // strings through TextDecoder, since .subarray() allocates garbage.
      // (As a tiny code save trick, compare endPtr against endIdx using a negation,
      // so that undefined/NaN means Infinity)
      while (heapOrArray[endPtr] && !(endPtr >= endIdx)) ++endPtr;
  
      if (endPtr - idx > 16 && heapOrArray.buffer && UTF8Decoder) {
        return UTF8Decoder.decode(heapOrArray.subarray(idx, endPtr));
      }
      var str = '';
      // If building with TextDecoder, we have already computed the string length
      // above, so test loop end condition against that
      while (idx < endPtr) {
        // For UTF8 byte structure, see:
        // http://en.wikipedia.org/wiki/UTF-8#Description
        // https://www.ietf.org/rfc/rfc2279.txt
        // https://tools.ietf.org/html/rfc3629
        var u0 = heapOrArray[idx++];
        if (!(u0 & 0x80)) { str += String.fromCharCode(u0); continue; }
        var u1 = heapOrArray[idx++] & 63;
        if ((u0 & 0xE0) == 0xC0) { str += String.fromCharCode(((u0 & 31) << 6) | u1); continue; }
        var u2 = heapOrArray[idx++] & 63;
        if ((u0 & 0xF0) == 0xE0) {
          u0 = ((u0 & 15) << 12) | (u1 << 6) | u2;
        } else {
          if ((u0 & 0xF8) != 0xF0) warnOnce('Invalid UTF-8 leading byte ' + ptrToString(u0) + ' encountered when deserializing a UTF-8 string in wasm memory to a JS string!');
          u0 = ((u0 & 7) << 18) | (u1 << 12) | (u2 << 6) | (heapOrArray[idx++] & 63);
        }
  
        if (u0 < 0x10000) {
          str += String.fromCharCode(u0);
        } else {
          var ch = u0 - 0x10000;
          str += String.fromCharCode(0xD800 | (ch >> 10), 0xDC00 | (ch & 0x3FF));
        }
      }
      return str;
    };
  
    /**
     * Given a pointer 'ptr' to a null-terminated UTF8-encoded string in the
     * emscripten HEAP, returns a copy of that string as a Javascript String object.
     *
     * @param {number} ptr
     * @param {number=} maxBytesToRead - An optional length that specifies the
     *   maximum number of bytes to read. You can omit this parameter to scan the
     *   string until the first 0 byte. If maxBytesToRead is passed, and the string
     *   at [ptr, ptr+maxBytesToReadr[ contains a null byte in the middle, then the
     *   string will cut short at that byte index (i.e. maxBytesToRead will not
     *   produce a string of exact length [ptr, ptr+maxBytesToRead[) N.B. mixing
     *   frequent uses of UTF8ToString() with and without maxBytesToRead may throw
     *   JS JIT optimizations off, so it is worth to consider consistently using one
     * @return {string}
     */
  var UTF8ToString = (ptr, maxBytesToRead) => {
      assert(typeof ptr == 'number', `UTF8ToString expects a number (got ${typeof ptr})`);
      return ptr ? UTF8ArrayToString(HEAPU8, ptr, maxBytesToRead) : '';
    };
  function ___assert_fail(condition, filename, line, func) {
    condition = bigintToI53Checked(condition);
    filename = bigintToI53Checked(filename);
    func = bigintToI53Checked(func);
  
    return abort(`Assertion failed: ${UTF8ToString(condition)}, at: ` + [filename ? UTF8ToString(filename) : 'unknown filename', line, func ? UTF8ToString(func) : 'unknown function']);
  }

  var ___call_sighandler = function(fp, sig) {
    fp = bigintToI53Checked(fp);
  
    return ((a1) => dynCall_vi(fp, a1))(sig);
  };

  var initRandomFill = () => {
      if (typeof crypto == 'object' && typeof crypto['getRandomValues'] == 'function') {
        // for modern web browsers
        return (view) => crypto.getRandomValues(view);
      } else
      // we couldn't find a proper implementation, as Math.random() is not suitable for /dev/random, see emscripten-core/emscripten/pull/7096
      abort('no cryptographic support found for randomDevice. consider polyfilling it if you want to use something insecure like Math.random(), e.g. put this in a --pre-js: var crypto = { getRandomValues: (array) => { for (var i = 0; i < array.length; i++) array[i] = (Math.random()*256)|0 } };');
    };
  var randomFill = (view) => {
      // Lazily init on the first invocation.
      return (randomFill = initRandomFill())(view);
    };
  
  var PATH = {
  isAbs:(path) => path.charAt(0) === '/',
  splitPath:(filename) => {
        var splitPathRe = /^(\/?|)([\s\S]*?)((?:\.{1,2}|[^\/]+?|)(\.[^.\/]*|))(?:[\/]*)$/;
        return splitPathRe.exec(filename).slice(1);
      },
  normalizeArray:(parts, allowAboveRoot) => {
        // if the path tries to go above the root, `up` ends up > 0
        var up = 0;
        for (var i = parts.length - 1; i >= 0; i--) {
          var last = parts[i];
          if (last === '.') {
            parts.splice(i, 1);
          } else if (last === '..') {
            parts.splice(i, 1);
            up++;
          } else if (up) {
            parts.splice(i, 1);
            up--;
          }
        }
        // if the path is allowed to go above the root, restore leading ..s
        if (allowAboveRoot) {
          for (; up; up--) {
            parts.unshift('..');
          }
        }
        return parts;
      },
  normalize:(path) => {
        var isAbsolute = PATH.isAbs(path),
            trailingSlash = path.substr(-1) === '/';
        // Normalize the path
        path = PATH.normalizeArray(path.split('/').filter((p) => !!p), !isAbsolute).join('/');
        if (!path && !isAbsolute) {
          path = '.';
        }
        if (path && trailingSlash) {
          path += '/';
        }
        return (isAbsolute ? '/' : '') + path;
      },
  dirname:(path) => {
        var result = PATH.splitPath(path),
            root = result[0],
            dir = result[1];
        if (!root && !dir) {
          // No dirname whatsoever
          return '.';
        }
        if (dir) {
          // It has a dirname, strip trailing slash
          dir = dir.substr(0, dir.length - 1);
        }
        return root + dir;
      },
  basename:(path) => {
        // EMSCRIPTEN return '/'' for '/', not an empty string
        if (path === '/') return '/';
        path = PATH.normalize(path);
        path = path.replace(/\/$/, "");
        var lastSlash = path.lastIndexOf('/');
        if (lastSlash === -1) return path;
        return path.substr(lastSlash+1);
      },
  join:(...paths) => PATH.normalize(paths.join('/')),
  join2:(l, r) => PATH.normalize(l + '/' + r),
  };
  
  
  var PATH_FS = {
  resolve:(...args) => {
        var resolvedPath = '',
          resolvedAbsolute = false;
        for (var i = args.length - 1; i >= -1 && !resolvedAbsolute; i--) {
          var path = (i >= 0) ? args[i] : FS.cwd();
          // Skip empty and invalid entries
          if (typeof path != 'string') {
            throw new TypeError('Arguments to path.resolve must be strings');
          } else if (!path) {
            return ''; // an invalid portion invalidates the whole thing
          }
          resolvedPath = path + '/' + resolvedPath;
          resolvedAbsolute = PATH.isAbs(path);
        }
        // At this point the path should be resolved to a full absolute path, but
        // handle relative paths to be safe (might happen when process.cwd() fails)
        resolvedPath = PATH.normalizeArray(resolvedPath.split('/').filter((p) => !!p), !resolvedAbsolute).join('/');
        return ((resolvedAbsolute ? '/' : '') + resolvedPath) || '.';
      },
  relative:(from, to) => {
        from = PATH_FS.resolve(from).substr(1);
        to = PATH_FS.resolve(to).substr(1);
        function trim(arr) {
          var start = 0;
          for (; start < arr.length; start++) {
            if (arr[start] !== '') break;
          }
          var end = arr.length - 1;
          for (; end >= 0; end--) {
            if (arr[end] !== '') break;
          }
          if (start > end) return [];
          return arr.slice(start, end - start + 1);
        }
        var fromParts = trim(from.split('/'));
        var toParts = trim(to.split('/'));
        var length = Math.min(fromParts.length, toParts.length);
        var samePartsLength = length;
        for (var i = 0; i < length; i++) {
          if (fromParts[i] !== toParts[i]) {
            samePartsLength = i;
            break;
          }
        }
        var outputParts = [];
        for (var i = samePartsLength; i < fromParts.length; i++) {
          outputParts.push('..');
        }
        outputParts = outputParts.concat(toParts.slice(samePartsLength));
        return outputParts.join('/');
      },
  };
  
  
  
  var FS_stdin_getChar_buffer = [];
  
  var lengthBytesUTF8 = (str) => {
      var len = 0;
      for (var i = 0; i < str.length; ++i) {
        // Gotcha: charCodeAt returns a 16-bit word that is a UTF-16 encoded code
        // unit, not a Unicode code point of the character! So decode
        // UTF16->UTF32->UTF8.
        // See http://unicode.org/faq/utf_bom.html#utf16-3
        var c = str.charCodeAt(i); // possibly a lead surrogate
        if (c <= 0x7F) {
          len++;
        } else if (c <= 0x7FF) {
          len += 2;
        } else if (c >= 0xD800 && c <= 0xDFFF) {
          len += 4; ++i;
        } else {
          len += 3;
        }
      }
      return len;
    };
  
  var stringToUTF8Array = (str, heap, outIdx, maxBytesToWrite) => {
      assert(typeof str === 'string', `stringToUTF8Array expects a string (got ${typeof str})`);
      // Parameter maxBytesToWrite is not optional. Negative values, 0, null,
      // undefined and false each don't write out any bytes.
      if (!(maxBytesToWrite > 0))
        return 0;
  
      var startIdx = outIdx;
      var endIdx = outIdx + maxBytesToWrite - 1; // -1 for string null terminator.
      for (var i = 0; i < str.length; ++i) {
        // Gotcha: charCodeAt returns a 16-bit word that is a UTF-16 encoded code
        // unit, not a Unicode code point of the character! So decode
        // UTF16->UTF32->UTF8.
        // See http://unicode.org/faq/utf_bom.html#utf16-3
        // For UTF8 byte structure, see http://en.wikipedia.org/wiki/UTF-8#Description
        // and https://www.ietf.org/rfc/rfc2279.txt
        // and https://tools.ietf.org/html/rfc3629
        var u = str.charCodeAt(i); // possibly a lead surrogate
        if (u >= 0xD800 && u <= 0xDFFF) {
          var u1 = str.charCodeAt(++i);
          u = 0x10000 + ((u & 0x3FF) << 10) | (u1 & 0x3FF);
        }
        if (u <= 0x7F) {
          if (outIdx >= endIdx) break;
          heap[outIdx++] = u;
        } else if (u <= 0x7FF) {
          if (outIdx + 1 >= endIdx) break;
          heap[outIdx++] = 0xC0 | (u >> 6);
          heap[outIdx++] = 0x80 | (u & 63);
        } else if (u <= 0xFFFF) {
          if (outIdx + 2 >= endIdx) break;
          heap[outIdx++] = 0xE0 | (u >> 12);
          heap[outIdx++] = 0x80 | ((u >> 6) & 63);
          heap[outIdx++] = 0x80 | (u & 63);
        } else {
          if (outIdx + 3 >= endIdx) break;
          if (u > 0x10FFFF) warnOnce('Invalid Unicode code point ' + ptrToString(u) + ' encountered when serializing a JS string to a UTF-8 string in wasm memory! (Valid unicode code points should be in range 0-0x10FFFF).');
          heap[outIdx++] = 0xF0 | (u >> 18);
          heap[outIdx++] = 0x80 | ((u >> 12) & 63);
          heap[outIdx++] = 0x80 | ((u >> 6) & 63);
          heap[outIdx++] = 0x80 | (u & 63);
        }
      }
      // Null-terminate the pointer to the buffer.
      heap[outIdx] = 0;
      return outIdx - startIdx;
    };
  /** @type {function(string, boolean=, number=)} */
  function intArrayFromString(stringy, dontAddNull, length) {
    var len = length > 0 ? length : lengthBytesUTF8(stringy)+1;
    var u8array = new Array(len);
    var numBytesWritten = stringToUTF8Array(stringy, u8array, 0, u8array.length);
    if (dontAddNull) u8array.length = numBytesWritten;
    return u8array;
  }
  var FS_stdin_getChar = () => {
      if (!FS_stdin_getChar_buffer.length) {
        var result = null;
        {}
        if (!result) {
          return null;
        }
        FS_stdin_getChar_buffer = intArrayFromString(result, true);
      }
      return FS_stdin_getChar_buffer.shift();
    };
  var TTY = {
  ttys:[],
  init() {
        // https://github.com/emscripten-core/emscripten/pull/1555
        // if (ENVIRONMENT_IS_NODE) {
        //   // currently, FS.init does not distinguish if process.stdin is a file or TTY
        //   // device, it always assumes it's a TTY device. because of this, we're forcing
        //   // process.stdin to UTF8 encoding to at least make stdin reading compatible
        //   // with text files until FS.init can be refactored.
        //   process.stdin.setEncoding('utf8');
        // }
      },
  shutdown() {
        // https://github.com/emscripten-core/emscripten/pull/1555
        // if (ENVIRONMENT_IS_NODE) {
        //   // inolen: any idea as to why node -e 'process.stdin.read()' wouldn't exit immediately (with process.stdin being a tty)?
        //   // isaacs: because now it's reading from the stream, you've expressed interest in it, so that read() kicks off a _read() which creates a ReadReq operation
        //   // inolen: I thought read() in that case was a synchronous operation that just grabbed some amount of buffered data if it exists?
        //   // isaacs: it is. but it also triggers a _read() call, which calls readStart() on the handle
        //   // isaacs: do process.stdin.pause() and i'd think it'd probably close the pending call
        //   process.stdin.pause();
        // }
      },
  register(dev, ops) {
        TTY.ttys[dev] = { input: [], output: [], ops: ops };
        FS.registerDevice(dev, TTY.stream_ops);
      },
  stream_ops:{
  open(stream) {
          var tty = TTY.ttys[stream.node.rdev];
          if (!tty) {
            throw new FS.ErrnoError(43);
          }
          stream.tty = tty;
          stream.seekable = false;
        },
  close(stream) {
          // flush any pending line data
          stream.tty.ops.fsync(stream.tty);
        },
  fsync(stream) {
          stream.tty.ops.fsync(stream.tty);
        },
  read(stream, buffer, offset, length, pos /* ignored */) {
          if (!stream.tty || !stream.tty.ops.get_char) {
            throw new FS.ErrnoError(60);
          }
          var bytesRead = 0;
          for (var i = 0; i < length; i++) {
            var result;
            try {
              result = stream.tty.ops.get_char(stream.tty);
            } catch (e) {
              throw new FS.ErrnoError(29);
            }
            if (result === undefined && bytesRead === 0) {
              throw new FS.ErrnoError(6);
            }
            if (result === null || result === undefined) break;
            bytesRead++;
            buffer[offset+i] = result;
          }
          if (bytesRead) {
            stream.node.atime = Date.now();
          }
          return bytesRead;
        },
  write(stream, buffer, offset, length, pos) {
          if (!stream.tty || !stream.tty.ops.put_char) {
            throw new FS.ErrnoError(60);
          }
          try {
            for (var i = 0; i < length; i++) {
              stream.tty.ops.put_char(stream.tty, buffer[offset+i]);
            }
          } catch (e) {
            throw new FS.ErrnoError(29);
          }
          if (length) {
            stream.node.mtime = stream.node.ctime = Date.now();
          }
          return i;
        },
  },
  default_tty_ops:{
  get_char(tty) {
          return FS_stdin_getChar();
        },
  put_char(tty, val) {
          if (val === null || val === 10) {
            out(UTF8ArrayToString(tty.output));
            tty.output = [];
          } else {
            if (val != 0) tty.output.push(val); // val == 0 would cut text output off in the middle.
          }
        },
  fsync(tty) {
          if (tty.output && tty.output.length > 0) {
            out(UTF8ArrayToString(tty.output));
            tty.output = [];
          }
        },
  ioctl_tcgets(tty) {
          // typical setting
          return {
            c_iflag: 25856,
            c_oflag: 5,
            c_cflag: 191,
            c_lflag: 35387,
            c_cc: [
              0x03, 0x1c, 0x7f, 0x15, 0x04, 0x00, 0x01, 0x00, 0x11, 0x13, 0x1a, 0x00,
              0x12, 0x0f, 0x17, 0x16, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            ]
          };
        },
  ioctl_tcsets(tty, optional_actions, data) {
          // currently just ignore
          return 0;
        },
  ioctl_tiocgwinsz(tty) {
          return [24, 80];
        },
  },
  default_tty1_ops:{
  put_char(tty, val) {
          if (val === null || val === 10) {
            err(UTF8ArrayToString(tty.output));
            tty.output = [];
          } else {
            if (val != 0) tty.output.push(val);
          }
        },
  fsync(tty) {
          if (tty.output && tty.output.length > 0) {
            err(UTF8ArrayToString(tty.output));
            tty.output = [];
          }
        },
  },
  };
  
  
  var zeroMemory = (address, size) => {
      HEAPU8.fill(0, address, address + size);
    };
  
  var alignMemory = (size, alignment) => {
      assert(alignment, "alignment argument is required");
      return Math.ceil(size / alignment) * alignment;
    };
  var mmapAlloc = (size) => {
      size = alignMemory(size, 65536);
      var ptr = _emscripten_builtin_memalign(65536, size);
      if (ptr) zeroMemory(ptr, size);
      return ptr;
    };
  var MEMFS = {
  ops_table:null,
  mount(mount) {
        return MEMFS.createNode(null, '/', 16895, 0);
      },
  createNode(parent, name, mode, dev) {
        if (FS.isBlkdev(mode) || FS.isFIFO(mode)) {
          // no supported
          throw new FS.ErrnoError(63);
        }
        MEMFS.ops_table ||= {
          dir: {
            node: {
              getattr: MEMFS.node_ops.getattr,
              setattr: MEMFS.node_ops.setattr,
              lookup: MEMFS.node_ops.lookup,
              mknod: MEMFS.node_ops.mknod,
              rename: MEMFS.node_ops.rename,
              unlink: MEMFS.node_ops.unlink,
              rmdir: MEMFS.node_ops.rmdir,
              readdir: MEMFS.node_ops.readdir,
              symlink: MEMFS.node_ops.symlink
            },
            stream: {
              llseek: MEMFS.stream_ops.llseek
            }
          },
          file: {
            node: {
              getattr: MEMFS.node_ops.getattr,
              setattr: MEMFS.node_ops.setattr
            },
            stream: {
              llseek: MEMFS.stream_ops.llseek,
              read: MEMFS.stream_ops.read,
              write: MEMFS.stream_ops.write,
              allocate: MEMFS.stream_ops.allocate,
              mmap: MEMFS.stream_ops.mmap,
              msync: MEMFS.stream_ops.msync
            }
          },
          link: {
            node: {
              getattr: MEMFS.node_ops.getattr,
              setattr: MEMFS.node_ops.setattr,
              readlink: MEMFS.node_ops.readlink
            },
            stream: {}
          },
          chrdev: {
            node: {
              getattr: MEMFS.node_ops.getattr,
              setattr: MEMFS.node_ops.setattr
            },
            stream: FS.chrdev_stream_ops
          }
        };
        var node = FS.createNode(parent, name, mode, dev);
        if (FS.isDir(node.mode)) {
          node.node_ops = MEMFS.ops_table.dir.node;
          node.stream_ops = MEMFS.ops_table.dir.stream;
          node.contents = {};
        } else if (FS.isFile(node.mode)) {
          node.node_ops = MEMFS.ops_table.file.node;
          node.stream_ops = MEMFS.ops_table.file.stream;
          node.usedBytes = 0; // The actual number of bytes used in the typed array, as opposed to contents.length which gives the whole capacity.
          // When the byte data of the file is populated, this will point to either a typed array, or a normal JS array. Typed arrays are preferred
          // for performance, and used by default. However, typed arrays are not resizable like normal JS arrays are, so there is a small disk size
          // penalty involved for appending file writes that continuously grow a file similar to std::vector capacity vs used -scheme.
          node.contents = null; 
        } else if (FS.isLink(node.mode)) {
          node.node_ops = MEMFS.ops_table.link.node;
          node.stream_ops = MEMFS.ops_table.link.stream;
        } else if (FS.isChrdev(node.mode)) {
          node.node_ops = MEMFS.ops_table.chrdev.node;
          node.stream_ops = MEMFS.ops_table.chrdev.stream;
        }
        node.atime = node.mtime = node.ctime = Date.now();
        // add the new node to the parent
        if (parent) {
          parent.contents[name] = node;
          parent.atime = parent.mtime = parent.ctime = node.atime;
        }
        return node;
      },
  getFileDataAsTypedArray(node) {
        if (!node.contents) return new Uint8Array(0);
        if (node.contents.subarray) return node.contents.subarray(0, node.usedBytes); // Make sure to not return excess unused bytes.
        return new Uint8Array(node.contents);
      },
  expandFileStorage(node, newCapacity) {
        var prevCapacity = node.contents ? node.contents.length : 0;
        if (prevCapacity >= newCapacity) return; // No need to expand, the storage was already large enough.
        // Don't expand strictly to the given requested limit if it's only a very small increase, but instead geometrically grow capacity.
        // For small filesizes (<1MB), perform size*2 geometric increase, but for large sizes, do a much more conservative size*1.125 increase to
        // avoid overshooting the allocation cap by a very large margin.
        var CAPACITY_DOUBLING_MAX = 1024 * 1024;
        newCapacity = Math.max(newCapacity, (prevCapacity * (prevCapacity < CAPACITY_DOUBLING_MAX ? 2.0 : 1.125)) >>> 0);
        if (prevCapacity != 0) newCapacity = Math.max(newCapacity, 256); // At minimum allocate 256b for each file when expanding.
        var oldContents = node.contents;
        node.contents = new Uint8Array(newCapacity); // Allocate new storage.
        if (node.usedBytes > 0) node.contents.set(oldContents.subarray(0, node.usedBytes), 0); // Copy old data over to the new storage.
      },
  resizeFileStorage(node, newSize) {
        if (node.usedBytes == newSize) return;
        if (newSize == 0) {
          node.contents = null; // Fully decommit when requesting a resize to zero.
          node.usedBytes = 0;
        } else {
          var oldContents = node.contents;
          node.contents = new Uint8Array(newSize); // Allocate new storage.
          if (oldContents) {
            node.contents.set(oldContents.subarray(0, Math.min(newSize, node.usedBytes))); // Copy old data over to the new storage.
          }
          node.usedBytes = newSize;
        }
      },
  node_ops:{
  getattr(node) {
          var attr = {};
          // device numbers reuse inode numbers.
          attr.dev = FS.isChrdev(node.mode) ? node.id : 1;
          attr.ino = node.id;
          attr.mode = node.mode;
          attr.nlink = 1;
          attr.uid = 0;
          attr.gid = 0;
          attr.rdev = node.rdev;
          if (FS.isDir(node.mode)) {
            attr.size = 4096;
          } else if (FS.isFile(node.mode)) {
            attr.size = node.usedBytes;
          } else if (FS.isLink(node.mode)) {
            attr.size = node.link.length;
          } else {
            attr.size = 0;
          }
          attr.atime = new Date(node.atime);
          attr.mtime = new Date(node.mtime);
          attr.ctime = new Date(node.ctime);
          // NOTE: In our implementation, st_blocks = Math.ceil(st_size/st_blksize),
          //       but this is not required by the standard.
          attr.blksize = 4096;
          attr.blocks = Math.ceil(attr.size / attr.blksize);
          return attr;
        },
  setattr(node, attr) {
          for (const key of ["mode", "atime", "mtime", "ctime"]) {
            if (attr[key]) {
              node[key] = attr[key];
            }
          }
          if (attr.size !== undefined) {
            MEMFS.resizeFileStorage(node, attr.size);
          }
        },
  lookup(parent, name) {
          throw new FS.ErrnoError(44);
        },
  mknod(parent, name, mode, dev) {
          return MEMFS.createNode(parent, name, mode, dev);
        },
  rename(old_node, new_dir, new_name) {
          var new_node;
          try {
            new_node = FS.lookupNode(new_dir, new_name);
          } catch (e) {}
          if (new_node) {
            if (FS.isDir(old_node.mode)) {
              // if we're overwriting a directory at new_name, make sure it's empty.
              for (var i in new_node.contents) {
                throw new FS.ErrnoError(55);
              }
            }
            FS.hashRemoveNode(new_node);
          }
          // do the internal rewiring
          delete old_node.parent.contents[old_node.name];
          new_dir.contents[new_name] = old_node;
          old_node.name = new_name;
          new_dir.ctime = new_dir.mtime = old_node.parent.ctime = old_node.parent.mtime = Date.now();
        },
  unlink(parent, name) {
          delete parent.contents[name];
          parent.ctime = parent.mtime = Date.now();
        },
  rmdir(parent, name) {
          var node = FS.lookupNode(parent, name);
          for (var i in node.contents) {
            throw new FS.ErrnoError(55);
          }
          delete parent.contents[name];
          parent.ctime = parent.mtime = Date.now();
        },
  readdir(node) {
          return ['.', '..', ...Object.keys(node.contents)];
        },
  symlink(parent, newname, oldpath) {
          var node = MEMFS.createNode(parent, newname, 0o777 | 40960, 0);
          node.link = oldpath;
          return node;
        },
  readlink(node) {
          if (!FS.isLink(node.mode)) {
            throw new FS.ErrnoError(28);
          }
          return node.link;
        },
  },
  stream_ops:{
  read(stream, buffer, offset, length, position) {
          var contents = stream.node.contents;
          if (position >= stream.node.usedBytes) return 0;
          var size = Math.min(stream.node.usedBytes - position, length);
          assert(size >= 0);
          if (size > 8 && contents.subarray) { // non-trivial, and typed array
            buffer.set(contents.subarray(position, position + size), offset);
          } else {
            for (var i = 0; i < size; i++) buffer[offset + i] = contents[position + i];
          }
          return size;
        },
  write(stream, buffer, offset, length, position, canOwn) {
          // The data buffer should be a typed array view
          assert(!(buffer instanceof ArrayBuffer));
  
          if (!length) return 0;
          var node = stream.node;
          node.mtime = node.ctime = Date.now();
  
          if (buffer.subarray && (!node.contents || node.contents.subarray)) { // This write is from a typed array to a typed array?
            if (canOwn) {
              assert(position === 0, 'canOwn must imply no weird position inside the file');
              node.contents = buffer.subarray(offset, offset + length);
              node.usedBytes = length;
              return length;
            } else if (node.usedBytes === 0 && position === 0) { // If this is a simple first write to an empty file, do a fast set since we don't need to care about old data.
              node.contents = buffer.slice(offset, offset + length);
              node.usedBytes = length;
              return length;
            } else if (position + length <= node.usedBytes) { // Writing to an already allocated and used subrange of the file?
              node.contents.set(buffer.subarray(offset, offset + length), position);
              return length;
            }
          }
  
          // Appending to an existing file and we need to reallocate, or source data did not come as a typed array.
          MEMFS.expandFileStorage(node, position+length);
          if (node.contents.subarray && buffer.subarray) {
            // Use typed array write which is available.
            node.contents.set(buffer.subarray(offset, offset + length), position);
          } else {
            for (var i = 0; i < length; i++) {
             node.contents[position + i] = buffer[offset + i]; // Or fall back to manual write if not.
            }
          }
          node.usedBytes = Math.max(node.usedBytes, position + length);
          return length;
        },
  llseek(stream, offset, whence) {
          var position = offset;
          if (whence === 1) {
            position += stream.position;
          } else if (whence === 2) {
            if (FS.isFile(stream.node.mode)) {
              position += stream.node.usedBytes;
            }
          }
          if (position < 0) {
            throw new FS.ErrnoError(28);
          }
          return position;
        },
  allocate(stream, offset, length) {
          MEMFS.expandFileStorage(stream.node, offset + length);
          stream.node.usedBytes = Math.max(stream.node.usedBytes, offset + length);
        },
  mmap(stream, length, position, prot, flags) {
          if (!FS.isFile(stream.node.mode)) {
            throw new FS.ErrnoError(43);
          }
          var ptr;
          var allocated;
          var contents = stream.node.contents;
          // Only make a new copy when MAP_PRIVATE is specified.
          if (!(flags & 2) && contents && contents.buffer === HEAP8.buffer) {
            // We can't emulate MAP_SHARED when the file is not backed by the
            // buffer we're mapping to (e.g. the HEAP buffer).
            allocated = false;
            ptr = contents.byteOffset;
          } else {
            allocated = true;
            ptr = mmapAlloc(length);
            if (!ptr) {
              throw new FS.ErrnoError(48);
            }
            if (contents) {
              // Try to avoid unnecessary slices.
              if (position > 0 || position + length < contents.length) {
                if (contents.subarray) {
                  contents = contents.subarray(position, position + length);
                } else {
                  contents = Array.prototype.slice.call(contents, position, position + length);
                }
              }
              HEAP8.set(contents, ptr);
            }
          }
          return { ptr, allocated };
        },
  msync(stream, buffer, offset, length, mmapFlags) {
          MEMFS.stream_ops.write(stream, buffer, 0, length, offset, false);
          // should we check if bytesWritten and length are the same?
          return 0;
        },
  },
  };
  
  var asyncLoad = async (url) => {
      var arrayBuffer = await readAsync(url);
      assert(arrayBuffer, `Loading data file "${url}" failed (no arrayBuffer).`);
      return new Uint8Array(arrayBuffer);
    };
  asyncLoad.isAsync = true;
  
  
  var FS_createDataFile = (parent, name, fileData, canRead, canWrite, canOwn) => {
      FS.createDataFile(parent, name, fileData, canRead, canWrite, canOwn);
    };
  
  var preloadPlugins = Module['preloadPlugins'] || [];
  var FS_handledByPreloadPlugin = (byteArray, fullname, finish, onerror) => {
      // Ensure plugins are ready.
      if (typeof Browser != 'undefined') Browser.init();
  
      var handled = false;
      preloadPlugins.forEach((plugin) => {
        if (handled) return;
        if (plugin['canHandle'](fullname)) {
          plugin['handle'](byteArray, fullname, finish, onerror);
          handled = true;
        }
      });
      return handled;
    };
  var FS_createPreloadedFile = (parent, name, url, canRead, canWrite, onload, onerror, dontCreateFile, canOwn, preFinish) => {
      // TODO we should allow people to just pass in a complete filename instead
      // of parent and name being that we just join them anyways
      var fullname = name ? PATH_FS.resolve(PATH.join2(parent, name)) : parent;
      var dep = getUniqueRunDependency(`cp ${fullname}`); // might have several active requests for the same fullname
      function processData(byteArray) {
        function finish(byteArray) {
          preFinish?.();
          if (!dontCreateFile) {
            FS_createDataFile(parent, name, byteArray, canRead, canWrite, canOwn);
          }
          onload?.();
          removeRunDependency(dep);
        }
        if (FS_handledByPreloadPlugin(byteArray, fullname, finish, () => {
          onerror?.();
          removeRunDependency(dep);
        })) {
          return;
        }
        finish(byteArray);
      }
      addRunDependency(dep);
      if (typeof url == 'string') {
        asyncLoad(url).then(processData, onerror);
      } else {
        processData(url);
      }
    };
  
  var FS_modeStringToFlags = (str) => {
      var flagModes = {
        'r': 0,
        'r+': 2,
        'w': 512 | 64 | 1,
        'w+': 512 | 64 | 2,
        'a': 1024 | 64 | 1,
        'a+': 1024 | 64 | 2,
      };
      var flags = flagModes[str];
      if (typeof flags == 'undefined') {
        throw new Error(`Unknown file open mode: ${str}`);
      }
      return flags;
    };
  
  var FS_getMode = (canRead, canWrite) => {
      var mode = 0;
      if (canRead) mode |= 292 | 73;
      if (canWrite) mode |= 146;
      return mode;
    };
  
  
  
  
  
  
  var strError = (errno) => UTF8ToString(_strerror(errno));
  
  var ERRNO_CODES = {
      'EPERM': 63,
      'ENOENT': 44,
      'ESRCH': 71,
      'EINTR': 27,
      'EIO': 29,
      'ENXIO': 60,
      'E2BIG': 1,
      'ENOEXEC': 45,
      'EBADF': 8,
      'ECHILD': 12,
      'EAGAIN': 6,
      'EWOULDBLOCK': 6,
      'ENOMEM': 48,
      'EACCES': 2,
      'EFAULT': 21,
      'ENOTBLK': 105,
      'EBUSY': 10,
      'EEXIST': 20,
      'EXDEV': 75,
      'ENODEV': 43,
      'ENOTDIR': 54,
      'EISDIR': 31,
      'EINVAL': 28,
      'ENFILE': 41,
      'EMFILE': 33,
      'ENOTTY': 59,
      'ETXTBSY': 74,
      'EFBIG': 22,
      'ENOSPC': 51,
      'ESPIPE': 70,
      'EROFS': 69,
      'EMLINK': 34,
      'EPIPE': 64,
      'EDOM': 18,
      'ERANGE': 68,
      'ENOMSG': 49,
      'EIDRM': 24,
      'ECHRNG': 106,
      'EL2NSYNC': 156,
      'EL3HLT': 107,
      'EL3RST': 108,
      'ELNRNG': 109,
      'EUNATCH': 110,
      'ENOCSI': 111,
      'EL2HLT': 112,
      'EDEADLK': 16,
      'ENOLCK': 46,
      'EBADE': 113,
      'EBADR': 114,
      'EXFULL': 115,
      'ENOANO': 104,
      'EBADRQC': 103,
      'EBADSLT': 102,
      'EDEADLOCK': 16,
      'EBFONT': 101,
      'ENOSTR': 100,
      'ENODATA': 116,
      'ETIME': 117,
      'ENOSR': 118,
      'ENONET': 119,
      'ENOPKG': 120,
      'EREMOTE': 121,
      'ENOLINK': 47,
      'EADV': 122,
      'ESRMNT': 123,
      'ECOMM': 124,
      'EPROTO': 65,
      'EMULTIHOP': 36,
      'EDOTDOT': 125,
      'EBADMSG': 9,
      'ENOTUNIQ': 126,
      'EBADFD': 127,
      'EREMCHG': 128,
      'ELIBACC': 129,
      'ELIBBAD': 130,
      'ELIBSCN': 131,
      'ELIBMAX': 132,
      'ELIBEXEC': 133,
      'ENOSYS': 52,
      'ENOTEMPTY': 55,
      'ENAMETOOLONG': 37,
      'ELOOP': 32,
      'EOPNOTSUPP': 138,
      'EPFNOSUPPORT': 139,
      'ECONNRESET': 15,
      'ENOBUFS': 42,
      'EAFNOSUPPORT': 5,
      'EPROTOTYPE': 67,
      'ENOTSOCK': 57,
      'ENOPROTOOPT': 50,
      'ESHUTDOWN': 140,
      'ECONNREFUSED': 14,
      'EADDRINUSE': 3,
      'ECONNABORTED': 13,
      'ENETUNREACH': 40,
      'ENETDOWN': 38,
      'ETIMEDOUT': 73,
      'EHOSTDOWN': 142,
      'EHOSTUNREACH': 23,
      'EINPROGRESS': 26,
      'EALREADY': 7,
      'EDESTADDRREQ': 17,
      'EMSGSIZE': 35,
      'EPROTONOSUPPORT': 66,
      'ESOCKTNOSUPPORT': 137,
      'EADDRNOTAVAIL': 4,
      'ENETRESET': 39,
      'EISCONN': 30,
      'ENOTCONN': 53,
      'ETOOMANYREFS': 141,
      'EUSERS': 136,
      'EDQUOT': 19,
      'ESTALE': 72,
      'ENOTSUP': 138,
      'ENOMEDIUM': 148,
      'EILSEQ': 25,
      'EOVERFLOW': 61,
      'ECANCELED': 11,
      'ENOTRECOVERABLE': 56,
      'EOWNERDEAD': 62,
      'ESTRPIPE': 135,
    };
  var FS = {
  root:null,
  mounts:[],
  devices:{
  },
  streams:[],
  nextInode:1,
  nameTable:null,
  currentPath:"/",
  initialized:false,
  ignorePermissions:true,
  ErrnoError:class extends Error {
        name = 'ErrnoError';
        // We set the `name` property to be able to identify `FS.ErrnoError`
        // - the `name` is a standard ECMA-262 property of error objects. Kind of good to have it anyway.
        // - when using PROXYFS, an error can come from an underlying FS
        // as different FS objects have their own FS.ErrnoError each,
        // the test `err instanceof FS.ErrnoError` won't detect an error coming from another filesystem, causing bugs.
        // we'll use the reliable test `err.name == "ErrnoError"` instead
        constructor(errno) {
          super(runtimeInitialized ? strError(errno) : '');
          this.errno = errno;
          for (var key in ERRNO_CODES) {
            if (ERRNO_CODES[key] === errno) {
              this.code = key;
              break;
            }
          }
        }
      },
  filesystems:null,
  syncFSRequests:0,
  readFiles:{
  },
  FSStream:class {
        shared = {};
        get object() {
          return this.node;
        }
        set object(val) {
          this.node = val;
        }
        get isRead() {
          return (this.flags & 2097155) !== 1;
        }
        get isWrite() {
          return (this.flags & 2097155) !== 0;
        }
        get isAppend() {
          return (this.flags & 1024);
        }
        get flags() {
          return this.shared.flags;
        }
        set flags(val) {
          this.shared.flags = val;
        }
        get position() {
          return this.shared.position;
        }
        set position(val) {
          this.shared.position = val;
        }
      },
  FSNode:class {
        node_ops = {};
        stream_ops = {};
        readMode = 292 | 73;
        writeMode = 146;
        mounted = null;
        constructor(parent, name, mode, rdev) {
          if (!parent) {
            parent = this;  // root node sets parent to itself
          }
          this.parent = parent;
          this.mount = parent.mount;
          this.id = FS.nextInode++;
          this.name = name;
          this.mode = mode;
          this.rdev = rdev;
          this.atime = this.mtime = this.ctime = Date.now();
        }
        get read() {
          return (this.mode & this.readMode) === this.readMode;
        }
        set read(val) {
          val ? this.mode |= this.readMode : this.mode &= ~this.readMode;
        }
        get write() {
          return (this.mode & this.writeMode) === this.writeMode;
        }
        set write(val) {
          val ? this.mode |= this.writeMode : this.mode &= ~this.writeMode;
        }
        get isFolder() {
          return FS.isDir(this.mode);
        }
        get isDevice() {
          return FS.isChrdev(this.mode);
        }
      },
  lookupPath(path, opts = {}) {
        if (!path) return { path: '', node: null };
        opts.follow_mount ??= true
  
        if (!PATH.isAbs(path)) {
          path = FS.cwd() + '/' + path;
        }
  
        // limit max consecutive symlinks to 40 (SYMLOOP_MAX).
        linkloop: for (var nlinks = 0; nlinks < 40; nlinks++) {
          // split the absolute path
          var parts = path.split('/').filter((p) => !!p && (p !== '.'));
  
          // start at the root
          var current = FS.root;
          var current_path = '/';
  
          for (var i = 0; i < parts.length; i++) {
            var islast = (i === parts.length-1);
            if (islast && opts.parent) {
              // stop resolving
              break;
            }
  
            if (parts[i] === '..') {
              current_path = PATH.dirname(current_path);
              current = current.parent;
              continue;
            }
  
            current_path = PATH.join2(current_path, parts[i]);
            try {
              current = FS.lookupNode(current, parts[i]);
            } catch (e) {
              // if noent_okay is true, suppress a ENOENT in the last component
              // and return an object with an undefined node. This is needed for
              // resolving symlinks in the path when creating a file.
              if ((e?.errno === 44) && islast && opts.noent_okay) {
                return { path: current_path };
              }
              throw e;
            }
  
            // jump to the mount's root node if this is a mountpoint
            if (FS.isMountpoint(current) && (!islast || opts.follow_mount)) {
              current = current.mounted.root;
            }
  
            // by default, lookupPath will not follow a symlink if it is the final path component.
            // setting opts.follow = true will override this behavior.
            if (FS.isLink(current.mode) && (!islast || opts.follow)) {
              if (!current.node_ops.readlink) {
                throw new FS.ErrnoError(52);
              }
              var link = current.node_ops.readlink(current);
              if (!PATH.isAbs(link)) {
                link = PATH.dirname(current_path) + '/' + link;
              }
              path = link + '/' + parts.slice(i + 1).join('/');
              continue linkloop;
            }
          }
          return { path: current_path, node: current };
        }
        throw new FS.ErrnoError(32);
      },
  getPath(node) {
        var path;
        while (true) {
          if (FS.isRoot(node)) {
            var mount = node.mount.mountpoint;
            if (!path) return mount;
            return mount[mount.length-1] !== '/' ? `${mount}/${path}` : mount + path;
          }
          path = path ? `${node.name}/${path}` : node.name;
          node = node.parent;
        }
      },
  hashName(parentid, name) {
        var hash = 0;
  
        for (var i = 0; i < name.length; i++) {
          hash = ((hash << 5) - hash + name.charCodeAt(i)) | 0;
        }
        return ((parentid + hash) >>> 0) % FS.nameTable.length;
      },
  hashAddNode(node) {
        var hash = FS.hashName(node.parent.id, node.name);
        node.name_next = FS.nameTable[hash];
        FS.nameTable[hash] = node;
      },
  hashRemoveNode(node) {
        var hash = FS.hashName(node.parent.id, node.name);
        if (FS.nameTable[hash] === node) {
          FS.nameTable[hash] = node.name_next;
        } else {
          var current = FS.nameTable[hash];
          while (current) {
            if (current.name_next === node) {
              current.name_next = node.name_next;
              break;
            }
            current = current.name_next;
          }
        }
      },
  lookupNode(parent, name) {
        var errCode = FS.mayLookup(parent);
        if (errCode) {
          throw new FS.ErrnoError(errCode);
        }
        var hash = FS.hashName(parent.id, name);
        for (var node = FS.nameTable[hash]; node; node = node.name_next) {
          var nodeName = node.name;
          if (node.parent.id === parent.id && nodeName === name) {
            return node;
          }
        }
        // if we failed to find it in the cache, call into the VFS
        return FS.lookup(parent, name);
      },
  createNode(parent, name, mode, rdev) {
        assert(typeof parent == 'object')
        var node = new FS.FSNode(parent, name, mode, rdev);
  
        FS.hashAddNode(node);
  
        return node;
      },
  destroyNode(node) {
        FS.hashRemoveNode(node);
      },
  isRoot(node) {
        return node === node.parent;
      },
  isMountpoint(node) {
        return !!node.mounted;
      },
  isFile(mode) {
        return (mode & 61440) === 32768;
      },
  isDir(mode) {
        return (mode & 61440) === 16384;
      },
  isLink(mode) {
        return (mode & 61440) === 40960;
      },
  isChrdev(mode) {
        return (mode & 61440) === 8192;
      },
  isBlkdev(mode) {
        return (mode & 61440) === 24576;
      },
  isFIFO(mode) {
        return (mode & 61440) === 4096;
      },
  isSocket(mode) {
        return (mode & 49152) === 49152;
      },
  flagsToPermissionString(flag) {
        var perms = ['r', 'w', 'rw'][flag & 3];
        if ((flag & 512)) {
          perms += 'w';
        }
        return perms;
      },
  nodePermissions(node, perms) {
        if (FS.ignorePermissions) {
          return 0;
        }
        // return 0 if any user, group or owner bits are set.
        if (perms.includes('r') && !(node.mode & 292)) {
          return 2;
        } else if (perms.includes('w') && !(node.mode & 146)) {
          return 2;
        } else if (perms.includes('x') && !(node.mode & 73)) {
          return 2;
        }
        return 0;
      },
  mayLookup(dir) {
        if (!FS.isDir(dir.mode)) return 54;
        var errCode = FS.nodePermissions(dir, 'x');
        if (errCode) return errCode;
        if (!dir.node_ops.lookup) return 2;
        return 0;
      },
  mayCreate(dir, name) {
        if (!FS.isDir(dir.mode)) {
          return 54;
        }
        try {
          var node = FS.lookupNode(dir, name);
          return 20;
        } catch (e) {
        }
        return FS.nodePermissions(dir, 'wx');
      },
  mayDelete(dir, name, isdir) {
        var node;
        try {
          node = FS.lookupNode(dir, name);
        } catch (e) {
          return e.errno;
        }
        var errCode = FS.nodePermissions(dir, 'wx');
        if (errCode) {
          return errCode;
        }
        if (isdir) {
          if (!FS.isDir(node.mode)) {
            return 54;
          }
          if (FS.isRoot(node) || FS.getPath(node) === FS.cwd()) {
            return 10;
          }
        } else {
          if (FS.isDir(node.mode)) {
            return 31;
          }
        }
        return 0;
      },
  mayOpen(node, flags) {
        if (!node) {
          return 44;
        }
        if (FS.isLink(node.mode)) {
          return 32;
        } else if (FS.isDir(node.mode)) {
          if (FS.flagsToPermissionString(flags) !== 'r' || // opening for write
              (flags & 512)) { // TODO: check for O_SEARCH? (== search for dir only)
            return 31;
          }
        }
        return FS.nodePermissions(node, FS.flagsToPermissionString(flags));
      },
  MAX_OPEN_FDS:4096,
  nextfd() {
        for (var fd = 0; fd <= FS.MAX_OPEN_FDS; fd++) {
          if (!FS.streams[fd]) {
            return fd;
          }
        }
        throw new FS.ErrnoError(33);
      },
  getStreamChecked(fd) {
        var stream = FS.getStream(fd);
        if (!stream) {
          throw new FS.ErrnoError(8);
        }
        return stream;
      },
  getStream:(fd) => FS.streams[fd],
  createStream(stream, fd = -1) {
        assert(fd >= -1);
  
        // clone it, so we can return an instance of FSStream
        stream = Object.assign(new FS.FSStream(), stream);
        if (fd == -1) {
          fd = FS.nextfd();
        }
        stream.fd = fd;
        FS.streams[fd] = stream;
        return stream;
      },
  closeStream(fd) {
        FS.streams[fd] = null;
      },
  dupStream(origStream, fd = -1) {
        var stream = FS.createStream(origStream, fd);
        stream.stream_ops?.dup?.(stream);
        return stream;
      },
  chrdev_stream_ops:{
  open(stream) {
          var device = FS.getDevice(stream.node.rdev);
          // override node's stream ops with the device's
          stream.stream_ops = device.stream_ops;
          // forward the open call
          stream.stream_ops.open?.(stream);
        },
  llseek() {
          throw new FS.ErrnoError(70);
        },
  },
  major:(dev) => ((dev) >> 8),
  minor:(dev) => ((dev) & 0xff),
  makedev:(ma, mi) => ((ma) << 8 | (mi)),
  registerDevice(dev, ops) {
        FS.devices[dev] = { stream_ops: ops };
      },
  getDevice:(dev) => FS.devices[dev],
  getMounts(mount) {
        var mounts = [];
        var check = [mount];
  
        while (check.length) {
          var m = check.pop();
  
          mounts.push(m);
  
          check.push(...m.mounts);
        }
  
        return mounts;
      },
  syncfs(populate, callback) {
        if (typeof populate == 'function') {
          callback = populate;
          populate = false;
        }
  
        FS.syncFSRequests++;
  
        if (FS.syncFSRequests > 1) {
          err(`warning: ${FS.syncFSRequests} FS.syncfs operations in flight at once, probably just doing extra work`);
        }
  
        var mounts = FS.getMounts(FS.root.mount);
        var completed = 0;
  
        function doCallback(errCode) {
          assert(FS.syncFSRequests > 0);
          FS.syncFSRequests--;
          return callback(errCode);
        }
  
        function done(errCode) {
          if (errCode) {
            if (!done.errored) {
              done.errored = true;
              return doCallback(errCode);
            }
            return;
          }
          if (++completed >= mounts.length) {
            doCallback(null);
          }
        };
  
        // sync all mounts
        mounts.forEach((mount) => {
          if (!mount.type.syncfs) {
            return done(null);
          }
          mount.type.syncfs(mount, populate, done);
        });
      },
  mount(type, opts, mountpoint) {
        if (typeof type == 'string') {
          // The filesystem was not included, and instead we have an error
          // message stored in the variable.
          throw type;
        }
        var root = mountpoint === '/';
        var pseudo = !mountpoint;
        var node;
  
        if (root && FS.root) {
          throw new FS.ErrnoError(10);
        } else if (!root && !pseudo) {
          var lookup = FS.lookupPath(mountpoint, { follow_mount: false });
  
          mountpoint = lookup.path;  // use the absolute path
          node = lookup.node;
  
          if (FS.isMountpoint(node)) {
            throw new FS.ErrnoError(10);
          }
  
          if (!FS.isDir(node.mode)) {
            throw new FS.ErrnoError(54);
          }
        }
  
        var mount = {
          type,
          opts,
          mountpoint,
          mounts: []
        };
  
        // create a root node for the fs
        var mountRoot = type.mount(mount);
        mountRoot.mount = mount;
        mount.root = mountRoot;
  
        if (root) {
          FS.root = mountRoot;
        } else if (node) {
          // set as a mountpoint
          node.mounted = mount;
  
          // add the new mount to the current mount's children
          if (node.mount) {
            node.mount.mounts.push(mount);
          }
        }
  
        return mountRoot;
      },
  unmount(mountpoint) {
        var lookup = FS.lookupPath(mountpoint, { follow_mount: false });
  
        if (!FS.isMountpoint(lookup.node)) {
          throw new FS.ErrnoError(28);
        }
  
        // destroy the nodes for this mount, and all its child mounts
        var node = lookup.node;
        var mount = node.mounted;
        var mounts = FS.getMounts(mount);
  
        Object.keys(FS.nameTable).forEach((hash) => {
          var current = FS.nameTable[hash];
  
          while (current) {
            var next = current.name_next;
  
            if (mounts.includes(current.mount)) {
              FS.destroyNode(current);
            }
  
            current = next;
          }
        });
  
        // no longer a mountpoint
        node.mounted = null;
  
        // remove this mount from the child mounts
        var idx = node.mount.mounts.indexOf(mount);
        assert(idx !== -1);
        node.mount.mounts.splice(idx, 1);
      },
  lookup(parent, name) {
        return parent.node_ops.lookup(parent, name);
      },
  mknod(path, mode, dev) {
        var lookup = FS.lookupPath(path, { parent: true });
        var parent = lookup.node;
        var name = PATH.basename(path);
        if (!name || name === '.' || name === '..') {
          throw new FS.ErrnoError(28);
        }
        var errCode = FS.mayCreate(parent, name);
        if (errCode) {
          throw new FS.ErrnoError(errCode);
        }
        if (!parent.node_ops.mknod) {
          throw new FS.ErrnoError(63);
        }
        return parent.node_ops.mknod(parent, name, mode, dev);
      },
  statfs(path) {
  
        // NOTE: None of the defaults here are true. We're just returning safe and
        //       sane values.
        var rtn = {
          bsize: 4096,
          frsize: 4096,
          blocks: 1e6,
          bfree: 5e5,
          bavail: 5e5,
          files: FS.nextInode,
          ffree: FS.nextInode - 1,
          fsid: 42,
          flags: 2,
          namelen: 255,
        };
  
        var parent = FS.lookupPath(path, {follow: true}).node;
        if (parent?.node_ops.statfs) {
          Object.assign(rtn, parent.node_ops.statfs(parent.mount.opts.root));
        }
        return rtn;
      },
  create(path, mode = 0o666) {
        mode &= 4095;
        mode |= 32768;
        return FS.mknod(path, mode, 0);
      },
  mkdir(path, mode = 0o777) {
        mode &= 511 | 512;
        mode |= 16384;
        return FS.mknod(path, mode, 0);
      },
  mkdirTree(path, mode) {
        var dirs = path.split('/');
        var d = '';
        for (var i = 0; i < dirs.length; ++i) {
          if (!dirs[i]) continue;
          d += '/' + dirs[i];
          try {
            FS.mkdir(d, mode);
          } catch(e) {
            if (e.errno != 20) throw e;
          }
        }
      },
  mkdev(path, mode, dev) {
        if (typeof dev == 'undefined') {
          dev = mode;
          mode = 0o666;
        }
        mode |= 8192;
        return FS.mknod(path, mode, dev);
      },
  symlink(oldpath, newpath) {
        if (!PATH_FS.resolve(oldpath)) {
          throw new FS.ErrnoError(44);
        }
        var lookup = FS.lookupPath(newpath, { parent: true });
        var parent = lookup.node;
        if (!parent) {
          throw new FS.ErrnoError(44);
        }
        var newname = PATH.basename(newpath);
        var errCode = FS.mayCreate(parent, newname);
        if (errCode) {
          throw new FS.ErrnoError(errCode);
        }
        if (!parent.node_ops.symlink) {
          throw new FS.ErrnoError(63);
        }
        return parent.node_ops.symlink(parent, newname, oldpath);
      },
  rename(old_path, new_path) {
        var old_dirname = PATH.dirname(old_path);
        var new_dirname = PATH.dirname(new_path);
        var old_name = PATH.basename(old_path);
        var new_name = PATH.basename(new_path);
        // parents must exist
        var lookup, old_dir, new_dir;
  
        // let the errors from non existent directories percolate up
        lookup = FS.lookupPath(old_path, { parent: true });
        old_dir = lookup.node;
        lookup = FS.lookupPath(new_path, { parent: true });
        new_dir = lookup.node;
  
        if (!old_dir || !new_dir) throw new FS.ErrnoError(44);
        // need to be part of the same mount
        if (old_dir.mount !== new_dir.mount) {
          throw new FS.ErrnoError(75);
        }
        // source must exist
        var old_node = FS.lookupNode(old_dir, old_name);
        // old path should not be an ancestor of the new path
        var relative = PATH_FS.relative(old_path, new_dirname);
        if (relative.charAt(0) !== '.') {
          throw new FS.ErrnoError(28);
        }
        // new path should not be an ancestor of the old path
        relative = PATH_FS.relative(new_path, old_dirname);
        if (relative.charAt(0) !== '.') {
          throw new FS.ErrnoError(55);
        }
        // see if the new path already exists
        var new_node;
        try {
          new_node = FS.lookupNode(new_dir, new_name);
        } catch (e) {
          // not fatal
        }
        // early out if nothing needs to change
        if (old_node === new_node) {
          return;
        }
        // we'll need to delete the old entry
        var isdir = FS.isDir(old_node.mode);
        var errCode = FS.mayDelete(old_dir, old_name, isdir);
        if (errCode) {
          throw new FS.ErrnoError(errCode);
        }
        // need delete permissions if we'll be overwriting.
        // need create permissions if new doesn't already exist.
        errCode = new_node ?
          FS.mayDelete(new_dir, new_name, isdir) :
          FS.mayCreate(new_dir, new_name);
        if (errCode) {
          throw new FS.ErrnoError(errCode);
        }
        if (!old_dir.node_ops.rename) {
          throw new FS.ErrnoError(63);
        }
        if (FS.isMountpoint(old_node) || (new_node && FS.isMountpoint(new_node))) {
          throw new FS.ErrnoError(10);
        }
        // if we are going to change the parent, check write permissions
        if (new_dir !== old_dir) {
          errCode = FS.nodePermissions(old_dir, 'w');
          if (errCode) {
            throw new FS.ErrnoError(errCode);
          }
        }
        // remove the node from the lookup hash
        FS.hashRemoveNode(old_node);
        // do the underlying fs rename
        try {
          old_dir.node_ops.rename(old_node, new_dir, new_name);
          // update old node (we do this here to avoid each backend
          // needing to)
          old_node.parent = new_dir;
        } catch (e) {
          throw e;
        } finally {
          // add the node back to the hash (in case node_ops.rename
          // changed its name)
          FS.hashAddNode(old_node);
        }
      },
  rmdir(path) {
        var lookup = FS.lookupPath(path, { parent: true });
        var parent = lookup.node;
        var name = PATH.basename(path);
        var node = FS.lookupNode(parent, name);
        var errCode = FS.mayDelete(parent, name, true);
        if (errCode) {
          throw new FS.ErrnoError(errCode);
        }
        if (!parent.node_ops.rmdir) {
          throw new FS.ErrnoError(63);
        }
        if (FS.isMountpoint(node)) {
          throw new FS.ErrnoError(10);
        }
        parent.node_ops.rmdir(parent, name);
        FS.destroyNode(node);
      },
  readdir(path) {
        var lookup = FS.lookupPath(path, { follow: true });
        var node = lookup.node;
        if (!node.node_ops.readdir) {
          throw new FS.ErrnoError(54);
        }
        return node.node_ops.readdir(node);
      },
  unlink(path) {
        var lookup = FS.lookupPath(path, { parent: true });
        var parent = lookup.node;
        if (!parent) {
          throw new FS.ErrnoError(44);
        }
        var name = PATH.basename(path);
        var node = FS.lookupNode(parent, name);
        var errCode = FS.mayDelete(parent, name, false);
        if (errCode) {
          // According to POSIX, we should map EISDIR to EPERM, but
          // we instead do what Linux does (and we must, as we use
          // the musl linux libc).
          throw new FS.ErrnoError(errCode);
        }
        if (!parent.node_ops.unlink) {
          throw new FS.ErrnoError(63);
        }
        if (FS.isMountpoint(node)) {
          throw new FS.ErrnoError(10);
        }
        parent.node_ops.unlink(parent, name);
        FS.destroyNode(node);
      },
  readlink(path) {
        var lookup = FS.lookupPath(path);
        var link = lookup.node;
        if (!link) {
          throw new FS.ErrnoError(44);
        }
        if (!link.node_ops.readlink) {
          throw new FS.ErrnoError(28);
        }
        return link.node_ops.readlink(link);
      },
  stat(path, dontFollow) {
        var lookup = FS.lookupPath(path, { follow: !dontFollow });
        var node = lookup.node;
        if (!node) {
          throw new FS.ErrnoError(44);
        }
        if (!node.node_ops.getattr) {
          throw new FS.ErrnoError(63);
        }
        return node.node_ops.getattr(node);
      },
  lstat(path) {
        return FS.stat(path, true);
      },
  chmod(path, mode, dontFollow) {
        var node;
        if (typeof path == 'string') {
          var lookup = FS.lookupPath(path, { follow: !dontFollow });
          node = lookup.node;
        } else {
          node = path;
        }
        if (!node.node_ops.setattr) {
          throw new FS.ErrnoError(63);
        }
        node.node_ops.setattr(node, {
          mode: (mode & 4095) | (node.mode & ~4095),
          ctime: Date.now()
        });
      },
  lchmod(path, mode) {
        FS.chmod(path, mode, true);
      },
  fchmod(fd, mode) {
        var stream = FS.getStreamChecked(fd);
        FS.chmod(stream.node, mode);
      },
  chown(path, uid, gid, dontFollow) {
        var node;
        if (typeof path == 'string') {
          var lookup = FS.lookupPath(path, { follow: !dontFollow });
          node = lookup.node;
        } else {
          node = path;
        }
        if (!node.node_ops.setattr) {
          throw new FS.ErrnoError(63);
        }
        node.node_ops.setattr(node, {
          timestamp: Date.now()
          // we ignore the uid / gid for now
        });
      },
  lchown(path, uid, gid) {
        FS.chown(path, uid, gid, true);
      },
  fchown(fd, uid, gid) {
        var stream = FS.getStreamChecked(fd);
        FS.chown(stream.node, uid, gid);
      },
  truncate(path, len) {
        if (len < 0) {
          throw new FS.ErrnoError(28);
        }
        var node;
        if (typeof path == 'string') {
          var lookup = FS.lookupPath(path, { follow: true });
          node = lookup.node;
        } else {
          node = path;
        }
        if (!node.node_ops.setattr) {
          throw new FS.ErrnoError(63);
        }
        if (FS.isDir(node.mode)) {
          throw new FS.ErrnoError(31);
        }
        if (!FS.isFile(node.mode)) {
          throw new FS.ErrnoError(28);
        }
        var errCode = FS.nodePermissions(node, 'w');
        if (errCode) {
          throw new FS.ErrnoError(errCode);
        }
        node.node_ops.setattr(node, {
          size: len,
          timestamp: Date.now()
        });
      },
  ftruncate(fd, len) {
        var stream = FS.getStreamChecked(fd);
        if ((stream.flags & 2097155) === 0) {
          throw new FS.ErrnoError(28);
        }
        FS.truncate(stream.node, len);
      },
  utime(path, atime, mtime) {
        var lookup = FS.lookupPath(path, { follow: true });
        var node = lookup.node;
        node.node_ops.setattr(node, {
          atime: atime,
          mtime: mtime
        });
      },
  open(path, flags, mode = 0o666) {
        if (path === "") {
          throw new FS.ErrnoError(44);
        }
        flags = typeof flags == 'string' ? FS_modeStringToFlags(flags) : flags;
        if ((flags & 64)) {
          mode = (mode & 4095) | 32768;
        } else {
          mode = 0;
        }
        var node;
        if (typeof path == 'object') {
          node = path;
        } else {
          // noent_okay makes it so that if the final component of the path
          // doesn't exist, lookupPath returns `node: undefined`. `path` will be
          // updated to point to the target of all symlinks.
          var lookup = FS.lookupPath(path, {
            follow: !(flags & 131072),
            noent_okay: true
          });
          node = lookup.node;
          path = lookup.path;
        }
        // perhaps we need to create the node
        var created = false;
        if ((flags & 64)) {
          if (node) {
            // if O_CREAT and O_EXCL are set, error out if the node already exists
            if ((flags & 128)) {
              throw new FS.ErrnoError(20);
            }
          } else {
            // node doesn't exist, try to create it
            node = FS.mknod(path, mode, 0);
            created = true;
          }
        }
        if (!node) {
          throw new FS.ErrnoError(44);
        }
        // can't truncate a device
        if (FS.isChrdev(node.mode)) {
          flags &= ~512;
        }
        // if asked only for a directory, then this must be one
        if ((flags & 65536) && !FS.isDir(node.mode)) {
          throw new FS.ErrnoError(54);
        }
        // check permissions, if this is not a file we just created now (it is ok to
        // create and write to a file with read-only permissions; it is read-only
        // for later use)
        if (!created) {
          var errCode = FS.mayOpen(node, flags);
          if (errCode) {
            throw new FS.ErrnoError(errCode);
          }
        }
        // do truncation if necessary
        if ((flags & 512) && !created) {
          FS.truncate(node, 0);
        }
        // we've already handled these, don't pass down to the underlying vfs
        flags &= ~(128 | 512 | 131072);
  
        // register the stream with the filesystem
        var stream = FS.createStream({
          node,
          path: FS.getPath(node),  // we want the absolute path to the node
          flags,
          seekable: true,
          position: 0,
          stream_ops: node.stream_ops,
          // used by the file family libc calls (fopen, fwrite, ferror, etc.)
          ungotten: [],
          error: false
        });
        // call the new stream's open function
        if (stream.stream_ops.open) {
          stream.stream_ops.open(stream);
        }
        if (Module['logReadFiles'] && !(flags & 1)) {
          if (!(path in FS.readFiles)) {
            FS.readFiles[path] = 1;
          }
        }
        return stream;
      },
  close(stream) {
        if (FS.isClosed(stream)) {
          throw new FS.ErrnoError(8);
        }
        if (stream.getdents) stream.getdents = null; // free readdir state
        try {
          if (stream.stream_ops.close) {
            stream.stream_ops.close(stream);
          }
        } catch (e) {
          throw e;
        } finally {
          FS.closeStream(stream.fd);
        }
        stream.fd = null;
      },
  isClosed(stream) {
        return stream.fd === null;
      },
  llseek(stream, offset, whence) {
        if (FS.isClosed(stream)) {
          throw new FS.ErrnoError(8);
        }
        if (!stream.seekable || !stream.stream_ops.llseek) {
          throw new FS.ErrnoError(70);
        }
        if (whence != 0 && whence != 1 && whence != 2) {
          throw new FS.ErrnoError(28);
        }
        stream.position = stream.stream_ops.llseek(stream, offset, whence);
        stream.ungotten = [];
        return stream.position;
      },
  read(stream, buffer, offset, length, position) {
        assert(offset >= 0);
        if (length < 0 || position < 0) {
          throw new FS.ErrnoError(28);
        }
        if (FS.isClosed(stream)) {
          throw new FS.ErrnoError(8);
        }
        if ((stream.flags & 2097155) === 1) {
          throw new FS.ErrnoError(8);
        }
        if (FS.isDir(stream.node.mode)) {
          throw new FS.ErrnoError(31);
        }
        if (!stream.stream_ops.read) {
          throw new FS.ErrnoError(28);
        }
        var seeking = typeof position != 'undefined';
        if (!seeking) {
          position = stream.position;
        } else if (!stream.seekable) {
          throw new FS.ErrnoError(70);
        }
        var bytesRead = stream.stream_ops.read(stream, buffer, offset, length, position);
        if (!seeking) stream.position += bytesRead;
        return bytesRead;
      },
  write(stream, buffer, offset, length, position, canOwn) {
        assert(offset >= 0);
        if (length < 0 || position < 0) {
          throw new FS.ErrnoError(28);
        }
        if (FS.isClosed(stream)) {
          throw new FS.ErrnoError(8);
        }
        if ((stream.flags & 2097155) === 0) {
          throw new FS.ErrnoError(8);
        }
        if (FS.isDir(stream.node.mode)) {
          throw new FS.ErrnoError(31);
        }
        if (!stream.stream_ops.write) {
          throw new FS.ErrnoError(28);
        }
        if (stream.seekable && stream.flags & 1024) {
          // seek to the end before writing in append mode
          FS.llseek(stream, 0, 2);
        }
        var seeking = typeof position != 'undefined';
        if (!seeking) {
          position = stream.position;
        } else if (!stream.seekable) {
          throw new FS.ErrnoError(70);
        }
        var bytesWritten = stream.stream_ops.write(stream, buffer, offset, length, position, canOwn);
        if (!seeking) stream.position += bytesWritten;
        return bytesWritten;
      },
  allocate(stream, offset, length) {
        if (FS.isClosed(stream)) {
          throw new FS.ErrnoError(8);
        }
        if (offset < 0 || length <= 0) {
          throw new FS.ErrnoError(28);
        }
        if ((stream.flags & 2097155) === 0) {
          throw new FS.ErrnoError(8);
        }
        if (!FS.isFile(stream.node.mode) && !FS.isDir(stream.node.mode)) {
          throw new FS.ErrnoError(43);
        }
        if (!stream.stream_ops.allocate) {
          throw new FS.ErrnoError(138);
        }
        stream.stream_ops.allocate(stream, offset, length);
      },
  mmap(stream, length, position, prot, flags) {
        // User requests writing to file (prot & PROT_WRITE != 0).
        // Checking if we have permissions to write to the file unless
        // MAP_PRIVATE flag is set. According to POSIX spec it is possible
        // to write to file opened in read-only mode with MAP_PRIVATE flag,
        // as all modifications will be visible only in the memory of
        // the current process.
        if ((prot & 2) !== 0
            && (flags & 2) === 0
            && (stream.flags & 2097155) !== 2) {
          throw new FS.ErrnoError(2);
        }
        if ((stream.flags & 2097155) === 1) {
          throw new FS.ErrnoError(2);
        }
        if (!stream.stream_ops.mmap) {
          throw new FS.ErrnoError(43);
        }
        if (!length) {
          throw new FS.ErrnoError(28);
        }
        return stream.stream_ops.mmap(stream, length, position, prot, flags);
      },
  msync(stream, buffer, offset, length, mmapFlags) {
        assert(offset >= 0);
        if (!stream.stream_ops.msync) {
          return 0;
        }
        return stream.stream_ops.msync(stream, buffer, offset, length, mmapFlags);
      },
  ioctl(stream, cmd, arg) {
        if (!stream.stream_ops.ioctl) {
          throw new FS.ErrnoError(59);
        }
        return stream.stream_ops.ioctl(stream, cmd, arg);
      },
  readFile(path, opts = {}) {
        opts.flags = opts.flags || 0;
        opts.encoding = opts.encoding || 'binary';
        if (opts.encoding !== 'utf8' && opts.encoding !== 'binary') {
          throw new Error(`Invalid encoding type "${opts.encoding}"`);
        }
        var ret;
        var stream = FS.open(path, opts.flags);
        var stat = FS.stat(path);
        var length = stat.size;
        var buf = new Uint8Array(length);
        FS.read(stream, buf, 0, length, 0);
        if (opts.encoding === 'utf8') {
          ret = UTF8ArrayToString(buf);
        } else if (opts.encoding === 'binary') {
          ret = buf;
        }
        FS.close(stream);
        return ret;
      },
  writeFile(path, data, opts = {}) {
        opts.flags = opts.flags || 577;
        var stream = FS.open(path, opts.flags, opts.mode);
        if (typeof data == 'string') {
          var buf = new Uint8Array(lengthBytesUTF8(data)+1);
          var actualNumBytes = stringToUTF8Array(data, buf, 0, buf.length);
          FS.write(stream, buf, 0, actualNumBytes, undefined, opts.canOwn);
        } else if (ArrayBuffer.isView(data)) {
          FS.write(stream, data, 0, data.byteLength, undefined, opts.canOwn);
        } else {
          throw new Error('Unsupported data type');
        }
        FS.close(stream);
      },
  cwd:() => FS.currentPath,
  chdir(path) {
        var lookup = FS.lookupPath(path, { follow: true });
        if (lookup.node === null) {
          throw new FS.ErrnoError(44);
        }
        if (!FS.isDir(lookup.node.mode)) {
          throw new FS.ErrnoError(54);
        }
        var errCode = FS.nodePermissions(lookup.node, 'x');
        if (errCode) {
          throw new FS.ErrnoError(errCode);
        }
        FS.currentPath = lookup.path;
      },
  createDefaultDirectories() {
        FS.mkdir('/tmp');
        FS.mkdir('/home');
        FS.mkdir('/home/web_user');
      },
  createDefaultDevices() {
        // create /dev
        FS.mkdir('/dev');
        // setup /dev/null
        FS.registerDevice(FS.makedev(1, 3), {
          read: () => 0,
          write: (stream, buffer, offset, length, pos) => length,
          llseek: () => 0,
        });
        FS.mkdev('/dev/null', FS.makedev(1, 3));
        // setup /dev/tty and /dev/tty1
        // stderr needs to print output using err() rather than out()
        // so we register a second tty just for it.
        TTY.register(FS.makedev(5, 0), TTY.default_tty_ops);
        TTY.register(FS.makedev(6, 0), TTY.default_tty1_ops);
        FS.mkdev('/dev/tty', FS.makedev(5, 0));
        FS.mkdev('/dev/tty1', FS.makedev(6, 0));
        // setup /dev/[u]random
        // use a buffer to avoid overhead of individual crypto calls per byte
        var randomBuffer = new Uint8Array(1024), randomLeft = 0;
        var randomByte = () => {
          if (randomLeft === 0) {
            randomLeft = randomFill(randomBuffer).byteLength;
          }
          return randomBuffer[--randomLeft];
        };
        FS.createDevice('/dev', 'random', randomByte);
        FS.createDevice('/dev', 'urandom', randomByte);
        // we're not going to emulate the actual shm device,
        // just create the tmp dirs that reside in it commonly
        FS.mkdir('/dev/shm');
        FS.mkdir('/dev/shm/tmp');
      },
  createSpecialDirectories() {
        // create /proc/self/fd which allows /proc/self/fd/6 => readlink gives the
        // name of the stream for fd 6 (see test_unistd_ttyname)
        FS.mkdir('/proc');
        var proc_self = FS.mkdir('/proc/self');
        FS.mkdir('/proc/self/fd');
        FS.mount({
          mount() {
            var node = FS.createNode(proc_self, 'fd', 16895, 73);
            node.stream_ops = {
              llseek: MEMFS.stream_ops.llseek,
            };
            node.node_ops = {
              lookup(parent, name) {
                var fd = +name;
                var stream = FS.getStreamChecked(fd);
                var ret = {
                  parent: null,
                  mount: { mountpoint: 'fake' },
                  node_ops: { readlink: () => stream.path },
                  id: fd + 1,
                };
                ret.parent = ret; // make it look like a simple root node
                return ret;
              },
              readdir() {
                return Array.from(FS.streams.entries())
                  .filter(([k, v]) => v)
                  .map(([k, v]) => k.toString());
              }
            };
            return node;
          }
        }, {}, '/proc/self/fd');
      },
  createStandardStreams(input, output, error) {
        // TODO deprecate the old functionality of a single
        // input / output callback and that utilizes FS.createDevice
        // and instead require a unique set of stream ops
  
        // by default, we symlink the standard streams to the
        // default tty devices. however, if the standard streams
        // have been overwritten we create a unique device for
        // them instead.
        if (input) {
          FS.createDevice('/dev', 'stdin', input);
        } else {
          FS.symlink('/dev/tty', '/dev/stdin');
        }
        if (output) {
          FS.createDevice('/dev', 'stdout', null, output);
        } else {
          FS.symlink('/dev/tty', '/dev/stdout');
        }
        if (error) {
          FS.createDevice('/dev', 'stderr', null, error);
        } else {
          FS.symlink('/dev/tty1', '/dev/stderr');
        }
  
        // open default streams for the stdin, stdout and stderr devices
        var stdin = FS.open('/dev/stdin', 0);
        var stdout = FS.open('/dev/stdout', 1);
        var stderr = FS.open('/dev/stderr', 1);
        assert(stdin.fd === 0, `invalid handle for stdin (${stdin.fd})`);
        assert(stdout.fd === 1, `invalid handle for stdout (${stdout.fd})`);
        assert(stderr.fd === 2, `invalid handle for stderr (${stderr.fd})`);
      },
  staticInit() {
        FS.nameTable = new Array(4096);
  
        FS.mount(MEMFS, {}, '/');
  
        FS.createDefaultDirectories();
        FS.createDefaultDevices();
        FS.createSpecialDirectories();
  
        FS.filesystems = {
          'MEMFS': MEMFS,
        };
      },
  init(input, output, error) {
        assert(!FS.initialized, 'FS.init was previously called. If you want to initialize later with custom parameters, remove any earlier calls (note that one is automatically added to the generated code)');
        FS.initialized = true;
  
        // Allow Module.stdin etc. to provide defaults, if none explicitly passed to us here
        input ??= Module['stdin'];
        output ??= Module['stdout'];
        error ??= Module['stderr'];
  
        FS.createStandardStreams(input, output, error);
      },
  quit() {
        FS.initialized = false;
        // force-flush all streams, so we get musl std streams printed out
        _fflush(0);
        // close all of our streams
        for (var i = 0; i < FS.streams.length; i++) {
          var stream = FS.streams[i];
          if (!stream) {
            continue;
          }
          FS.close(stream);
        }
      },
  findObject(path, dontResolveLastLink) {
        var ret = FS.analyzePath(path, dontResolveLastLink);
        if (!ret.exists) {
          return null;
        }
        return ret.object;
      },
  analyzePath(path, dontResolveLastLink) {
        // operate from within the context of the symlink's target
        try {
          var lookup = FS.lookupPath(path, { follow: !dontResolveLastLink });
          path = lookup.path;
        } catch (e) {
        }
        var ret = {
          isRoot: false, exists: false, error: 0, name: null, path: null, object: null,
          parentExists: false, parentPath: null, parentObject: null
        };
        try {
          var lookup = FS.lookupPath(path, { parent: true });
          ret.parentExists = true;
          ret.parentPath = lookup.path;
          ret.parentObject = lookup.node;
          ret.name = PATH.basename(path);
          lookup = FS.lookupPath(path, { follow: !dontResolveLastLink });
          ret.exists = true;
          ret.path = lookup.path;
          ret.object = lookup.node;
          ret.name = lookup.node.name;
          ret.isRoot = lookup.path === '/';
        } catch (e) {
          ret.error = e.errno;
        };
        return ret;
      },
  createPath(parent, path, canRead, canWrite) {
        parent = typeof parent == 'string' ? parent : FS.getPath(parent);
        var parts = path.split('/').reverse();
        while (parts.length) {
          var part = parts.pop();
          if (!part) continue;
          var current = PATH.join2(parent, part);
          try {
            FS.mkdir(current);
          } catch (e) {
            // ignore EEXIST
          }
          parent = current;
        }
        return current;
      },
  createFile(parent, name, properties, canRead, canWrite) {
        var path = PATH.join2(typeof parent == 'string' ? parent : FS.getPath(parent), name);
        var mode = FS_getMode(canRead, canWrite);
        return FS.create(path, mode);
      },
  createDataFile(parent, name, data, canRead, canWrite, canOwn) {
        var path = name;
        if (parent) {
          parent = typeof parent == 'string' ? parent : FS.getPath(parent);
          path = name ? PATH.join2(parent, name) : parent;
        }
        var mode = FS_getMode(canRead, canWrite);
        var node = FS.create(path, mode);
        if (data) {
          if (typeof data == 'string') {
            var arr = new Array(data.length);
            for (var i = 0, len = data.length; i < len; ++i) arr[i] = data.charCodeAt(i);
            data = arr;
          }
          // make sure we can write to the file
          FS.chmod(node, mode | 146);
          var stream = FS.open(node, 577);
          FS.write(stream, data, 0, data.length, 0, canOwn);
          FS.close(stream);
          FS.chmod(node, mode);
        }
      },
  createDevice(parent, name, input, output) {
        var path = PATH.join2(typeof parent == 'string' ? parent : FS.getPath(parent), name);
        var mode = FS_getMode(!!input, !!output);
        FS.createDevice.major ??= 64;
        var dev = FS.makedev(FS.createDevice.major++, 0);
        // Create a fake device that a set of stream ops to emulate
        // the old behavior.
        FS.registerDevice(dev, {
          open(stream) {
            stream.seekable = false;
          },
          close(stream) {
            // flush any pending line data
            if (output?.buffer?.length) {
              output(10);
            }
          },
          read(stream, buffer, offset, length, pos /* ignored */) {
            var bytesRead = 0;
            for (var i = 0; i < length; i++) {
              var result;
              try {
                result = input();
              } catch (e) {
                throw new FS.ErrnoError(29);
              }
              if (result === undefined && bytesRead === 0) {
                throw new FS.ErrnoError(6);
              }
              if (result === null || result === undefined) break;
              bytesRead++;
              buffer[offset+i] = result;
            }
            if (bytesRead) {
              stream.node.atime = Date.now();
            }
            return bytesRead;
          },
          write(stream, buffer, offset, length, pos) {
            for (var i = 0; i < length; i++) {
              try {
                output(buffer[offset+i]);
              } catch (e) {
                throw new FS.ErrnoError(29);
              }
            }
            if (length) {
              stream.node.mtime = stream.node.ctime = Date.now();
            }
            return i;
          }
        });
        return FS.mkdev(path, mode, dev);
      },
  forceLoadFile(obj) {
        if (obj.isDevice || obj.isFolder || obj.link || obj.contents) return true;
        if (typeof XMLHttpRequest != 'undefined') {
          throw new Error("Lazy loading should have been performed (contents set) in createLazyFile, but it was not. Lazy loading only works in web workers. Use --embed-file or --preload-file in emcc on the main thread.");
        } else { // Command-line.
          try {
            obj.contents = readBinary(obj.url);
            obj.usedBytes = obj.contents.length;
          } catch (e) {
            throw new FS.ErrnoError(29);
          }
        }
      },
  createLazyFile(parent, name, url, canRead, canWrite) {
        // Lazy chunked Uint8Array (implements get and length from Uint8Array).
        // Actual getting is abstracted away for eventual reuse.
        class LazyUint8Array {
          lengthKnown = false;
          chunks = []; // Loaded chunks. Index is the chunk number
          get(idx) {
            if (idx > this.length-1 || idx < 0) {
              return undefined;
            }
            var chunkOffset = idx % this.chunkSize;
            var chunkNum = (idx / this.chunkSize)|0;
            return this.getter(chunkNum)[chunkOffset];
          }
          setDataGetter(getter) {
            this.getter = getter;
          }
          cacheLength() {
            // Find length
            var xhr = new XMLHttpRequest();
            xhr.open('HEAD', url, false);
            xhr.send(null);
            if (!(xhr.status >= 200 && xhr.status < 300 || xhr.status === 304)) throw new Error("Couldn't load " + url + ". Status: " + xhr.status);
            var datalength = Number(xhr.getResponseHeader("Content-length"));
            var header;
            var hasByteServing = (header = xhr.getResponseHeader("Accept-Ranges")) && header === "bytes";
            var usesGzip = (header = xhr.getResponseHeader("Content-Encoding")) && header === "gzip";
  
            var chunkSize = 1024*1024; // Chunk size in bytes
  
            if (!hasByteServing) chunkSize = datalength;
  
            // Function to get a range from the remote URL.
            var doXHR = (from, to) => {
              if (from > to) throw new Error("invalid range (" + from + ", " + to + ") or no bytes requested!");
              if (to > datalength-1) throw new Error("only " + datalength + " bytes available! programmer error!");
  
              // TODO: Use mozResponseArrayBuffer, responseStream, etc. if available.
              var xhr = new XMLHttpRequest();
              xhr.open('GET', url, false);
              if (datalength !== chunkSize) xhr.setRequestHeader("Range", "bytes=" + from + "-" + to);
  
              // Some hints to the browser that we want binary data.
              xhr.responseType = 'arraybuffer';
              if (xhr.overrideMimeType) {
                xhr.overrideMimeType('text/plain; charset=x-user-defined');
              }
  
              xhr.send(null);
              if (!(xhr.status >= 200 && xhr.status < 300 || xhr.status === 304)) throw new Error("Couldn't load " + url + ". Status: " + xhr.status);
              if (xhr.response !== undefined) {
                return new Uint8Array(/** @type{Array<number>} */(xhr.response || []));
              }
              return intArrayFromString(xhr.responseText || '', true);
            };
            var lazyArray = this;
            lazyArray.setDataGetter((chunkNum) => {
              var start = chunkNum * chunkSize;
              var end = (chunkNum+1) * chunkSize - 1; // including this byte
              end = Math.min(end, datalength-1); // if datalength-1 is selected, this is the last block
              if (typeof lazyArray.chunks[chunkNum] == 'undefined') {
                lazyArray.chunks[chunkNum] = doXHR(start, end);
              }
              if (typeof lazyArray.chunks[chunkNum] == 'undefined') throw new Error('doXHR failed!');
              return lazyArray.chunks[chunkNum];
            });
  
            if (usesGzip || !datalength) {
              // if the server uses gzip or doesn't supply the length, we have to download the whole file to get the (uncompressed) length
              chunkSize = datalength = 1; // this will force getter(0)/doXHR do download the whole file
              datalength = this.getter(0).length;
              chunkSize = datalength;
              out("LazyFiles on gzip forces download of the whole file when length is accessed");
            }
  
            this._length = datalength;
            this._chunkSize = chunkSize;
            this.lengthKnown = true;
          }
          get length() {
            if (!this.lengthKnown) {
              this.cacheLength();
            }
            return this._length;
          }
          get chunkSize() {
            if (!this.lengthKnown) {
              this.cacheLength();
            }
            return this._chunkSize;
          }
        }
  
        if (typeof XMLHttpRequest != 'undefined') {
          if (!ENVIRONMENT_IS_WORKER) throw 'Cannot do synchronous binary XHRs outside webworkers in modern browsers. Use --embed-file or --preload-file in emcc';
          var lazyArray = new LazyUint8Array();
          var properties = { isDevice: false, contents: lazyArray };
        } else {
          var properties = { isDevice: false, url: url };
        }
  
        var node = FS.createFile(parent, name, properties, canRead, canWrite);
        // This is a total hack, but I want to get this lazy file code out of the
        // core of MEMFS. If we want to keep this lazy file concept I feel it should
        // be its own thin LAZYFS proxying calls to MEMFS.
        if (properties.contents) {
          node.contents = properties.contents;
        } else if (properties.url) {
          node.contents = null;
          node.url = properties.url;
        }
        // Add a function that defers querying the file size until it is asked the first time.
        Object.defineProperties(node, {
          usedBytes: {
            get: function() { return this.contents.length; }
          }
        });
        // override each stream op with one that tries to force load the lazy file first
        var stream_ops = {};
        var keys = Object.keys(node.stream_ops);
        keys.forEach((key) => {
          var fn = node.stream_ops[key];
          stream_ops[key] = (...args) => {
            FS.forceLoadFile(node);
            return fn(...args);
          };
        });
        function writeChunks(stream, buffer, offset, length, position) {
          var contents = stream.node.contents;
          if (position >= contents.length)
            return 0;
          var size = Math.min(contents.length - position, length);
          assert(size >= 0);
          if (contents.slice) { // normal array
            for (var i = 0; i < size; i++) {
              buffer[offset + i] = contents[position + i];
            }
          } else {
            for (var i = 0; i < size; i++) { // LazyUint8Array from sync binary XHR
              buffer[offset + i] = contents.get(position + i);
            }
          }
          return size;
        }
        // use a custom read function
        stream_ops.read = (stream, buffer, offset, length, position) => {
          FS.forceLoadFile(node);
          return writeChunks(stream, buffer, offset, length, position)
        };
        // use a custom mmap function
        stream_ops.mmap = (stream, length, position, prot, flags) => {
          FS.forceLoadFile(node);
          var ptr = mmapAlloc(length);
          if (!ptr) {
            throw new FS.ErrnoError(48);
          }
          writeChunks(stream, HEAP8, ptr, length, position);
          return { ptr, allocated: true };
        };
        node.stream_ops = stream_ops;
        return node;
      },
  absolutePath() {
        abort('FS.absolutePath has been removed; use PATH_FS.resolve instead');
      },
  createFolder() {
        abort('FS.createFolder has been removed; use FS.mkdir instead');
      },
  createLink() {
        abort('FS.createLink has been removed; use FS.symlink instead');
      },
  joinPath() {
        abort('FS.joinPath has been removed; use PATH.join instead');
      },
  mmapAlloc() {
        abort('FS.mmapAlloc has been replaced by the top level function mmapAlloc');
      },
  standardizePath() {
        abort('FS.standardizePath has been removed; use PATH.normalize instead');
      },
  };
  var SOCKFS = {
  websocketArgs:{
  },
  callbacks:{
  },
  on(event, callback) {
        SOCKFS.callbacks[event] = callback;
      },
  emit(event, param) {
        SOCKFS.callbacks[event]?.(param);
      },
  mount(mount) {
        // The incomming Module['websocket'] can be used for configuring 
        // configuring subprotocol/url, etc
        SOCKFS.websocketArgs = Module['websocket'] || {};
        // Add the Event registration mechanism to the exported websocket configuration
        // object so we can register network callbacks from native JavaScript too.
        // For more documentation see system/include/emscripten/emscripten.h
        (Module['websocket'] ??= {})['on'] = SOCKFS.on;
  
        return FS.createNode(null, '/', 16895, 0);
      },
  createSocket(family, type, protocol) {
        type &= ~526336; // Some applications may pass it; it makes no sense for a single process.
        var streaming = type == 1;
        if (streaming && protocol && protocol != 6) {
          throw new FS.ErrnoError(66); // if SOCK_STREAM, must be tcp or 0.
        }
  
        // create our internal socket structure
        var sock = {
          family,
          type,
          protocol,
          server: null,
          error: null, // Used in getsockopt for SOL_SOCKET/SO_ERROR test
          peers: {},
          pending: [],
          recv_queue: [],
          sock_ops: SOCKFS.websocket_sock_ops
        };
  
        // create the filesystem node to store the socket structure
        var name = SOCKFS.nextname();
        var node = FS.createNode(SOCKFS.root, name, 49152, 0);
        node.sock = sock;
  
        // and the wrapping stream that enables library functions such
        // as read and write to indirectly interact with the socket
        var stream = FS.createStream({
          path: name,
          node,
          flags: 2,
          seekable: false,
          stream_ops: SOCKFS.stream_ops
        });
  
        // map the new stream to the socket structure (sockets have a 1:1
        // relationship with a stream)
        sock.stream = stream;
  
        return sock;
      },
  getSocket(fd) {
        var stream = FS.getStream(fd);
        if (!stream || !FS.isSocket(stream.node.mode)) {
          return null;
        }
        return stream.node.sock;
      },
  stream_ops:{
  poll(stream) {
          var sock = stream.node.sock;
          return sock.sock_ops.poll(sock);
        },
  ioctl(stream, request, varargs) {
          var sock = stream.node.sock;
          return sock.sock_ops.ioctl(sock, request, varargs);
        },
  read(stream, buffer, offset, length, position /* ignored */) {
          var sock = stream.node.sock;
          var msg = sock.sock_ops.recvmsg(sock, length);
          if (!msg) {
            // socket is closed
            return 0;
          }
          buffer.set(msg.buffer, offset);
          return msg.buffer.length;
        },
  write(stream, buffer, offset, length, position /* ignored */) {
          var sock = stream.node.sock;
          return sock.sock_ops.sendmsg(sock, buffer, offset, length);
        },
  close(stream) {
          var sock = stream.node.sock;
          sock.sock_ops.close(sock);
        },
  },
  nextname() {
        if (!SOCKFS.nextname.current) {
          SOCKFS.nextname.current = 0;
        }
        return `socket[${SOCKFS.nextname.current++}]`;
      },
  websocket_sock_ops:{
  createPeer(sock, addr, port) {
          var ws;
  
          if (typeof addr == 'object') {
            ws = addr;
            addr = null;
            port = null;
          }
  
          if (ws) {
            // for sockets that've already connected (e.g. we're the server)
            // we can inspect the _socket property for the address
            if (ws._socket) {
              addr = ws._socket.remoteAddress;
              port = ws._socket.remotePort;
            }
            // if we're just now initializing a connection to the remote,
            // inspect the url property
            else {
              var result = /ws[s]?:\/\/([^:]+):(\d+)/.exec(ws.url);
              if (!result) {
                throw new Error('WebSocket URL must be in the format ws(s)://address:port');
              }
              addr = result[1];
              port = parseInt(result[2], 10);
            }
          } else {
            // create the actual websocket object and connect
            try {
              // The default value is 'ws://' the replace is needed because the compiler replaces '//' comments with '#'
              // comments without checking context, so we'd end up with ws:#, the replace swaps the '#' for '//' again.
              var url = 'ws:#'.replace('#', '//');
              // Make the WebSocket subprotocol (Sec-WebSocket-Protocol) default to binary if no configuration is set.
              var subProtocols = 'binary'; // The default value is 'binary'
              // The default WebSocket options
              var opts = undefined;
  
              // Fetch runtime WebSocket URL config.
              if (SOCKFS.websocketArgs['url']) {
                url = SOCKFS.websocketArgs['url'];
              }
              // Fetch runtime WebSocket subprotocol config.
              if (SOCKFS.websocketArgs['subprotocol']) {
                subProtocols = SOCKFS.websocketArgs['subprotocol'];
              } else if (SOCKFS.websocketArgs['subprotocol'] === null) {
                subProtocols = 'null'
              }
  
              if (url === 'ws://' || url === 'wss://') { // Is the supplied URL config just a prefix, if so complete it.
                var parts = addr.split('/');
                url = url + parts[0] + ":" + port + "/" + parts.slice(1).join('/');
              }
  
              if (subProtocols !== 'null') {
                // The regex trims the string (removes spaces at the beginning and end, then splits the string by
                // <any space>,<any space> into an Array. Whitespace removal is important for Websockify and ws.
                subProtocols = subProtocols.replace(/^ +| +$/g,"").split(/ *, */);
  
                opts = subProtocols;
              }
  
              // If node we use the ws library.
              var WebSocketConstructor;
              {
                WebSocketConstructor = WebSocket;
              }
              ws = new WebSocketConstructor(url, opts);
              ws.binaryType = 'arraybuffer';
            } catch (e) {
              throw new FS.ErrnoError(23);
            }
          }
  
          var peer = {
            addr,
            port,
            socket: ws,
            msg_send_queue: []
          };
  
          SOCKFS.websocket_sock_ops.addPeer(sock, peer);
          SOCKFS.websocket_sock_ops.handlePeerEvents(sock, peer);
  
          // if this is a bound dgram socket, send the port number first to allow
          // us to override the ephemeral port reported to us by remotePort on the
          // remote end.
          if (sock.type === 2 && typeof sock.sport != 'undefined') {
            peer.msg_send_queue.push(new Uint8Array([
                255, 255, 255, 255,
                'p'.charCodeAt(0), 'o'.charCodeAt(0), 'r'.charCodeAt(0), 't'.charCodeAt(0),
                ((sock.sport & 0xff00) >> 8) , (sock.sport & 0xff)
            ]));
          }
  
          return peer;
        },
  getPeer(sock, addr, port) {
          return sock.peers[addr + ':' + port];
        },
  addPeer(sock, peer) {
          sock.peers[peer.addr + ':' + peer.port] = peer;
        },
  removePeer(sock, peer) {
          delete sock.peers[peer.addr + ':' + peer.port];
        },
  handlePeerEvents(sock, peer) {
          var first = true;
  
          var handleOpen = function () {
  
            sock.connecting = false;
            SOCKFS.emit('open', sock.stream.fd);
  
            try {
              var queued = peer.msg_send_queue.shift();
              while (queued) {
                peer.socket.send(queued);
                queued = peer.msg_send_queue.shift();
              }
            } catch (e) {
              // not much we can do here in the way of proper error handling as we've already
              // lied and said this data was sent. shut it down.
              peer.socket.close();
            }
          };
  
          function handleMessage(data) {
            if (typeof data == 'string') {
              var encoder = new TextEncoder(); // should be utf-8
              data = encoder.encode(data); // make a typed array from the string
            } else {
              assert(data.byteLength !== undefined); // must receive an ArrayBuffer
              if (data.byteLength == 0) {
                // An empty ArrayBuffer will emit a pseudo disconnect event
                // as recv/recvmsg will return zero which indicates that a socket
                // has performed a shutdown although the connection has not been disconnected yet.
                return;
              }
              data = new Uint8Array(data); // make a typed array view on the array buffer
            }
  
            // if this is the port message, override the peer's port with it
            var wasfirst = first;
            first = false;
            if (wasfirst &&
                data.length === 10 &&
                data[0] === 255 && data[1] === 255 && data[2] === 255 && data[3] === 255 &&
                data[4] === 'p'.charCodeAt(0) && data[5] === 'o'.charCodeAt(0) && data[6] === 'r'.charCodeAt(0) && data[7] === 't'.charCodeAt(0)) {
              // update the peer's port and it's key in the peer map
              var newport = ((data[8] << 8) | data[9]);
              SOCKFS.websocket_sock_ops.removePeer(sock, peer);
              peer.port = newport;
              SOCKFS.websocket_sock_ops.addPeer(sock, peer);
              return;
            }
  
            sock.recv_queue.push({ addr: peer.addr, port: peer.port, data: data });
            SOCKFS.emit('message', sock.stream.fd);
          };
  
          if (ENVIRONMENT_IS_NODE) {
            peer.socket.on('open', handleOpen);
            peer.socket.on('message', function(data, isBinary) {
              if (!isBinary) {
                return;
              }
              handleMessage((new Uint8Array(data)).buffer); // copy from node Buffer -> ArrayBuffer
            });
            peer.socket.on('close', function() {
              SOCKFS.emit('close', sock.stream.fd);
            });
            peer.socket.on('error', function(error) {
              // Although the ws library may pass errors that may be more descriptive than
              // ECONNREFUSED they are not necessarily the expected error code e.g.
              // ENOTFOUND on getaddrinfo seems to be node.js specific, so using ECONNREFUSED
              // is still probably the most useful thing to do.
              sock.error = 14; // Used in getsockopt for SOL_SOCKET/SO_ERROR test.
              SOCKFS.emit('error', [sock.stream.fd, sock.error, 'ECONNREFUSED: Connection refused']);
              // don't throw
            });
          } else {
            peer.socket.onopen = handleOpen;
            peer.socket.onclose = function() {
              SOCKFS.emit('close', sock.stream.fd);
            };
            peer.socket.onmessage = function peer_socket_onmessage(event) {
              handleMessage(event.data);
            };
            peer.socket.onerror = function(error) {
              // The WebSocket spec only allows a 'simple event' to be thrown on error,
              // so we only really know as much as ECONNREFUSED.
              sock.error = 14; // Used in getsockopt for SOL_SOCKET/SO_ERROR test.
              SOCKFS.emit('error', [sock.stream.fd, sock.error, 'ECONNREFUSED: Connection refused']);
            };
          }
        },
  poll(sock) {
          if (sock.type === 1 && sock.server) {
            // listen sockets should only say they're available for reading
            // if there are pending clients.
            return sock.pending.length ? (64 | 1) : 0;
          }
  
          var mask = 0;
          var dest = sock.type === 1 ?  // we only care about the socket state for connection-based sockets
            SOCKFS.websocket_sock_ops.getPeer(sock, sock.daddr, sock.dport) :
            null;
  
          if (sock.recv_queue.length ||
              !dest ||  // connection-less sockets are always ready to read
              (dest && dest.socket.readyState === dest.socket.CLOSING) ||
              (dest && dest.socket.readyState === dest.socket.CLOSED)) {  // let recv return 0 once closed
            mask |= (64 | 1);
          }
  
          if (!dest ||  // connection-less sockets are always ready to write
              (dest && dest.socket.readyState === dest.socket.OPEN)) {
            mask |= 4;
          }
  
          if ((dest && dest.socket.readyState === dest.socket.CLOSING) ||
              (dest && dest.socket.readyState === dest.socket.CLOSED)) {
            // When an non-blocking connect fails mark the socket as writable.
            // Its up to the calling code to then use getsockopt with SO_ERROR to
            // retrieve the error.
            // See https://man7.org/linux/man-pages/man2/connect.2.html
            if (sock.connecting) {
              mask |= 4;
            } else  {
              mask |= 16;
            }
          }
  
          return mask;
        },
  ioctl(sock, request, arg) {
          switch (request) {
            case 21531:
              var bytes = 0;
              if (sock.recv_queue.length) {
                bytes = sock.recv_queue[0].data.length;
              }
              HEAP32[((arg)/4)] = bytes;
              return 0;
            default:
              return 28;
          }
        },
  close(sock) {
          // if we've spawned a listen server, close it
          if (sock.server) {
            try {
              sock.server.close();
            } catch (e) {
            }
            sock.server = null;
          }
          // close any peer connections
          var peers = Object.keys(sock.peers);
          for (var i = 0; i < peers.length; i++) {
            var peer = sock.peers[peers[i]];
            try {
              peer.socket.close();
            } catch (e) {
            }
            SOCKFS.websocket_sock_ops.removePeer(sock, peer);
          }
          return 0;
        },
  bind(sock, addr, port) {
          if (typeof sock.saddr != 'undefined' || typeof sock.sport != 'undefined') {
            throw new FS.ErrnoError(28);  // already bound
          }
          sock.saddr = addr;
          sock.sport = port;
          // in order to emulate dgram sockets, we need to launch a listen server when
          // binding on a connection-less socket
          // note: this is only required on the server side
          if (sock.type === 2) {
            // close the existing server if it exists
            if (sock.server) {
              sock.server.close();
              sock.server = null;
            }
            // swallow error operation not supported error that occurs when binding in the
            // browser where this isn't supported
            try {
              sock.sock_ops.listen(sock, 0);
            } catch (e) {
              if (!(e.name === 'ErrnoError')) throw e;
              if (e.errno !== 138) throw e;
            }
          }
        },
  connect(sock, addr, port) {
          if (sock.server) {
            throw new FS.ErrnoError(138);
          }
  
          // TODO autobind
          // if (!sock.addr && sock.type == 2) {
          // }
  
          // early out if we're already connected / in the middle of connecting
          if (typeof sock.daddr != 'undefined' && typeof sock.dport != 'undefined') {
            var dest = SOCKFS.websocket_sock_ops.getPeer(sock, sock.daddr, sock.dport);
            if (dest) {
              if (dest.socket.readyState === dest.socket.CONNECTING) {
                throw new FS.ErrnoError(7);
              } else {
                throw new FS.ErrnoError(30);
              }
            }
          }
  
          // add the socket to our peer list and set our
          // destination address / port to match
          var peer = SOCKFS.websocket_sock_ops.createPeer(sock, addr, port);
          sock.daddr = peer.addr;
          sock.dport = peer.port;
  
          // because we cannot synchronously block to wait for the WebSocket
          // connection to complete, we return here pretending that the connection
          // was a success.
          sock.connecting = true;
        },
  listen(sock, backlog) {
          if (!ENVIRONMENT_IS_NODE) {
            throw new FS.ErrnoError(138);
          }
        },
  accept(listensock) {
          if (!listensock.server || !listensock.pending.length) {
            throw new FS.ErrnoError(28);
          }
          var newsock = listensock.pending.shift();
          newsock.stream.flags = listensock.stream.flags;
          return newsock;
        },
  getname(sock, peer) {
          var addr, port;
          if (peer) {
            if (sock.daddr === undefined || sock.dport === undefined) {
              throw new FS.ErrnoError(53);
            }
            addr = sock.daddr;
            port = sock.dport;
          } else {
            // TODO saddr and sport will be set for bind()'d UDP sockets, but what
            // should we be returning for TCP sockets that've been connect()'d?
            addr = sock.saddr || 0;
            port = sock.sport || 0;
          }
          return { addr, port };
        },
  sendmsg(sock, buffer, offset, length, addr, port) {
          if (sock.type === 2) {
            // connection-less sockets will honor the message address,
            // and otherwise fall back to the bound destination address
            if (addr === undefined || port === undefined) {
              addr = sock.daddr;
              port = sock.dport;
            }
            // if there was no address to fall back to, error out
            if (addr === undefined || port === undefined) {
              throw new FS.ErrnoError(17);
            }
          } else {
            // connection-based sockets will only use the bound
            addr = sock.daddr;
            port = sock.dport;
          }
  
          // find the peer for the destination address
          var dest = SOCKFS.websocket_sock_ops.getPeer(sock, addr, port);
  
          // early out if not connected with a connection-based socket
          if (sock.type === 1) {
            if (!dest || dest.socket.readyState === dest.socket.CLOSING || dest.socket.readyState === dest.socket.CLOSED) {
              throw new FS.ErrnoError(53);
            }
          }
  
          // create a copy of the incoming data to send, as the WebSocket API
          // doesn't work entirely with an ArrayBufferView, it'll just send
          // the entire underlying buffer
          if (ArrayBuffer.isView(buffer)) {
            offset += buffer.byteOffset;
            buffer = buffer.buffer;
          }
  
          var data = buffer.slice(offset, offset + length);
  
          // if we don't have a cached connectionless UDP datagram connection, or
          // the TCP socket is still connecting, queue the message to be sent upon
          // connect, and lie, saying the data was sent now.
          if (!dest || dest.socket.readyState !== dest.socket.OPEN) {
            // if we're not connected, open a new connection
            if (sock.type === 2) {
              if (!dest || dest.socket.readyState === dest.socket.CLOSING || dest.socket.readyState === dest.socket.CLOSED) {
                dest = SOCKFS.websocket_sock_ops.createPeer(sock, addr, port);
              }
            }
            dest.msg_send_queue.push(data);
            return length;
          }
  
          try {
            // send the actual data
            dest.socket.send(data);
            return length;
          } catch (e) {
            throw new FS.ErrnoError(28);
          }
        },
  recvmsg(sock, length) {
          // http://pubs.opengroup.org/onlinepubs/7908799/xns/recvmsg.html
          if (sock.type === 1 && sock.server) {
            // tcp servers should not be recv()'ing on the listen socket
            throw new FS.ErrnoError(53);
          }
  
          var queued = sock.recv_queue.shift();
          if (!queued) {
            if (sock.type === 1) {
              var dest = SOCKFS.websocket_sock_ops.getPeer(sock, sock.daddr, sock.dport);
  
              if (!dest) {
                // if we have a destination address but are not connected, error out
                throw new FS.ErrnoError(53);
              }
              if (dest.socket.readyState === dest.socket.CLOSING || dest.socket.readyState === dest.socket.CLOSED) {
                // return null if the socket has closed
                return null;
              }
              // else, our socket is in a valid state but truly has nothing available
              throw new FS.ErrnoError(6);
            }
            throw new FS.ErrnoError(6);
          }
  
          // queued.data will be an ArrayBuffer if it's unadulterated, but if it's
          // requeued TCP data it'll be an ArrayBufferView
          var queuedLength = queued.data.byteLength || queued.data.length;
          var queuedOffset = queued.data.byteOffset || 0;
          var queuedBuffer = queued.data.buffer || queued.data;
          var bytesRead = Math.min(length, queuedLength);
          var res = {
            buffer: new Uint8Array(queuedBuffer, queuedOffset, bytesRead),
            addr: queued.addr,
            port: queued.port
          };
  
          // push back any unread data for TCP connections
          if (sock.type === 1 && bytesRead < queuedLength) {
            var bytesRemaining = queuedLength - bytesRead;
            queued.data = new Uint8Array(queuedBuffer, queuedOffset + bytesRead, bytesRemaining);
            sock.recv_queue.unshift(queued);
          }
  
          return res;
        },
  },
  };
  
  var getSocketFromFD = (fd) => {
      var socket = SOCKFS.getSocket(fd);
      if (!socket) throw new FS.ErrnoError(8);
      return socket;
    };
  
  var Sockets = {
  BUFFER_SIZE:10240,
  MAX_BUFFER_SIZE:10485760,
  nextFd:1,
  fds:{
  },
  nextport:1,
  maxport:65535,
  peer:null,
  connections:{
  },
  portmap:{
  },
  localAddr:4261412874,
  addrPool:[33554442,50331658,67108874,83886090,100663306,117440522,134217738,150994954,167772170,184549386,201326602,218103818,234881034],
  };
  
  var inetPton4 = (str) => {
      var b = str.split('.');
      for (var i = 0; i < 4; i++) {
        var tmp = Number(b[i]);
        if (isNaN(tmp)) return null;
        b[i] = tmp;
      }
      return (b[0] | (b[1] << 8) | (b[2] << 16) | (b[3] << 24)) >>> 0;
    };
  
  
  /** @suppress {checkTypes} */
  var jstoi_q = (str) => parseInt(str);
  var inetPton6 = (str) => {
      var words;
      var w, offset, z, i;
      /* http://home.deds.nl/~aeron/regex/ */
      var valid6regx = /^((?=.*::)(?!.*::.+::)(::)?([\dA-F]{1,4}:(:|\b)|){5}|([\dA-F]{1,4}:){6})((([\dA-F]{1,4}((?!\3)::|:\b|$))|(?!\2\3)){2}|(((2[0-4]|1\d|[1-9])?\d|25[0-5])\.?\b){4})$/i
      var parts = [];
      if (!valid6regx.test(str)) {
        return null;
      }
      if (str === "::") {
        return [0, 0, 0, 0, 0, 0, 0, 0];
      }
      // Z placeholder to keep track of zeros when splitting the string on ":"
      if (str.startsWith("::")) {
        str = str.replace("::", "Z:"); // leading zeros case
      } else {
        str = str.replace("::", ":Z:");
      }
  
      if (str.indexOf(".") > 0) {
        // parse IPv4 embedded stress
        str = str.replace(new RegExp('[.]', 'g'), ":");
        words = str.split(":");
        words[words.length-4] = jstoi_q(words[words.length-4]) + jstoi_q(words[words.length-3])*256;
        words[words.length-3] = jstoi_q(words[words.length-2]) + jstoi_q(words[words.length-1])*256;
        words = words.slice(0, words.length-2);
      } else {
        words = str.split(":");
      }
  
      offset = 0; z = 0;
      for (w=0; w < words.length; w++) {
        if (typeof words[w] == 'string') {
          if (words[w] === 'Z') {
            // compressed zeros - write appropriate number of zero words
            for (z = 0; z < (8 - words.length+1); z++) {
              parts[w+z] = 0;
            }
            offset = z-1;
          } else {
            // parse hex to field to 16-bit value and write it in network byte-order
            parts[w+offset] = _htons(parseInt(words[w],16));
          }
        } else {
          // parsed IPv4 words
          parts[w+offset] = words[w];
        }
      }
      return [
        (parts[1] << 16) | parts[0],
        (parts[3] << 16) | parts[2],
        (parts[5] << 16) | parts[4],
        (parts[7] << 16) | parts[6]
      ];
    };
  
  
  /** @param {number=} addrlen */
  var writeSockaddr = (sa, family, addr, port, addrlen) => {
      switch (family) {
        case 2:
          addr = inetPton4(addr);
          zeroMemory(sa, 16);
          if (addrlen) {
            HEAP32[((addrlen)/4)] = 16;
          }
          HEAP16[((sa)/2)] = family;
          HEAP32[(((sa)+(4))/4)] = addr;
          HEAP16[(((sa)+(2))/2)] = _htons(port);
          break;
        case 10:
          addr = inetPton6(addr);
          zeroMemory(sa, 28);
          if (addrlen) {
            HEAP32[((addrlen)/4)] = 28;
          }
          HEAP32[((sa)/4)] = family;
          HEAP32[(((sa)+(8))/4)] = addr[0];
          HEAP32[(((sa)+(12))/4)] = addr[1];
          HEAP32[(((sa)+(16))/4)] = addr[2];
          HEAP32[(((sa)+(20))/4)] = addr[3];
          HEAP16[(((sa)+(2))/2)] = _htons(port);
          break;
        default:
          return 5;
      }
      return 0;
    };
  
  
  var DNS = {
  address_map:{
  id:1,
  addrs:{
  },
  names:{
  },
  },
  lookup_name(name) {
        // If the name is already a valid ipv4 / ipv6 address, don't generate a fake one.
        var res = inetPton4(name);
        if (res !== null) {
          return name;
        }
        res = inetPton6(name);
        if (res !== null) {
          return name;
        }
  
        // See if this name is already mapped.
        var addr;
  
        if (DNS.address_map.addrs[name]) {
          addr = DNS.address_map.addrs[name];
        } else {
          var id = DNS.address_map.id++;
          assert(id < 65535, 'exceeded max address mappings of 65535');
  
          addr = '172.29.' + (id & 0xff) + '.' + (id & 0xff00);
  
          DNS.address_map.names[addr] = name;
          DNS.address_map.addrs[name] = addr;
        }
  
        return addr;
      },
  lookup_addr(addr) {
        if (DNS.address_map.names[addr]) {
          return DNS.address_map.names[addr];
        }
  
        return null;
      },
  };
  
  function ___syscall_accept4(fd, addr, addrlen, flags, d1, d2) {
    addr = bigintToI53Checked(addr);
    addrlen = bigintToI53Checked(addrlen);
  
    
  try {
  
      var sock = getSocketFromFD(fd);
      var newsock = sock.sock_ops.accept(sock);
      if (addr) {
        var errno = writeSockaddr(addr, newsock.family, DNS.lookup_name(newsock.daddr), newsock.dport, addrlen);
        assert(!errno);
      }
      return newsock.stream.fd;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  var inetNtop4 = (addr) =>
      (addr & 0xff) + '.' + ((addr >> 8) & 0xff) + '.' + ((addr >> 16) & 0xff) + '.' + ((addr >> 24) & 0xff);
  
  
  var inetNtop6 = (ints) => {
      //  ref:  http://www.ietf.org/rfc/rfc2373.txt - section 2.5.4
      //  Format for IPv4 compatible and mapped  128-bit IPv6 Addresses
      //  128-bits are split into eight 16-bit words
      //  stored in network byte order (big-endian)
      //  |                80 bits               | 16 |      32 bits        |
      //  +-----------------------------------------------------------------+
      //  |               10 bytes               |  2 |      4 bytes        |
      //  +--------------------------------------+--------------------------+
      //  +               5 words                |  1 |      2 words        |
      //  +--------------------------------------+--------------------------+
      //  |0000..............................0000|0000|    IPv4 ADDRESS     | (compatible)
      //  +--------------------------------------+----+---------------------+
      //  |0000..............................0000|FFFF|    IPv4 ADDRESS     | (mapped)
      //  +--------------------------------------+----+---------------------+
      var str = "";
      var word = 0;
      var longest = 0;
      var lastzero = 0;
      var zstart = 0;
      var len = 0;
      var i = 0;
      var parts = [
        ints[0] & 0xffff,
        (ints[0] >> 16),
        ints[1] & 0xffff,
        (ints[1] >> 16),
        ints[2] & 0xffff,
        (ints[2] >> 16),
        ints[3] & 0xffff,
        (ints[3] >> 16)
      ];
  
      // Handle IPv4-compatible, IPv4-mapped, loopback and any/unspecified addresses
  
      var hasipv4 = true;
      var v4part = "";
      // check if the 10 high-order bytes are all zeros (first 5 words)
      for (i = 0; i < 5; i++) {
        if (parts[i] !== 0) { hasipv4 = false; break; }
      }
  
      if (hasipv4) {
        // low-order 32-bits store an IPv4 address (bytes 13 to 16) (last 2 words)
        v4part = inetNtop4(parts[6] | (parts[7] << 16));
        // IPv4-mapped IPv6 address if 16-bit value (bytes 11 and 12) == 0xFFFF (6th word)
        if (parts[5] === -1) {
          str = "::ffff:";
          str += v4part;
          return str;
        }
        // IPv4-compatible IPv6 address if 16-bit value (bytes 11 and 12) == 0x0000 (6th word)
        if (parts[5] === 0) {
          str = "::";
          //special case IPv6 addresses
          if (v4part === "0.0.0.0") v4part = ""; // any/unspecified address
          if (v4part === "0.0.0.1") v4part = "1";// loopback address
          str += v4part;
          return str;
        }
      }
  
      // Handle all other IPv6 addresses
  
      // first run to find the longest contiguous zero words
      for (word = 0; word < 8; word++) {
        if (parts[word] === 0) {
          if (word - lastzero > 1) {
            len = 0;
          }
          lastzero = word;
          len++;
        }
        if (len > longest) {
          longest = len;
          zstart = word - longest + 1;
        }
      }
  
      for (word = 0; word < 8; word++) {
        if (longest > 1) {
          // compress contiguous zeros - to produce "::"
          if (parts[word] === 0 && word >= zstart && word < (zstart + longest) ) {
            if (word === zstart) {
              str += ":";
              if (zstart === 0) str += ":"; //leading zeros case
            }
            continue;
          }
        }
        // converts 16-bit words from big-endian to little-endian before converting to hex string
        str += Number(_ntohs(parts[word] & 0xffff)).toString(16);
        str += word < 7 ? ":" : "";
      }
      return str;
    };
  
  var readSockaddr = (sa, salen) => {
      // family / port offsets are common to both sockaddr_in and sockaddr_in6
      var family = HEAP16[((sa)/2)];
      var port = _ntohs(HEAPU16[(((sa)+(2))/2)]);
      var addr;
  
      switch (family) {
        case 2:
          if (salen !== 16) {
            return { errno: 28 };
          }
          addr = HEAP32[(((sa)+(4))/4)];
          addr = inetNtop4(addr);
          break;
        case 10:
          if (salen !== 28) {
            return { errno: 28 };
          }
          addr = [
            HEAP32[(((sa)+(8))/4)],
            HEAP32[(((sa)+(12))/4)],
            HEAP32[(((sa)+(16))/4)],
            HEAP32[(((sa)+(20))/4)]
          ];
          addr = inetNtop6(addr);
          break;
        default:
          return { errno: 5 };
      }
  
      return { family: family, addr: addr, port: port };
    };
  
  
  var getSocketAddress = (addrp, addrlen) => {
      var info = readSockaddr(addrp, addrlen);
      if (info.errno) throw new FS.ErrnoError(info.errno);
      info.addr = DNS.lookup_addr(info.addr) || info.addr;
      return info;
    };
  
  function ___syscall_bind(fd, addr, addrlen, d1, d2, d3) {
    addr = bigintToI53Checked(addr);
    addrlen = bigintToI53Checked(addrlen);
  
    
  try {
  
      var sock = getSocketFromFD(fd);
      var info = getSocketAddress(addr, addrlen);
      sock.sock_ops.bind(sock, info.addr, info.port);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  var SYSCALLS = {
  DEFAULT_POLLMASK:5,
  calculateAt(dirfd, path, allowEmpty) {
        if (PATH.isAbs(path)) {
          return path;
        }
        // relative path
        var dir;
        if (dirfd === -100) {
          dir = FS.cwd();
        } else {
          var dirstream = SYSCALLS.getStreamFromFD(dirfd);
          dir = dirstream.path;
        }
        if (path.length == 0) {
          if (!allowEmpty) {
            throw new FS.ErrnoError(44);;
          }
          return dir;
        }
        return dir + '/' + path;
      },
  doStat(func, path, buf) {
        var stat = func(path);
        HEAP32[((buf)/4)] = stat.dev;
        HEAP32[(((buf)+(4))/4)] = stat.mode;
        HEAPU64[(((buf)+(8))/8)] = BigInt(stat.nlink);
        HEAP32[(((buf)+(16))/4)] = stat.uid;
        HEAP32[(((buf)+(20))/4)] = stat.gid;
        HEAP32[(((buf)+(24))/4)] = stat.rdev;
        HEAP64[(((buf)+(32))/8)] = BigInt(stat.size);
        HEAP32[(((buf)+(40))/4)] = 4096;
        HEAP32[(((buf)+(44))/4)] = stat.blocks;
        var atime = stat.atime.getTime();
        var mtime = stat.mtime.getTime();
        var ctime = stat.ctime.getTime();
        HEAP64[(((buf)+(48))/8)] = BigInt(Math.floor(atime / 1000));
        HEAPU64[(((buf)+(56))/8)] = BigInt((atime % 1000) * 1000 * 1000);
        HEAP64[(((buf)+(64))/8)] = BigInt(Math.floor(mtime / 1000));
        HEAPU64[(((buf)+(72))/8)] = BigInt((mtime % 1000) * 1000 * 1000);
        HEAP64[(((buf)+(80))/8)] = BigInt(Math.floor(ctime / 1000));
        HEAPU64[(((buf)+(88))/8)] = BigInt((ctime % 1000) * 1000 * 1000);
        HEAP64[(((buf)+(96))/8)] = BigInt(stat.ino);
        return 0;
      },
  doMsync(addr, stream, len, flags, offset) {
        if (!FS.isFile(stream.node.mode)) {
          throw new FS.ErrnoError(43);
        }
        if (flags & 2) {
          // MAP_PRIVATE calls need not to be synced back to underlying fs
          return 0;
        }
        var buffer = HEAPU8.slice(addr, addr + len);
        FS.msync(stream, buffer, offset, len, flags);
      },
  getStreamFromFD(fd) {
        var stream = FS.getStreamChecked(fd);
        return stream;
      },
  varargs:undefined,
  getStr(ptr) {
        var ret = UTF8ToString(ptr);
        return ret;
      },
  };
  
  function ___syscall_chdir(path) {
    path = bigintToI53Checked(path);
  
    
  try {
  
      path = SYSCALLS.getStr(path);
      FS.chdir(path);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function ___syscall_chmod(path, mode) {
    path = bigintToI53Checked(path);
  
    
  try {
  
      path = SYSCALLS.getStr(path);
      FS.chmod(path, mode);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  function ___syscall_connect(fd, addr, addrlen, d1, d2, d3) {
    addr = bigintToI53Checked(addr);
    addrlen = bigintToI53Checked(addrlen);
  
    
  try {
  
      var sock = getSocketFromFD(fd);
      var info = getSocketAddress(addr, addrlen);
      sock.sock_ops.connect(sock, info.addr, info.port);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  function ___syscall_dup(fd) {
  try {
  
      var old = SYSCALLS.getStreamFromFD(fd);
      return FS.dupStream(old).fd;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  }

  function ___syscall_dup3(fd, newfd, flags) {
  try {
  
      var old = SYSCALLS.getStreamFromFD(fd);
      assert(!flags);
      if (old.fd === newfd) return -28;
      // Check newfd is within range of valid open file descriptors.
      if (newfd < 0 || newfd >= FS.MAX_OPEN_FDS) return -8;
      var existing = FS.getStream(newfd);
      if (existing) FS.close(existing);
      return FS.dupStream(old, newfd).fd;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  }

  
  function ___syscall_faccessat(dirfd, path, amode, flags) {
    path = bigintToI53Checked(path);
  
    
  try {
  
      path = SYSCALLS.getStr(path);
      assert(flags === 0 || flags == 512);
      path = SYSCALLS.calculateAt(dirfd, path);
      if (amode & ~7) {
        // need a valid mode
        return -28;
      }
      var lookup = FS.lookupPath(path, { follow: true });
      var node = lookup.node;
      if (!node) {
        return -44;
      }
      var perms = '';
      if (amode & 4) perms += 'r';
      if (amode & 2) perms += 'w';
      if (amode & 1) perms += 'x';
      if (perms /* otherwise, they've just passed F_OK */ && FS.nodePermissions(node, perms)) {
        return -2;
      }
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function ___syscall_fallocate(fd, mode, offset, len) {
    offset = bigintToI53Checked(offset);
    len = bigintToI53Checked(len);
  
    
  try {
  
      if (isNaN(offset)) return 61;
      var stream = SYSCALLS.getStreamFromFD(fd)
      assert(mode === 0);
      FS.allocate(stream, offset, len);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  function ___syscall_fchmod(fd, mode) {
  try {
  
      FS.fchmod(fd, mode);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  }

  
  function ___syscall_fchmodat2(dirfd, path, mode, flags) {
    path = bigintToI53Checked(path);
  
    
  try {
  
      var nofollow = flags & 256;
      path = SYSCALLS.getStr(path);
      path = SYSCALLS.calculateAt(dirfd, path);
      FS.chmod(path, mode, nofollow);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  function ___syscall_fchown32(fd, owner, group) {
  try {
  
      FS.fchown(fd, owner, group);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  }

  
  function ___syscall_fchownat(dirfd, path, owner, group, flags) {
    path = bigintToI53Checked(path);
  
    
  try {
  
      path = SYSCALLS.getStr(path);
      var nofollow = flags & 256;
      flags = flags & (~256);
      assert(flags === 0);
      path = SYSCALLS.calculateAt(dirfd, path);
      (nofollow ? FS.lchown : FS.chown)(path, owner, group);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  var syscallGetVarargP = () => {
      assert(SYSCALLS.varargs != undefined);
      var ret = Number(HEAPU64[((SYSCALLS.varargs)/8)]);
      SYSCALLS.varargs += 8;
      return ret;
    };
  
  var syscallGetVarargI = () => {
      assert(SYSCALLS.varargs != undefined);
      // the `+` prepended here is necessary to convince the JSCompiler that varargs is indeed a number.
      var ret = HEAP32[((+SYSCALLS.varargs)/4)];
      SYSCALLS.varargs += 4;
      return ret;
    };
  
  
  function ___syscall_fcntl64(fd, cmd, varargs) {
    varargs = bigintToI53Checked(varargs);
  
    
  SYSCALLS.varargs = varargs;
  try {
  
      var stream = SYSCALLS.getStreamFromFD(fd);
      switch (cmd) {
        case 0: {
          var arg = syscallGetVarargI();
          if (arg < 0) {
            return -28;
          }
          while (FS.streams[arg]) {
            arg++;
          }
          var newStream;
          newStream = FS.dupStream(stream, arg);
          return newStream.fd;
        }
        case 1:
        case 2:
          return 0;  // FD_CLOEXEC makes no sense for a single process.
        case 3:
          return stream.flags;
        case 4: {
          var arg = syscallGetVarargI();
          stream.flags |= arg;
          return 0;
        }
        case 5: {
          var arg = syscallGetVarargP();
          var offset = 0;
          // We're always unlocked.
          HEAP16[(((arg)+(offset))/2)] = 2;
          return 0;
        }
        case 6:
        case 7:
          return 0; // Pretend that the locking is successful.
      }
      return -28;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function ___syscall_fstat64(fd, buf) {
    buf = bigintToI53Checked(buf);
  
    
  try {
  
      var stream = SYSCALLS.getStreamFromFD(fd);
      return SYSCALLS.doStat(FS.stat, stream.path, buf);
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  function ___syscall_ftruncate64(fd, length) {
    length = bigintToI53Checked(length);
  
    
  try {
  
      if (isNaN(length)) return 61;
      FS.ftruncate(fd, length);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  var stringToUTF8 = (str, outPtr, maxBytesToWrite) => {
      assert(typeof maxBytesToWrite == 'number', 'stringToUTF8(str, outPtr, maxBytesToWrite) is missing the third parameter that specifies the length of the output buffer!');
      return stringToUTF8Array(str, HEAPU8, outPtr, maxBytesToWrite);
    };
  
  function ___syscall_getcwd(buf, size) {
    buf = bigintToI53Checked(buf);
    size = bigintToI53Checked(size);
  
    
  try {
  
      if (size === 0) return -28;
      var cwd = FS.cwd();
      var cwdLengthInBytes = lengthBytesUTF8(cwd) + 1;
      if (size < cwdLengthInBytes) return -68;
      stringToUTF8(cwd, buf, size);
      return cwdLengthInBytes;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  function ___syscall_getdents64(fd, dirp, count) {
    dirp = bigintToI53Checked(dirp);
    count = bigintToI53Checked(count);
  
    
  try {
  
      var stream = SYSCALLS.getStreamFromFD(fd)
      stream.getdents ||= FS.readdir(stream.path);
  
      var struct_size = 280;
      var pos = 0;
      var off = FS.llseek(stream, 0, 1);
  
      var startIdx = Math.floor(off / struct_size);
      var endIdx = Math.min(stream.getdents.length, startIdx + Math.floor(count/struct_size))
      for (var idx = startIdx; idx < endIdx; idx++) {
        var id;
        var type;
        var name = stream.getdents[idx];
        if (name === '.') {
          id = stream.node.id;
          type = 4; // DT_DIR
        }
        else if (name === '..') {
          var lookup = FS.lookupPath(stream.path, { parent: true });
          id = lookup.node.id;
          type = 4; // DT_DIR
        }
        else {
          var child;
          try {
            child = FS.lookupNode(stream.node, name);
          } catch (e) {
            // If the entry is not a directory, file, or symlink, nodefs
            // lookupNode will raise EINVAL. Skip these and continue.
            if (e?.errno === 28) {
              continue;
            }
            throw e;
          }
          id = child.id;
          type = FS.isChrdev(child.mode) ? 2 :  // DT_CHR, character device.
                 FS.isDir(child.mode) ? 4 :     // DT_DIR, directory.
                 FS.isLink(child.mode) ? 10 :   // DT_LNK, symbolic link.
                 8;                             // DT_REG, regular file.
        }
        assert(id);
        HEAP64[((dirp + pos)/8)] = BigInt(id);
        HEAP64[(((dirp + pos)+(8))/8)] = BigInt((idx + 1) * struct_size);
        HEAP16[(((dirp + pos)+(16))/2)] = 280;
        HEAP8[(dirp + pos)+(18)] = type;
        stringToUTF8(name, dirp + pos + 19, 256);
        pos += struct_size;
      }
      FS.llseek(stream, idx * struct_size, 0);
      return pos;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  
  function ___syscall_getpeername(fd, addr, addrlen, d1, d2, d3) {
    addr = bigintToI53Checked(addr);
    addrlen = bigintToI53Checked(addrlen);
  
    
  try {
  
      var sock = getSocketFromFD(fd);
      if (!sock.daddr) {
        return -53; // The socket is not connected.
      }
      var errno = writeSockaddr(addr, sock.family, DNS.lookup_name(sock.daddr), sock.dport, addrlen);
      assert(!errno);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  
  function ___syscall_getsockname(fd, addr, addrlen, d1, d2, d3) {
    addr = bigintToI53Checked(addr);
    addrlen = bigintToI53Checked(addrlen);
  
    
  try {
  
      var sock = getSocketFromFD(fd);
      // TODO: sock.saddr should never be undefined, see TODO in websocket_sock_ops.getname
      var errno = writeSockaddr(addr, sock.family, DNS.lookup_name(sock.saddr || '0.0.0.0'), sock.sport, addrlen);
      assert(!errno);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function ___syscall_getsockopt(fd, level, optname, optval, optlen, d1) {
    optval = bigintToI53Checked(optval);
    optlen = bigintToI53Checked(optlen);
  
    
  try {
  
      var sock = getSocketFromFD(fd);
      // Minimal getsockopt aimed at resolving https://github.com/emscripten-core/emscripten/issues/2211
      // so only supports SOL_SOCKET with SO_ERROR.
      if (level === 1) {
        if (optname === 4) {
          HEAP32[((optval)/4)] = sock.error;
          HEAP32[((optlen)/4)] = 4;
          sock.error = null; // Clear the error (The SO_ERROR option obtains and then clears this field).
          return 0;
        }
      }
      return -50; // The option is unknown at the level indicated.
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  function ___syscall_ioctl(fd, op, varargs) {
    varargs = bigintToI53Checked(varargs);
  
    
  SYSCALLS.varargs = varargs;
  try {
  
      var stream = SYSCALLS.getStreamFromFD(fd);
      switch (op) {
        case 21509: {
          if (!stream.tty) return -59;
          return 0;
        }
        case 21505: {
          if (!stream.tty) return -59;
          if (stream.tty.ops.ioctl_tcgets) {
            var termios = stream.tty.ops.ioctl_tcgets(stream);
            var argp = syscallGetVarargP();
            HEAP32[((argp)/4)] = termios.c_iflag || 0;
            HEAP32[(((argp)+(4))/4)] = termios.c_oflag || 0;
            HEAP32[(((argp)+(8))/4)] = termios.c_cflag || 0;
            HEAP32[(((argp)+(12))/4)] = termios.c_lflag || 0;
            for (var i = 0; i < 32; i++) {
              HEAP8[(argp + i)+(17)] = termios.c_cc[i] || 0;
            }
            return 0;
          }
          return 0;
        }
        case 21510:
        case 21511:
        case 21512: {
          if (!stream.tty) return -59;
          return 0; // no-op, not actually adjusting terminal settings
        }
        case 21506:
        case 21507:
        case 21508: {
          if (!stream.tty) return -59;
          if (stream.tty.ops.ioctl_tcsets) {
            var argp = syscallGetVarargP();
            var c_iflag = HEAP32[((argp)/4)];
            var c_oflag = HEAP32[(((argp)+(4))/4)];
            var c_cflag = HEAP32[(((argp)+(8))/4)];
            var c_lflag = HEAP32[(((argp)+(12))/4)];
            var c_cc = []
            for (var i = 0; i < 32; i++) {
              c_cc.push(HEAP8[(argp + i)+(17)]);
            }
            return stream.tty.ops.ioctl_tcsets(stream.tty, op, { c_iflag, c_oflag, c_cflag, c_lflag, c_cc });
          }
          return 0; // no-op, not actually adjusting terminal settings
        }
        case 21519: {
          if (!stream.tty) return -59;
          var argp = syscallGetVarargP();
          HEAP32[((argp)/4)] = 0;
          return 0;
        }
        case 21520: {
          if (!stream.tty) return -59;
          return -28; // not supported
        }
        case 21531: {
          var argp = syscallGetVarargP();
          return FS.ioctl(stream, op, argp);
        }
        case 21523: {
          // TODO: in theory we should write to the winsize struct that gets
          // passed in, but for now musl doesn't read anything on it
          if (!stream.tty) return -59;
          if (stream.tty.ops.ioctl_tiocgwinsz) {
            var winsize = stream.tty.ops.ioctl_tiocgwinsz(stream.tty);
            var argp = syscallGetVarargP();
            HEAP16[((argp)/2)] = winsize[0];
            HEAP16[(((argp)+(2))/2)] = winsize[1];
          }
          return 0;
        }
        case 21524: {
          // TODO: technically, this ioctl call should change the window size.
          // but, since emscripten doesn't have any concept of a terminal window
          // yet, we'll just silently throw it away as we do TIOCGWINSZ
          if (!stream.tty) return -59;
          return 0;
        }
        case 21515: {
          if (!stream.tty) return -59;
          return 0;
        }
        default: return -28; // not supported
      }
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  function ___syscall_listen(fd, backlog) {
  try {
  
      var sock = getSocketFromFD(fd);
      sock.sock_ops.listen(sock, backlog);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  }

  
  function ___syscall_lstat64(path, buf) {
    path = bigintToI53Checked(path);
    buf = bigintToI53Checked(buf);
  
    
  try {
  
      path = SYSCALLS.getStr(path);
      return SYSCALLS.doStat(FS.lstat, path, buf);
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function ___syscall_mkdirat(dirfd, path, mode) {
    path = bigintToI53Checked(path);
  
    
  try {
  
      path = SYSCALLS.getStr(path);
      path = SYSCALLS.calculateAt(dirfd, path);
      FS.mkdir(path, mode, 0);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function ___syscall_newfstatat(dirfd, path, buf, flags) {
    path = bigintToI53Checked(path);
    buf = bigintToI53Checked(buf);
  
    
  try {
  
      path = SYSCALLS.getStr(path);
      var nofollow = flags & 256;
      var allowEmpty = flags & 4096;
      flags = flags & (~6400);
      assert(!flags, `unknown flags in __syscall_newfstatat: ${flags}`);
      path = SYSCALLS.calculateAt(dirfd, path, allowEmpty);
      return SYSCALLS.doStat(nofollow ? FS.lstat : FS.stat, path, buf);
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  function ___syscall_openat(dirfd, path, flags, varargs) {
    path = bigintToI53Checked(path);
    varargs = bigintToI53Checked(varargs);
  
    
  SYSCALLS.varargs = varargs;
  try {
  
      path = SYSCALLS.getStr(path);
      path = SYSCALLS.calculateAt(dirfd, path);
      var mode = varargs ? syscallGetVarargI() : 0;
      return FS.open(path, flags, mode).fd;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  var PIPEFS = {
  BUCKET_BUFFER_SIZE:8192,
  mount(mount) {
        // Do not pollute the real root directory or its child nodes with pipes
        // Looks like it is OK to create another pseudo-root node not linked to the FS.root hierarchy this way
        return FS.createNode(null, '/', 16384 | 0o777, 0);
      },
  createPipe() {
        var pipe = {
          buckets: [],
          // refcnt 2 because pipe has a read end and a write end. We need to be
          // able to read from the read end after write end is closed.
          refcnt : 2,
        };
  
        pipe.buckets.push({
          buffer: new Uint8Array(PIPEFS.BUCKET_BUFFER_SIZE),
          offset: 0,
          roffset: 0
        });
  
        var rName = PIPEFS.nextname();
        var wName = PIPEFS.nextname();
        var rNode = FS.createNode(PIPEFS.root, rName, 4096, 0);
        var wNode = FS.createNode(PIPEFS.root, wName, 4096, 0);
  
        rNode.pipe = pipe;
        wNode.pipe = pipe;
  
        var readableStream = FS.createStream({
          path: rName,
          node: rNode,
          flags: 0,
          seekable: false,
          stream_ops: PIPEFS.stream_ops
        });
        rNode.stream = readableStream;
  
        var writableStream = FS.createStream({
          path: wName,
          node: wNode,
          flags: 1,
          seekable: false,
          stream_ops: PIPEFS.stream_ops
        });
        wNode.stream = writableStream;
  
        return {
          readable_fd: readableStream.fd,
          writable_fd: writableStream.fd
        };
      },
  stream_ops:{
  poll(stream) {
          var pipe = stream.node.pipe;
  
          if ((stream.flags & 2097155) === 1) {
            return (256 | 4);
          }
          if (pipe.buckets.length > 0) {
            for (var i = 0; i < pipe.buckets.length; i++) {
              var bucket = pipe.buckets[i];
              if (bucket.offset - bucket.roffset > 0) {
                return (64 | 1);
              }
            }
          }
  
          return 0;
        },
  ioctl(stream, request, varargs) {
          return 28;
        },
  fsync(stream) {
          return 28;
        },
  read(stream, buffer, offset, length, position /* ignored */) {
          var pipe = stream.node.pipe;
          var currentLength = 0;
  
          for (var i = 0; i < pipe.buckets.length; i++) {
            var bucket = pipe.buckets[i];
            currentLength += bucket.offset - bucket.roffset;
          }
  
          var data = buffer.subarray(offset, offset + length);
  
          if (length <= 0) {
            return 0;
          }
          if (currentLength == 0) {
            // Behave as if the read end is always non-blocking
            throw new FS.ErrnoError(6);
          }
          var toRead = Math.min(currentLength, length);
  
          var totalRead = toRead;
          var toRemove = 0;
  
          for (var i = 0; i < pipe.buckets.length; i++) {
            var currBucket = pipe.buckets[i];
            var bucketSize = currBucket.offset - currBucket.roffset;
  
            if (toRead <= bucketSize) {
              var tmpSlice = currBucket.buffer.subarray(currBucket.roffset, currBucket.offset);
              if (toRead < bucketSize) {
                tmpSlice = tmpSlice.subarray(0, toRead);
                currBucket.roffset += toRead;
              } else {
                toRemove++;
              }
              data.set(tmpSlice);
              break;
            } else {
              var tmpSlice = currBucket.buffer.subarray(currBucket.roffset, currBucket.offset);
              data.set(tmpSlice);
              data = data.subarray(tmpSlice.byteLength);
              toRead -= tmpSlice.byteLength;
              toRemove++;
            }
          }
  
          if (toRemove && toRemove == pipe.buckets.length) {
            // Do not generate excessive garbage in use cases such as
            // write several bytes, read everything, write several bytes, read everything...
            toRemove--;
            pipe.buckets[toRemove].offset = 0;
            pipe.buckets[toRemove].roffset = 0;
          }
  
          pipe.buckets.splice(0, toRemove);
  
          return totalRead;
        },
  write(stream, buffer, offset, length, position /* ignored */) {
          var pipe = stream.node.pipe;
  
          var data = buffer.subarray(offset, offset + length);
  
          var dataLen = data.byteLength;
          if (dataLen <= 0) {
            return 0;
          }
  
          var currBucket = null;
  
          if (pipe.buckets.length == 0) {
            currBucket = {
              buffer: new Uint8Array(PIPEFS.BUCKET_BUFFER_SIZE),
              offset: 0,
              roffset: 0
            };
            pipe.buckets.push(currBucket);
          } else {
            currBucket = pipe.buckets[pipe.buckets.length - 1];
          }
  
          assert(currBucket.offset <= PIPEFS.BUCKET_BUFFER_SIZE);
  
          var freeBytesInCurrBuffer = PIPEFS.BUCKET_BUFFER_SIZE - currBucket.offset;
          if (freeBytesInCurrBuffer >= dataLen) {
            currBucket.buffer.set(data, currBucket.offset);
            currBucket.offset += dataLen;
            return dataLen;
          } else if (freeBytesInCurrBuffer > 0) {
            currBucket.buffer.set(data.subarray(0, freeBytesInCurrBuffer), currBucket.offset);
            currBucket.offset += freeBytesInCurrBuffer;
            data = data.subarray(freeBytesInCurrBuffer, data.byteLength);
          }
  
          var numBuckets = (data.byteLength / PIPEFS.BUCKET_BUFFER_SIZE) | 0;
          var remElements = data.byteLength % PIPEFS.BUCKET_BUFFER_SIZE;
  
          for (var i = 0; i < numBuckets; i++) {
            var newBucket = {
              buffer: new Uint8Array(PIPEFS.BUCKET_BUFFER_SIZE),
              offset: PIPEFS.BUCKET_BUFFER_SIZE,
              roffset: 0
            };
            pipe.buckets.push(newBucket);
            newBucket.buffer.set(data.subarray(0, PIPEFS.BUCKET_BUFFER_SIZE));
            data = data.subarray(PIPEFS.BUCKET_BUFFER_SIZE, data.byteLength);
          }
  
          if (remElements > 0) {
            var newBucket = {
              buffer: new Uint8Array(PIPEFS.BUCKET_BUFFER_SIZE),
              offset: data.byteLength,
              roffset: 0
            };
            pipe.buckets.push(newBucket);
            newBucket.buffer.set(data);
          }
  
          return dataLen;
        },
  close(stream) {
          var pipe = stream.node.pipe;
          pipe.refcnt--;
          if (pipe.refcnt === 0) {
            pipe.buckets = null;
          }
        },
  },
  nextname() {
        if (!PIPEFS.nextname.current) {
          PIPEFS.nextname.current = 0;
        }
        return 'pipe[' + (PIPEFS.nextname.current++) + ']';
      },
  };
  
  function ___syscall_pipe(fdPtr) {
    fdPtr = bigintToI53Checked(fdPtr);
  
    
  try {
  
      if (fdPtr == 0) {
        throw new FS.ErrnoError(21);
      }
  
      var res = PIPEFS.createPipe();
  
      HEAP32[((fdPtr)/4)] = res.readable_fd;
      HEAP32[(((fdPtr)+(4))/4)] = res.writable_fd;
  
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function ___syscall_poll(fds, nfds, timeout) {
    fds = bigintToI53Checked(fds);
  
    
  try {
  
      var nonzero = 0;
      for (var i = 0; i < nfds; i++) {
        var pollfd = fds + 8 * i;
        var fd = HEAP32[((pollfd)/4)];
        var events = HEAP16[(((pollfd)+(4))/2)];
        var mask = 32;
        var stream = FS.getStream(fd);
        if (stream) {
          mask = SYSCALLS.DEFAULT_POLLMASK;
          if (stream.stream_ops.poll) {
            mask = stream.stream_ops.poll(stream, -1);
          }
        }
        mask &= events | 8 | 16;
        if (mask) nonzero++;
        HEAP16[(((pollfd)+(6))/2)] = mask;
      }
      return nonzero;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  
  function ___syscall_readlinkat(dirfd, path, buf, bufsize) {
    path = bigintToI53Checked(path);
    buf = bigintToI53Checked(buf);
    bufsize = bigintToI53Checked(bufsize);
  
    
  try {
  
      path = SYSCALLS.getStr(path);
      path = SYSCALLS.calculateAt(dirfd, path);
      if (bufsize <= 0) return -28;
      var ret = FS.readlink(path);
  
      var len = Math.min(bufsize, lengthBytesUTF8(ret));
      var endChar = HEAP8[buf+len];
      stringToUTF8(ret, buf, bufsize+1);
      // readlink is one of the rare functions that write out a C string, but does never append a null to the output buffer(!)
      // stringToUTF8() always appends a null byte, so restore the character under the null byte after the write.
      HEAP8[buf+len] = endChar;
      return len;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  
  function ___syscall_recvfrom(fd, buf, len, flags, addr, addrlen) {
    buf = bigintToI53Checked(buf);
    len = bigintToI53Checked(len);
    addr = bigintToI53Checked(addr);
    addrlen = bigintToI53Checked(addrlen);
  
    
  try {
  
      var sock = getSocketFromFD(fd);
      var msg = sock.sock_ops.recvmsg(sock, len);
      if (!msg) return 0; // socket is closed
      if (addr) {
        var errno = writeSockaddr(addr, sock.family, DNS.lookup_name(msg.addr), msg.port, addrlen);
        assert(!errno);
      }
      HEAPU8.set(msg.buffer, buf);
      return msg.buffer.byteLength;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  
  function ___syscall_recvmsg(fd, message, flags, d1, d2, d3) {
    message = bigintToI53Checked(message);
  
    
  try {
  
      var sock = getSocketFromFD(fd);
      var iov = HEAPU64[(((message)+(16))/8)];
      var num = HEAP32[(((message)+(24))/4)];
      // get the total amount of data we can read across all arrays
      var total = 0;
      for (var i = 0; i < num; i++) {
        total += HEAP32[(((iov)+((16 * i) + 8))/4)];
      }
      // try to read total data
      var msg = sock.sock_ops.recvmsg(sock, total);
      if (!msg) return 0; // socket is closed
  
      // TODO honor flags:
      // MSG_OOB
      // Requests out-of-band data. The significance and semantics of out-of-band data are protocol-specific.
      // MSG_PEEK
      // Peeks at the incoming message.
      // MSG_WAITALL
      // Requests that the function block until the full amount of data requested can be returned. The function may return a smaller amount of data if a signal is caught, if the connection is terminated, if MSG_PEEK was specified, or if an error is pending for the socket.
  
      // write the source address out
      var name = Number(HEAPU64[((message)/8)]);
      if (name) {
        var errno = writeSockaddr(name, sock.family, DNS.lookup_name(msg.addr), msg.port);
        assert(!errno);
      }
      // write the buffer out to the scatter-gather arrays
      var bytesRead = 0;
      var bytesRemaining = msg.buffer.byteLength;
      for (var i = 0; bytesRemaining > 0 && i < num; i++) {
        var iovbase = HEAPU64[(((iov)+((16 * i) + 0))/8)];
        var iovlen = HEAP32[(((iov)+((16 * i) + 8))/4)];
        if (!iovlen) {
          continue;
        }
        var length = Math.min(iovlen, bytesRemaining);
        var buf = msg.buffer.subarray(bytesRead, bytesRead + length);
        HEAPU8.set(buf, iovbase + bytesRead);
        bytesRead += length;
        bytesRemaining -= length;
      }
  
      // TODO set msghdr.msg_flags
      // MSG_EOR
      // End of record was received (if supported by the protocol).
      // MSG_OOB
      // Out-of-band data was received.
      // MSG_TRUNC
      // Normal data was truncated.
      // MSG_CTRUNC
  
      return bytesRead;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function ___syscall_renameat(olddirfd, oldpath, newdirfd, newpath) {
    oldpath = bigintToI53Checked(oldpath);
    newpath = bigintToI53Checked(newpath);
  
    
  try {
  
      oldpath = SYSCALLS.getStr(oldpath);
      newpath = SYSCALLS.getStr(newpath);
      oldpath = SYSCALLS.calculateAt(olddirfd, oldpath);
      newpath = SYSCALLS.calculateAt(newdirfd, newpath);
      FS.rename(oldpath, newpath);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function ___syscall_rmdir(path) {
    path = bigintToI53Checked(path);
  
    
  try {
  
      path = SYSCALLS.getStr(path);
      FS.rmdir(path);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  
  function ___syscall_sendmsg(fd, message, flags, d1, d2, d3) {
    message = bigintToI53Checked(message);
    d1 = bigintToI53Checked(d1);
    d2 = bigintToI53Checked(d2);
  
    
  try {
  
      var sock = getSocketFromFD(fd);
      var iov = Number(HEAPU64[(((message)+(16))/8)]);
      var num = HEAP32[(((message)+(24))/4)];
      // read the address and port to send to
      var addr, port;
      var name = Number(HEAPU64[((message)/8)]);
      var namelen = HEAP32[(((message)+(8))/4)];
      if (name) {
        var info = getSocketAddress(name, namelen);
        port = info.port;
        addr = info.addr;
      }
      // concatenate scatter-gather arrays into one message buffer
      var total = 0;
      for (var i = 0; i < num; i++) {
        total += HEAP32[(((iov)+((16 * i) + 8))/4)];
      }
      var view = new Uint8Array(total);
      var offset = 0;
      for (var i = 0; i < num; i++) {
        var iovbase = HEAPU64[(((iov)+((16 * i) + 0))/8)];
        var iovlen = HEAP32[(((iov)+((16 * i) + 8))/4)];
        for (var j = 0; j < iovlen; j++) {
          view[offset++] = HEAP8[(iovbase)+(j)];
        }
      }
      // write the buffer
      return sock.sock_ops.sendmsg(sock, view, 0, total, addr, port);
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  function ___syscall_sendto(fd, message, length, flags, addr, addr_len) {
    message = bigintToI53Checked(message);
    length = bigintToI53Checked(length);
    addr = bigintToI53Checked(addr);
    addr_len = bigintToI53Checked(addr_len);
  
    
  try {
  
      var sock = getSocketFromFD(fd);
      if (!addr) {
        // send, no address provided
        return FS.write(sock.stream, HEAP8, message, length);
      }
      var dest = getSocketAddress(addr, addr_len);
      // sendto an address
      return sock.sock_ops.sendmsg(sock, HEAP8, message, length, dest.addr, dest.port);
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  function ___syscall_socket(domain, type, protocol) {
  try {
  
      var sock = SOCKFS.createSocket(domain, type, protocol);
      assert(sock.stream.fd < 64); // XXX ? select() assumes socket fd values are in 0..63
      return sock.stream.fd;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  }

  
  function ___syscall_stat64(path, buf) {
    path = bigintToI53Checked(path);
    buf = bigintToI53Checked(buf);
  
    
  try {
  
      path = SYSCALLS.getStr(path);
      return SYSCALLS.doStat(FS.stat, path, buf);
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function ___syscall_statfs64(path, size, buf) {
    path = bigintToI53Checked(path);
    size = bigintToI53Checked(size);
    buf = bigintToI53Checked(buf);
  
    
  try {
  
      assert(size === 104);
      var stats = FS.statfs(SYSCALLS.getStr(path));
      HEAP32[(((buf)+(8))/4)] = stats.bsize;
      HEAP32[(((buf)+(56))/4)] = stats.bsize;
      HEAP32[(((buf)+(16))/4)] = stats.blocks;
      HEAP32[(((buf)+(20))/4)] = stats.bfree;
      HEAP32[(((buf)+(24))/4)] = stats.bavail;
      HEAP32[(((buf)+(28))/4)] = stats.files;
      HEAP32[(((buf)+(32))/4)] = stats.ffree;
      HEAP32[(((buf)+(36))/4)] = stats.fsid;
      HEAP32[(((buf)+(64))/4)] = stats.flags;  // ST_NOSUID
      HEAP32[(((buf)+(48))/4)] = stats.namelen;
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function ___syscall_symlinkat(target, dirfd, linkpath) {
    target = bigintToI53Checked(target);
    linkpath = bigintToI53Checked(linkpath);
  
    
  try {
  
      target = SYSCALLS.getStr(target);
      linkpath = SYSCALLS.getStr(linkpath);
      linkpath = SYSCALLS.calculateAt(dirfd, linkpath);
      FS.symlink(target, linkpath);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function ___syscall_unlinkat(dirfd, path, flags) {
    path = bigintToI53Checked(path);
  
    
  try {
  
      path = SYSCALLS.getStr(path);
      path = SYSCALLS.calculateAt(dirfd, path);
      if (flags === 0) {
        FS.unlink(path);
      } else if (flags === 512) {
        FS.rmdir(path);
      } else {
        abort('Invalid flags passed to unlinkat');
      }
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  var readI53FromI64 = (ptr) => {
      return HEAPU32[((ptr)/4)] + HEAP32[(((ptr)+(4))/4)] * 4294967296;
    };
  
  
  function ___syscall_utimensat(dirfd, path, times, flags) {
    path = bigintToI53Checked(path);
    times = bigintToI53Checked(times);
  
    
  try {
  
      path = SYSCALLS.getStr(path);
      assert(flags === 0);
      path = SYSCALLS.calculateAt(dirfd, path, true);
      var now = Date.now(), atime, mtime;
      if (!times) {
        atime = now;
        mtime = now;
      } else {
        var seconds = readI53FromI64(times);
        var nanoseconds = HEAP32[(((times)+(8))/4)];
        if (nanoseconds == 1073741823) {
          atime = now;
        } else if (nanoseconds == 1073741822) {
          atime = null;
        } else {
          atime = (seconds*1000) + (nanoseconds/(1000*1000));
        }
        times += 16;
        seconds = readI53FromI64(times);
        nanoseconds = HEAP32[(((times)+(8))/4)];
        if (nanoseconds == 1073741823) {
          mtime = now;
        } else if (nanoseconds == 1073741822) {
          mtime = null;
        } else {
          mtime = (seconds*1000) + (nanoseconds/(1000*1000));
        }
      }
      // null here means UTIME_OMIT was passed. If both were set to UTIME_OMIT then
      // we can skip the call completely.
      if ((mtime ?? atime) !== null) {
        FS.utime(path, atime, mtime);
      }
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  var __abort_js = () =>
      abort('native code called abort()');

  
  
  
  
  function __emscripten_lookup_name(name) {
    name = bigintToI53Checked(name);
  
    
      // uint32_t _emscripten_lookup_name(const char *name);
      var nameString = UTF8ToString(name);
      return inetPton4(DNS.lookup_name(nameString));
    ;
  }

  var runtimeKeepaliveCounter = 0;
  var __emscripten_runtime_keepalive_clear = () => {
      noExitRuntime = false;
      runtimeKeepaliveCounter = 0;
    };

  var __emscripten_throw_longjmp = () => {
      throw Infinity;
    };

  function __gmtime_js(time, tmPtr) {
    time = bigintToI53Checked(time);
    tmPtr = bigintToI53Checked(tmPtr);
  
    
      var date = new Date(time * 1000);
      HEAP32[((tmPtr)/4)] = date.getUTCSeconds();
      HEAP32[(((tmPtr)+(4))/4)] = date.getUTCMinutes();
      HEAP32[(((tmPtr)+(8))/4)] = date.getUTCHours();
      HEAP32[(((tmPtr)+(12))/4)] = date.getUTCDate();
      HEAP32[(((tmPtr)+(16))/4)] = date.getUTCMonth();
      HEAP32[(((tmPtr)+(20))/4)] = date.getUTCFullYear()-1900;
      HEAP32[(((tmPtr)+(24))/4)] = date.getUTCDay();
      var start = Date.UTC(date.getUTCFullYear(), 0, 1, 0, 0, 0, 0);
      var yday = ((date.getTime() - start) / (1000 * 60 * 60 * 24))|0;
      HEAP32[(((tmPtr)+(28))/4)] = yday;
    ;
  }

  var isLeapYear = (year) => year%4 === 0 && (year%100 !== 0 || year%400 === 0);
  
  var MONTH_DAYS_LEAP_CUMULATIVE = [0,31,60,91,121,152,182,213,244,274,305,335];
  
  var MONTH_DAYS_REGULAR_CUMULATIVE = [0,31,59,90,120,151,181,212,243,273,304,334];
  var ydayFromDate = (date) => {
      var leap = isLeapYear(date.getFullYear());
      var monthDaysCumulative = (leap ? MONTH_DAYS_LEAP_CUMULATIVE : MONTH_DAYS_REGULAR_CUMULATIVE);
      var yday = monthDaysCumulative[date.getMonth()] + date.getDate() - 1; // -1 since it's days since Jan 1
  
      return yday;
    };
  
  function __localtime_js(time, tmPtr) {
    time = bigintToI53Checked(time);
    tmPtr = bigintToI53Checked(tmPtr);
  
    
      var date = new Date(time*1000);
      HEAP32[((tmPtr)/4)] = date.getSeconds();
      HEAP32[(((tmPtr)+(4))/4)] = date.getMinutes();
      HEAP32[(((tmPtr)+(8))/4)] = date.getHours();
      HEAP32[(((tmPtr)+(12))/4)] = date.getDate();
      HEAP32[(((tmPtr)+(16))/4)] = date.getMonth();
      HEAP32[(((tmPtr)+(20))/4)] = date.getFullYear()-1900;
      HEAP32[(((tmPtr)+(24))/4)] = date.getDay();
  
      var yday = ydayFromDate(date)|0;
      HEAP32[(((tmPtr)+(28))/4)] = yday;
      HEAP64[(((tmPtr)+(40))/8)] = BigInt(-(date.getTimezoneOffset() * 60));
  
      // Attention: DST is in December in South, and some regions don't have DST at all.
      var start = new Date(date.getFullYear(), 0, 1);
      var summerOffset = new Date(date.getFullYear(), 6, 1).getTimezoneOffset();
      var winterOffset = start.getTimezoneOffset();
      var dst = (summerOffset != winterOffset && date.getTimezoneOffset() == Math.min(winterOffset, summerOffset))|0;
      HEAP32[(((tmPtr)+(32))/4)] = dst;
    ;
  }

  
  var __mktime_js = function(tmPtr) {
    tmPtr = bigintToI53Checked(tmPtr);
  
    var ret = (() => { 
      var date = new Date(HEAP32[(((tmPtr)+(20))/4)] + 1900,
                          HEAP32[(((tmPtr)+(16))/4)],
                          HEAP32[(((tmPtr)+(12))/4)],
                          HEAP32[(((tmPtr)+(8))/4)],
                          HEAP32[(((tmPtr)+(4))/4)],
                          HEAP32[((tmPtr)/4)],
                          0);
  
      // There's an ambiguous hour when the time goes back; the tm_isdst field is
      // used to disambiguate it.  Date() basically guesses, so we fix it up if it
      // guessed wrong, or fill in tm_isdst with the guess if it's -1.
      var dst = HEAP32[(((tmPtr)+(32))/4)];
      var guessedOffset = date.getTimezoneOffset();
      var start = new Date(date.getFullYear(), 0, 1);
      var summerOffset = new Date(date.getFullYear(), 6, 1).getTimezoneOffset();
      var winterOffset = start.getTimezoneOffset();
      var dstOffset = Math.min(winterOffset, summerOffset); // DST is in December in South
      if (dst < 0) {
        // Attention: some regions don't have DST at all.
        HEAP32[(((tmPtr)+(32))/4)] = Number(summerOffset != winterOffset && dstOffset == guessedOffset);
      } else if ((dst > 0) != (dstOffset == guessedOffset)) {
        var nonDstOffset = Math.max(winterOffset, summerOffset);
        var trueOffset = dst > 0 ? dstOffset : nonDstOffset;
        // Don't try setMinutes(date.getMinutes() + ...) -- it's messed up.
        date.setTime(date.getTime() + (trueOffset - guessedOffset)*60000);
      }
  
      HEAP32[(((tmPtr)+(24))/4)] = date.getDay();
      var yday = ydayFromDate(date)|0;
      HEAP32[(((tmPtr)+(28))/4)] = yday;
      // To match expected behavior, update fields from date
      HEAP32[((tmPtr)/4)] = date.getSeconds();
      HEAP32[(((tmPtr)+(4))/4)] = date.getMinutes();
      HEAP32[(((tmPtr)+(8))/4)] = date.getHours();
      HEAP32[(((tmPtr)+(12))/4)] = date.getDate();
      HEAP32[(((tmPtr)+(16))/4)] = date.getMonth();
      HEAP32[(((tmPtr)+(20))/4)] = date.getYear();
  
      var timeMs = date.getTime();
      if (isNaN(timeMs)) {
        return -1;
      }
      // Return time in microseconds
      return timeMs / 1000;
     })();
    return BigInt(ret);
  };

  
  
  
  
  
  function __mmap_js(len, prot, flags, fd, offset, allocated, addr) {
    len = bigintToI53Checked(len);
    offset = bigintToI53Checked(offset);
    allocated = bigintToI53Checked(allocated);
    addr = bigintToI53Checked(addr);
  
    
  try {
  
      if (isNaN(offset)) return 61;
      var stream = SYSCALLS.getStreamFromFD(fd);
      var res = FS.mmap(stream, len, offset, prot, flags);
      var ptr = res.ptr;
      HEAP32[((allocated)/4)] = res.allocated;
      HEAPU64[((addr)/8)] = BigInt(ptr);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function __msync_js(addr, len, prot, flags, fd, offset) {
    addr = bigintToI53Checked(addr);
    len = bigintToI53Checked(len);
    offset = bigintToI53Checked(offset);
  
    
  try {
  
      if (isNaN(offset)) return 61;
      SYSCALLS.doMsync(addr, SYSCALLS.getStreamFromFD(fd), len, flags, offset);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  function __munmap_js(addr, len, prot, flags, fd, offset) {
    addr = bigintToI53Checked(addr);
    len = bigintToI53Checked(len);
    offset = bigintToI53Checked(offset);
  
    
  try {
  
      var stream = SYSCALLS.getStreamFromFD(fd);
      if (prot & 2) {
        SYSCALLS.doMsync(addr, stream, len, flags, offset);
      }
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return -e.errno;
  }
  ;
  }

  
  
  var __tzset_js = function(timezone, daylight, std_name, dst_name) {
    timezone = bigintToI53Checked(timezone);
    daylight = bigintToI53Checked(daylight);
    std_name = bigintToI53Checked(std_name);
    dst_name = bigintToI53Checked(dst_name);
  
    
      // TODO: Use (malleable) environment variables instead of system settings.
      var currentYear = new Date().getFullYear();
      var winter = new Date(currentYear, 0, 1);
      var summer = new Date(currentYear, 6, 1);
      var winterOffset = winter.getTimezoneOffset();
      var summerOffset = summer.getTimezoneOffset();
  
      // Local standard timezone offset. Local standard time is not adjusted for
      // daylight savings.  This code uses the fact that getTimezoneOffset returns
      // a greater value during Standard Time versus Daylight Saving Time (DST).
      // Thus it determines the expected output during Standard Time, and it
      // compares whether the output of the given date the same (Standard) or less
      // (DST).
      var stdTimezoneOffset = Math.max(winterOffset, summerOffset);
  
      // timezone is specified as seconds west of UTC ("The external variable
      // `timezone` shall be set to the difference, in seconds, between
      // Coordinated Universal Time (UTC) and local standard time."), the same
      // as returned by stdTimezoneOffset.
      // See http://pubs.opengroup.org/onlinepubs/009695399/functions/tzset.html
      HEAPU64[((timezone)/8)] = BigInt(stdTimezoneOffset * 60);
  
      HEAP32[((daylight)/4)] = Number(winterOffset != summerOffset);
  
      var extractZone = (timezoneOffset) => {
        // Why inverse sign?
        // Read here https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/Date/getTimezoneOffset
        var sign = timezoneOffset >= 0 ? "-" : "+";
  
        var absOffset = Math.abs(timezoneOffset)
        var hours = String(Math.floor(absOffset / 60)).padStart(2, "0");
        var minutes = String(absOffset % 60).padStart(2, "0");
  
        return `UTC${sign}${hours}${minutes}`;
      }
  
      var winterName = extractZone(winterOffset);
      var summerName = extractZone(summerOffset);
      assert(winterName);
      assert(summerName);
      assert(lengthBytesUTF8(winterName) <= 16, `timezone name truncated to fit in TZNAME_MAX (${winterName})`);
      assert(lengthBytesUTF8(summerName) <= 16, `timezone name truncated to fit in TZNAME_MAX (${summerName})`);
      if (summerOffset < winterOffset) {
        // Northern hemisphere
        stringToUTF8(winterName, std_name, 17);
        stringToUTF8(summerName, dst_name, 17);
      } else {
        stringToUTF8(winterName, dst_name, 17);
        stringToUTF8(summerName, std_name, 17);
      }
    ;
  };

  var _emscripten_get_now = () => performance.now();
  
  var _emscripten_date_now = () => Date.now();
  
  var nowIsMonotonic = 1;
  
  var checkWasiClock = (clock_id) => clock_id >= 0 && clock_id <= 3;
  
  function _clock_time_get(clk_id, ignored_precision, ptime) {
    ignored_precision = bigintToI53Checked(ignored_precision);
    ptime = bigintToI53Checked(ptime);
  
    
      if (!checkWasiClock(clk_id)) {
        return 28;
      }
      var now;
      // all wasi clocks but realtime are monotonic
      if (clk_id === 0) {
        now = _emscripten_date_now();
      } else if (nowIsMonotonic) {
        now = _emscripten_get_now();
      } else {
        return 52;
      }
      // "now" is in ms, and wasi times are in ns.
      var nsec = Math.round(now * 1000 * 1000);
      HEAP64[((ptime)/8)] = BigInt(nsec);
      return 0;
    ;
  }

  var readEmAsmArgsArray = [];
  
  var readEmAsmArgs = (sigPtr, buf) => {
      // Nobody should have mutated _readEmAsmArgsArray underneath us to be something else than an array.
      assert(Array.isArray(readEmAsmArgsArray));
      // The input buffer is allocated on the stack, so it must be stack-aligned.
      assert(buf % 16 == 0);
      readEmAsmArgsArray.length = 0;
      var ch;
      // Most arguments are i32s, so shift the buffer pointer so it is a plain
      // index into HEAP32.
      while (ch = HEAPU8[sigPtr++]) {
        var chr = String.fromCharCode(ch);
        var validChars = ['d', 'f', 'i', 'p'];
        // In WASM_BIGINT mode we support passing i64 values as bigint.
        validChars.push('j');
        assert(validChars.includes(chr), `Invalid character ${ch}("${chr}") in readEmAsmArgs! Use only [${validChars}], and do not specify "v" for void return argument.`);
        // Floats are always passed as doubles, so all types except for 'i'
        // are 8 bytes and require alignment.
        var wide = (ch != 105);
        buf += wide && (buf % 8) ? 4 : 0;
        readEmAsmArgsArray.push(
          // Special case for pointers under wasm64 or CAN_ADDRESS_2GB mode.
          ch == 112 ? Number(HEAPU64[((buf)/8)]) :
          ch == 106 ? HEAP64[((buf)/8)] :
          ch == 105 ?
            HEAP32[((buf)/4)] :
            HEAPF64[((buf)/8)]
        );
        buf += wide ? 8 : 4;
      }
      return readEmAsmArgsArray;
    };
  var runMainThreadEmAsm = (emAsmAddr, sigPtr, argbuf, sync) => {
      var args = readEmAsmArgs(sigPtr, argbuf);
      assert(ASM_CONSTS.hasOwnProperty(emAsmAddr), `No EM_ASM constant found at address ${emAsmAddr}.  The loaded WebAssembly file is likely out of sync with the generated JavaScript.`);
      return ASM_CONSTS[emAsmAddr](...args);
    };
  
  function _emscripten_asm_const_async_on_main_thread(emAsmAddr, sigPtr, argbuf) {
    emAsmAddr = bigintToI53Checked(emAsmAddr);
    sigPtr = bigintToI53Checked(sigPtr);
    argbuf = bigintToI53Checked(argbuf);
  
    return runMainThreadEmAsm(emAsmAddr, sigPtr, argbuf, 0);
  }

  var runEmAsmFunction = (code, sigPtr, argbuf) => {
      var args = readEmAsmArgs(sigPtr, argbuf);
      assert(ASM_CONSTS.hasOwnProperty(code), `No EM_ASM constant found at address ${code}.  The loaded WebAssembly file is likely out of sync with the generated JavaScript.`);
      return ASM_CONSTS[code](...args);
    };
  
  function _emscripten_asm_const_double(code, sigPtr, argbuf) {
    code = bigintToI53Checked(code);
    sigPtr = bigintToI53Checked(sigPtr);
    argbuf = bigintToI53Checked(argbuf);
  
    
      return runEmAsmFunction(code, sigPtr, argbuf);
    ;
  }

  
  function _emscripten_asm_const_int(code, sigPtr, argbuf) {
    code = bigintToI53Checked(code);
    sigPtr = bigintToI53Checked(sigPtr);
    argbuf = bigintToI53Checked(argbuf);
  
    
      return runEmAsmFunction(code, sigPtr, argbuf);
    ;
  }

  
  function _emscripten_asm_const_int_sync_on_main_thread(emAsmAddr, sigPtr, argbuf) {
    emAsmAddr = bigintToI53Checked(emAsmAddr);
    sigPtr = bigintToI53Checked(sigPtr);
    argbuf = bigintToI53Checked(argbuf);
  
    return runMainThreadEmAsm(emAsmAddr, sigPtr, argbuf, 1);
  }

  
  function _emscripten_console_log(str) {
    str = bigintToI53Checked(str);
  
    
      assert(typeof str == 'number');
      console.log(UTF8ToString(str));
    ;
  }


  
  function _emscripten_err(str) {
    str = bigintToI53Checked(str);
  
    return err(UTF8ToString(str));
  }

  var runAndAbortIfError = (func) => {
      try {
        return func();
      } catch (e) {
        abort(e);
      }
    };
  
  var handleException = (e) => {
      // Certain exception types we do not treat as errors since they are used for
      // internal control flow.
      // 1. ExitStatus, which is thrown by exit()
      // 2. "unwind", which is thrown by emscripten_unwind_to_js_event_loop() and others
      //    that wish to return to JS event loop.
      if (e instanceof ExitStatus || e == 'unwind') {
        return EXITSTATUS;
      }
      checkStackCookie();
      if (e instanceof WebAssembly.RuntimeError) {
        if (_emscripten_stack_get_current() <= 0) {
          err('Stack overflow detected.  You can try increasing -sSTACK_SIZE (currently set to 65536)');
        }
      }
      quit_(1, e);
    };
  
  
  var keepRuntimeAlive = () => noExitRuntime || runtimeKeepaliveCounter > 0;
  var _proc_exit = (code) => {
      EXITSTATUS = code;
      if (!keepRuntimeAlive()) {
        Module['onExit']?.(code);
        ABORT = true;
      }
      quit_(code, new ExitStatus(code));
    };
  
  
  /** @suppress {duplicate } */
  /** @param {boolean|number=} implicit */
  var exitJS = (status, implicit) => {
      EXITSTATUS = status;
  
      checkUnflushedContent();
  
      // if exit() was called explicitly, warn the user if the runtime isn't actually being shut down
      if (keepRuntimeAlive() && !implicit) {
        var msg = `program exited (with status: ${status}), but keepRuntimeAlive() is set (counter=${runtimeKeepaliveCounter}) due to an async operation, so halting execution but not exiting the runtime or preventing further async execution (you can use emscripten_force_exit, if you want to force a true shutdown)`;
        readyPromiseReject(msg);
        err(msg);
      }
  
      _proc_exit(status);
    };
  var _exit = exitJS;
  
  
  var maybeExit = () => {
      if (!keepRuntimeAlive()) {
        try {
          _exit(EXITSTATUS);
        } catch (e) {
          handleException(e);
        }
      }
    };
  var callUserCallback = (func) => {
      if (ABORT) {
        err('user callback triggered after runtime exited or application aborted.  Ignoring.');
        return;
      }
      try {
        func();
        maybeExit();
      } catch (e) {
        handleException(e);
      }
    };
  
  var sigToWasmTypes = (sig) => {
      var typeNames = {
        'i': 'i32',
        'j': 'i64',
        'f': 'f32',
        'd': 'f64',
        'e': 'externref',
        'p': 'i64',
      };
      var type = {
        parameters: [],
        results: sig[0] == 'v' ? [] : [typeNames[sig[0]]]
      };
      for (var i = 1; i < sig.length; ++i) {
        assert(sig[i] in typeNames, 'invalid signature char: ' + sig[i]);
        type.parameters.push(typeNames[sig[i]]);
      }
      return type;
    };
  
  var runtimeKeepalivePush = () => {
      runtimeKeepaliveCounter += 1;
    };
  
  var runtimeKeepalivePop = () => {
      assert(runtimeKeepaliveCounter > 0);
      runtimeKeepaliveCounter -= 1;
    };
  
  
  var Asyncify = {
  rewindArguments:{
  },
  instrumentWasmImports(imports) {
        var importPattern = /^(qemu_js_sleep|qemu_js_fetch_range|qemu_js_overlay_flush|qemu_js_migration_read|ffi_call_js|invoke_.*|__asyncjs__.*)$/;
  
        for (let [x, original] of Object.entries(imports)) {
          if (typeof original == 'function') {
            let isAsyncifyImport = original.isAsync || importPattern.test(x);
            imports[x] = (...args) => {
              var originalAsyncifyState = Asyncify.state;
              try {
                return original(...args);
              } finally {
                // Only asyncify-declared imports are allowed to change the
                // state.
                // Changing the state from normal to disabled is allowed (in any
                // function) as that is what shutdown does (and we don't have an
                // explicit list of shutdown imports).
                var changedToDisabled =
                      originalAsyncifyState === Asyncify.State.Normal &&
                      Asyncify.state        === Asyncify.State.Disabled;
                // invoke_* functions are allowed to change the state if we do
                // not ignore indirect calls.
                var ignoredInvoke = x.startsWith('invoke_') &&
                                    true;
                if (Asyncify.state !== originalAsyncifyState &&
                    !isAsyncifyImport &&
                    !changedToDisabled &&
                    !ignoredInvoke) {
                  throw new Error(`import ${x} was not in ASYNCIFY_IMPORTS, but changed the state`);
                }
              }
            };
          }
        }
      },
  saveRewindArguments(funcName, passedArguments) {
        return Asyncify.rewindArguments[funcName] = Array.from(passedArguments)
      },
  restoreRewindArguments(funcName) {
        return Asyncify.rewindArguments[funcName] || []
      },
  instrumentWasmExports(exports) {
        var ret = {};
        for (let [x, original] of Object.entries(exports)) {
          if (typeof original == 'function') {
            ret[x] = (...args) => {
              Asyncify.exportCallStack.push(x);
              try {
                Asyncify.saveRewindArguments(x, args);
                return original(...args);
              } finally {
                if (!ABORT) {
                  var y = Asyncify.exportCallStack.pop();
                  assert(y === x);
                  Asyncify.maybeStopUnwind();
                }
              }
            };
          } else {
            ret[x] = original;
          }
        }
        return ret;
      },
  State:{
  Normal:0,
  Unwinding:1,
  Rewinding:2,
  Disabled:3,
  },
  state:0,
  StackSize:4194304,
  currData:null,
  handleSleepReturnValue:0,
  exportCallStack:[],
  callStackNameToId:{
  },
  callStackIdToName:{
  },
  callStackId:0,
  asyncPromiseHandlers:null,
  sleepCallbacks:[],
  getCallStackId(funcName) {
        var id = Asyncify.callStackNameToId[funcName];
        if (id === undefined) {
          id = Asyncify.callStackId++;
          Asyncify.callStackNameToId[funcName] = id;
          Asyncify.callStackIdToName[id] = funcName;
        }
        return id;
      },
  maybeStopUnwind() {
        if (Asyncify.currData &&
            Asyncify.state === Asyncify.State.Unwinding &&
            Asyncify.exportCallStack.length === 0) {
          // We just finished unwinding.
          // Be sure to set the state before calling any other functions to avoid
          // possible infinite recursion here (For example in debug pthread builds
          // the dbg() function itself can call back into WebAssembly to get the
          // current pthread_self() pointer).
          Asyncify.state = Asyncify.State.Normal;
          
          // Keep the runtime alive so that a re-wind can be done later.
          runAndAbortIfError(_asyncify_stop_unwind);
          if (typeof Fibers != 'undefined') {
            Fibers.trampoline();
          }
        }
      },
  whenDone() {
        assert(Asyncify.currData, 'Tried to wait for an async operation when none is in progress.');
        assert(!Asyncify.asyncPromiseHandlers, 'Cannot have multiple async operations in flight at once');
        return new Promise((resolve, reject) => {
          Asyncify.asyncPromiseHandlers = { resolve, reject };
        });
      },
  allocateData() {
        // An asyncify data structure has three fields:
        //  0  current stack pos
        //  4  max stack pos
        //  8  id of function at bottom of the call stack (callStackIdToName[id] == name of js function)
        //
        // The Asyncify ABI only interprets the first two fields, the rest is for the runtime.
        // We also embed a stack in the same memory region here, right next to the structure.
        // This struct is also defined as asyncify_data_t in emscripten/fiber.h
        var ptr = _malloc(24 + Asyncify.StackSize);
        Asyncify.setDataHeader(ptr, ptr + 24, Asyncify.StackSize);
        Asyncify.setDataRewindFunc(ptr);
        return ptr;
      },
  setDataHeader(ptr, stack, stackSize) {
        HEAPU64[((ptr)/8)] = BigInt(stack);
        HEAPU64[(((ptr)+(8))/8)] = BigInt(stack + stackSize);
      },
  setDataRewindFunc(ptr) {
        var bottomOfCallStack = Asyncify.exportCallStack[0];
        var rewindId = Asyncify.getCallStackId(bottomOfCallStack);
        HEAP32[(((ptr)+(16))/4)] = rewindId;
      },
  getDataRewindFuncName(ptr) {
        var id = HEAP32[(((ptr)+(16))/4)];
        var name = Asyncify.callStackIdToName[id];
        return name;
      },
  getDataRewindFunc(name) {
        var func = wasmExports[name];
        return func;
      },
  doRewind(ptr) {
        var name = Asyncify.getDataRewindFuncName(ptr);
        var func = Asyncify.getDataRewindFunc(name);
        // Once we have rewound and the stack we no longer need to artificially
        // keep the runtime alive.
        
        // When re-winding, the arguments to a function are ignored.  For i32 arguments we
        // can just call the function with no args at all since and the engine will produce zeros
        // for all arguments.  However, for i64 arguments we get `undefined cannot be converted to
        // BigInt`.
        return func(...Asyncify.restoreRewindArguments(name));
      },
  handleSleep(startAsync) {
        assert(Asyncify.state !== Asyncify.State.Disabled, 'Asyncify cannot be done during or after the runtime exits');
        if (ABORT) return;
        if (Asyncify.state === Asyncify.State.Normal) {
          // Prepare to sleep. Call startAsync, and see what happens:
          // if the code decided to call our callback synchronously,
          // then no async operation was in fact begun, and we don't
          // need to do anything.
          var reachedCallback = false;
          var reachedAfterCallback = false;
          startAsync((handleSleepReturnValue = 0) => {
            assert(!handleSleepReturnValue || typeof handleSleepReturnValue == 'number' || typeof handleSleepReturnValue == 'boolean'); // old emterpretify API supported other stuff
            if (ABORT) return;
            Asyncify.handleSleepReturnValue = handleSleepReturnValue;
            reachedCallback = true;
            if (!reachedAfterCallback) {
              // We are happening synchronously, so no need for async.
              return;
            }
            // This async operation did not happen synchronously, so we did
            // unwind. In that case there can be no compiled code on the stack,
            // as it might break later operations (we can rewind ok now, but if
            // we unwind again, we would unwind through the extra compiled code
            // too).
            assert(!Asyncify.exportCallStack.length, 'Waking up (starting to rewind) must be done from JS, without compiled code on the stack.');
            Asyncify.state = Asyncify.State.Rewinding;
            runAndAbortIfError(() => _asyncify_start_rewind(Asyncify.currData));
            if (typeof MainLoop != 'undefined' && MainLoop.func) {
              MainLoop.resume();
            }
            var asyncWasmReturnValue, isError = false;
            try {
              asyncWasmReturnValue = Asyncify.doRewind(Asyncify.currData);
            } catch (err) {
              asyncWasmReturnValue = err;
              isError = true;
            }
            // Track whether the return value was handled by any promise handlers.
            var handled = false;
            if (!Asyncify.currData) {
              // All asynchronous execution has finished.
              // `asyncWasmReturnValue` now contains the final
              // return value of the exported async WASM function.
              //
              // Note: `asyncWasmReturnValue` is distinct from
              // `Asyncify.handleSleepReturnValue`.
              // `Asyncify.handleSleepReturnValue` contains the return
              // value of the last C function to have executed
              // `Asyncify.handleSleep()`, where as `asyncWasmReturnValue`
              // contains the return value of the exported WASM function
              // that may have called C functions that
              // call `Asyncify.handleSleep()`.
              var asyncPromiseHandlers = Asyncify.asyncPromiseHandlers;
              if (asyncPromiseHandlers) {
                Asyncify.asyncPromiseHandlers = null;
                (isError ? asyncPromiseHandlers.reject : asyncPromiseHandlers.resolve)(asyncWasmReturnValue);
                handled = true;
              }
            }
            if (isError && !handled) {
              // If there was an error and it was not handled by now, we have no choice but to
              // rethrow that error into the global scope where it can be caught only by
              // `onerror` or `onunhandledpromiserejection`.
              throw asyncWasmReturnValue;
            }
          });
          reachedAfterCallback = true;
          if (!reachedCallback) {
            // A true async operation was begun; start a sleep.
            Asyncify.state = Asyncify.State.Unwinding;
            // TODO: reuse, don't alloc/free every sleep
            Asyncify.currData = Asyncify.allocateData();
            if (typeof MainLoop != 'undefined' && MainLoop.func) {
              MainLoop.pause();
            }
            runAndAbortIfError(() => _asyncify_start_unwind(Asyncify.currData));
          }
        } else if (Asyncify.state === Asyncify.State.Rewinding) {
          // Stop a resume.
          Asyncify.state = Asyncify.State.Normal;
          runAndAbortIfError(_asyncify_stop_rewind);
          _free(Asyncify.currData);
          Asyncify.currData = null;
          // Call all sleep callbacks now that the sleep-resume is all done.
          Asyncify.sleepCallbacks.forEach(callUserCallback);
        } else {
          abort(`invalid state: ${Asyncify.state}`);
        }
        return Asyncify.handleSleepReturnValue;
      },
  handleAsync(startAsync) {
        return Asyncify.handleSleep((wakeUp) => {
          // TODO: add error handling as a second param when handleSleep implements it.
          startAsync().then(wakeUp);
        });
      },
  };
  
  
  
  var Fibers = {
  nextFiber:0,
  trampolineRunning:false,
  trampoline() {
        if (!Fibers.trampolineRunning && Fibers.nextFiber) {
          Fibers.trampolineRunning = true;
          do {
            var fiber = Fibers.nextFiber;
            Fibers.nextFiber = 0;
            Fibers.finishContextSwitch(fiber);
          } while (Fibers.nextFiber);
          Fibers.trampolineRunning = false;
        }
      },
  finishContextSwitch(newFiber) {
        var stack_base = Number(HEAPU64[((newFiber)/8)]);
        var stack_max =  Number(HEAPU64[(((newFiber)+(8))/8)]);
        _emscripten_stack_set_limits(stack_base, stack_max);
  
        stackRestore(Number(HEAPU64[(((newFiber)+(16))/8)]));
  
        var entryPoint = Number(HEAPU64[(((newFiber)+(24))/8)]);
  
        if (entryPoint !== 0) {
          writeStackCookie();
          Asyncify.currData = null;
          HEAPU64[(((newFiber)+(24))/8)] = BigInt(0);
  
          var userData = Number(HEAPU64[(((newFiber)+(32))/8)]);
          ((a1) => dynCall_vj(entryPoint, BigInt(a1)))(userData);
        } else {
          var asyncifyData = newFiber + 40;
          Asyncify.currData = asyncifyData;
  
          Asyncify.state = Asyncify.State.Rewinding;
          _asyncify_start_rewind(asyncifyData);
          Asyncify.doRewind(asyncifyData);
        }
      },
  };
  
  
  function _emscripten_fiber_swap(oldFiber, newFiber) {
    oldFiber = bigintToI53Checked(oldFiber);
    newFiber = bigintToI53Checked(newFiber);
  
    
      if (ABORT) return;
      if (Asyncify.state === Asyncify.State.Normal) {
        Asyncify.state = Asyncify.State.Unwinding;
  
        var asyncifyData = oldFiber + 40;
        Asyncify.setDataRewindFunc(asyncifyData);
        Asyncify.currData = asyncifyData;
  
        _asyncify_start_unwind(asyncifyData);
  
        var stackTop = stackSave();
        HEAPU64[(((oldFiber)+(16))/8)] = BigInt(stackTop);
  
        Fibers.nextFiber = newFiber;
      } else {
        assert(Asyncify.state === Asyncify.State.Rewinding);
        Asyncify.state = Asyncify.State.Normal;
        _asyncify_stop_rewind();
        Asyncify.currData = null;
      }
    ;
  }
  _emscripten_fiber_swap.isAsync = true;

  var getHeapMax = () =>
      HEAPU8.length;
  
  var _emscripten_get_heap_max = () => BigInt(getHeapMax());;


  var _emscripten_is_main_browser_thread = () =>
      !ENVIRONMENT_IS_WORKER;

  
  
  var abortOnCannotGrowMemory = (requestedSize) => {
      abort(`Cannot enlarge memory arrays to size ${requestedSize} bytes (OOM). Either (1) compile with -sINITIAL_MEMORY=X with X higher than the current value ${HEAP8.length}, (2) compile with -sALLOW_MEMORY_GROWTH which allows increasing the size at runtime, or (3) if you want malloc to return NULL (0) instead of this abort, compile with -sABORTING_MALLOC=0`);
    };
  
  function _emscripten_resize_heap(requestedSize) {
    requestedSize = bigintToI53Checked(requestedSize);
  
    
      var oldSize = HEAPU8.length;
      abortOnCannotGrowMemory(requestedSize);
    ;
  }

  var JSEvents = {
  memcpy(target, src, size) {
        HEAP8.set(HEAP8.subarray(src, src + size), target);
      },
  removeAllEventListeners() {
        while (JSEvents.eventHandlers.length) {
          JSEvents._removeHandler(JSEvents.eventHandlers.length - 1);
        }
        JSEvents.deferredCalls = [];
      },
  inEventHandler:0,
  deferredCalls:[],
  deferCall(targetFunction, precedence, argsList) {
        function arraysHaveEqualContent(arrA, arrB) {
          if (arrA.length != arrB.length) return false;
  
          for (var i in arrA) {
            if (arrA[i] != arrB[i]) return false;
          }
          return true;
        }
        // Test if the given call was already queued, and if so, don't add it again.
        for (var call of JSEvents.deferredCalls) {
          if (call.targetFunction == targetFunction && arraysHaveEqualContent(call.argsList, argsList)) {
            return;
          }
        }
        JSEvents.deferredCalls.push({
          targetFunction,
          precedence,
          argsList
        });
  
        JSEvents.deferredCalls.sort((x,y) => x.precedence < y.precedence);
      },
  removeDeferredCalls(targetFunction) {
        JSEvents.deferredCalls = JSEvents.deferredCalls.filter((call) => call.targetFunction != targetFunction);
      },
  canPerformEventHandlerRequests() {
        if (navigator.userActivation) {
          // Verify against transient activation status from UserActivation API
          // whether it is possible to perform a request here without needing to defer. See
          // https://developer.mozilla.org/en-US/docs/Web/Security/User_activation#transient_activation
          // and https://caniuse.com/mdn-api_useractivation
          // At the time of writing, Firefox does not support this API: https://bugzilla.mozilla.org/show_bug.cgi?id=1791079
          return navigator.userActivation.isActive;
        }
  
        return JSEvents.inEventHandler && JSEvents.currentEventHandler.allowsDeferredCalls;
      },
  runDeferredCalls() {
        if (!JSEvents.canPerformEventHandlerRequests()) {
          return;
        }
        var deferredCalls = JSEvents.deferredCalls;
        JSEvents.deferredCalls = [];
        for (var call of deferredCalls) {
          call.targetFunction(...call.argsList);
        }
      },
  eventHandlers:[],
  removeAllHandlersOnTarget:(target, eventTypeString) => {
        for (var i = 0; i < JSEvents.eventHandlers.length; ++i) {
          if (JSEvents.eventHandlers[i].target == target &&
            (!eventTypeString || eventTypeString == JSEvents.eventHandlers[i].eventTypeString)) {
             JSEvents._removeHandler(i--);
           }
        }
      },
  _removeHandler(i) {
        var h = JSEvents.eventHandlers[i];
        h.target.removeEventListener(h.eventTypeString, h.eventListenerFunc, h.useCapture);
        JSEvents.eventHandlers.splice(i, 1);
      },
  registerOrRemoveHandler(eventHandler) {
        if (!eventHandler.target) {
          err('registerOrRemoveHandler: the target element for event handler registration does not exist, when processing the following event handler registration:');
          console.dir(eventHandler);
          return -4;
        }
        if (eventHandler.callbackfunc) {
          eventHandler.eventListenerFunc = function(event) {
            // Increment nesting count for the event handler.
            ++JSEvents.inEventHandler;
            JSEvents.currentEventHandler = eventHandler;
            // Process any old deferred calls the user has placed.
            JSEvents.runDeferredCalls();
            // Process the actual event, calls back to user C code handler.
            eventHandler.handlerFunc(event);
            // Process any new deferred calls that were placed right now from this event handler.
            JSEvents.runDeferredCalls();
            // Out of event handler - restore nesting count.
            --JSEvents.inEventHandler;
          };
  
          eventHandler.target.addEventListener(eventHandler.eventTypeString,
                                               eventHandler.eventListenerFunc,
                                               eventHandler.useCapture);
          JSEvents.eventHandlers.push(eventHandler);
        } else {
          for (var i = 0; i < JSEvents.eventHandlers.length; ++i) {
            if (JSEvents.eventHandlers[i].target == eventHandler.target
             && JSEvents.eventHandlers[i].eventTypeString == eventHandler.eventTypeString) {
               JSEvents._removeHandler(i--);
             }
          }
        }
        return 0;
      },
  getNodeNameForTarget(target) {
        if (!target) return '';
        if (target == window) return '#window';
        if (target == screen) return '#screen';
        return target?.nodeName || '';
      },
  fullscreenEnabled() {
        return document.fullscreenEnabled
         ;
      },
  };
  
  var maybeCStringToJsString = (cString) => {
      // "cString > 2" checks if the input is a number, and isn't of the special
      // values we accept here, EMSCRIPTEN_EVENT_TARGET_* (which map to 0, 1, 2).
      // In other words, if cString > 2 then it's a pointer to a valid place in
      // memory, and points to a C string.
      return cString > 2 ? UTF8ToString(cString) : cString;
    };
  
  /** @type {Object} */
  var specialHTMLTargets = [0, typeof document != 'undefined' ? document : 0, typeof window != 'undefined' ? window : 0];
  var findEventTarget = (target) => {
      target = maybeCStringToJsString(target);
      var domElement = specialHTMLTargets[target] || (typeof document != 'undefined' ? document.querySelector(target) : null);
      return domElement;
    };
  
  
  var registerKeyEventCallback = (target, userData, useCapture, callbackfunc, eventTypeId, eventTypeString, targetThread) => {
      JSEvents.keyEvent ||= _malloc(160);
  
      var keyEventHandlerFunc = (e) => {
        assert(e);
  
        var keyEventData = JSEvents.keyEvent;
        HEAPF64[((keyEventData)/8)] = e.timeStamp;
  
        var idx = ((keyEventData)/4);
  
        HEAP32[idx + 2] = e.location;
        HEAP8[keyEventData + 12] = e.ctrlKey;
        HEAP8[keyEventData + 13] = e.shiftKey;
        HEAP8[keyEventData + 14] = e.altKey;
        HEAP8[keyEventData + 15] = e.metaKey;
        HEAP8[keyEventData + 16] = e.repeat;
        HEAP32[idx + 5] = e.charCode;
        HEAP32[idx + 6] = e.keyCode;
        HEAP32[idx + 7] = e.which;
        stringToUTF8(e.key || '', keyEventData + 32, 32);
        stringToUTF8(e.code || '', keyEventData + 64, 32);
        stringToUTF8(e.char || '', keyEventData + 96, 32);
        stringToUTF8(e.locale || '', keyEventData + 128, 32);
  
        if (((a1, a2, a3) => dynCall_iijj(callbackfunc, a1, BigInt(a2), BigInt(a3)))(eventTypeId, keyEventData, userData)) e.preventDefault();
      };
  
      var eventHandler = {
        target: findEventTarget(target),
        eventTypeString,
        callbackfunc,
        handlerFunc: keyEventHandlerFunc,
        useCapture
      };
      return JSEvents.registerOrRemoveHandler(eventHandler);
    };
  
  function _emscripten_set_keydown_callback_on_thread(target, userData, useCapture, callbackfunc, targetThread) {
    target = bigintToI53Checked(target);
    userData = bigintToI53Checked(userData);
    callbackfunc = bigintToI53Checked(callbackfunc);
    targetThread = bigintToI53Checked(targetThread);
  
    return registerKeyEventCallback(target, userData, useCapture, callbackfunc, 2, "keydown", targetThread);
  }

  
  function _emscripten_set_keyup_callback_on_thread(target, userData, useCapture, callbackfunc, targetThread) {
    target = bigintToI53Checked(target);
    userData = bigintToI53Checked(userData);
    callbackfunc = bigintToI53Checked(callbackfunc);
    targetThread = bigintToI53Checked(targetThread);
  
    return registerKeyEventCallback(target, userData, useCapture, callbackfunc, 3, "keyup", targetThread);
  }

  
  
  var getBoundingClientRect = (e) => specialHTMLTargets.indexOf(e) < 0 ? e.getBoundingClientRect() : {'left':0,'top':0};
  
  var fillMouseEventData = (eventStruct, e, target) => {
      assert(eventStruct % 4 == 0);
      HEAPF64[((eventStruct)/8)] = e.timeStamp;
      var idx = ((eventStruct)/4);
      HEAP32[idx + 2] = e.screenX;
      HEAP32[idx + 3] = e.screenY;
      HEAP32[idx + 4] = e.clientX;
      HEAP32[idx + 5] = e.clientY;
      HEAP8[eventStruct + 24] = e.ctrlKey;
      HEAP8[eventStruct + 25] = e.shiftKey;
      HEAP8[eventStruct + 26] = e.altKey;
      HEAP8[eventStruct + 27] = e.metaKey;
      HEAP16[idx*2 + 14] = e.button;
      HEAP16[idx*2 + 15] = e.buttons;
  
      HEAP32[idx + 8] = e["movementX"]
        ;
  
      HEAP32[idx + 9] = e["movementY"]
        ;
  
      // Note: rect contains doubles (truncated to placate SAFE_HEAP, which is the same behaviour when writing to HEAP32 anyway)
      var rect = getBoundingClientRect(target);
      HEAP32[idx + 10] = e.clientX - (rect.left | 0);
      HEAP32[idx + 11] = e.clientY - (rect.top  | 0);
  
    };
  
  
  var registerMouseEventCallback = (target, userData, useCapture, callbackfunc, eventTypeId, eventTypeString, targetThread) => {
      JSEvents.mouseEvent ||= _malloc(64);
      target = findEventTarget(target);
  
      var mouseEventHandlerFunc = (e = event) => {
        // TODO: Make this access thread safe, or this could update live while app is reading it.
        fillMouseEventData(JSEvents.mouseEvent, e, target);
  
        if (((a1, a2, a3) => dynCall_iijj(callbackfunc, a1, BigInt(a2), BigInt(a3)))(eventTypeId, JSEvents.mouseEvent, userData)) e.preventDefault();
      };
  
      var eventHandler = {
        target,
        allowsDeferredCalls: eventTypeString != 'mousemove' && eventTypeString != 'mouseenter' && eventTypeString != 'mouseleave', // Mouse move events do not allow fullscreen/pointer lock requests to be handled in them!
        eventTypeString,
        callbackfunc,
        handlerFunc: mouseEventHandlerFunc,
        useCapture
      };
      return JSEvents.registerOrRemoveHandler(eventHandler);
    };
  
  function _emscripten_set_mousedown_callback_on_thread(target, userData, useCapture, callbackfunc, targetThread) {
    target = bigintToI53Checked(target);
    userData = bigintToI53Checked(userData);
    callbackfunc = bigintToI53Checked(callbackfunc);
    targetThread = bigintToI53Checked(targetThread);
  
    return registerMouseEventCallback(target, userData, useCapture, callbackfunc, 5, "mousedown", targetThread);
  }

  
  function _emscripten_set_mousemove_callback_on_thread(target, userData, useCapture, callbackfunc, targetThread) {
    target = bigintToI53Checked(target);
    userData = bigintToI53Checked(userData);
    callbackfunc = bigintToI53Checked(callbackfunc);
    targetThread = bigintToI53Checked(targetThread);
  
    return registerMouseEventCallback(target, userData, useCapture, callbackfunc, 8, "mousemove", targetThread);
  }

  
  function _emscripten_set_mouseup_callback_on_thread(target, userData, useCapture, callbackfunc, targetThread) {
    target = bigintToI53Checked(target);
    userData = bigintToI53Checked(userData);
    callbackfunc = bigintToI53Checked(callbackfunc);
    targetThread = bigintToI53Checked(targetThread);
  
    return registerMouseEventCallback(target, userData, useCapture, callbackfunc, 6, "mouseup", targetThread);
  }

  
  
  
  
  var registerWheelEventCallback = (target, userData, useCapture, callbackfunc, eventTypeId, eventTypeString, targetThread) => {
      JSEvents.wheelEvent ||= _malloc(96);
  
      // The DOM Level 3 events spec event 'wheel'
      var wheelHandlerFunc = (e = event) => {
        var wheelEvent = JSEvents.wheelEvent;
        fillMouseEventData(wheelEvent, e, target);
        HEAPF64[(((wheelEvent)+(64))/8)] = e["deltaX"];
        HEAPF64[(((wheelEvent)+(72))/8)] = e["deltaY"];
        HEAPF64[(((wheelEvent)+(80))/8)] = e["deltaZ"];
        HEAP32[(((wheelEvent)+(88))/4)] = e["deltaMode"];
        if (((a1, a2, a3) => dynCall_iijj(callbackfunc, a1, BigInt(a2), BigInt(a3)))(eventTypeId, wheelEvent, userData)) e.preventDefault();
      };
  
      var eventHandler = {
        target,
        allowsDeferredCalls: true,
        eventTypeString,
        callbackfunc,
        handlerFunc: wheelHandlerFunc,
        useCapture
      };
      return JSEvents.registerOrRemoveHandler(eventHandler);
    };
  
  
  function _emscripten_set_wheel_callback_on_thread(target, userData, useCapture, callbackfunc, targetThread) {
    target = bigintToI53Checked(target);
    userData = bigintToI53Checked(userData);
    callbackfunc = bigintToI53Checked(callbackfunc);
    targetThread = bigintToI53Checked(targetThread);
  
    
      target = findEventTarget(target);
      if (!target) return -4;
      if (typeof target.onwheel != 'undefined') {
        return registerWheelEventCallback(target, userData, useCapture, callbackfunc, 9, "wheel", targetThread);
      } else {
        return -1;
      }
    ;
  }

  /** @param {number=} timeout */
  var safeSetTimeout = (func, timeout) => {
      
      return setTimeout(() => {
        
        callUserCallback(func);
      }, timeout);
    };
  var _emscripten_sleep = (ms) => {
      // emscripten_sleep() does not return a value, but we still need a |return|
      // here for stack switching support (ASYNCIFY=2). In that mode this function
      // returns a Promise instead of nothing, and that Promise is what tells the
      // wasm VM to pause the stack.
      return Asyncify.handleSleep((wakeUp) => safeSetTimeout(wakeUp, ms));
    };
  _emscripten_sleep.isAsync = true;

  var ENV = {
  };
  
  var getExecutableName = () => thisProgram || './this.program';
  var getEnvStrings = () => {
      if (!getEnvStrings.strings) {
        // Default values.
        // Browser language detection #8751
        var lang = ((typeof navigator == 'object' && navigator.languages && navigator.languages[0]) || 'C').replace('-', '_') + '.UTF-8';
        var env = {
          'USER': 'web_user',
          'LOGNAME': 'web_user',
          'PATH': '/',
          'PWD': '/',
          'HOME': '/home/web_user',
          'LANG': lang,
          '_': getExecutableName()
        };
        // Apply the user-provided values, if any.
        for (var x in ENV) {
          // x is a key in ENV; if ENV[x] is undefined, that means it was
          // explicitly set to be so. We allow user code to do that to
          // force variables with default values to remain unset.
          if (ENV[x] === undefined) delete env[x];
          else env[x] = ENV[x];
        }
        var strings = [];
        for (var x in env) {
          strings.push(`${x}=${env[x]}`);
        }
        getEnvStrings.strings = strings;
      }
      return getEnvStrings.strings;
    };
  
  var stringToAscii = (str, buffer) => {
      for (var i = 0; i < str.length; ++i) {
        assert(str.charCodeAt(i) === (str.charCodeAt(i) & 0xff));
        HEAP8[buffer++] = str.charCodeAt(i);
      }
      // Null-terminate the string
      HEAP8[buffer] = 0;
    };
  
  var _environ_get = function(__environ, environ_buf) {
    __environ = bigintToI53Checked(__environ);
    environ_buf = bigintToI53Checked(environ_buf);
  
    
      var bufSize = 0;
      getEnvStrings().forEach((string, i) => {
        var ptr = environ_buf + bufSize;
        HEAPU64[(((__environ)+(i*8))/8)] = BigInt(ptr);
        stringToAscii(string, ptr);
        bufSize += string.length + 1;
      });
      return 0;
    ;
  };

  
  var _environ_sizes_get = function(penviron_count, penviron_buf_size) {
    penviron_count = bigintToI53Checked(penviron_count);
    penviron_buf_size = bigintToI53Checked(penviron_buf_size);
  
    
      var strings = getEnvStrings();
      HEAPU64[((penviron_count)/8)] = BigInt(strings.length);
      var bufSize = 0;
      strings.forEach((string) => bufSize += string.length + 1);
      HEAPU64[((penviron_buf_size)/8)] = BigInt(bufSize);
      return 0;
    ;
  };


  function _fd_close(fd) {
  try {
  
      var stream = SYSCALLS.getStreamFromFD(fd);
      FS.close(stream);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return e.errno;
  }
  }

  
  function _fd_fdstat_get(fd, pbuf) {
    pbuf = bigintToI53Checked(pbuf);
  
    
  try {
  
      var rightsBase = 0;
      var rightsInheriting = 0;
      var flags = 0;
      {
        var stream = SYSCALLS.getStreamFromFD(fd);
        // All character devices are terminals (other things a Linux system would
        // assume is a character device, like the mouse, we have special APIs for).
        var type = stream.tty ? 2 :
                   FS.isDir(stream.mode) ? 3 :
                   FS.isLink(stream.mode) ? 7 :
                   4;
      }
      HEAP8[pbuf] = type;
      HEAP16[(((pbuf)+(2))/2)] = flags;
      HEAP64[(((pbuf)+(8))/8)] = BigInt(rightsBase);
      HEAP64[(((pbuf)+(16))/8)] = BigInt(rightsInheriting);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return e.errno;
  }
  ;
  }

  /** @param {number=} offset */
  var doReadv = (stream, iov, iovcnt, offset) => {
      var ret = 0;
      for (var i = 0; i < iovcnt; i++) {
        var ptr = Number(HEAPU64[((iov)/8)]);
        var len = Number(HEAPU64[(((iov)+(8))/8)]);
        iov += 16;
        var curr = FS.read(stream, HEAP8, ptr, len, offset);
        if (curr < 0) return -1;
        ret += curr;
        if (curr < len) break; // nothing more to read
        if (typeof offset != 'undefined') {
          offset += curr;
        }
      }
      return ret;
    };
  
  
  function _fd_pread(fd, iov, iovcnt, offset, pnum) {
    iov = bigintToI53Checked(iov);
    iovcnt = bigintToI53Checked(iovcnt);
    offset = bigintToI53Checked(offset);
    pnum = bigintToI53Checked(pnum);
  
    
  try {
  
      if (isNaN(offset)) return 61;
      var stream = SYSCALLS.getStreamFromFD(fd)
      var num = doReadv(stream, iov, iovcnt, offset);
      HEAPU64[((pnum)/8)] = BigInt(num);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return e.errno;
  }
  ;
  }

  /** @param {number=} offset */
  var doWritev = (stream, iov, iovcnt, offset) => {
      var ret = 0;
      for (var i = 0; i < iovcnt; i++) {
        var ptr = Number(HEAPU64[((iov)/8)]);
        var len = Number(HEAPU64[(((iov)+(8))/8)]);
        iov += 16;
        var curr = FS.write(stream, HEAP8, ptr, len, offset);
        if (curr < 0) return -1;
        ret += curr;
        if (curr < len) {
          // No more space to write.
          break;
        }
        if (typeof offset != 'undefined') {
          offset += curr;
        }
      }
      return ret;
    };
  
  
  function _fd_pwrite(fd, iov, iovcnt, offset, pnum) {
    iov = bigintToI53Checked(iov);
    iovcnt = bigintToI53Checked(iovcnt);
    offset = bigintToI53Checked(offset);
    pnum = bigintToI53Checked(pnum);
  
    
  try {
  
      if (isNaN(offset)) return 61;
      var stream = SYSCALLS.getStreamFromFD(fd)
      var num = doWritev(stream, iov, iovcnt, offset);
      HEAPU64[((pnum)/8)] = BigInt(num);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return e.errno;
  }
  ;
  }

  
  
  function _fd_read(fd, iov, iovcnt, pnum) {
    iov = bigintToI53Checked(iov);
    iovcnt = bigintToI53Checked(iovcnt);
    pnum = bigintToI53Checked(pnum);
  
    
  try {
  
      var stream = SYSCALLS.getStreamFromFD(fd);
      var num = doReadv(stream, iov, iovcnt);
      HEAPU64[((pnum)/8)] = BigInt(num);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return e.errno;
  }
  ;
  }

  
  function _fd_seek(fd, offset, whence, newOffset) {
    offset = bigintToI53Checked(offset);
    newOffset = bigintToI53Checked(newOffset);
  
    
  try {
  
      if (isNaN(offset)) return 61;
      var stream = SYSCALLS.getStreamFromFD(fd);
      FS.llseek(stream, offset, whence);
      HEAP64[((newOffset)/8)] = BigInt(stream.position);
      if (stream.getdents && offset === 0 && whence === 0) stream.getdents = null; // reset readdir state
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return e.errno;
  }
  ;
  }

  var _fd_sync = function (fd) {
  try {
  
      var stream = SYSCALLS.getStreamFromFD(fd);
      return Asyncify.handleSleep((wakeUp) => {
        var mount = stream.node.mount;
        if (!mount.type.syncfs) {
          // We write directly to the file system, so there's nothing to do here.
          wakeUp(0);
          return;
        }
        mount.type.syncfs(mount, false, (err) => {
          if (err) {
            wakeUp(29);
            return;
          }
          wakeUp(0);
        });
      });
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return e.errno;
  }
  };
  _fd_sync.isAsync = true;

  
  
  function _fd_write(fd, iov, iovcnt, pnum) {
    iov = bigintToI53Checked(iov);
    iovcnt = bigintToI53Checked(iovcnt);
    pnum = bigintToI53Checked(pnum);
  
    
  try {
  
      var stream = SYSCALLS.getStreamFromFD(fd);
      var num = doWritev(stream, iov, iovcnt);
      HEAPU64[((pnum)/8)] = BigInt(num);
      return 0;
    } catch (e) {
    if (typeof FS == 'undefined' || !(e.name === 'ErrnoError')) throw e;
    return e.errno;
  }
  ;
  }

  
  
  
  
  
  
  
  
  
  
  function _getaddrinfo(node, service, hint, out) {
    node = bigintToI53Checked(node);
    service = bigintToI53Checked(service);
    hint = bigintToI53Checked(hint);
    out = bigintToI53Checked(out);
  
    
      // Note getaddrinfo currently only returns a single addrinfo with ai_next defaulting to NULL. When NULL
      // hints are specified or ai_family set to AF_UNSPEC or ai_socktype or ai_protocol set to 0 then we
      // really should provide a linked list of suitable addrinfo values.
      var addrs = [];
      var canon = null;
      var addr = 0;
      var port = 0;
      var flags = 0;
      var family = 0;
      var type = 0;
      var proto = 0;
      var ai, last;
  
      function allocaddrinfo(family, type, proto, canon, addr, port) {
        var sa, salen, ai;
        var errno;
  
        salen = family === 10 ?
          28 :
          16;
        addr = family === 10 ?
          inetNtop6(addr) :
          inetNtop4(addr);
        sa = _malloc(salen);
        errno = writeSockaddr(sa, family, addr, port);
        assert(!errno);
  
        ai = _malloc(48);
        HEAP32[(((ai)+(4))/4)] = family;
        HEAP32[(((ai)+(8))/4)] = type;
        HEAP32[(((ai)+(12))/4)] = proto;
        HEAPU64[(((ai)+(32))/8)] = BigInt(canon);
        HEAPU64[(((ai)+(24))/8)] = BigInt(sa);
        if (family === 10) {
          HEAP32[(((ai)+(16))/4)] = 28;
        } else {
          HEAP32[(((ai)+(16))/4)] = 16;
        }
        HEAP32[(((ai)+(40))/4)] = 0;
  
        return ai;
      }
  
      if (hint) {
        flags = HEAP32[((hint)/4)];
        family = HEAP32[(((hint)+(4))/4)];
        type = HEAP32[(((hint)+(8))/4)];
        proto = HEAP32[(((hint)+(12))/4)];
      }
      if (type && !proto) {
        proto = type === 2 ? 17 : 6;
      }
      if (!type && proto) {
        type = proto === 17 ? 2 : 1;
      }
  
      // If type or proto are set to zero in hints we should really be returning multiple addrinfo values, but for
      // now default to a TCP STREAM socket so we can at least return a sensible addrinfo given NULL hints.
      if (proto === 0) {
        proto = 6;
      }
      if (type === 0) {
        type = 1;
      }
  
      if (!node && !service) {
        return -2;
      }
      if (flags & ~(1|2|4|
          1024|8|16|32)) {
        return -1;
      }
      if (hint !== 0 && (HEAP32[((hint)/4)] & 2) && !node) {
        return -1;
      }
      if (flags & 32) {
        // TODO
        return -2;
      }
      if (type !== 0 && type !== 1 && type !== 2) {
        return -7;
      }
      if (family !== 0 && family !== 2 && family !== 10) {
        return -6;
      }
  
      if (service) {
        service = UTF8ToString(service);
        port = parseInt(service, 10);
  
        if (isNaN(port)) {
          if (flags & 1024) {
            return -2;
          }
          // TODO support resolving well-known service names from:
          // http://www.iana.org/assignments/service-names-port-numbers/service-names-port-numbers.txt
          return -8;
        }
      }
  
      if (!node) {
        if (family === 0) {
          family = 2;
        }
        if ((flags & 1) === 0) {
          if (family === 2) {
            addr = _htonl(2130706433);
          } else {
            addr = [0, 0, 0, _htonl(1)];
          }
        }
        ai = allocaddrinfo(family, type, proto, null, addr, port);
        HEAPU64[((out)/8)] = BigInt(ai);
        return 0;
      }
  
      //
      // try as a numeric address
      //
      node = UTF8ToString(node);
      addr = inetPton4(node);
      if (addr !== null) {
        // incoming node is a valid ipv4 address
        if (family === 0 || family === 2) {
          family = 2;
        }
        else if (family === 10 && (flags & 8)) {
          addr = [0, 0, _htonl(0xffff), addr];
          family = 10;
        } else {
          return -2;
        }
      } else {
        addr = inetPton6(node);
        if (addr !== null) {
          // incoming node is a valid ipv6 address
          if (family === 0 || family === 10) {
            family = 10;
          } else {
            return -2;
          }
        }
      }
      if (addr != null) {
        ai = allocaddrinfo(family, type, proto, node, addr, port);
        HEAPU64[((out)/8)] = BigInt(ai);
        return 0;
      }
      if (flags & 4) {
        return -2;
      }
  
      //
      // try as a hostname
      //
      // resolve the hostname to a temporary fake address
      node = DNS.lookup_name(node);
      addr = inetPton4(node);
      if (family === 0) {
        family = 2;
      } else if (family === 10) {
        addr = [0, 0, _htonl(0xffff), addr];
      }
      ai = allocaddrinfo(family, type, proto, null, addr, port);
      HEAPU64[((out)/8)] = BigInt(ai);
      return 0;
    ;
  }

  
  
  
  
  function _getnameinfo(sa, salen, node, nodelen, serv, servlen, flags) {
    sa = bigintToI53Checked(sa);
    node = bigintToI53Checked(node);
    serv = bigintToI53Checked(serv);
  
    
      var info = readSockaddr(sa, salen);
      if (info.errno) {
        return -6;
      }
      var port = info.port;
      var addr = info.addr;
  
      var overflowed = false;
  
      if (node && nodelen) {
        var lookup;
        if ((flags & 1) || !(lookup = DNS.lookup_addr(addr))) {
          if (flags & 8) {
            return -2;
          }
        } else {
          addr = lookup;
        }
        var numBytesWrittenExclNull = stringToUTF8(addr, node, nodelen);
  
        if (numBytesWrittenExclNull+1 >= nodelen) {
          overflowed = true;
        }
      }
  
      if (serv && servlen) {
        port = '' + port;
        var numBytesWrittenExclNull = stringToUTF8(port, serv, servlen);
  
        if (numBytesWrittenExclNull+1 >= servlen) {
          overflowed = true;
        }
      }
  
      if (overflowed) {
        // Note: even when we overflow, getnameinfo() is specced to write out the truncated results.
        return -12;
      }
  
      return 0;
    ;
  }




  
  
  var stackAlloc = (sz) => __emscripten_stack_alloc(sz);
  var stringToUTF8OnStack = (str) => {
      var size = lengthBytesUTF8(str) + 1;
      var ret = stackAlloc(size);
      stringToUTF8(str, ret, size);
      return ret;
    };

  var wasmTableMirror = [];
  
  /** @type {WebAssembly.Table} */
  var wasmTable;
  var getWasmTableEntry = (funcPtr) => {
      // Function pointers should show up as numbers, even under wasm64, but
      // we still have some places where bigint values can flow here.
      // https://github.com/emscripten-core/emscripten/issues/18200
      funcPtr = Number(funcPtr);
      var func = wasmTableMirror[funcPtr];
      if (!func) {
        if (funcPtr >= wasmTableMirror.length) wasmTableMirror.length = funcPtr + 1;
        /** @suppress {checkTypes} */
        wasmTableMirror[funcPtr] = func = wasmTable.get(BigInt(funcPtr));
      }
      /** @suppress {checkTypes} */
      assert(wasmTable.get(BigInt(funcPtr)) == func, 'JavaScript-side Wasm function table mirror is out of date!');
      return func;
    };

  
  var setWasmTableEntry = (idx, func) => {
      /** @suppress {checkTypes} */
      wasmTable.set(BigInt(idx), func);
      // With ABORT_ON_WASM_EXCEPTIONS wasmTable.get is overridden to return wrapped
      // functions so we need to call it here to retrieve the potential wrapper correctly
      // instead of just storing 'func' directly into wasmTableMirror
      /** @suppress {checkTypes} */
      wasmTableMirror[idx] = wasmTable.get(BigInt(idx));
    };

  var freeTableIndexes = [];
  
  var getEmptyTableSlot = () => {
      // Reuse a free index if there is one, otherwise grow.
      if (freeTableIndexes.length) {
        return freeTableIndexes.pop();
      }
      // Grow the table
      try {
        /** @suppress {checkTypes} */
        wasmTable.grow(BigInt(1));
      } catch (err) {
        if (!(err instanceof RangeError)) {
          throw err;
        }
        throw 'Unable to grow wasm table. Set ALLOW_TABLE_GROWTH.';
      }
      return Number(wasmTable.length) - 1;
    };

  var uleb128Encode = (n, target) => {
      assert(n < 16384);
      if (n < 128) {
        target.push(n);
      } else {
        target.push((n % 128) | 128, n >> 7);
      }
    };
  
  
  var generateFuncType = (sig, target) => {
      var sigRet = sig.slice(0, 1);
      var sigParam = sig.slice(1);
      var typeCodes = {
        'i': 0x7f, // i32
        'p': 0x7e, // i64
        'j': 0x7e, // i64
        'f': 0x7d, // f32
        'd': 0x7c, // f64
        'e': 0x6f, // externref
      };
  
      // Parameters, length + signatures
      target.push(0x60 /* form: func */);
      uleb128Encode(sigParam.length, target);
      for (var i = 0; i < sigParam.length; ++i) {
        assert(sigParam[i] in typeCodes, 'invalid signature char: ' + sigParam[i]);
        target.push(typeCodes[sigParam[i]]);
      }
  
      // Return values, length + signatures
      // With no multi-return in MVP, either 0 (void) or 1 (anything else)
      if (sigRet == 'v') {
        target.push(0x00);
      } else {
        target.push(0x01, typeCodes[sigRet]);
      }
    };
  var convertJsFunctionToWasm = (func, sig) => {
  
      // If the type reflection proposal is available, use the new
      // "WebAssembly.Function" constructor.
      // Otherwise, construct a minimal wasm module importing the JS function and
      // re-exporting it.
      if (typeof WebAssembly.Function == "function") {
        return new WebAssembly.Function(sigToWasmTypes(sig), func);
      }
  
      // The module is static, with the exception of the type section, which is
      // generated based on the signature passed in.
      var typeSectionBody = [
        0x01, // count: 1
      ];
      generateFuncType(sig, typeSectionBody);
  
      // Rest of the module is static
      var bytes = [
        0x00, 0x61, 0x73, 0x6d, // magic ("\0asm")
        0x01, 0x00, 0x00, 0x00, // version: 1
        0x01, // Type section code
      ];
      // Write the overall length of the type section followed by the body
      uleb128Encode(typeSectionBody.length, bytes);
      bytes.push(...typeSectionBody);
  
      // The rest of the module is static
      bytes.push(
        0x02, 0x07, // import section
          // (import "e" "f" (func 0 (type 0)))
          0x01, 0x01, 0x65, 0x01, 0x66, 0x00, 0x00,
        0x07, 0x05, // export section
          // (export "f" (func 0 (type 0)))
          0x01, 0x01, 0x66, 0x00, 0x00,
      );
  
      // We can compile this wasm module synchronously because it is very small.
      // This accepts an import (at "e.f"), that it reroutes to an export (at "f")
      var module = new WebAssembly.Module(new Uint8Array(bytes));
      var instance = new WebAssembly.Instance(module, { 'e': { 'f': func } });
      var wrappedFunc = instance.exports['f'];
      return wrappedFunc;
    };




  
  
  var updateTableMap = (offset, count) => {
      if (functionsInTableMap) {
        for (var i = offset; i < offset + count; i++) {
          var item = getWasmTableEntry(i);
          // Ignore null values.
          if (item) {
            functionsInTableMap.set(item, i);
          }
        }
      }
    };
  
  var functionsInTableMap;
  
  var getFunctionAddress = (func) => {
      // First, create the map if this is the first use.
      if (!functionsInTableMap) {
        functionsInTableMap = new WeakMap();
        updateTableMap(0, Number(wasmTable.length));
      }
      return functionsInTableMap.get(func) || 0;
    };
  
  
  
  
  
  /** @param {string=} sig */
  var addFunction = (func, sig) => {
      assert(typeof func != 'undefined');
      // Check if the function is already in the table, to ensure each function
      // gets a unique index.
      var rtn = getFunctionAddress(func);
      if (rtn) {
        return rtn;
      }
  
      // It's not in the table, add it now.
  
      var ret = getEmptyTableSlot();
  
      // Set the new value.
      try {
        // Attempting to call this with JS function will cause of table.set() to fail
        setWasmTableEntry(ret, func);
      } catch (err) {
        if (!(err instanceof TypeError)) {
          throw err;
        }
        assert(typeof sig != 'undefined', 'Missing signature argument to addFunction: ' + func);
        var wrapped = convertJsFunctionToWasm(func, sig);
        setWasmTableEntry(ret, wrapped);
      }
  
      functionsInTableMap.set(func, ret);
  
      return ret;
    };

  
  
  
  
  var removeFunction = (index) => {
      functionsInTableMap.delete(getWasmTableEntry(index));
      setWasmTableEntry(index, null);
      freeTableIndexes.push(index);
    };


  var FS_createPath = FS.createPath;



  var FS_unlink = (path) => FS.unlink(path);

  var FS_createLazyFile = FS.createLazyFile;

  var FS_createDevice = FS.createDevice;

  FS.createPreloadedFile = FS_createPreloadedFile;
  FS.staticInit();
  // Set module methods based on EXPORTED_RUNTIME_METHODS
  Module["FS_createPath"] = FS.createPath;
  Module["FS_createDataFile"] = FS.createDataFile;
  Module["FS_createPreloadedFile"] = FS.createPreloadedFile;
  Module["FS_unlink"] = FS.unlink;
  Module["FS_createLazyFile"] = FS.createLazyFile;
  Module["FS_createDevice"] = FS.createDevice;
  ;
function checkIncomingModuleAPI() {
  ignoredModuleProp('fetchSettings');
}
var wasmImports = {
  /** @export */
  __assert_fail: ___assert_fail,
  /** @export */
  __asyncjs__browser_http_fetch_range_async,
  /** @export */
  __asyncjs__browser_overlay_fetch_range_async,
  /** @export */
  __asyncjs__browser_tcg_js_yield,
  /** @export */
  __asyncjs__qemu_js_sleep,
  /** @export */
  __asyncjs__qio_channel_browser_http_fetch_range_async,
  /** @export */
  __call_sighandler: ___call_sighandler,
  /** @export */
  __syscall_accept4: ___syscall_accept4,
  /** @export */
  __syscall_bind: ___syscall_bind,
  /** @export */
  __syscall_chdir: ___syscall_chdir,
  /** @export */
  __syscall_chmod: ___syscall_chmod,
  /** @export */
  __syscall_connect: ___syscall_connect,
  /** @export */
  __syscall_dup: ___syscall_dup,
  /** @export */
  __syscall_dup3: ___syscall_dup3,
  /** @export */
  __syscall_faccessat: ___syscall_faccessat,
  /** @export */
  __syscall_fallocate: ___syscall_fallocate,
  /** @export */
  __syscall_fchmod: ___syscall_fchmod,
  /** @export */
  __syscall_fchmodat2: ___syscall_fchmodat2,
  /** @export */
  __syscall_fchown32: ___syscall_fchown32,
  /** @export */
  __syscall_fchownat: ___syscall_fchownat,
  /** @export */
  __syscall_fcntl64: ___syscall_fcntl64,
  /** @export */
  __syscall_fstat64: ___syscall_fstat64,
  /** @export */
  __syscall_ftruncate64: ___syscall_ftruncate64,
  /** @export */
  __syscall_getcwd: ___syscall_getcwd,
  /** @export */
  __syscall_getdents64: ___syscall_getdents64,
  /** @export */
  __syscall_getpeername: ___syscall_getpeername,
  /** @export */
  __syscall_getsockname: ___syscall_getsockname,
  /** @export */
  __syscall_getsockopt: ___syscall_getsockopt,
  /** @export */
  __syscall_ioctl: ___syscall_ioctl,
  /** @export */
  __syscall_listen: ___syscall_listen,
  /** @export */
  __syscall_lstat64: ___syscall_lstat64,
  /** @export */
  __syscall_mkdirat: ___syscall_mkdirat,
  /** @export */
  __syscall_newfstatat: ___syscall_newfstatat,
  /** @export */
  __syscall_openat: ___syscall_openat,
  /** @export */
  __syscall_pipe: ___syscall_pipe,
  /** @export */
  __syscall_poll: ___syscall_poll,
  /** @export */
  __syscall_readlinkat: ___syscall_readlinkat,
  /** @export */
  __syscall_recvfrom: ___syscall_recvfrom,
  /** @export */
  __syscall_recvmsg: ___syscall_recvmsg,
  /** @export */
  __syscall_renameat: ___syscall_renameat,
  /** @export */
  __syscall_rmdir: ___syscall_rmdir,
  /** @export */
  __syscall_sendmsg: ___syscall_sendmsg,
  /** @export */
  __syscall_sendto: ___syscall_sendto,
  /** @export */
  __syscall_socket: ___syscall_socket,
  /** @export */
  __syscall_stat64: ___syscall_stat64,
  /** @export */
  __syscall_statfs64: ___syscall_statfs64,
  /** @export */
  __syscall_symlinkat: ___syscall_symlinkat,
  /** @export */
  __syscall_unlinkat: ___syscall_unlinkat,
  /** @export */
  __syscall_utimensat: ___syscall_utimensat,
  /** @export */
  _abort_js: __abort_js,
  /** @export */
  _emscripten_lookup_name: __emscripten_lookup_name,
  /** @export */
  _emscripten_runtime_keepalive_clear: __emscripten_runtime_keepalive_clear,
  /** @export */
  _emscripten_throw_longjmp: __emscripten_throw_longjmp,
  /** @export */
  _gmtime_js: __gmtime_js,
  /** @export */
  _localtime_js: __localtime_js,
  /** @export */
  _mktime_js: __mktime_js,
  /** @export */
  _mmap_js: __mmap_js,
  /** @export */
  _msync_js: __msync_js,
  /** @export */
  _munmap_js: __munmap_js,
  /** @export */
  _tzset_js: __tzset_js,
  /** @export */
  apic_js_stats,
  /** @export */
  browser_canvas_js_event_stats,
  /** @export */
  browser_canvas_js_int_env,
  /** @export */
  browser_canvas_js_pop_input,
  /** @export */
  browser_canvas_js_publish_drain_stats,
  /** @export */
  browser_canvas_js_publish_input_stats,
  /** @export */
  browser_canvas_js_registration_stats,
  /** @export */
  browser_canvas_js_update,
  /** @export */
  browser_chardev_js_read,
  /** @export */
  browser_chardev_js_write,
  /** @export */
  browser_tcg_exec_js_int_env,
  /** @export */
  browser_tcg_exec_js_number_env,
  /** @export */
  browser_tcg_exec_js_string_env,
  /** @export */
  browser_tcg_exec_trace_js_all_enabled,
  /** @export */
  browser_tcg_exec_trace_js_enabled,
  /** @export */
  browser_tcg_exec_trace_stats,
  /** @export */
  browser_tcg_interrupt_js_stats,
  /** @export */
  browser_tcg_js_clock_stats,
  /** @export */
  browser_tcg_js_hpet_delta_guest_timer_drain_slices,
  /** @export */
  browser_tcg_js_hpet_delta_guest_timer_yield_active,
  /** @export */
  browser_tcg_js_hpet_delta_no_guest_timer_skip_active,
  /** @export */
  browser_tcg_js_int_env,
  /** @export */
  browser_tcg_js_late_pc_buckets,
  /** @export */
  browser_tcg_js_pc56867d0_exact_host_yield_active,
  /** @export */
  browser_tcg_js_post873_timer_handoff,
  /** @export */
  browser_tcg_js_post_input_active,
  /** @export */
  browser_tcg_js_post_input_host_yield_interval,
  /** @export */
  browser_tcg_js_post_input_int_env,
  /** @export */
  browser_tcg_js_run_pc_trace,
  /** @export */
  browser_tcg_js_stats,
  /** @export */
  browser_tcg_short_pc_js_stats,
  /** @export */
  clock_time_get: _clock_time_get,
  /** @export */
  cpu_irq_js_stats,
  /** @export */
  cpu_timers_wasm64_js_int_env,
  /** @export */
  cpu_timers_wasm64_js_post_input_scale_ppm,
  /** @export */
  emscripten_asm_const_async_on_main_thread: _emscripten_asm_const_async_on_main_thread,
  /** @export */
  emscripten_asm_const_double: _emscripten_asm_const_double,
  /** @export */
  emscripten_asm_const_int: _emscripten_asm_const_int,
  /** @export */
  emscripten_asm_const_int_sync_on_main_thread: _emscripten_asm_const_int_sync_on_main_thread,
  /** @export */
  emscripten_console_log: _emscripten_console_log,
  /** @export */
  emscripten_date_now: _emscripten_date_now,
  /** @export */
  emscripten_err: _emscripten_err,
  /** @export */
  emscripten_fiber_swap: _emscripten_fiber_swap,
  /** @export */
  emscripten_get_heap_max: _emscripten_get_heap_max,
  /** @export */
  emscripten_get_now: _emscripten_get_now,
  /** @export */
  emscripten_is_main_browser_thread: _emscripten_is_main_browser_thread,
  /** @export */
  emscripten_resize_heap: _emscripten_resize_heap,
  /** @export */
  emscripten_set_keydown_callback_on_thread: _emscripten_set_keydown_callback_on_thread,
  /** @export */
  emscripten_set_keyup_callback_on_thread: _emscripten_set_keyup_callback_on_thread,
  /** @export */
  emscripten_set_mousedown_callback_on_thread: _emscripten_set_mousedown_callback_on_thread,
  /** @export */
  emscripten_set_mousemove_callback_on_thread: _emscripten_set_mousemove_callback_on_thread,
  /** @export */
  emscripten_set_mouseup_callback_on_thread: _emscripten_set_mouseup_callback_on_thread,
  /** @export */
  emscripten_set_wheel_callback_on_thread: _emscripten_set_wheel_callback_on_thread,
  /** @export */
  emscripten_sleep: _emscripten_sleep,
  /** @export */
  environ_get: _environ_get,
  /** @export */
  environ_sizes_get: _environ_sizes_get,
  /** @export */
  exit: _exit,
  /** @export */
  fd_close: _fd_close,
  /** @export */
  fd_fdstat_get: _fd_fdstat_get,
  /** @export */
  fd_pread: _fd_pread,
  /** @export */
  fd_pwrite: _fd_pwrite,
  /** @export */
  fd_read: _fd_read,
  /** @export */
  fd_seek: _fd_seek,
  /** @export */
  fd_sync: _fd_sync,
  /** @export */
  fd_write: _fd_write,
  /** @export */
  ffi_call_js,
  /** @export */
  getaddrinfo: _getaddrinfo,
  /** @export */
  getnameinfo: _getnameinfo,
  /** @export */
  hpet_js_input_boost_min_period_ms,
  /** @export */
  hpet_js_int_env,
  /** @export */
  hpet_js_stats,
  /** @export */
  init_wasm_js,
  /** @export */
  instantiate_wasm,
  /** @export */
  invoke_i,
  /** @export */
  invoke_ii,
  /** @export */
  invoke_iij,
  /** @export */
  invoke_iijj,
  /** @export */
  invoke_ij,
  /** @export */
  invoke_iji,
  /** @export */
  invoke_ijj,
  /** @export */
  invoke_ijjij,
  /** @export */
  invoke_ijjj,
  /** @export */
  invoke_ijjjjii,
  /** @export */
  invoke_j,
  /** @export */
  invoke_ji,
  /** @export */
  invoke_jj,
  /** @export */
  invoke_jjj,
  /** @export */
  invoke_jjji,
  /** @export */
  invoke_jjjj,
  /** @export */
  invoke_v,
  /** @export */
  invoke_vj,
  /** @export */
  invoke_vji,
  /** @export */
  invoke_vjii,
  /** @export */
  invoke_vjj,
  /** @export */
  invoke_vjji,
  /** @export */
  invoke_vjjij,
  /** @export */
  invoke_vjjijj,
  /** @export */
  invoke_vjjji,
  /** @export */
  invoke_vjjjj,
  /** @export */
  invoke_vjjjjj,
  /** @export */
  main_loop_wasm64_epoch_js_stats,
  /** @export */
  main_loop_wasm64_epoch_stats_enabled_js,
  /** @export */
  pit_js_stats,
  /** @export */
  proc_exit: _proc_exit,
  /** @export */
  qemu_input_js_bool_env,
  /** @export */
  qemu_input_js_handler_stats,
  /** @export */
  qemu_input_js_stats,
  /** @export */
  qemu_js_host_tick_hz,
  /** @export */
  tcg_wasm64_target_js_int_env,
  /** @export */
  tcg_wasm64_target_js_string_env,
  /** @export */
  usb_hid_js_int_env,
  /** @export */
  usb_hid_js_report,
  /** @export */
  usb_hid_js_stats,
  /** @export */
  wasm64_exact_preprobe_stats_js_sync,
  /** @export */
  wasm64_get_host_event_seq,
  /** @export */
  wasm64_get_js_instantiate_num,
  /** @export */
  wasm64_get_js_int_env,
  /** @export */
  wasm64_get_js_string_env,
  /** @export */
  wasm64_get_js_uint32_env,
  /** @export */
  wasm64_get_post_input_pc_same_tb_loop_budget,
  /** @export */
  wasm64_get_post_input_runtime_tb_budget,
  /** @export */
  wasm64_get_post_input_same_tb_loop_budget,
  /** @export */
  wasm64_host_event_js_stats,
  /** @export */
  wasm64_ide_stat,
  /** @export */
  wasm64_ioport_stats,
  /** @export */
  wasm64_ioport_stats_enabled_js,
  /** @export */
  wasm64_late_route_bucket_js_stats,
  /** @export */
  wasm64_late_route_control_js_stats,
  /** @export */
  wasm64_late_route_cstats_js_active,
  /** @export */
  wasm64_late_route_cstats_js_flush,
  /** @export */
  wasm64_late_route_top_tb_js_stats,
  /** @export */
  wasm64_partial_resume_js_stats,
  /** @export */
  wasm64_post873_tb_exit_edge_js_stats,
  /** @export */
  wasm64_post_input_force_tci_active,
  /** @export */
  wasm64_post_input_pc_force_tci_active,
  /** @export */
  wasm64_postdiff_exact_probe_stats_js_sync,
  /** @export */
  wasm64_postdiff_state_contract_js_sample,
  /** @export */
  wasm64_postdiff_workunit_stats_js_sync,
  /** @export */
  wasm64_qemu_ldst_pc_ordinal_detail_js_sync,
  /** @export */
  wasm64_qemu_ldst_pc_ordinal_event_js_sync,
  /** @export */
  wasm64_qemu_ldst_pc_ordinal_stats_js_sync,
  /** @export */
  wasm64_qemu_ldst_pc_shape_js_record_raw,
  /** @export */
  wasm64_qemu_ldst_pc_split_stats_js_sync,
  /** @export */
  wasm64_qemu_ldst_pc_stats_js_sync,
  /** @export */
  wasm64_qemu_ldst_stats_js_sync,
  /** @export */
  wasm64_same_tb_loop_js_stats,
  /** @export */
  wasm64_selected_pc_loop_js_stats,
  /** @export */
  wasm64_store_mmu_counter_js_enabled,
  /** @export */
  wasm64_store_mmu_counter_js_flush,
  /** @export */
  wasm64_store_mmu_trace_js_enabled,
  /** @export */
  wasm64_store_mmu_trace_js_record,
  /** @export */
  wasm64_store_mmu_trace_stq_only_js_enabled,
  /** @export */
  wasm64_superblock_background_build_guard_js_stats,
  /** @export */
  wasm64_superblock_boundary_epoch_js_stats,
  /** @export */
  wasm64_superblock_build_js,
  /** @export */
  wasm64_superblock_candidate_js_stats,
  /** @export */
  wasm64_superblock_entry_pc_call_limit_js_stats,
  /** @export */
  wasm64_superblock_exec_js_stats,
  /** @export */
  wasm64_superblock_helper_chain_disable_triggered,
  /** @export */
  wasm64_superblock_helper_chain_skip_consume,
  /** @export */
  wasm64_superblock_inline_helper_budget_admission_blocked,
  /** @export */
  wasm64_superblock_inline_helper_revalidation_boundary,
  /** @export */
  wasm64_superblock_plan_js_stats,
  /** @export */
  wasm64_superblock_post_input_block_active,
  /** @export */
  wasm64_superblock_post_input_interrupt_epoch,
  /** @export */
  wasm64_superblock_post_input_interrupt_pending,
  /** @export */
  wasm64_superblock_resume_followup_js_stats,
  /** @export */
  wasm64_superblock_store_helper_disable_triggered,
  /** @export */
  wasm64_superblock_store_helper_exit_triggered,
  /** @export */
  wasm64_superblock_unknown_missing_budget_admission_blocked,
  /** @export */
  wasm64_superblock_unknown_missing_budget_exhausted,
  /** @export */
  wasm64_tcg_boundary_trace_js_stats,
  /** @export */
  wasm64_tcg_exit_reason_js_stats,
  /** @export */
  wasm64_tci_trace_call_stats,
  /** @export */
  wasm64_tci_trace_js_all,
  /** @export */
  wasm64_tci_trace_js_pc,
  /** @export */
  wasm64_tci_trace_stats,
  /** @export */
  wasm64_tci_yield_js_stats,
  /** @export */
  wasm64_trace_dispatch_js_stats,
  /** @export */
  wasm64_trace_js_stats,
  /** @export */
  wasm64_trace_post_input_active,
  /** @export */
  wasm64_trace_runtime_probe_js_stats,
  /** @export */
  wasm64_x86_cpl_stats,
  /** @export */
  wasm64_x86_cpl_stats_enabled_js,
  /** @export */
  wasm64_x86_tb_state_stats,
  /** @export */
  wasm64_x86_tb_state_stats_enabled_js,
  /** @export */
  x86_hardirq_state_js_stats,
  /** @export */
  x86_interrupt_js_stats,
  /** @export */
  x86_return_js_stats,
  /** @export */
  xhci_js_bool_env,
  /** @export */
  xhci_js_dma_report_stats,
  /** @export */
  xhci_js_event_stats,
  /** @export */
  xhci_js_intr_stats,
  /** @export */
  xhci_js_mmio_stats,
  /** @export */
  xhci_js_ring_stats,
  /** @export */
  xhci_js_stats,
  /** @export */
  xhci_js_trb_stats,
  /** @export */
  xhci_pci_js_bool_env,
  /** @export */
  xhci_pci_js_intr_stats
};
var wasmExports;
createWasm();
var ___wasm_call_ctors = createExportWrapper('__wasm_call_ctors', 0);
var _ntohs = createExportWrapper('ntohs', 1);
var _htonl = createExportWrapper('htonl', 1);
var _htons = createExportWrapper('htons', 1);
var _strerror = createExportWrapper('strerror', 1);
var _qemu_wasm64_trace_light_stats_flush = Module['_qemu_wasm64_trace_light_stats_flush'] = createExportWrapper('qemu_wasm64_trace_light_stats_flush', 0);
var _qemu_wasm64_store_mmu_counter_flush = Module['_qemu_wasm64_store_mmu_counter_flush'] = createExportWrapper('qemu_wasm64_store_mmu_counter_flush', 0);
var _qemu_wasm64_browser_tcg_host_wake = Module['_qemu_wasm64_browser_tcg_host_wake'] = createExportWrapper('qemu_wasm64_browser_tcg_host_wake', 0);
var _malloc = createExportWrapper('malloc', 1);
var _free = createExportWrapper('free', 1);
var _fflush = createExportWrapper('fflush', 1);
var _main = Module['_main'] = createExportWrapper('__main_argc_argv', 2);
var _emscripten_stack_get_end = () => (_emscripten_stack_get_end = wasmExports['emscripten_stack_get_end'])();
var _emscripten_stack_get_base = () => (_emscripten_stack_get_base = wasmExports['emscripten_stack_get_base'])();
var _emscripten_builtin_memalign = createExportWrapper('emscripten_builtin_memalign', 2);
var _setThrew = createExportWrapper('setThrew', 2);
var _emscripten_stack_init = () => (_emscripten_stack_init = wasmExports['emscripten_stack_init'])();
var _emscripten_stack_set_limits = (a0, a1) => (_emscripten_stack_set_limits = wasmExports['emscripten_stack_set_limits'])(a0, a1);
var _emscripten_stack_get_free = () => (_emscripten_stack_get_free = wasmExports['emscripten_stack_get_free'])();
var __emscripten_stack_restore = (a0) => (__emscripten_stack_restore = wasmExports['_emscripten_stack_restore'])(a0);
var __emscripten_stack_alloc = (a0) => (__emscripten_stack_alloc = wasmExports['_emscripten_stack_alloc'])(a0);
var _emscripten_stack_get_current = () => (_emscripten_stack_get_current = wasmExports['emscripten_stack_get_current'])();
var dynCall_vjj = Module['dynCall_vjj'] = createExportWrapper('dynCall_vjj', 3);
var dynCall_v = Module['dynCall_v'] = createExportWrapper('dynCall_v', 1);
var dynCall_ijji = Module['dynCall_ijji'] = createExportWrapper('dynCall_ijji', 4);
var dynCall_jj = Module['dynCall_jj'] = createExportWrapper('dynCall_jj', 2);
var dynCall_vjjj = Module['dynCall_vjjj'] = createExportWrapper('dynCall_vjjj', 4);
var dynCall_vj = Module['dynCall_vj'] = createExportWrapper('dynCall_vj', 2);
var dynCall_vji = Module['dynCall_vji'] = createExportWrapper('dynCall_vji', 3);
var dynCall_ijjij = Module['dynCall_ijjij'] = createExportWrapper('dynCall_ijjij', 5);
var dynCall_ijjj = Module['dynCall_ijjj'] = createExportWrapper('dynCall_ijjj', 4);
var dynCall_ijj = Module['dynCall_ijj'] = createExportWrapper('dynCall_ijj', 3);
var dynCall_vijj = Module['dynCall_vijj'] = createExportWrapper('dynCall_vijj', 4);
var dynCall_vjii = Module['dynCall_vjii'] = createExportWrapper('dynCall_vjii', 4);
var dynCall_vjjjj = Module['dynCall_vjjjj'] = createExportWrapper('dynCall_vjjjj', 5);
var dynCall_vjjjjj = Module['dynCall_vjjjjj'] = createExportWrapper('dynCall_vjjjjj', 6);
var dynCall_jjj = Module['dynCall_jjj'] = createExportWrapper('dynCall_jjj', 3);
var dynCall_ijij = Module['dynCall_ijij'] = createExportWrapper('dynCall_ijij', 4);
var dynCall_vjiiii = Module['dynCall_vjiiii'] = createExportWrapper('dynCall_vjiiii', 6);
var dynCall_iij = Module['dynCall_iij'] = createExportWrapper('dynCall_iij', 3);
var dynCall_ijiij = Module['dynCall_ijiij'] = createExportWrapper('dynCall_ijiij', 5);
var dynCall_ij = Module['dynCall_ij'] = createExportWrapper('dynCall_ij', 2);
var dynCall_iiii = Module['dynCall_iiii'] = createExportWrapper('dynCall_iiii', 4);
var dynCall_iijj = Module['dynCall_iijj'] = createExportWrapper('dynCall_iijj', 4);
var dynCall_iji = Module['dynCall_iji'] = createExportWrapper('dynCall_iji', 3);
var dynCall_vjji = Module['dynCall_vjji'] = createExportWrapper('dynCall_vjji', 4);
var dynCall_vjiii = Module['dynCall_vjiii'] = createExportWrapper('dynCall_vjiii', 5);
var dynCall_jjii = Module['dynCall_jjii'] = createExportWrapper('dynCall_jjii', 4);
var dynCall_vjiiiijjjj = Module['dynCall_vjiiiijjjj'] = createExportWrapper('dynCall_vjiiiijjjj', 10);
var dynCall_viij = Module['dynCall_viij'] = createExportWrapper('dynCall_viij', 4);
var dynCall_vjjijj = Module['dynCall_vjjijj'] = createExportWrapper('dynCall_vjjijj', 6);
var dynCall_i = Module['dynCall_i'] = createExportWrapper('dynCall_i', 1);
var dynCall_vjjij = Module['dynCall_vjjij'] = createExportWrapper('dynCall_vjjij', 5);
var dynCall_jjjj = Module['dynCall_jjjj'] = createExportWrapper('dynCall_jjjj', 4);
var dynCall_jjij = Module['dynCall_jjij'] = createExportWrapper('dynCall_jjij', 4);
var dynCall_ijjiii = Module['dynCall_ijjiii'] = createExportWrapper('dynCall_ijjiii', 6);
var dynCall_jjjjji = Module['dynCall_jjjjji'] = createExportWrapper('dynCall_jjjjji', 6);
var dynCall_ijjii = Module['dynCall_ijjii'] = createExportWrapper('dynCall_ijjii', 5);
var dynCall_jjjji = Module['dynCall_jjjji'] = createExportWrapper('dynCall_jjjji', 5);
var dynCall_vjij = Module['dynCall_vjij'] = createExportWrapper('dynCall_vjij', 4);
var dynCall_vjjji = Module['dynCall_vjjji'] = createExportWrapper('dynCall_vjjji', 5);
var dynCall_ijijj = Module['dynCall_ijijj'] = createExportWrapper('dynCall_ijijj', 5);
var dynCall_jjji = Module['dynCall_jjji'] = createExportWrapper('dynCall_jjji', 4);
var dynCall_vij = Module['dynCall_vij'] = createExportWrapper('dynCall_vij', 3);
var dynCall_vjid = Module['dynCall_vjid'] = createExportWrapper('dynCall_vjid', 4);
var dynCall_ijiii = Module['dynCall_ijiii'] = createExportWrapper('dynCall_ijiii', 5);
var dynCall_vjijj = Module['dynCall_vjijj'] = createExportWrapper('dynCall_vjijj', 5);
var dynCall_ijiiji = Module['dynCall_ijiiji'] = createExportWrapper('dynCall_ijiiji', 6);
var dynCall_ijjjij = Module['dynCall_ijjjij'] = createExportWrapper('dynCall_ijjjij', 6);
var dynCall_ijjjjjj = Module['dynCall_ijjjjjj'] = createExportWrapper('dynCall_ijjjjjj', 7);
var dynCall_vjiiiiii = Module['dynCall_vjiiiiii'] = createExportWrapper('dynCall_vjiiiiii', 8);
var dynCall_jjjiii = Module['dynCall_jjjiii'] = createExportWrapper('dynCall_jjjiii', 6);
var dynCall_ijijii = Module['dynCall_ijijii'] = createExportWrapper('dynCall_ijijii', 6);
var dynCall_jjjjjj = Module['dynCall_jjjjjj'] = createExportWrapper('dynCall_jjjjjj', 6);
var dynCall_ijii = Module['dynCall_ijii'] = createExportWrapper('dynCall_ijii', 4);
var dynCall_vjiji = Module['dynCall_vjiji'] = createExportWrapper('dynCall_vjiji', 5);
var dynCall_vjjiii = Module['dynCall_vjjiii'] = createExportWrapper('dynCall_vjjiii', 6);
var dynCall_jjjjj = Module['dynCall_jjjjj'] = createExportWrapper('dynCall_jjjjj', 5);
var dynCall_vjjjii = Module['dynCall_vjjjii'] = createExportWrapper('dynCall_vjjjii', 6);
var dynCall_vjjiji = Module['dynCall_vjjiji'] = createExportWrapper('dynCall_vjjiji', 6);
var dynCall_ijjjj = Module['dynCall_ijjjj'] = createExportWrapper('dynCall_ijjjj', 5);
var dynCall_ijjjjj = Module['dynCall_ijjjjj'] = createExportWrapper('dynCall_ijjjjj', 6);
var dynCall_jjiji = Module['dynCall_jjiji'] = createExportWrapper('dynCall_jjiji', 5);
var dynCall_ijjiij = Module['dynCall_ijjiij'] = createExportWrapper('dynCall_ijjiij', 6);
var dynCall_jjiijj = Module['dynCall_jjiijj'] = createExportWrapper('dynCall_jjiijj', 6);
var dynCall_vjjiij = Module['dynCall_vjjiij'] = createExportWrapper('dynCall_vjjiij', 6);
var dynCall_vjjiiiij = Module['dynCall_vjjiiiij'] = createExportWrapper('dynCall_vjjiiiij', 8);
var dynCall_jji = Module['dynCall_jji'] = createExportWrapper('dynCall_jji', 3);
var dynCall_j = Module['dynCall_j'] = createExportWrapper('dynCall_j', 1);
var dynCall_ijiji = Module['dynCall_ijiji'] = createExportWrapper('dynCall_ijiji', 5);
var dynCall_ijjijj = Module['dynCall_ijjijj'] = createExportWrapper('dynCall_ijjijj', 6);
var dynCall_vi = Module['dynCall_vi'] = createExportWrapper('dynCall_vi', 2);
var dynCall_vjjijjjjj = Module['dynCall_vjjijjjjj'] = createExportWrapper('dynCall_vjjijjjjj', 9);
var dynCall_ijjjji = Module['dynCall_ijjjji'] = createExportWrapper('dynCall_ijjjji', 6);
var dynCall_ijjji = Module['dynCall_ijjji'] = createExportWrapper('dynCall_ijjji', 5);
var dynCall_ijjjiijj = Module['dynCall_ijjjiijj'] = createExportWrapper('dynCall_ijjjiijj', 8);
var dynCall_vjijjj = Module['dynCall_vjijjj'] = createExportWrapper('dynCall_vjijjj', 6);
var dynCall_iijjijij = Module['dynCall_iijjijij'] = createExportWrapper('dynCall_iijjijij', 8);
var dynCall_ijjjiij = Module['dynCall_ijjjiij'] = createExportWrapper('dynCall_ijjjiij', 7);
var dynCall_iiiij = Module['dynCall_iiiij'] = createExportWrapper('dynCall_iiiij', 5);
var dynCall_jjjjjjij = Module['dynCall_jjjjjjij'] = createExportWrapper('dynCall_jjjjjjij', 8);
var dynCall_jjjij = Module['dynCall_jjjij'] = createExportWrapper('dynCall_jjjij', 5);
var dynCall_vjjjjjj = Module['dynCall_vjjjjjj'] = createExportWrapper('dynCall_vjjjjjj', 7);
var dynCall_ii = Module['dynCall_ii'] = createExportWrapper('dynCall_ii', 2);
var dynCall_iiiiiij = Module['dynCall_iiiiiij'] = createExportWrapper('dynCall_iiiiiij', 7);
var dynCall_jjjijij = Module['dynCall_jjjijij'] = createExportWrapper('dynCall_jjjijij', 7);
var dynCall_jjijij = Module['dynCall_jjijij'] = createExportWrapper('dynCall_jjijij', 6);
var dynCall_vjjjij = Module['dynCall_vjjjij'] = createExportWrapper('dynCall_vjjjij', 6);
var dynCall_vjiiiij = Module['dynCall_vjiiiij'] = createExportWrapper('dynCall_vjiiiij', 7);
var dynCall_iii = Module['dynCall_iii'] = createExportWrapper('dynCall_iii', 3);
var dynCall_vjiiijii = Module['dynCall_vjiiijii'] = createExportWrapper('dynCall_vjiiijii', 8);
var dynCall_vjiiiii = Module['dynCall_vjiiiii'] = createExportWrapper('dynCall_vjiiiii', 7);
var dynCall_vjiiij = Module['dynCall_vjiiij'] = createExportWrapper('dynCall_vjiiij', 6);
var dynCall_vjiiiijijiji = Module['dynCall_vjiiiijijiji'] = createExportWrapper('dynCall_vjiiiijijiji', 12);
var dynCall_vijjj = Module['dynCall_vijjj'] = createExportWrapper('dynCall_vijjj', 5);
var dynCall_ijjiiiiii = Module['dynCall_ijjiiiiii'] = createExportWrapper('dynCall_ijjiiiiii', 9);
var dynCall_ijjijdd = Module['dynCall_ijjijdd'] = createExportWrapper('dynCall_ijjijdd', 7);
var dynCall_vjiiiiiiiij = Module['dynCall_vjiiiiiiiij'] = createExportWrapper('dynCall_vjiiiiiiiij', 11);
var dynCall_vjjijjj = Module['dynCall_vjjijjj'] = createExportWrapper('dynCall_vjjijjj', 7);
var dynCall_vjjjjjjjj = Module['dynCall_vjjjjjjjj'] = createExportWrapper('dynCall_vjjjjjjjj', 9);
var dynCall_jjjjjjjj = Module['dynCall_jjjjjjjj'] = createExportWrapper('dynCall_jjjjjjjj', 8);
var dynCall_ijjjjjjjj = Module['dynCall_ijjjjjjjj'] = createExportWrapper('dynCall_ijjjjjjjj', 9);
var dynCall_jjjiiiijjijjj = Module['dynCall_jjjiiiijjijjj'] = createExportWrapper('dynCall_jjjiiiijjijjj', 13);
var dynCall_vjjii = Module['dynCall_vjjii'] = createExportWrapper('dynCall_vjjii', 5);
var dynCall_ijjiiiijiiii = Module['dynCall_ijjiiiijiiii'] = createExportWrapper('dynCall_ijjiiiijiiii', 12);
var dynCall_vijji = Module['dynCall_vijji'] = createExportWrapper('dynCall_vijji', 5);
var dynCall_ijjiiiij = Module['dynCall_ijjiiiij'] = createExportWrapper('dynCall_ijjiiiij', 8);
var dynCall_jjijj = Module['dynCall_jjijj'] = createExportWrapper('dynCall_jjijj', 5);
var dynCall_ijjjjii = Module['dynCall_ijjjjii'] = createExportWrapper('dynCall_ijjjjii', 7);
var dynCall_ji = Module['dynCall_ji'] = createExportWrapper('dynCall_ji', 2);
var dynCall_vjjjjjjj = Module['dynCall_vjjjjjjj'] = createExportWrapper('dynCall_vjjjjjjj', 8);
var dynCall_vjijij = Module['dynCall_vjijij'] = createExportWrapper('dynCall_vjijij', 6);
var dynCall_vjiij = Module['dynCall_vjiij'] = createExportWrapper('dynCall_vjiij', 5);
var dynCall_vjjjji = Module['dynCall_vjjjji'] = createExportWrapper('dynCall_vjjjji', 6);
var dynCall_jiji = Module['dynCall_jiji'] = createExportWrapper('dynCall_jiji', 4);
var dynCall_vjjjjji = Module['dynCall_vjjjjji'] = createExportWrapper('dynCall_vjjjjji', 7);
var dynCall_vjjjjjii = Module['dynCall_vjjjjjii'] = createExportWrapper('dynCall_vjjjjjii', 8);
var dynCall_vjjjjjij = Module['dynCall_vjjjjjij'] = createExportWrapper('dynCall_vjjjjjij', 8);
var dynCall_ijjjjjij = Module['dynCall_ijjjjjij'] = createExportWrapper('dynCall_ijjjjjij', 8);
var dynCall_ijjjjjjj = Module['dynCall_ijjjjjjj'] = createExportWrapper('dynCall_ijjjjjjj', 8);
var dynCall_jij = Module['dynCall_jij'] = createExportWrapper('dynCall_jij', 3);
var dynCall_viijjij = Module['dynCall_viijjij'] = createExportWrapper('dynCall_viijjij', 7);
var dynCall_ijijjjjj = Module['dynCall_ijijjjjj'] = createExportWrapper('dynCall_ijijjjjj', 8);
var dynCall_ijjjjji = Module['dynCall_ijjjjji'] = createExportWrapper('dynCall_ijjjjji', 7);
var dynCall_ijjjjij = Module['dynCall_ijjjjij'] = createExportWrapper('dynCall_ijjjjij', 7);
var dynCall_ijjiiij = Module['dynCall_ijjiiij'] = createExportWrapper('dynCall_ijjiiij', 7);
var dynCall_jjjjjijj = Module['dynCall_jjjjjijj'] = createExportWrapper('dynCall_jjjjjijj', 8);
var dynCall_ijjjjjjii = Module['dynCall_ijjjjjjii'] = createExportWrapper('dynCall_ijjjjjjii', 9);
var dynCall_ijjjjjijj = Module['dynCall_ijjjjjijj'] = createExportWrapper('dynCall_ijjjjjijj', 9);
var dynCall_ijjiji = Module['dynCall_ijjiji'] = createExportWrapper('dynCall_ijjiji', 6);
var dynCall_jjiiiiijj = Module['dynCall_jjiiiiijj'] = createExportWrapper('dynCall_jjiiiiijj', 9);
var dynCall_jjjjjjj = Module['dynCall_jjjjjjj'] = createExportWrapper('dynCall_jjjjjjj', 7);
var dynCall_vjiiijj = Module['dynCall_vjiiijj'] = createExportWrapper('dynCall_vjiiijj', 7);
var dynCall_vjijjji = Module['dynCall_vjijjji'] = createExportWrapper('dynCall_vjijjji', 7);
var dynCall_ijjiiiiiii = Module['dynCall_ijjiiiiiii'] = createExportWrapper('dynCall_ijjiiiiiii', 10);
var dynCall_ijjjjjii = Module['dynCall_ijjjjjii'] = createExportWrapper('dynCall_ijjjjjii', 8);
var dynCall_vjjjijjj = Module['dynCall_vjjjijjj'] = createExportWrapper('dynCall_vjjjijjj', 8);
var dynCall_jjjijj = Module['dynCall_jjjijj'] = createExportWrapper('dynCall_jjjijj', 6);
var dynCall_vjjiijjj = Module['dynCall_vjjiijjj'] = createExportWrapper('dynCall_vjjiijjj', 8);
var dynCall_ijijjj = Module['dynCall_ijijjj'] = createExportWrapper('dynCall_ijijjj', 6);
var dynCall_ijjiijjj = Module['dynCall_ijjiijjj'] = createExportWrapper('dynCall_ijjiijjj', 8);
var dynCall_vjjjjjijjj = Module['dynCall_vjjjjjijjj'] = createExportWrapper('dynCall_vjjjjjijjj', 10);
var dynCall_jiijj = Module['dynCall_jiijj'] = createExportWrapper('dynCall_jiijj', 5);
var dynCall_jjiij = Module['dynCall_jjiij'] = createExportWrapper('dynCall_jjiij', 5);
var dynCall_jjijjj = Module['dynCall_jjijjj'] = createExportWrapper('dynCall_jjijjj', 6);
var dynCall_vjjiijjjjj = Module['dynCall_vjjiijjjjj'] = createExportWrapper('dynCall_vjjiijjjjj', 10);
var dynCall_vjjiiijjj = Module['dynCall_vjjiiijjj'] = createExportWrapper('dynCall_vjjiiijjj', 9);
var dynCall_vjiijjj = Module['dynCall_vjiijjj'] = createExportWrapper('dynCall_vjiijjj', 7);
var dynCall_ijijjjjjjj = Module['dynCall_ijijjjjjjj'] = createExportWrapper('dynCall_ijijjjjjjj', 10);
var dynCall_vjiijjjjj = Module['dynCall_vjiijjjjj'] = createExportWrapper('dynCall_vjiijjjjj', 9);
var dynCall_vijjjj = Module['dynCall_vijjjj'] = createExportWrapper('dynCall_vijjjj', 6);
var dynCall_ijjjjjijjj = Module['dynCall_ijjjjjijjj'] = createExportWrapper('dynCall_ijjjjjijjj', 10);
var dynCall_jjijjjj = Module['dynCall_jjijjjj'] = createExportWrapper('dynCall_jjijjjj', 7);
var dynCall_iiij = Module['dynCall_iiij'] = createExportWrapper('dynCall_iiij', 4);
var dynCall_vjijjjj = Module['dynCall_vjijjjj'] = createExportWrapper('dynCall_vjijjjj', 7);
var dynCall_vjjiijjjj = Module['dynCall_vjjiijjjj'] = createExportWrapper('dynCall_vjjiijjjj', 9);
var dynCall_vjjjjjjjiijjjj = Module['dynCall_vjjjjjjjiijjjj'] = createExportWrapper('dynCall_vjjjjjjjiijjjj', 14);
var dynCall_vjjjiijjjj = Module['dynCall_vjjjiijjjj'] = createExportWrapper('dynCall_vjjjiijjjj', 10);
var dynCall_jjjiijj = Module['dynCall_jjjiijj'] = createExportWrapper('dynCall_jjjiijj', 7);
var dynCall_ijjijijj = Module['dynCall_ijjijijj'] = createExportWrapper('dynCall_ijjijijj', 8);
var dynCall_ijjijjjj = Module['dynCall_ijjijjjj'] = createExportWrapper('dynCall_ijjijjjj', 8);
var dynCall_iijjj = Module['dynCall_iijjj'] = createExportWrapper('dynCall_iijjj', 5);
var dynCall_jjjiij = Module['dynCall_jjjiij'] = createExportWrapper('dynCall_jjjiij', 6);
var dynCall_ijdiiii = Module['dynCall_ijdiiii'] = createExportWrapper('dynCall_ijdiiii', 7);
var _asyncify_start_unwind = createExportWrapper('asyncify_start_unwind', 1);
var _asyncify_stop_unwind = createExportWrapper('asyncify_stop_unwind', 0);
var _asyncify_start_rewind = createExportWrapper('asyncify_start_rewind', 1);
var _asyncify_stop_rewind = createExportWrapper('asyncify_stop_rewind', 0);

function invoke_v(index) {
  var sp = stackSave();
  try {
    dynCall_v(Number(index));
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_vjjijj(index,a1,a2,a3,a4,a5) {
  var sp = stackSave();
  try {
    dynCall_vjjijj(Number(index),a1,a2,a3,a4,a5);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_vj(index,a1) {
  var sp = stackSave();
  try {
    dynCall_vj(Number(index),a1);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_i(index) {
  var sp = stackSave();
  try {
    return dynCall_i(Number(index));
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_vjj(index,a1,a2) {
  var sp = stackSave();
  try {
    dynCall_vjj(Number(index),a1,a2);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_ij(index,a1) {
  var sp = stackSave();
  try {
    return dynCall_ij(Number(index),a1);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_jjj(index,a1,a2) {
  var sp = stackSave();
  try {
    return dynCall_jjj(Number(index),a1,a2);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
    return 0n;
  }
}

function invoke_vjjij(index,a1,a2,a3,a4) {
  var sp = stackSave();
  try {
    dynCall_vjjij(Number(index),a1,a2,a3,a4);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_jjjj(index,a1,a2,a3) {
  var sp = stackSave();
  try {
    return dynCall_jjjj(Number(index),a1,a2,a3);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
    return 0n;
  }
}

function invoke_ijj(index,a1,a2) {
  var sp = stackSave();
  try {
    return dynCall_ijj(Number(index),a1,a2);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_vjjjjj(index,a1,a2,a3,a4,a5) {
  var sp = stackSave();
  try {
    dynCall_vjjjjj(Number(index),a1,a2,a3,a4,a5);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_ijjj(index,a1,a2,a3) {
  var sp = stackSave();
  try {
    return dynCall_ijjj(Number(index),a1,a2,a3);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_jj(index,a1) {
  var sp = stackSave();
  try {
    return dynCall_jj(Number(index),a1);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
    return 0n;
  }
}

function invoke_vji(index,a1,a2) {
  var sp = stackSave();
  try {
    dynCall_vji(Number(index),a1,a2);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_vjjjj(index,a1,a2,a3,a4) {
  var sp = stackSave();
  try {
    dynCall_vjjjj(Number(index),a1,a2,a3,a4);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_ijjij(index,a1,a2,a3,a4) {
  var sp = stackSave();
  try {
    return dynCall_ijjij(Number(index),a1,a2,a3,a4);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_ijjjjii(index,a1,a2,a3,a4,a5,a6) {
  var sp = stackSave();
  try {
    return dynCall_ijjjjii(Number(index),a1,a2,a3,a4,a5,a6);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_jjji(index,a1,a2,a3) {
  var sp = stackSave();
  try {
    return dynCall_jjji(Number(index),a1,a2,a3);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
    return 0n;
  }
}

function invoke_ji(index,a1) {
  var sp = stackSave();
  try {
    return dynCall_ji(Number(index),a1);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
    return 0n;
  }
}

function invoke_j(index) {
  var sp = stackSave();
  try {
    return dynCall_j(Number(index));
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
    return 0n;
  }
}

function invoke_iij(index,a1,a2) {
  var sp = stackSave();
  try {
    return dynCall_iij(Number(index),a1,a2);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_vjii(index,a1,a2,a3) {
  var sp = stackSave();
  try {
    dynCall_vjii(Number(index),a1,a2,a3);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_ii(index,a1) {
  var sp = stackSave();
  try {
    return dynCall_ii(Number(index),a1);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_vjji(index,a1,a2,a3) {
  var sp = stackSave();
  try {
    dynCall_vjji(Number(index),a1,a2,a3);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_vjjji(index,a1,a2,a3,a4) {
  var sp = stackSave();
  try {
    dynCall_vjjji(Number(index),a1,a2,a3,a4);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_iji(index,a1,a2) {
  var sp = stackSave();
  try {
    return dynCall_iji(Number(index),a1,a2);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

function invoke_iijj(index,a1,a2,a3) {
  var sp = stackSave();
  try {
    return dynCall_iijj(Number(index),a1,a2,a3);
  } catch(e) {
    stackRestore(sp);
    if (e !== e+0) throw e;
    _setThrew(1, 0);
  }
}

// Argument name here must shadow the `wasmExports` global so
// that it is recognised by metadce and minify-import-export-names
// passes.
function applySignatureConversions(wasmExports) {
  // First, make a copy of the incoming exports object
  wasmExports = Object.assign({}, wasmExports);
  var makeWrapper_p_ = (f) => (a0) => Number(f(a0));
  var makeWrapper_pp = (f) => (a0) => Number(f(BigInt(a0)));
  var makeWrapper__p = (f) => (a0) => f(BigInt(a0));
  var makeWrapper___PP = (f) => (a0, a1, a2) => f(a0, BigInt(a1 ? a1 : 0), BigInt(a2 ? a2 : 0));
  var makeWrapper_p = (f) => () => Number(f());
  var makeWrapper_ppp = (f) => (a0, a1) => Number(f(BigInt(a0), BigInt(a1)));
  var makeWrapper__pp = (f) => (a0, a1) => f(BigInt(a0), BigInt(a1));
  var makeWrapper__p__ = (f) => (a0, a1, a2) => f(BigInt(a0), a1, a2);
  var makeWrapper__p___ = (f) => (a0, a1, a2, a3) => f(BigInt(a0), a1, a2, a3);
  var makeWrapper__p_ = (f) => (a0, a1) => f(BigInt(a0), a1);
  var makeWrapper__p____ = (f) => (a0, a1, a2, a3, a4) => f(BigInt(a0), a1, a2, a3, a4);
  var makeWrapper__p_____ = (f) => (a0, a1, a2, a3, a4, a5) => f(BigInt(a0), a1, a2, a3, a4, a5);
  var makeWrapper__p_________ = (f) => (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9) => f(BigInt(a0), a1, a2, a3, a4, a5, a6, a7, a8, a9);
  var makeWrapper__p______ = (f) => (a0, a1, a2, a3, a4, a5, a6) => f(BigInt(a0), a1, a2, a3, a4, a5, a6);
  var makeWrapper__p_______ = (f) => (a0, a1, a2, a3, a4, a5, a6, a7) => f(BigInt(a0), a1, a2, a3, a4, a5, a6, a7);
  var makeWrapper__p________ = (f) => (a0, a1, a2, a3, a4, a5, a6, a7, a8) => f(BigInt(a0), a1, a2, a3, a4, a5, a6, a7, a8);
  var makeWrapper__p___________ = (f) => (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11) => f(BigInt(a0), a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11);
  var makeWrapper__p__________ = (f) => (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10) => f(BigInt(a0), a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);
  var makeWrapper__p____________ = (f) => (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12) => f(BigInt(a0), a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12);
  var makeWrapper__p_____________ = (f) => (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13) => f(BigInt(a0), a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13);

  wasmExports['strerror'] = makeWrapper_p_(wasmExports['strerror']);
  wasmExports['malloc'] = makeWrapper_pp(wasmExports['malloc']);
  wasmExports['free'] = makeWrapper__p(wasmExports['free']);
  wasmExports['fflush'] = makeWrapper__p(wasmExports['fflush']);
  wasmExports['__main_argc_argv'] = makeWrapper___PP(wasmExports['__main_argc_argv']);
  wasmExports['emscripten_stack_get_end'] = makeWrapper_p(wasmExports['emscripten_stack_get_end']);
  wasmExports['emscripten_stack_get_base'] = makeWrapper_p(wasmExports['emscripten_stack_get_base']);
  wasmExports['emscripten_builtin_memalign'] = makeWrapper_ppp(wasmExports['emscripten_builtin_memalign']);
  wasmExports['setThrew'] = makeWrapper__p(wasmExports['setThrew']);
  wasmExports['emscripten_stack_set_limits'] = makeWrapper__pp(wasmExports['emscripten_stack_set_limits']);
  wasmExports['_emscripten_stack_restore'] = makeWrapper__p(wasmExports['_emscripten_stack_restore']);
  wasmExports['_emscripten_stack_alloc'] = makeWrapper_pp(wasmExports['_emscripten_stack_alloc']);
  wasmExports['emscripten_stack_get_current'] = makeWrapper_p(wasmExports['emscripten_stack_get_current']);
  wasmExports['dynCall_vjj'] = makeWrapper__p__(wasmExports['dynCall_vjj']);
  wasmExports['dynCall_v'] = makeWrapper__p(wasmExports['dynCall_v']);
  wasmExports['dynCall_ijji'] = makeWrapper__p___(wasmExports['dynCall_ijji']);
  wasmExports['dynCall_jj'] = makeWrapper__p_(wasmExports['dynCall_jj']);
  wasmExports['dynCall_vjjj'] = makeWrapper__p___(wasmExports['dynCall_vjjj']);
  wasmExports['dynCall_vj'] = makeWrapper__p_(wasmExports['dynCall_vj']);
  wasmExports['dynCall_vji'] = makeWrapper__p__(wasmExports['dynCall_vji']);
  wasmExports['dynCall_ijjij'] = makeWrapper__p____(wasmExports['dynCall_ijjij']);
  wasmExports['dynCall_ijjj'] = makeWrapper__p___(wasmExports['dynCall_ijjj']);
  wasmExports['dynCall_ijj'] = makeWrapper__p__(wasmExports['dynCall_ijj']);
  wasmExports['dynCall_vijj'] = makeWrapper__p___(wasmExports['dynCall_vijj']);
  wasmExports['dynCall_vjii'] = makeWrapper__p___(wasmExports['dynCall_vjii']);
  wasmExports['dynCall_vjjjj'] = makeWrapper__p____(wasmExports['dynCall_vjjjj']);
  wasmExports['dynCall_vjjjjj'] = makeWrapper__p_____(wasmExports['dynCall_vjjjjj']);
  wasmExports['dynCall_jjj'] = makeWrapper__p__(wasmExports['dynCall_jjj']);
  wasmExports['dynCall_ijij'] = makeWrapper__p___(wasmExports['dynCall_ijij']);
  wasmExports['dynCall_vjiiii'] = makeWrapper__p_____(wasmExports['dynCall_vjiiii']);
  wasmExports['dynCall_iij'] = makeWrapper__p__(wasmExports['dynCall_iij']);
  wasmExports['dynCall_ijiij'] = makeWrapper__p____(wasmExports['dynCall_ijiij']);
  wasmExports['dynCall_ij'] = makeWrapper__p_(wasmExports['dynCall_ij']);
  wasmExports['dynCall_iiii'] = makeWrapper__p___(wasmExports['dynCall_iiii']);
  wasmExports['dynCall_iijj'] = makeWrapper__p___(wasmExports['dynCall_iijj']);
  wasmExports['dynCall_iji'] = makeWrapper__p__(wasmExports['dynCall_iji']);
  wasmExports['dynCall_vjji'] = makeWrapper__p___(wasmExports['dynCall_vjji']);
  wasmExports['dynCall_vjiii'] = makeWrapper__p____(wasmExports['dynCall_vjiii']);
  wasmExports['dynCall_jjii'] = makeWrapper__p___(wasmExports['dynCall_jjii']);
  wasmExports['dynCall_vjiiiijjjj'] = makeWrapper__p_________(wasmExports['dynCall_vjiiiijjjj']);
  wasmExports['dynCall_viij'] = makeWrapper__p___(wasmExports['dynCall_viij']);
  wasmExports['dynCall_vjjijj'] = makeWrapper__p_____(wasmExports['dynCall_vjjijj']);
  wasmExports['dynCall_i'] = makeWrapper__p(wasmExports['dynCall_i']);
  wasmExports['dynCall_vjjij'] = makeWrapper__p____(wasmExports['dynCall_vjjij']);
  wasmExports['dynCall_jjjj'] = makeWrapper__p___(wasmExports['dynCall_jjjj']);
  wasmExports['dynCall_jjij'] = makeWrapper__p___(wasmExports['dynCall_jjij']);
  wasmExports['dynCall_ijjiii'] = makeWrapper__p_____(wasmExports['dynCall_ijjiii']);
  wasmExports['dynCall_jjjjji'] = makeWrapper__p_____(wasmExports['dynCall_jjjjji']);
  wasmExports['dynCall_ijjii'] = makeWrapper__p____(wasmExports['dynCall_ijjii']);
  wasmExports['dynCall_jjjji'] = makeWrapper__p____(wasmExports['dynCall_jjjji']);
  wasmExports['dynCall_vjij'] = makeWrapper__p___(wasmExports['dynCall_vjij']);
  wasmExports['dynCall_vjjji'] = makeWrapper__p____(wasmExports['dynCall_vjjji']);
  wasmExports['dynCall_ijijj'] = makeWrapper__p____(wasmExports['dynCall_ijijj']);
  wasmExports['dynCall_jjji'] = makeWrapper__p___(wasmExports['dynCall_jjji']);
  wasmExports['dynCall_vij'] = makeWrapper__p__(wasmExports['dynCall_vij']);
  wasmExports['dynCall_vjid'] = makeWrapper__p___(wasmExports['dynCall_vjid']);
  wasmExports['dynCall_ijiii'] = makeWrapper__p____(wasmExports['dynCall_ijiii']);
  wasmExports['dynCall_vjijj'] = makeWrapper__p____(wasmExports['dynCall_vjijj']);
  wasmExports['dynCall_ijiiji'] = makeWrapper__p_____(wasmExports['dynCall_ijiiji']);
  wasmExports['dynCall_ijjjij'] = makeWrapper__p_____(wasmExports['dynCall_ijjjij']);
  wasmExports['dynCall_ijjjjjj'] = makeWrapper__p______(wasmExports['dynCall_ijjjjjj']);
  wasmExports['dynCall_vjiiiiii'] = makeWrapper__p_______(wasmExports['dynCall_vjiiiiii']);
  wasmExports['dynCall_jjjiii'] = makeWrapper__p_____(wasmExports['dynCall_jjjiii']);
  wasmExports['dynCall_ijijii'] = makeWrapper__p_____(wasmExports['dynCall_ijijii']);
  wasmExports['dynCall_jjjjjj'] = makeWrapper__p_____(wasmExports['dynCall_jjjjjj']);
  wasmExports['dynCall_ijii'] = makeWrapper__p___(wasmExports['dynCall_ijii']);
  wasmExports['dynCall_vjiji'] = makeWrapper__p____(wasmExports['dynCall_vjiji']);
  wasmExports['dynCall_vjjiii'] = makeWrapper__p_____(wasmExports['dynCall_vjjiii']);
  wasmExports['dynCall_jjjjj'] = makeWrapper__p____(wasmExports['dynCall_jjjjj']);
  wasmExports['dynCall_vjjjii'] = makeWrapper__p_____(wasmExports['dynCall_vjjjii']);
  wasmExports['dynCall_vjjiji'] = makeWrapper__p_____(wasmExports['dynCall_vjjiji']);
  wasmExports['dynCall_ijjjj'] = makeWrapper__p____(wasmExports['dynCall_ijjjj']);
  wasmExports['dynCall_ijjjjj'] = makeWrapper__p_____(wasmExports['dynCall_ijjjjj']);
  wasmExports['dynCall_jjiji'] = makeWrapper__p____(wasmExports['dynCall_jjiji']);
  wasmExports['dynCall_ijjiij'] = makeWrapper__p_____(wasmExports['dynCall_ijjiij']);
  wasmExports['dynCall_jjiijj'] = makeWrapper__p_____(wasmExports['dynCall_jjiijj']);
  wasmExports['dynCall_vjjiij'] = makeWrapper__p_____(wasmExports['dynCall_vjjiij']);
  wasmExports['dynCall_vjjiiiij'] = makeWrapper__p_______(wasmExports['dynCall_vjjiiiij']);
  wasmExports['dynCall_jji'] = makeWrapper__p__(wasmExports['dynCall_jji']);
  wasmExports['dynCall_j'] = makeWrapper__p(wasmExports['dynCall_j']);
  wasmExports['dynCall_ijiji'] = makeWrapper__p____(wasmExports['dynCall_ijiji']);
  wasmExports['dynCall_ijjijj'] = makeWrapper__p_____(wasmExports['dynCall_ijjijj']);
  wasmExports['dynCall_vi'] = makeWrapper__p_(wasmExports['dynCall_vi']);
  wasmExports['dynCall_vjjijjjjj'] = makeWrapper__p________(wasmExports['dynCall_vjjijjjjj']);
  wasmExports['dynCall_ijjjji'] = makeWrapper__p_____(wasmExports['dynCall_ijjjji']);
  wasmExports['dynCall_ijjji'] = makeWrapper__p____(wasmExports['dynCall_ijjji']);
  wasmExports['dynCall_ijjjiijj'] = makeWrapper__p_______(wasmExports['dynCall_ijjjiijj']);
  wasmExports['dynCall_vjijjj'] = makeWrapper__p_____(wasmExports['dynCall_vjijjj']);
  wasmExports['dynCall_iijjijij'] = makeWrapper__p_______(wasmExports['dynCall_iijjijij']);
  wasmExports['dynCall_ijjjiij'] = makeWrapper__p______(wasmExports['dynCall_ijjjiij']);
  wasmExports['dynCall_iiiij'] = makeWrapper__p____(wasmExports['dynCall_iiiij']);
  wasmExports['dynCall_jjjjjjij'] = makeWrapper__p_______(wasmExports['dynCall_jjjjjjij']);
  wasmExports['dynCall_jjjij'] = makeWrapper__p____(wasmExports['dynCall_jjjij']);
  wasmExports['dynCall_vjjjjjj'] = makeWrapper__p______(wasmExports['dynCall_vjjjjjj']);
  wasmExports['dynCall_ii'] = makeWrapper__p_(wasmExports['dynCall_ii']);
  wasmExports['dynCall_iiiiiij'] = makeWrapper__p______(wasmExports['dynCall_iiiiiij']);
  wasmExports['dynCall_jjjijij'] = makeWrapper__p______(wasmExports['dynCall_jjjijij']);
  wasmExports['dynCall_jjijij'] = makeWrapper__p_____(wasmExports['dynCall_jjijij']);
  wasmExports['dynCall_vjjjij'] = makeWrapper__p_____(wasmExports['dynCall_vjjjij']);
  wasmExports['dynCall_vjiiiij'] = makeWrapper__p______(wasmExports['dynCall_vjiiiij']);
  wasmExports['dynCall_iii'] = makeWrapper__p__(wasmExports['dynCall_iii']);
  wasmExports['dynCall_vjiiijii'] = makeWrapper__p_______(wasmExports['dynCall_vjiiijii']);
  wasmExports['dynCall_vjiiiii'] = makeWrapper__p______(wasmExports['dynCall_vjiiiii']);
  wasmExports['dynCall_vjiiij'] = makeWrapper__p_____(wasmExports['dynCall_vjiiij']);
  wasmExports['dynCall_vjiiiijijiji'] = makeWrapper__p___________(wasmExports['dynCall_vjiiiijijiji']);
  wasmExports['dynCall_vijjj'] = makeWrapper__p____(wasmExports['dynCall_vijjj']);
  wasmExports['dynCall_ijjiiiiii'] = makeWrapper__p________(wasmExports['dynCall_ijjiiiiii']);
  wasmExports['dynCall_ijjijdd'] = makeWrapper__p______(wasmExports['dynCall_ijjijdd']);
  wasmExports['dynCall_vjiiiiiiiij'] = makeWrapper__p__________(wasmExports['dynCall_vjiiiiiiiij']);
  wasmExports['dynCall_vjjijjj'] = makeWrapper__p______(wasmExports['dynCall_vjjijjj']);
  wasmExports['dynCall_vjjjjjjjj'] = makeWrapper__p________(wasmExports['dynCall_vjjjjjjjj']);
  wasmExports['dynCall_jjjjjjjj'] = makeWrapper__p_______(wasmExports['dynCall_jjjjjjjj']);
  wasmExports['dynCall_ijjjjjjjj'] = makeWrapper__p________(wasmExports['dynCall_ijjjjjjjj']);
  wasmExports['dynCall_jjjiiiijjijjj'] = makeWrapper__p____________(wasmExports['dynCall_jjjiiiijjijjj']);
  wasmExports['dynCall_vjjii'] = makeWrapper__p____(wasmExports['dynCall_vjjii']);
  wasmExports['dynCall_ijjiiiijiiii'] = makeWrapper__p___________(wasmExports['dynCall_ijjiiiijiiii']);
  wasmExports['dynCall_vijji'] = makeWrapper__p____(wasmExports['dynCall_vijji']);
  wasmExports['dynCall_ijjiiiij'] = makeWrapper__p_______(wasmExports['dynCall_ijjiiiij']);
  wasmExports['dynCall_jjijj'] = makeWrapper__p____(wasmExports['dynCall_jjijj']);
  wasmExports['dynCall_ijjjjii'] = makeWrapper__p______(wasmExports['dynCall_ijjjjii']);
  wasmExports['dynCall_ji'] = makeWrapper__p_(wasmExports['dynCall_ji']);
  wasmExports['dynCall_vjjjjjjj'] = makeWrapper__p_______(wasmExports['dynCall_vjjjjjjj']);
  wasmExports['dynCall_vjijij'] = makeWrapper__p_____(wasmExports['dynCall_vjijij']);
  wasmExports['dynCall_vjiij'] = makeWrapper__p____(wasmExports['dynCall_vjiij']);
  wasmExports['dynCall_vjjjji'] = makeWrapper__p_____(wasmExports['dynCall_vjjjji']);
  wasmExports['dynCall_jiji'] = makeWrapper__p___(wasmExports['dynCall_jiji']);
  wasmExports['dynCall_vjjjjji'] = makeWrapper__p______(wasmExports['dynCall_vjjjjji']);
  wasmExports['dynCall_vjjjjjii'] = makeWrapper__p_______(wasmExports['dynCall_vjjjjjii']);
  wasmExports['dynCall_vjjjjjij'] = makeWrapper__p_______(wasmExports['dynCall_vjjjjjij']);
  wasmExports['dynCall_ijjjjjij'] = makeWrapper__p_______(wasmExports['dynCall_ijjjjjij']);
  wasmExports['dynCall_ijjjjjjj'] = makeWrapper__p_______(wasmExports['dynCall_ijjjjjjj']);
  wasmExports['dynCall_jij'] = makeWrapper__p__(wasmExports['dynCall_jij']);
  wasmExports['dynCall_viijjij'] = makeWrapper__p______(wasmExports['dynCall_viijjij']);
  wasmExports['dynCall_ijijjjjj'] = makeWrapper__p_______(wasmExports['dynCall_ijijjjjj']);
  wasmExports['dynCall_ijjjjji'] = makeWrapper__p______(wasmExports['dynCall_ijjjjji']);
  wasmExports['dynCall_ijjjjij'] = makeWrapper__p______(wasmExports['dynCall_ijjjjij']);
  wasmExports['dynCall_ijjiiij'] = makeWrapper__p______(wasmExports['dynCall_ijjiiij']);
  wasmExports['dynCall_jjjjjijj'] = makeWrapper__p_______(wasmExports['dynCall_jjjjjijj']);
  wasmExports['dynCall_ijjjjjjii'] = makeWrapper__p________(wasmExports['dynCall_ijjjjjjii']);
  wasmExports['dynCall_ijjjjjijj'] = makeWrapper__p________(wasmExports['dynCall_ijjjjjijj']);
  wasmExports['dynCall_ijjiji'] = makeWrapper__p_____(wasmExports['dynCall_ijjiji']);
  wasmExports['dynCall_jjiiiiijj'] = makeWrapper__p________(wasmExports['dynCall_jjiiiiijj']);
  wasmExports['dynCall_jjjjjjj'] = makeWrapper__p______(wasmExports['dynCall_jjjjjjj']);
  wasmExports['dynCall_vjiiijj'] = makeWrapper__p______(wasmExports['dynCall_vjiiijj']);
  wasmExports['dynCall_vjijjji'] = makeWrapper__p______(wasmExports['dynCall_vjijjji']);
  wasmExports['dynCall_ijjiiiiiii'] = makeWrapper__p_________(wasmExports['dynCall_ijjiiiiiii']);
  wasmExports['dynCall_ijjjjjii'] = makeWrapper__p_______(wasmExports['dynCall_ijjjjjii']);
  wasmExports['dynCall_vjjjijjj'] = makeWrapper__p_______(wasmExports['dynCall_vjjjijjj']);
  wasmExports['dynCall_jjjijj'] = makeWrapper__p_____(wasmExports['dynCall_jjjijj']);
  wasmExports['dynCall_vjjiijjj'] = makeWrapper__p_______(wasmExports['dynCall_vjjiijjj']);
  wasmExports['dynCall_ijijjj'] = makeWrapper__p_____(wasmExports['dynCall_ijijjj']);
  wasmExports['dynCall_ijjiijjj'] = makeWrapper__p_______(wasmExports['dynCall_ijjiijjj']);
  wasmExports['dynCall_vjjjjjijjj'] = makeWrapper__p_________(wasmExports['dynCall_vjjjjjijjj']);
  wasmExports['dynCall_jiijj'] = makeWrapper__p____(wasmExports['dynCall_jiijj']);
  wasmExports['dynCall_jjiij'] = makeWrapper__p____(wasmExports['dynCall_jjiij']);
  wasmExports['dynCall_jjijjj'] = makeWrapper__p_____(wasmExports['dynCall_jjijjj']);
  wasmExports['dynCall_vjjiijjjjj'] = makeWrapper__p_________(wasmExports['dynCall_vjjiijjjjj']);
  wasmExports['dynCall_vjjiiijjj'] = makeWrapper__p________(wasmExports['dynCall_vjjiiijjj']);
  wasmExports['dynCall_vjiijjj'] = makeWrapper__p______(wasmExports['dynCall_vjiijjj']);
  wasmExports['dynCall_ijijjjjjjj'] = makeWrapper__p_________(wasmExports['dynCall_ijijjjjjjj']);
  wasmExports['dynCall_vjiijjjjj'] = makeWrapper__p________(wasmExports['dynCall_vjiijjjjj']);
  wasmExports['dynCall_vijjjj'] = makeWrapper__p_____(wasmExports['dynCall_vijjjj']);
  wasmExports['dynCall_ijjjjjijjj'] = makeWrapper__p_________(wasmExports['dynCall_ijjjjjijjj']);
  wasmExports['dynCall_jjijjjj'] = makeWrapper__p______(wasmExports['dynCall_jjijjjj']);
  wasmExports['dynCall_iiij'] = makeWrapper__p___(wasmExports['dynCall_iiij']);
  wasmExports['dynCall_vjijjjj'] = makeWrapper__p______(wasmExports['dynCall_vjijjjj']);
  wasmExports['dynCall_vjjiijjjj'] = makeWrapper__p________(wasmExports['dynCall_vjjiijjjj']);
  wasmExports['dynCall_vjjjjjjjiijjjj'] = makeWrapper__p_____________(wasmExports['dynCall_vjjjjjjjiijjjj']);
  wasmExports['dynCall_vjjjiijjjj'] = makeWrapper__p_________(wasmExports['dynCall_vjjjiijjjj']);
  wasmExports['dynCall_jjjiijj'] = makeWrapper__p______(wasmExports['dynCall_jjjiijj']);
  wasmExports['dynCall_ijjijijj'] = makeWrapper__p_______(wasmExports['dynCall_ijjijijj']);
  wasmExports['dynCall_ijjijjjj'] = makeWrapper__p_______(wasmExports['dynCall_ijjijjjj']);
  wasmExports['dynCall_iijjj'] = makeWrapper__p____(wasmExports['dynCall_iijjj']);
  wasmExports['dynCall_jjjiij'] = makeWrapper__p_____(wasmExports['dynCall_jjjiij']);
  wasmExports['dynCall_ijdiiii'] = makeWrapper__p______(wasmExports['dynCall_ijdiiii']);
  wasmExports['asyncify_start_unwind'] = makeWrapper__p(wasmExports['asyncify_start_unwind']);
  wasmExports['asyncify_start_rewind'] = makeWrapper__p(wasmExports['asyncify_start_rewind']);
  return wasmExports;
}

// include: postamble.js
// === Auto-generated postamble setup entry stuff ===

Module['addRunDependency'] = addRunDependency;
Module['removeRunDependency'] = removeRunDependency;
Module['addFunction'] = addFunction;
Module['removeFunction'] = removeFunction;
Module['FS_createPreloadedFile'] = FS_createPreloadedFile;
Module['FS_unlink'] = FS_unlink;
Module['FS_createPath'] = FS_createPath;
Module['FS_createDevice'] = FS_createDevice;
Module['FS'] = FS;
Module['FS_createDataFile'] = FS_createDataFile;
Module['FS_createLazyFile'] = FS_createLazyFile;
var missingLibrarySymbols = [
  'writeI53ToI64',
  'writeI53ToI64Clamped',
  'writeI53ToI64Signaling',
  'writeI53ToU64Clamped',
  'writeI53ToU64Signaling',
  'readI53FromU64',
  'convertI32PairToI53',
  'convertI32PairToI53Checked',
  'convertU32PairToI53',
  'getTempRet0',
  'setTempRet0',
  'growMemory',
  'emscriptenLog',
  'listenOnce',
  'autoResumeAudioContext',
  'dynCallLegacy',
  'getDynCaller',
  'dynCall',
  'asmjsMangle',
  'HandleAllocator',
  'getNativeTypeSize',
  'STACK_SIZE',
  'STACK_ALIGN',
  'POINTER_SIZE',
  'ASSERTIONS',
  'getCFunc',
  'ccall',
  'cwrap',
  'reallyNegative',
  'unSign',
  'strLen',
  'reSign',
  'formatString',
  'intArrayToString',
  'AsciiToString',
  'UTF16ToString',
  'stringToUTF16',
  'lengthBytesUTF16',
  'UTF32ToString',
  'stringToUTF32',
  'lengthBytesUTF32',
  'stringToNewUTF8',
  'writeArrayToMemory',
  'registerUiEventCallback',
  'registerFocusEventCallback',
  'fillDeviceOrientationEventData',
  'registerDeviceOrientationEventCallback',
  'fillDeviceMotionEventData',
  'registerDeviceMotionEventCallback',
  'screenOrientation',
  'fillOrientationChangeEventData',
  'registerOrientationChangeEventCallback',
  'fillFullscreenChangeEventData',
  'registerFullscreenChangeEventCallback',
  'JSEvents_requestFullscreen',
  'JSEvents_resizeCanvasForFullscreen',
  'registerRestoreOldStyle',
  'hideEverythingExceptGivenElement',
  'restoreHiddenElements',
  'setLetterbox',
  'softFullscreenResizeWebGLRenderTarget',
  'doRequestFullscreen',
  'fillPointerlockChangeEventData',
  'registerPointerlockChangeEventCallback',
  'registerPointerlockErrorEventCallback',
  'requestPointerLock',
  'fillVisibilityChangeEventData',
  'registerVisibilityChangeEventCallback',
  'registerTouchEventCallback',
  'fillGamepadEventData',
  'registerGamepadEventCallback',
  'registerBeforeUnloadEventCallback',
  'fillBatteryEventData',
  'battery',
  'registerBatteryEventCallback',
  'setCanvasElementSize',
  'getCanvasElementSize',
  'jsStackTrace',
  'getCallstack',
  'convertPCtoSourceLocation',
  'wasiRightsToMuslOFlags',
  'wasiOFlagsToMuslOFlags',
  'setImmediateWrapped',
  'safeRequestAnimationFrame',
  'clearImmediateWrapped',
  'polyfillSetImmediate',
  'registerPostMainLoop',
  'registerPreMainLoop',
  'getPromise',
  'makePromise',
  'idsToPromises',
  'makePromiseCallback',
  'ExceptionInfo',
  'findMatchingCatch',
  'Browser_asyncPrepareDataCounter',
  'arraySum',
  'addDays',
  'FS_mkdirTree',
  '_setNetworkCallback',
  'heapObjectForWebGLType',
  'toTypedArrayIndex',
  'webgl_enable_ANGLE_instanced_arrays',
  'webgl_enable_OES_vertex_array_object',
  'webgl_enable_WEBGL_draw_buffers',
  'webgl_enable_WEBGL_multi_draw',
  'webgl_enable_EXT_polygon_offset_clamp',
  'webgl_enable_EXT_clip_control',
  'webgl_enable_WEBGL_polygon_mode',
  'emscriptenWebGLGet',
  'computeUnpackAlignedImageSize',
  'colorChannelsInGlTextureFormat',
  'emscriptenWebGLGetTexPixelData',
  'emscriptenWebGLGetUniform',
  'webglGetUniformLocation',
  'webglPrepareUniformLocationsBeforeFirstUse',
  'webglGetLeftBracePos',
  'emscriptenWebGLGetVertexAttrib',
  '__glGetActiveAttribOrUniform',
  'writeGLArray',
  'registerWebGlEventCallback',
  'ALLOC_NORMAL',
  'ALLOC_STACK',
  'allocate',
  'writeStringToMemory',
  'writeAsciiToMemory',
  'setErrNo',
  'demangle',
  'stackTrace',
];
missingLibrarySymbols.forEach(missingLibrarySymbol)

var unexportedSymbols = [
  'run',
  'addOnPreRun',
  'addOnInit',
  'addOnPreMain',
  'addOnExit',
  'addOnPostRun',
  'out',
  'err',
  'callMain',
  'abort',
  'wasmMemory',
  'wasmExports',
  'writeStackCookie',
  'checkStackCookie',
  'readI53FromI64',
  'INT53_MAX',
  'INT53_MIN',
  'bigintToI53Checked',
  'stackSave',
  'stackRestore',
  'stackAlloc',
  'ptrToString',
  'zeroMemory',
  'exitJS',
  'getHeapMax',
  'abortOnCannotGrowMemory',
  'ENV',
  'ERRNO_CODES',
  'strError',
  'inetPton4',
  'inetNtop4',
  'inetPton6',
  'inetNtop6',
  'readSockaddr',
  'writeSockaddr',
  'DNS',
  'Protocols',
  'Sockets',
  'timers',
  'warnOnce',
  'readEmAsmArgsArray',
  'readEmAsmArgs',
  'runEmAsmFunction',
  'runMainThreadEmAsm',
  'jstoi_q',
  'jstoi_s',
  'getExecutableName',
  'handleException',
  'keepRuntimeAlive',
  'runtimeKeepalivePush',
  'runtimeKeepalivePop',
  'callUserCallback',
  'maybeExit',
  'asyncLoad',
  'alignMemory',
  'mmapAlloc',
  'wasmTable',
  'noExitRuntime',
  'uleb128Encode',
  'sigToWasmTypes',
  'generateFuncType',
  'convertJsFunctionToWasm',
  'freeTableIndexes',
  'functionsInTableMap',
  'getEmptyTableSlot',
  'updateTableMap',
  'getFunctionAddress',
  'setValue',
  'getValue',
  'PATH',
  'PATH_FS',
  'UTF8Decoder',
  'UTF8ArrayToString',
  'UTF8ToString',
  'stringToUTF8Array',
  'stringToUTF8',
  'lengthBytesUTF8',
  'intArrayFromString',
  'stringToAscii',
  'UTF16Decoder',
  'stringToUTF8OnStack',
  'JSEvents',
  'registerKeyEventCallback',
  'specialHTMLTargets',
  'maybeCStringToJsString',
  'findEventTarget',
  'findCanvasEventTarget',
  'getBoundingClientRect',
  'fillMouseEventData',
  'registerMouseEventCallback',
  'registerWheelEventCallback',
  'currentFullscreenStrategy',
  'restoreOldWindowedStyle',
  'UNWIND_CACHE',
  'ExitStatus',
  'getEnvStrings',
  'checkWasiClock',
  'doReadv',
  'doWritev',
  'initRandomFill',
  'randomFill',
  'safeSetTimeout',
  'promiseMap',
  'uncaughtExceptionCount',
  'exceptionLast',
  'exceptionCaught',
  'Browser',
  'getPreloadedImageData__data',
  'wget',
  'MONTH_DAYS_REGULAR',
  'MONTH_DAYS_LEAP',
  'MONTH_DAYS_REGULAR_CUMULATIVE',
  'MONTH_DAYS_LEAP_CUMULATIVE',
  'isLeapYear',
  'ydayFromDate',
  'SYSCALLS',
  'getSocketFromFD',
  'getSocketAddress',
  'preloadPlugins',
  'FS_modeStringToFlags',
  'FS_getMode',
  'FS_stdin_getChar_buffer',
  'FS_stdin_getChar',
  'FS_readFile',
  'MEMFS',
  'TTY',
  'PIPEFS',
  'SOCKFS',
  'tempFixedLengthArray',
  'miniTempWebGLFloatBuffers',
  'miniTempWebGLIntBuffers',
  'GL',
  'AL',
  'GLUT',
  'EGL',
  'GLEW',
  'IDBStore',
  'runAndAbortIfError',
  'Asyncify',
  'Fibers',
  'SDL',
  'SDL_gfx',
  'allocateUTF8',
  'allocateUTF8OnStack',
  'print',
  'printErr',
];
unexportedSymbols.forEach(unexportedRuntimeSymbol);



var calledRun;

dependenciesFulfilled = function runCaller() {
  // If run has never been called, and we should call run (INVOKE_RUN is true, and Module.noInitialRun is not false)
  if (!calledRun) run();
  if (!calledRun) dependenciesFulfilled = runCaller; // try this again later, after new deps are fulfilled
};

function callMain(args = []) {
  assert(runDependencies == 0, 'cannot call main when async dependencies remain! (listen on Module["onRuntimeInitialized"])');
  assert(__ATPRERUN__.length == 0, 'cannot call main when preRun functions remain to be called');

  var entryFunction = _main;

  args.unshift(thisProgram);

  var argc = args.length;
  var argv = stackAlloc((argc + 1) * 8);
  var argv_ptr = argv;
  args.forEach((arg) => {
    HEAPU64[((argv_ptr)/8)] = BigInt(stringToUTF8OnStack(arg));
    argv_ptr += 8;
  });
  HEAPU64[((argv_ptr)/8)] = BigInt(0);

  try {

    var ret = entryFunction(argc, BigInt(argv));

    // if we're not running an evented main loop, it's time to exit
    exitJS(ret, /* implicit = */ true);
    return ret;
  }
  catch (e) {
    return handleException(e);
  }
}

function stackCheckInit() {
  // This is normally called automatically during __wasm_call_ctors but need to
  // get these values before even running any of the ctors so we call it redundantly
  // here.
  _emscripten_stack_init();
  // TODO(sbc): Move writeStackCookie to native to to avoid this.
  writeStackCookie();
}

function run(args = arguments_) {

  if (runDependencies > 0) {
    return;
  }

  stackCheckInit();

  preRun();

  // a preRun added a dependency, run will be called later
  if (runDependencies > 0) {
    return;
  }

  function doRun() {
    // run may have just been called through dependencies being fulfilled just in this very frame,
    // or while the async setStatus time below was happening
    if (calledRun) return;
    calledRun = true;
    Module['calledRun'] = true;

    if (ABORT) return;

    initRuntime();

    preMain();

    readyPromiseResolve(Module);
    Module['onRuntimeInitialized']?.();

    if (shouldRunNow) callMain(args);

    postRun();
  }

  if (Module['setStatus']) {
    Module['setStatus']('Running...');
    setTimeout(() => {
      setTimeout(() => Module['setStatus'](''), 1);
      doRun();
    }, 1);
  } else
  {
    doRun();
  }
  checkStackCookie();
}

function checkUnflushedContent() {
  // Compiler settings do not allow exiting the runtime, so flushing
  // the streams is not possible. but in ASSERTIONS mode we check
  // if there was something to flush, and if so tell the user they
  // should request that the runtime be exitable.
  // Normally we would not even include flush() at all, but in ASSERTIONS
  // builds we do so just for this check, and here we see if there is any
  // content to flush, that is, we check if there would have been
  // something a non-ASSERTIONS build would have not seen.
  // How we flush the streams depends on whether we are in SYSCALLS_REQUIRE_FILESYSTEM=0
  // mode (which has its own special function for this; otherwise, all
  // the code is inside libc)
  var oldOut = out;
  var oldErr = err;
  var has = false;
  out = err = (x) => {
    has = true;
  }
  try { // it doesn't matter if it fails
    _fflush(0);
    // also flush in the JS FS layer
    ['stdout', 'stderr'].forEach((name) => {
      var info = FS.analyzePath('/dev/' + name);
      if (!info) return;
      var stream = info.object;
      var rdev = stream.rdev;
      var tty = TTY.ttys[rdev];
      if (tty?.output?.length) {
        has = true;
      }
    });
  } catch(e) {}
  out = oldOut;
  err = oldErr;
  if (has) {
    warnOnce('stdio streams had content in them that was not flushed. you should set EXIT_RUNTIME to 1 (see the Emscripten FAQ), or make sure to emit a newline when you printf etc.');
  }
}

if (Module['preInit']) {
  if (typeof Module['preInit'] == 'function') Module['preInit'] = [Module['preInit']];
  while (Module['preInit'].length > 0) {
    Module['preInit'].pop()();
  }
}

// shouldRunNow refers to calling main(), not run().
var shouldRunNow = true;

if (Module['noInitialRun']) shouldRunNow = false;

run();

// end include: postamble.js

// include: postamble_modularize.js
// In MODULARIZE mode we wrap the generated code in a factory function
// and return either the Module itself, or a promise of the module.
//
// We assign to the `moduleRtn` global here and configure closure to see
// this as and extern so it won't get minified.

moduleRtn = readyPromise;

// Assertion for attempting to access module properties on the incoming
// moduleArg.  In the past we used this object as the prototype of the module
// and assigned properties to it, but now we return a distinct object.  This
// keeps the instance private until it is ready (i.e the promise has been
// resolved).
for (const prop of Object.keys(Module)) {
  if (!(prop in moduleArg)) {
    Object.defineProperty(moduleArg, prop, {
      configurable: true,
      get() {
        abort(`Access to module property ('${prop}') is no longer possible via the module constructor argument; Instead, use the result of the module constructor.`)
      }
    });
  }
}
// end include: postamble_modularize.js



  return moduleRtn;
}
);
})();
export default Module;
