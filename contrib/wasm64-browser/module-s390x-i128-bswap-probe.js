Module.arguments = [
    '-nic', 'none',
    '-L', 'pack',
    '-machine', 's390-ccw-virtio,firmware=probe.bin',
    '-cpu', 'max',
    '-nographic',
    '-m', '128M',
    '-accel', 'tcg,tb-size=500',
    '-d', 'op',
];
