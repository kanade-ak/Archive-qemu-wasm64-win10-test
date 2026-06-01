Module.arguments = [
    '-nic', 'none',
    '-machine', 'virt',
    '-cpu', 'cortex-a53',
    '-nographic',
    '-m', '512M',
    '-accel', 'tcg,tb-size=500',
    '-drive', 'if=virtio,format=raw,file=pack/rootfs.bin',
    '-kernel', 'pack/Image',
    '-append', 'earlycon console=ttyAMA0,115200 root=/dev/vda rootfstype=ext4 rootwait rw init=/bin/sh loglevel=8',
];
