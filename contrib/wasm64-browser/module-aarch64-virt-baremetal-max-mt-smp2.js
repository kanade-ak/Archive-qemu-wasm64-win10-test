Module.arguments = [
    '-nic', 'none',
    '-machine', 'virt',
    '-cpu', 'max',
    '-smp', '2',
    '-nographic',
    '-m', '128M',
    '-accel', 'tcg,thread=multi,tb-size=500',
    '-kernel', 'pack/Image',
];
