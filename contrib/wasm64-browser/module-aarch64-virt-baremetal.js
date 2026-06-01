Module.arguments = [
    '-nic', 'none',
    '-machine', 'virt',
    '-cpu', 'cortex-a53',
    '-nographic',
    '-m', '128M',
    '-accel', 'tcg,tb-size=500',
    '-kernel', 'pack/Image',
];
