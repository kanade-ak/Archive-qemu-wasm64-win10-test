Module.arguments = [
    '-nic', 'none',
    '-machine', 'none',
    '-cpu', 'power9',
    '-nographic',
    '-m', '256M',
    '-accel', 'tcg,tb-size=500',
    '-device', 'loader,file=pack/probe.bin,addr=0xe20,force-raw=on',
    '-device', 'loader,addr=0xe20,cpu-num=0',
    '-d', 'op',
];
