Module.arguments = [
    '-nic', 'none',
    '-machine', 'virt',
    '-cpu', 'cortex-a53',
    '-nographic',
    '-m', '256M',
    '-accel', 'tcg,tb-size=500',
    '-icount', 'shift=3',
    '-kernel', 'pack/Image',
    '-initrd', 'pack/initramfs.cpio',
    '-append',
    'earlycon console=ttyAMA0,115200 rdinit=/init loglevel=7 wasm64_i128_helper_fault=1',
];
