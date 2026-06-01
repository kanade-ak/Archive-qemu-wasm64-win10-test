const params = new URLSearchParams(location.search);
const getLastParam = (names, fallback) => {
    const list = Array.isArray(names) ? names : [names];
    let value = fallback;
    for (const name of list) {
        const values = params.getAll(name);
        if (values.length) {
            value = values[values.length - 1];
        }
    }
    return value;
};
const disk = getLastParam('disk', 'pack/win10.raw');
const diskUrl = getLastParam(['disk_url', 'diskUrl'], 'win10.raw');
const diskBackend = getLastParam(['disk_backend', 'diskBackend'], 'lazyfile');
const diskSize = getLastParam(['disk_size', 'diskSize'], '34359738368');
const overlayManifest = getLastParam(
    ['overlay_manifest', 'overlayManifest'], 'win10-overlay.json');
const snapshot = getLastParam('snapshot', 'on');
const memory = getLastParam('memory', '2048M');
const machine = getLastParam('machine', 'pc-i440fx-8.2');
const accel = getLastParam('accel', 'tcg,tb-size=500');
const cpu = getLastParam('cpu', 'qemu64,+sse2,+nx,+lahf-lm,+cx16');
const driveIf = getLastParam('drive_if', 'ide');
const driveFormat = getLastParam('drive_format', 'raw');
const storage = getLastParam('storage', 'ide');
const serial = getLastParam('serial', 'none');
const monitor = getLastParam('monitor', 'none');
const vga = getLastParam('vga', 'std');
const usb = getLastParam('usb', 'on');
const mouse = getLastParam('mouse', 'auto');
const loadvm = getLastParam('loadvm', '');
const incoming = getLastParam('incoming', '');
const incomingBackend = getLastParam(
    ['incoming_backend', 'incomingBackend'], '');
const incomingUrl = getLastParam(['incoming_url', 'incomingUrl'], '');
const incomingSize = getLastParam(['incoming_size', 'incomingSize'], '');
const incomingChunkMb = Number(getLastParam(
    ['incoming_chunk_mb', 'incomingChunkMb'], '16'));
const incomingPathParam = getLastParam(['incoming_path', 'incomingPath'], '');
const lazyChunkMb = Number(getLastParam(['lazy_chunk_mb', 'lazyChunkMb'], '16'));
const lazyReadAheadChunks = Number(getLastParam(
    ['lazy_read_ahead_chunks', 'lazyReadAheadChunks'], '0'));
const lazyPrefetchChunks = Number(getLastParam(
    ['lazy_prefetch_chunks', 'lazyPrefetchChunks'], '0'));
const lazyPrefetchMaxInflight = Number(getLastParam(
    ['lazy_prefetch_max_inflight', 'lazyPrefetchMaxInflight'], '0'));
const blockChunkMb = Number(getLastParam(['block_chunk_mb', 'blockChunkMb'], '4'));
const blockAsync = getLastParam(['block_async', 'blockAsync'], '1');
const startClickMeta = getLastParam(['start_click_meta', 'startClickMeta'], '0');
const startMenuOverlay = getLastParam(['start_menu_overlay', 'startMenuOverlay'], '0');
const startMenuPrewarm = getLastParam(['start_menu_prewarm', 'startMenuPrewarm'], '0');
const extraArgs = params.getAll('arg');
const usbEnabled = !/^(0|off|false|none)$/i.test(usb);
const useBrowserHttp = /^(browser-http|http)$/i.test(diskBackend);
const useBrowserOverlay = /^(browser-overlay|overlay)$/i.test(diskBackend);
const useBrowserBlock = useBrowserHttp || useBrowserOverlay;
const incomingIsBrowserHttpUri = incoming.startsWith('browser-http:') ||
    incoming.startsWith('file:browser-http:');
const useBrowserIncoming = incomingIsBrowserHttpUri ||
    /^(browser-http|http)$/i.test(incomingBackend);
const browserHttpAsync = /^(1|on|true|yes)$/i.test(blockAsync) ? 'on' : 'off';
const effectiveSnapshot =
    useBrowserOverlay && !params.has('snapshot') ? 'off' : snapshot;
const incomingChunkBytes =
    Number.isFinite(incomingChunkMb) && incomingChunkMb > 0 ?
        Math.floor(incomingChunkMb * 1024 * 1024) :
        16 * 1024 * 1024;
const effectiveIncoming = (() => {
    if (incoming.startsWith('file:browser-http:')) {
        return incoming;
    }
    if (incoming.startsWith('browser-http:')) {
        return `file:${incoming}`;
    }
    if (useBrowserIncoming && incomingUrl) {
        const options = [
            `url=${incomingUrl}`,
            `chunk=${incomingChunkBytes}`,
            `async=${browserHttpAsync}`,
        ];
        if (incomingSize) {
            options.splice(1, 0, `size=${incomingSize}`);
        }
        return `file:browser-http:${options.join(';')}`;
    }
    return incoming;
})();

globalThis.__qemuWasm64MouseDebug = true;
if (/^(relative|rel|ps2)$/i.test(mouse) || !usbEnabled) {
    globalThis.__qemuWasm64ForceRelativeMouse = true;
    Module.forceRelativeMouse = true;
}
Module.hideSerialTerminal = params.get('terminal') !== 'show';
if (/^(1|on|true|yes)$/i.test(startClickMeta)) {
    globalThis.__qemuWasm64StartClickMeta = true;
    Module.startClickMeta = true;
}
if (/^(1|on|true|yes)$/i.test(startMenuOverlay)) {
    Module.startMenuOverlay = true;
}
if (/^(1|on|true|yes)$/i.test(startMenuPrewarm)) {
    Module.startMenuPrewarm = true;
}
if (Number.isFinite(lazyChunkMb) && lazyChunkMb > 0) {
    Module.lazyFileChunkSize = Math.floor(lazyChunkMb * 1024 * 1024);
}
if (Number.isFinite(lazyReadAheadChunks) && lazyReadAheadChunks >= 0) {
    Module.lazyFileReadAheadChunks = Math.floor(lazyReadAheadChunks);
}
if (Number.isFinite(lazyPrefetchChunks) && lazyPrefetchChunks >= 0) {
    Module.lazyFilePrefetchChunks = Math.floor(lazyPrefetchChunks);
}
if (Number.isFinite(lazyPrefetchMaxInflight) && lazyPrefetchMaxInflight >= 0) {
    Module.lazyFilePrefetchMaxInflight = Math.floor(lazyPrefetchMaxInflight);
}
if (Number.isFinite(blockChunkMb) && blockChunkMb > 0) {
    Module.browserHttpBlockChunkSize = Math.floor(blockChunkMb * 1024 * 1024);
}
Module.browserBlockOverlays = [
    ...(Module.browserBlockOverlays || []),
];
Module.lazyFiles = [
    ...(Module.lazyFiles || []),
];

const incomingFilePath = (() => {
    if (incomingPathParam) {
        return incomingPathParam;
    }
    if (!incoming.startsWith('file:')) {
        return '';
    }
    return incoming.slice('file:'.length).split(',')[0];
})();
if (!useBrowserIncoming && incoming && incomingUrl && incomingFilePath) {
    Module.lazyFiles.push({
        path: incomingFilePath.startsWith('/') ? incomingFilePath : `/${incomingFilePath}`,
        url: incomingUrl,
        canRead: true,
        canWrite: false,
    });
}

Module.arguments = [
    '-display', 'wasm-canvas',
    '-serial', serial,
    '-monitor', monitor,
    '-m', memory,
    '-L', 'pack/',
    '-nic', 'none',
    '-machine', machine,
    '-accel', accel,
    '-cpu', cpu,
    '-smp', '1',
    '-vga', vga,
    '-rtc', 'base=localtime',
    '-boot', 'order=c,menu=on,strict=off',
];

if (usbEnabled) {
    Module.arguments.push(
        '-device', 'qemu-xhci',
        '-device', 'usb-kbd',
        '-device', 'usb-tablet',
    );
}

if (disk !== 'none') {
    if (!useBrowserBlock && diskUrl !== 'none') {
        Module.lazyFiles.push({
            path: disk.startsWith('/') ? disk : `/${disk}`,
            url: diskUrl,
            canRead: true,
            canWrite: true,
        });
    }
    const blockChunkBytes = Module.browserHttpBlockChunkSize || 4 * 1024 * 1024;
    const browserHttpFile =
        `browser-http:url=${diskUrl};size=${diskSize};chunk=${blockChunkBytes};async=${browserHttpAsync}`;
    const browserOverlayFile =
        `browser-overlay:manifest=${overlayManifest};url=${diskUrl};size=${diskSize};chunk=${blockChunkBytes}`;
    if (useBrowserOverlay) {
        Module.browserBlockOverlays.push({
            manifest: overlayManifest,
            url: diskUrl,
            size: Number(diskSize),
            chunkSize: blockChunkBytes,
        });
    }
    const driveFile = useBrowserOverlay ? browserOverlayFile :
        (useBrowserHttp ? browserHttpFile : disk);
    if (storage === 'ahci') {
        Module.arguments.push(
            '-device', 'ich9-ahci,id=ahci',
            '-drive',
            `file=${driveFile},format=${driveFormat},if=none,id=win10disk,snapshot=${effectiveSnapshot},cache=unsafe`,
            '-device', 'ide-hd,drive=win10disk,bus=ahci.0',
        );
    } else {
        Module.arguments.push(
            '-drive',
            `file=${driveFile},format=${driveFormat},if=${driveIf},snapshot=${effectiveSnapshot},cache=unsafe`,
        );
    }
}

if (loadvm) {
    Module.arguments.push('-loadvm', loadvm);
}

if (effectiveIncoming) {
    Module.arguments.push('-incoming', effectiveIncoming);
}

Module.arguments.push(...extraArgs);
