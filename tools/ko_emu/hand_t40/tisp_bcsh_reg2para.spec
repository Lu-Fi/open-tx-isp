# tisp_bcsh_reg2para (t40, openimp #1943): 9 register words; the sign fold happens at exactly 8192, which random words do not hit.
# The register block is a 36-byte MAP window (KSEG0 0x80001000) whose words take threshold, range and extreme values, with
# nothing mapped behind its page: a loop that misses its end pointer faults there (a heap block would let it run on until
# the oracle times out, and a timed-out mutant is booked alive).
tisp_bcsh_reg2para tisp_bcsh_reg2para v0 out:64 r:0x80001000:0x80001000
MAP 0x1000 36 0=0,8191,8192,8193,16383,0xffffffff 4=8192,8191,5,0x80000000 8=8193,1,8192,0x7fffffff 12=0,16383,8192,0x2000 16=8192,8190,0x4000,0x1fff 20=8193,8192,2,0xffffe000 24=1,8192,16384,0x12345678 28=8191,8192,16000,0x3fff 32=8192,8193,8191,0,0xfffffffe
