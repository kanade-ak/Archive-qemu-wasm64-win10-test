const params = new URLSearchParams(location.search);
const disk = params.get('disk') || 'pack/empty.raw';

globalThis.__qemuWasm64MouseDebug = true;
Module.hideSerialTerminal = true;
Module.arguments = [
    '-display', 'wasm-canvas',
    '-serial', 'stdio',
    '-monitor', 'none',
    '-m', params.get('memory') || '2048M',
    '-L', 'pack/',
    '-nic', 'none',
    '-machine', 'pc',
    '-accel', 'tcg,tb-size=500',
    '-cpu', 'qemu64,+sse2,+nx,+lahf-lm,+cx16',
    '-smp', '1',
    '-device', 'qemu-xhci',
    '-device', 'usb-kbd',
    '-device', 'usb-tablet',
    '-vga', 'std',
    '-boot', 'menu=on,strict=off',
];

if (disk !== 'none') {
    Module.arguments.push('-drive', `file=${disk},format=raw,if=ide`);
}
