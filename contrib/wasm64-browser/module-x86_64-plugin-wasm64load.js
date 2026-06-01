Module.arguments = [
    '-nographic', '-m', '512M',
    '-L', 'pack/',
    '-plugin', 'file=/pack/libwasm64load.so',
    '-nic', 'none',
    '-drive', 'if=virtio,format=raw,file=pack/rootfs.bin',
    '-kernel', 'pack/kernel.img',
    '-append', 'earlyprintk=ttyS0 console=ttyS0 root=/dev/vda loglevel=7',
];
