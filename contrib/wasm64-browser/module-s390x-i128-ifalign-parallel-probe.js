Module.arguments = [
    '-nic', 'none',
    '-L', 'pack',
    '-machine', 's390-ccw-virtio,firmware=probe.bin',
    '-cpu', 'max',
    '-smp', '2',
    '-nographic',
    '-m', '128M',
    '-accel', 'tcg,thread=multi,tb-size=500',
    '-d', 'op',
];
