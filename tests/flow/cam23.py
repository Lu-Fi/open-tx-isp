"""cam23.py -- T23: the calls of its library; kernel functions as a structure and statistics as on T31 (cam31.py)"""
from cam31 import *


class Cam23(Cam31):
    FIFO = 0xd130, 0xd138, 0xd13c               # address of a free buffer, of a finished one, bit 0: no finished one left

    def __init__(self, soc, d, binf, extra=None, ports=True):
        super().__init__(soc, d, binf, extra, ports)
        self.c = dict(self.c, info=84); self.io = dict(self.io, reg=0x805456c1, rel=0x805456c2)
        if self.stock: self.SELECT, self.NONE = (1, 0), (0, 0)             # {on, index}; the library ours was made for passes the index

    def info(self):         # one word more than T31 in front of the bus type
        n = self.c['sensor'].encode(); return struct.pack('<32s2I20sIIHHI', n, 0, 1, n, 0x30, 0, 0, 0, 0).ljust(self.c['info'], b'\0')

    def mode(self, on): return 0xc01056c6, struct.pack('<4I', 0, 0x080000e1, on, 0)         # with the sensor
