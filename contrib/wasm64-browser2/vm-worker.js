import createQemu from './qemu-system-x86_64.js';

let started = false;
let inferredExit = false;
let statsTimer = 0;
let statsTimerMs = 0;

globalThis.__qemuWasm64InputQueue = [];
globalThis.__qemuWasm64CharInput = {};
globalThis.__qemuWasm64HostEvents = { seq: 0, input: 0, chardev: 0 };

const defaultFirmware = [
  'bios-256k.bin',
  'bios.bin',
  'vgabios.bin',
  'vgabios-cirrus.bin',
  'vgabios-stdvga.bin',
  'kvmvapic.bin',
];

function post(type, payload = {}) {
  self.postMessage({ type, ...payload });
}

function markHostEvent(kind) {
  const events = globalThis.__qemuWasm64HostEvents ||
    (globalThis.__qemuWasm64HostEvents = { seq: 0, input: 0, chardev: 0 });
  events.seq = ((events.seq || 0) + 1) >>> 0;
  if (kind === 'input') {
    events.input = (events.input || 0) + 1;
  } else {
    events.chardev = (events.chardev || 0) + 1;
  }
  events.lastKind = kind;
  events.updatedAt = Date.now();
  const wake = globalThis.__qemuWasm64Module
    ?._qemu_wasm64_browser_tcg_host_wake;
  if (typeof wake === 'function') {
    try {
      wake();
    } catch {
      // The runtime may be between teardown and reload; the next timer wake is
      // still a valid fallback.
    }
  }
}

function activatePostInputBoost() {
  const env = globalThis.__qemuWasm64Env || {};
  const boostMs = Number(env.QEMU_WASM64_TCG_POST_INPUT_BOOST_MS || 0);
  if (!Number.isFinite(boostMs) || boostMs <= 0) {
    return;
  }

  const now = Date.now();
  const boostUntil = now + Math.min(boostMs, 120000);
  globalThis.__qemuWasm64TcgPostInputBoostUntil = boostUntil;
  globalThis.__qemuWasm64TcgPostInputActivatedAt = now;

  const clockScale = Number(
    env.QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM || 0);
  if (Number.isFinite(clockScale) && clockScale > 0) {
    const clockScaleMs = Number(
      env.QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_MS || 0);
    globalThis.__qemuWasm64PostInputVirtualClockScaleUntil =
      Number.isFinite(clockScaleMs) && clockScaleMs > 0
        ? now + Math.min(clockScaleMs, 120000)
        : boostUntil;
    globalThis.__qemuWasm64PostInputVirtualClockScalePpm =
      Math.min(clockScale, 1000000);
  }

  const budget = Number(
    env.QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET || 0);
  if (Number.isFinite(budget) && budget > 0) {
    globalThis.__qemuWasm64TcgPostInputRuntimeTbBudget =
      Math.min(budget, 0x7fffffff);
  }

  const hostYield = Number(
    env.QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL || 0);
  if (Number.isFinite(hostYield) && hostYield > 0) {
    globalThis.__qemuWasm64TcgPostInputHostYieldInterval =
      Math.min(hostYield, 10000);
  }
}

function normalizeLine(value) {
  return String(value ?? '').replace(/\r?\n$/, '');
}

function inferExitFromStderr(line) {
  if (inferredExit) {
    return;
  }
  const match = line.match(/^program exited \(with status: (\d+)\),/);
  if (match) {
    inferredExit = true;
    post('exit', { code: Number(match[1]) || 0 });
  }
}

function enqueueCharInput(id, text) {
  const key = String(id || 'default');
  const queues = globalThis.__qemuWasm64CharInput;
  const queue = queues[key] || (queues[key] = []);
  queue.push(String(text || ''));
  markHostEvent('chardev');
}

function enqueueInput(msg) {
  const queue = globalThis.__qemuWasm64InputQueue;
  const kindMap = { move: 0, down: 1, up: 2 };
  const at = Date.now();
  if (msg.type === 'input.pointer') {
    queue.push({
      type: 1,
      kind: kindMap[msg.kind] ?? 0,
      x: Number(msg.x) || 0,
      y: Number(msg.y) || 0,
      button: Number.isFinite(Number(msg.button)) ? Number(msg.button) : -1,
      buttons: Number(msg.buttons) || 0,
      at,
    });
  } else if (msg.type === 'input.key') {
    queue.push({
      type: 2,
      code: String(msg.code || ''),
      down: !!msg.down,
      at,
    });
  } else if (msg.type === 'input.wheel') {
    queue.push({
      type: 3,
      deltaX: Number(msg.deltaX) || 0,
      deltaY: Number(msg.deltaY) || 0,
      at,
    });
  }
  if (queue.length > 4096) {
    queue.splice(0, queue.length - 4096);
  }
  const stats = globalThis.__qemuWasm64InputStats ||
    (globalThis.__qemuWasm64InputStats = {});
  stats.queued = queue.length;
  stats.received = (stats.received || 0) + 1;
  stats.updatedAt = Date.now();
  activatePostInputBoost();
  markHostEvent('input');
}

function argsExitBeforeMachineInit(args) {
  return args.some(arg => [
    '-version',
    '--version',
    '-help',
    '--help',
    '-h',
  ].includes(arg));
}

function ensureFirmwareSearchPath(args) {
  if (argsExitBeforeMachineInit(args)) {
    return args;
  }
  for (let i = 0; i < args.length; i++) {
    if (args[i] === '-L' || args[i].startsWith('-L')) {
      return args;
    }
  }
  return ['-L', '/usr/local/share/qemu', ...args];
}

async function loadFirmwareFiles(config, args) {
  if (argsExitBeforeMachineInit(args)) {
    return new Map();
  }

  const base = String(config.firmwareBase || 'firmware').replace(/\/+$/, '');
  const names = Array.isArray(config.firmware) ? config.firmware.map(String) : defaultFirmware;
  const files = new Map();

  await Promise.all(names.map(async name => {
    const response = await fetch(`${base}/${encodeURIComponent(name)}`);
    if (!response.ok) {
      throw new Error(`firmware fetch failed: ${name}: HTTP ${response.status}`);
    }
    files.set(name, new Uint8Array(await response.arrayBuffer()));
  }));

  return files;
}

function stageFirmware(module, files) {
  stageRuntimeFilesystem(module);

  if (!files.size) {
    return;
  }

  const FS = module.FS;
  if (!FS || typeof FS.writeFile !== 'function') {
    throw new Error('Emscripten FS runtime is unavailable for firmware staging');
  }

  const firmwareDir = '/usr/local/share/qemu';
  FS.mkdirTree(firmwareDir);
  for (const [name, bytes] of files) {
    FS.writeFile(`${firmwareDir}/${name}`, bytes);
  }
}

function stageRuntimeFilesystem(module) {
  const FS = module.FS;
  if (!FS || typeof FS.mkdirTree !== 'function') {
    return;
  }

  FS.mkdirTree('/tmp');
  FS.mkdirTree('/var/tmp');
}

function stageEnvironment(module, env) {
  if (!env || typeof env !== 'object') {
    return;
  }
  const target = globalThis.__qemuWasm64Env || (globalThis.__qemuWasm64Env = {});
  for (const [name, value] of Object.entries(env)) {
    target[String(name)] = String(value);
  }
}

function parseBrowserOverlaySpecs(args) {
  const specs = [];
  for (const arg of args) {
    const marker = 'browser-overlay:';
    const index = String(arg).indexOf(marker);
    if (index < 0) {
      continue;
    }
    const payload = String(arg).slice(index + marker.length);
    const fields = {};
    for (const part of payload.split(/[;,]/)) {
      const eq = part.indexOf('=');
      if (eq > 0) {
        fields[part.slice(0, eq)] = part.slice(eq + 1);
      }
    }
    if (fields.manifest && fields.url && fields.size && fields.chunk) {
      specs.push({
        id: fields.manifest,
        url: fields.url,
        size: Number(fields.size),
        chunkSize: Number(fields.chunk),
        store: String(fields.store || fields.opfs || 'auto').toLowerCase(),
        opfsPreopen: boolField(fields.opfs_preopen, false),
        opfsLimit: positiveIntField(fields.opfs_limit, 1024),
      });
    }
  }
  return specs;
}

function boolField(value, fallback = false) {
  if (value === undefined || value === null || value === '') {
    return fallback;
  }
  return /^(1|on|true|yes)$/i.test(String(value));
}

function positiveIntField(value, fallback) {
  const parsed = Number(value);
  if (!Number.isFinite(parsed) || parsed <= 0) {
    return fallback;
  }
  return Math.floor(parsed);
}

function idbRequest(request) {
  return new Promise((resolve, reject) => {
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error || new Error('IndexedDB request failed'));
  });
}

async function openOverlayDb() {
  if (!('indexedDB' in globalThis)) {
    return null;
  }
  const request = indexedDB.open('qemu-wasm64-browser2-overlay-v1', 2);
  request.onupgradeneeded = () => {
    const db = request.result;
    if (!db.objectStoreNames.contains('chunks')) {
      const chunks = db.createObjectStore('chunks', { keyPath: 'key' });
      chunks.createIndex('manifest', 'manifest', { unique: false });
    }
    if (!db.objectStoreNames.contains('manifests')) {
      db.createObjectStore('manifests', { keyPath: 'id' });
    }
    if (!db.objectStoreNames.contains('journal')) {
      const journal = db.createObjectStore('journal', { keyPath: 'key' });
      journal.createIndex('manifest', 'manifest', { unique: false });
    }
  };
  return idbRequest(request);
}

function overlayKey(manifest, chunk) {
  return `${manifest}:${chunk}`;
}

function overlayJournalKey(manifest, chunk) {
  return `${overlayKey(manifest, chunk)}:latest`;
}

function overlayBackend(store) {
  if (store?.backend) {
    return store.backend;
  }
  return store?.persistent ? 'browser-overlay-indexeddb' : 'browser-overlay-memory';
}

function overlayDirtyChunks(store) {
  const dirty = new Set();
  if (store?.chunks) {
    for (const chunk of store.chunks.keys()) {
      dirty.add(Number(chunk));
    }
  }
  if (store?.opfs?.dirtyChunks) {
    for (const chunk of store.opfs.dirtyChunks) {
      dirty.add(Number(chunk));
    }
  }
  return dirty.size;
}

function pushOverlayError(stats, err) {
  if (!stats) {
    return;
  }
  stats.errors.push(String(err));
  if (stats.errors.length > 16) {
    stats.errors.shift();
  }
}

function idbGetAll(index, value) {
  return new Promise((resolve, reject) => {
    const request = index.getAll(IDBKeyRange.only(value));
    request.onsuccess = () => resolve(request.result || []);
    request.onerror = () => reject(request.error || new Error('IndexedDB getAll failed'));
  });
}

function idbPut(store, value) {
  return new Promise((resolve, reject) => {
    const request = store.put(value);
    request.onsuccess = () => resolve();
    request.onerror = () => reject(request.error || new Error('IndexedDB put failed'));
  });
}

function persistOverlayManifest(store, spec, stats) {
  if (!store.db || !store.db.objectStoreNames.contains('manifests')) {
    return;
  }
  try {
    const tx = store.db.transaction('manifests', 'readwrite');
    idbPut(tx.objectStore('manifests'), {
      id: store.id,
      url: store.url,
      size: store.size,
      chunkSize: store.chunkSize,
      requestedStore: spec.store,
      backend: store.backend,
      updatedAt: Date.now(),
    }).then(() => {
      if (stats) {
        stats.manifestPersisted = true;
        stats.updatedAt = Date.now();
      }
    }).catch(err => pushOverlayError(stats, err));
  } catch (err) {
    pushOverlayError(stats, err);
  }
}

function persistOverlayJournal(store, chunkNum, op, bytesLength, stats) {
  if (!store.db || !store.db.objectStoreNames.contains('journal')) {
    return;
  }
  try {
    const tx = store.db.transaction('journal', 'readwrite');
    idbPut(tx.objectStore('journal'), {
      key: overlayJournalKey(store.id, chunkNum),
      manifest: store.id,
      chunk: Number(chunkNum),
      op,
      bytes: Number(bytesLength) || 0,
      updatedAt: Date.now(),
    }).then(() => {
      if (stats) {
        stats.journalWrites = (stats.journalWrites || 0) + 1;
        stats.updatedAt = Date.now();
      }
    }).catch(err => pushOverlayError(stats, err));
  } catch (err) {
    pushOverlayError(stats, err);
  }
}

function safeOpfsName(id) {
  const name = String(id || 'overlay')
    .replace(/[^A-Za-z0-9._-]+/g, '_')
    .replace(/^_+|_+$/g, '')
    .slice(0, 180);
  return name || 'overlay';
}

async function openOverlayOpfsRoot() {
  if (!globalThis.navigator?.storage?.getDirectory) {
    return null;
  }
  const root = await navigator.storage.getDirectory();
  return root.getDirectoryHandle('qemu-wasm64-browser2-overlay-v1', {
    create: true,
  });
}

async function openOpfsChunkHandle(fileHandle) {
  if (typeof fileHandle.createSyncAccessHandle !== 'function') {
    throw new Error('OPFS SyncAccessHandle is unavailable');
  }
  return fileHandle.createSyncAccessHandle();
}

function opfsChunkSize(handle) {
  if (!handle) {
    return 0;
  }
  return Number(handle.getSize()) || 0;
}

async function prepareOpfsStore(spec, stats) {
  const root = await openOverlayOpfsRoot();
  if (!root) {
    return null;
  }

  const dir = await root.getDirectoryHandle(safeOpfsName(spec.id), {
    create: true,
  });
  const handles = new Map();
  const dirtyChunks = new Set();
  const chunkCount = Math.ceil(spec.size / spec.chunkSize);
  const opfsForced = spec.store === 'opfs' || spec.store === 'sync-access-handle';
  const preopenAll = opfsForced || spec.opfsPreopen || chunkCount <= spec.opfsLimit;

  if (typeof dir.entries === 'function') {
    for await (const [name, fileHandle] of dir.entries()) {
      const match = /^chunk-(\d+)$/.exec(name);
      if (!match || fileHandle.kind !== 'file') {
        continue;
      }
      const chunkNum = Number(match[1]);
      const syncHandle = await openOpfsChunkHandle(fileHandle);
      handles.set(chunkNum, syncHandle);
      if (opfsChunkSize(syncHandle) > 0) {
        dirtyChunks.add(chunkNum);
      }
    }
  }

  if (preopenAll) {
    for (let chunkNum = 0; chunkNum < chunkCount; chunkNum++) {
      if (handles.has(chunkNum)) {
        continue;
      }
      const fileHandle = await dir.getFileHandle(`chunk-${chunkNum}`, {
        create: true,
      });
      handles.set(chunkNum, await openOpfsChunkHandle(fileHandle));
    }
  }

  stats.opfs = {
    available: true,
    preopenAll,
    handles: handles.size,
    dirtyHandles: dirtyChunks.size,
  };

  return {
    dir,
    handles,
    dirtyChunks,
    preopenAll,
  };
}

function shouldUseOpfs(spec) {
  if (spec.store === 'idb' || spec.store === 'indexeddb') {
    return false;
  }
  if (spec.store === 'opfs' || spec.store === 'sync-access-handle') {
    return true;
  }
  const chunkCount = Math.ceil(spec.size / spec.chunkSize);
  return chunkCount <= spec.opfsLimit;
}

async function prepareOverlayStores(args) {
  const specs = parseBrowserOverlaySpecs(args);
  const overlays = globalThis.__qemuWasm64BrowserOverlayStores ||
    (globalThis.__qemuWasm64BrowserOverlayStores = new Map());
  const statsRoot = globalThis.__qemuWasm64BrowserOverlay ||
    (globalThis.__qemuWasm64BrowserOverlay = { stores: {} });
  let db = null;

  if (!specs.length) {
    return;
  }

  try {
    db = await openOverlayDb();
  } catch (err) {
    db = null;
    statsRoot.errors = statsRoot.errors || [];
    statsRoot.errors.push(String(err));
  }

  for (const spec of specs) {
    const stats = statsRoot.stores[spec.id] || (statsRoot.stores[spec.id] = {
      id: spec.id,
      backend: 'browser-overlay-memory',
      dirtyChunks: 0,
      reads: 0,
      writes: 0,
      flushes: 0,
      overlayHits: 0,
      preloadChunks: 0,
      pendingWrites: 0,
      errors: [],
    });
    stats.url = spec.url;
    stats.size = spec.size;
    stats.chunkSize = spec.chunkSize;
    stats.requestedStore = spec.store;
    stats.opfsLimit = spec.opfsLimit;

    let opfs = null;
    if (shouldUseOpfs(spec)) {
      try {
        opfs = await prepareOpfsStore(spec, stats);
      } catch (err) {
        pushOverlayError(stats, err);
      }
    }

    const store = overlays.get(spec.id) || {
      id: spec.id,
      url: spec.url,
      size: spec.size,
      chunkSize: spec.chunkSize,
      chunks: new Map(),
      db,
      opfs,
      backend: opfs ? 'browser-overlay-opfs-sync' :
        (db ? 'browser-overlay-indexeddb' : 'browser-overlay-memory'),
      persistent: !!(opfs || db),
      pendingWrites: 0,
    };
    store.url = spec.url;
    store.size = spec.size;
    store.chunkSize = spec.chunkSize;
    store.db = db;
    store.opfs = opfs;
    store.backend = opfs ? 'browser-overlay-opfs-sync' :
      (db ? 'browser-overlay-indexeddb' : 'browser-overlay-memory');
    store.persistent = !!(opfs || db);
    overlays.set(spec.id, store);
    stats.backend = overlayBackend(store);
    persistOverlayManifest(store, spec, stats);

    if (opfs) {
      stats.preloadChunks = opfs.dirtyChunks.size;
      stats.dirtyChunks = overlayDirtyChunks(store);
    } else if (db) {
      try {
        const tx = db.transaction('chunks', 'readonly');
        const rows = await idbGetAll(tx.objectStore('chunks').index('manifest'), spec.id);
        for (const row of rows) {
          store.chunks.set(Number(row.chunk), new Uint8Array(row.bytes));
        }
        stats.preloadChunks = rows.length;
        stats.dirtyChunks = store.chunks.size;
      } catch (err) {
        pushOverlayError(stats, err);
      }
    }
    stats.updatedAt = Date.now();
  }
}

function readOpfsChunk(store, chunkNum, chunkOff, length, dst, heap, stats) {
  const handle = store.opfs?.handles?.get(chunkNum);
  if (!handle) {
    return 0;
  }
  try {
    const size = opfsChunkSize(handle);
    if (size === 0) {
      return 0;
    }
    if (chunkOff + Number(length) > size) {
      return -5;
    }
    const target = heap.subarray(Number(dst), Number(dst) + Number(length));
    const read = Number(handle.read(target, { at: chunkOff })) || 0;
    return read === Number(length) ? Number(length) : -5;
  } catch (err) {
    pushOverlayError(stats, err);
    return -5;
  }
}

function writeOpfsChunk(store, chunkNum, bytes, stats) {
  const handle = store.opfs?.handles?.get(Number(chunkNum));
  if (!handle) {
    return false;
  }
  try {
    handle.truncate(0);
    const written = Number(handle.write(bytes, { at: 0 })) || 0;
    if (written !== bytes.byteLength) {
      throw new Error(`short OPFS write: ${written}/${bytes.byteLength}`);
    }
    handle.truncate(bytes.byteLength);
    handle.flush();
    store.opfs.dirtyChunks.add(Number(chunkNum));
    if (stats?.opfs) {
      stats.opfs.dirtyHandles = store.opfs.dirtyChunks.size;
    }
    return true;
  } catch (err) {
    pushOverlayError(stats, err);
    return false;
  }
}

function flushOpfsStore(store, stats) {
  if (!store.opfs?.handles) {
    return true;
  }
  try {
    for (const chunkNum of store.opfs.dirtyChunks) {
      const handle = store.opfs.handles.get(chunkNum);
      if (handle) {
        handle.flush();
      }
    }
    return true;
  } catch (err) {
    pushOverlayError(stats, err);
    return false;
  }
}

function persistOverlayChunk(store, chunkNum, bytes) {
  if (!store.db) {
    return;
  }
  const statsRoot = globalThis.__qemuWasm64BrowserOverlay;
  const stats = statsRoot?.stores?.[store.id];
  store.pendingWrites = (store.pendingWrites || 0) + 1;
  if (stats) {
    stats.pendingWrites = store.pendingWrites;
  }
  const tx = store.db.transaction('chunks', 'readwrite');
  idbPut(tx.objectStore('chunks'), {
    key: overlayKey(store.id, chunkNum),
    manifest: store.id,
    chunk: Number(chunkNum),
    bytes,
    updatedAt: Date.now(),
  }).then(() => {
    persistOverlayJournal(store, Number(chunkNum), 'write-indexeddb',
                          bytes.byteLength, stats);
  }).catch(err => {
    if (stats) {
      pushOverlayError(stats, err);
    }
  }).finally(() => {
    store.pendingWrites = Math.max(0, (store.pendingWrites || 1) - 1);
    if (stats) {
      stats.pendingWrites = store.pendingWrites;
      stats.updatedAt = Date.now();
    }
  });
}

function installOverlayBridge() {
  const overlays = globalThis.__qemuWasm64BrowserOverlayStores ||
    (globalThis.__qemuWasm64BrowserOverlayStores = new Map());
  const statsRoot = globalThis.__qemuWasm64BrowserOverlay ||
    (globalThis.__qemuWasm64BrowserOverlay = { stores: {} });

  function getStore(id) {
    return overlays.get(id);
  }

  globalThis.__qemuWasm64BrowserOverlayEnsure = (id, url, size, chunkSize) => {
    id = String(id);
    if (!overlays.has(id)) {
      overlays.set(id, {
        id,
        url: String(url),
        size: Number(size),
        chunkSize: Number(chunkSize),
        chunks: new Map(),
        backend: 'browser-overlay-memory',
        persistent: false,
        pendingWrites: 0,
      });
    }
    const store = getStore(id);
    const stats = statsRoot.stores[id] || (statsRoot.stores[id] = {
      id,
      backend: overlayBackend(store),
      dirtyChunks: 0,
      reads: 0,
      writes: 0,
      flushes: 0,
      overlayHits: 0,
      pendingWrites: 0,
      errors: [],
    });
    stats.backend = overlayBackend(store);
    stats.url = store.url;
    stats.size = store.size;
    stats.chunkSize = store.chunkSize;
    stats.dirtyChunks = overlayDirtyChunks(store);
    stats.pendingWrites = store.pendingWrites || 0;
    stats.updatedAt = Date.now();
    return 0;
  };

  globalThis.__qemuWasm64BrowserOverlayRead = (id, offset, length, dst, heap) => {
    const store = getStore(String(id));
    if (!store) {
      return -38;
    }
    const chunkNum = Math.floor(Number(offset) / store.chunkSize);
    const chunkOff = Number(offset) - chunkNum * store.chunkSize;
    const chunk = store.chunks.get(chunkNum);
    const stats = statsRoot.stores[String(id)];
    if (stats) {
      stats.reads++;
      stats.updatedAt = Date.now();
    }
    if (chunk) {
      if (chunkOff + Number(length) > chunk.byteLength) {
        return -5;
      }
      heap.set(chunk.subarray(chunkOff, chunkOff + Number(length)), Number(dst));
      if (stats) {
        stats.overlayHits++;
      }
      return Number(length);
    }
    const opfsRead = readOpfsChunk(store, chunkNum, chunkOff, length, dst, heap,
                                   stats);
    if (opfsRead > 0 && stats) {
      stats.overlayHits++;
    }
    return opfsRead;
  };

  globalThis.__qemuWasm64BrowserOverlayWriteChunk =
      (id, chunkNum, chunkLen, src, heap) => {
    const store = getStore(String(id));
    if (!store) {
      return -38;
    }
    const bytes = new Uint8Array(Number(chunkLen));
    bytes.set(heap.subarray(Number(src), Number(src) + Number(chunkLen)));
    const stats = statsRoot.stores[String(id)];
    const wroteOpfs = writeOpfsChunk(store, Number(chunkNum), bytes, stats);
    if (wroteOpfs) {
      persistOverlayJournal(store, Number(chunkNum), 'write-opfs',
                            bytes.byteLength, stats);
    }
    if (!wroteOpfs) {
      store.chunks.set(Number(chunkNum), bytes);
      persistOverlayChunk(store, Number(chunkNum), bytes);
    }
    if (stats) {
      stats.writes++;
      stats.backend = overlayBackend(store);
      stats.dirtyChunks = overlayDirtyChunks(store);
      stats.pendingWrites = store.pendingWrites || 0;
      stats.updatedAt = Date.now();
    }
    return 0;
  };

  globalThis.__qemuWasm64BrowserOverlayFlush = id => {
    const store = getStore(String(id));
    if (!store) {
      return -38;
    }
    const stats = statsRoot.stores[String(id)];
    flushOpfsStore(store, stats);
    if (stats) {
      stats.flushes++;
      stats.backend = overlayBackend(store);
      stats.dirtyChunks = overlayDirtyChunks(store);
      stats.pendingWrites = store.pendingWrites || 0;
      stats.updatedAt = Date.now();
    }
    return 0;
  };
}

function flushLightStats() {
  const flush = globalThis.__qemuWasm64Module
    ?._qemu_wasm64_trace_light_stats_flush;
  if (typeof flush === 'function') {
    try {
      flush();
    } catch {
      // Optional diagnostic export; stats snapshots remain best-effort.
    }
  }
}

function collectStats() {
  flushLightStats();
  return {
    canvas: globalThis.__qemuWasm64CanvasStats || null,
    canvasRegistration: globalThis.__qemuWasm64CanvasRegistration || null,
    canvasEvents: globalThis.__qemuWasm64CanvasEvents || null,
    input: globalThis.__qemuWasm64InputStats || null,
    chardev: globalThis.__qemuWasm64CharStats || null,
    block: globalThis.__qemuWasm64BlockStats || null,
    blockWorker: globalThis.__qemuWasm64BlockWorkerStats || null,
    migration: globalThis.__qemuWasm64MigrationStats || null,
    migrationWorker: globalThis.__qemuWasm64MigrationWorkerStats || null,
    overlay: globalThis.__qemuWasm64BrowserOverlay || null,
    ioport: globalThis.__qemuWasm64IoPortStats || null,
    x86tb: globalThis.__qemuWasm64X86TbStats || null,
    tciTrace: globalThis.__qemuWasm64TciTrace || null,
    execTrace: globalThis.__qemuWasm64ExecTrace || null,
    tcgExitReasons: globalThis.__qemuWasm64TcgExitReasonStats || null,
    x86Return: globalThis.__qemuWasm64X86ReturnStats || null,
    tcg: globalThis.__qemuWasm64TcgStats || null,
    trace: globalThis.__qemuWasm64TraceStats || null,
    wasmTb: globalThis.__qemuWasm64WasmTbStats || null,
    tciYield: globalThis.__qemuWasm64TciYieldStats || null,
    hostEvents: globalThis.__qemuWasm64HostEvents || null,
  };
}

function compactStatsMap(map, fields) {
  const out = {};
  for (const [name, entry] of Object.entries(map || {})) {
    const compact = {};
    for (const field of fields) {
      if (entry && Object.prototype.hasOwnProperty.call(entry, field)) {
        compact[field] = entry[field];
      }
    }
    out[name] = compact;
  }
  return out;
}

function collectPeriodicStats() {
  flushLightStats();
  const migrationFields = [
    'backend', 'readOnly', 'size', 'hasSize', 'offset', 'chunkSize',
    'reads', 'readBytes', 'rangeFetches', 'rangeBytes', 'cacheHits',
    'cacheMisses', 'cacheReadBytes', 'cacheWrites', 'cacheWriteBytes',
    'cacheErrors', 'pendingWrites', 'errorCount', 'inflight', 'eof',
    'updatedAt',
  ];
  const blockFields = [
    'backend', 'readOnly', 'size', 'chunkSize', 'reads', 'readBytes',
    'writes', 'writeBytes', 'overlayHits', 'rangeFetches', 'rangeBytes',
    'flushes', 'errorCount', 'inflight', 'updatedAt',
  ];
  const overlayFields = [
    'backend', 'dirtyChunks', 'reads', 'writes', 'flushes', 'overlayHits',
    'preloadChunks', 'pendingWrites', 'size', 'chunkSize', 'requestedStore',
    'opfsLimit', 'manifestPersisted', 'updatedAt', 'journalWrites',
  ];
  const migration = globalThis.__qemuWasm64MigrationStats || null;
  const migrationWorker = globalThis.__qemuWasm64MigrationWorkerStats || null;
  const block = globalThis.__qemuWasm64BlockStats || null;
  const blockWorker = globalThis.__qemuWasm64BlockWorkerStats || null;
  const overlay = globalThis.__qemuWasm64BrowserOverlay || null;

  return {
    canvas: globalThis.__qemuWasm64CanvasStats || null,
    canvasRegistration: globalThis.__qemuWasm64CanvasRegistration || null,
    canvasEvents: globalThis.__qemuWasm64CanvasEvents || null,
    input: globalThis.__qemuWasm64InputStats || null,
    chardev: globalThis.__qemuWasm64CharStats || null,
    block: block ? {
      backends: compactStatsMap(block.backends, blockFields),
    } : null,
    blockWorker: blockWorker ? {
      backends: compactStatsMap(blockWorker.backends, blockFields),
    } : null,
    migration: migration ? {
      incoming: compactStatsMap(migration.incoming, migrationFields),
    } : null,
    migrationWorker: migrationWorker ? {
      incoming: compactStatsMap(migrationWorker.incoming, migrationFields),
    } : null,
    overlay: overlay ? {
      stores: compactStatsMap(overlay.stores, overlayFields),
    } : null,
    ioport: globalThis.__qemuWasm64IoPortStats || null,
    tcgExitReasons: globalThis.__qemuWasm64TcgExitReasonStats || null,
    tcg: globalThis.__qemuWasm64TcgStats || null,
    wasmTb: globalThis.__qemuWasm64WasmTbStats || null,
    tciYield: globalThis.__qemuWasm64TciYieldStats || null,
    hostEvents: globalThis.__qemuWasm64HostEvents || null,
  };
}

function normalizeStatsIntervalMs(value, fallback = 1000) {
  const number = Number(value);
  if (!Number.isFinite(number) || number < 250) {
    return fallback;
  }
  return Math.min(number, 60000);
}

function statsIntervalMs() {
  const env = globalThis.__qemuWasm64Env || {};
  return normalizeStatsIntervalMs(env.QEMU_WASM64_STATS_INTERVAL_MS, 1000);
}

function initialStatsIntervalMs() {
  const env = globalThis.__qemuWasm64Env || {};
  return normalizeStatsIntervalMs(
    env.QEMU_WASM64_INITIAL_STATS_INTERVAL_MS,
    Math.min(statsIntervalMs(), 1000));
}

function setStatsTimer(intervalMs) {
  const interval = normalizeStatsIntervalMs(intervalMs, statsIntervalMs());
  if (statsTimer && statsTimerMs === interval) {
    return;
  }
  if (statsTimer) {
    clearInterval(statsTimer);
    statsTimer = 0;
  }
  statsTimerMs = interval;
  statsTimer = setInterval(() => {
    post('stats', { stats: collectPeriodicStats() });
  }, interval);
}

function startStatsTimer() {
  setStatsTimer(initialStatsIntervalMs());
}

function setStatsIntervalFromMessage(value) {
  setStatsTimer(normalizeStatsIntervalMs(value, statsIntervalMs()));
}

self.onmessage = event => {
  const msg = event.data || {};
  if (msg.type === 'stats.interval') {
    setStatsIntervalFromMessage(msg.ms);
    return;
  }
  if (msg.type === 'input.pointer' || msg.type === 'input.key' ||
      msg.type === 'input.wheel') {
    enqueueInput(msg);
    return;
  }
  if (msg.type === 'qmp.in') {
    enqueueCharInput(msg.id || 'qmp0', msg.text || '');
    return;
  }
  if (msg.type === 'serial.in') {
    enqueueCharInput(msg.id || 'serial0', msg.text || '');
    return;
  }
  if (msg.type !== 'start' || started) {
    return;
  }
  started = true;
  if (msg.canvas) {
    globalThis.__qemuWasm64DisplayCanvas = msg.canvas;
  }
  start(msg.config || {}).catch(err => {
    post('error', {
      message: String(err && err.message ? err.message : err),
      stack: err && err.stack ? String(err.stack) : '',
    });
  });
};

async function start(config) {
  const requestedArgs = Array.isArray(config.args) ? config.args.map(String) : ['-version'];
  const args = ensureFirmwareSearchPath(requestedArgs);
  const wasm = String(config.wasm || 'qemu-system-x86_64.wasm');

  stageEnvironment(null, config.env);
  post('status', { status: 'loading' });
  await prepareOverlayStores(args);
  installOverlayBridge();
  startStatsTimer();
  const firmwareFiles = await loadFirmwareFiles(config, args);

  let moduleInstance;
  try {
    moduleInstance = await createQemu({
      arguments: args,
      preRun: [
        module => {
          stageEnvironment(module, config.env);
          stageFirmware(module, firmwareFiles);
        },
      ],
      locateFile(path) {
        return path.endsWith('.wasm') ? wasm : path;
      },
      print(text) {
        post('stdout', { text: normalizeLine(text) });
      },
      printErr(text) {
        const line = normalizeLine(text);
        post('stderr', { text: line });
        inferExitFromStderr(line);
      },
      onRuntimeInitialized() {
        post('ready');
      },
      quit(code, exception) {
        post('exit', { code: Number(code) || 0 });
        throw exception;
      },
    });
  } catch (err) {
    if (err && typeof err === 'object' && err.name === 'ExitStatus') {
      post('exit', { code: Number(err.status) || 0 });
      return;
    }
    if (typeof err === 'number') {
      post('exit', { code: err });
      return;
    }
    throw err;
  }

  if (inferredExit) {
    return;
  }
  globalThis.__qemuWasm64Module = moduleInstance;
  post('status', { status: 'running' });
  if (moduleInstance && moduleInstance.calledRun) {
    post('status', { status: 'called-run' });
  }
}
