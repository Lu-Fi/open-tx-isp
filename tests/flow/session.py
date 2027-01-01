"""session.py -- the calls a streamer makes: sensor registration, sensor on, links, stream, frames, stop, close."""
import os, struct
from kmod import *

T40 = dict(reg=0x80645405, rel=0x80645406, enum=0xc0045402, get=0x80085403, inp=0xc0085404, on=0x80085407, off=0x80085408, link=0x80085409,
           unlink=0x8008540a, lon=0xc008540b, loff=0xc008540c)
T23 = dict(reg=0x805056c1, rel=0x805056c2, enum=0xc050561a, get=0x40045626, inp=0xc0045627, on=0x80045612, off=0x80045613, link=0x800456d0,
           unlink=0x800456d1, lon=0x800456d2, loff=0x800456d3)


class Session(Kernel):
    """a loaded ISP module with a real sensor driver behind an emulated i2c bus"""
    def __init__(self, path, offs, conf, **kw):
        self.c = conf; self.sreg = {}; self.swr = []; self.files0 = kw.pop('files', {})
        super().__init__(path, offs, **kw); self.files = self.files0

    def _models(self):
        super()._models(); T, o = self.trap, self.o
        T('i2c_get_adapter', lambda n, *_: self.adap); T('i2c_put_adapter', lambda *_: 0)

        def drv(owner, d, *_): self.take('i2c driver', d); self.i2cdrv = d; return 0
        T('i2c_register_driver', drv); T('i2c_del_driver', lambda d, *_: self.give('i2c driver', d))

        def newdev(a, info, *_):
            c = self.raw(2048); self.take('i2c client', c); self.e.write(c + o['i2c_client.addr'], self.e.read(info + 22, 2))
            self.w32(c + o['i2c_client.adapter'], a); self.w32(c + o['i2c_client.dev'] + o['device.driver'], self.i2cdrv + o['i2c_driver.driver'])
            if 'i2c_client.driver' in o: self.w32(c + o['i2c_client.driver'], self.i2cdrv)
            self.client = c
            # the bus binds the driver: probe(client, id), then the caller gets the client
            r = s32(self.nested(self.r32(self.i2cdrv + o['i2c_driver.probe']), c, self.r32(self.i2cdrv + o['i2c_driver.id_table'])))
            if r: self.log.append(('i2c', 'sensor probe returns %d' % r)); self.w32(c + o['i2c_client.dev'] + o['device.driver'], 0)
            return c
        T('i2c_new_device', newdev)

        def unreg(c, *_): self.give('i2c client', c); self.nested(self.r32(self.i2cdrv + o['i2c_driver.remove']), c); return 0
        T('i2c_unregister_device', unreg); T('i2c_verify_client', lambda d, *_: d - o['i2c_client.dev'])

        def xfer(a, m, n, *_):
            if getattr(self, 'dead', 0): return -5          # the sensor does not answer
            ms = [struct.unpack('<3HxxI', self.e.read(m + 12 * i, 12)) for i in range(n)]
            if n == 1:
                b = self.e.read(ms[0][3], ms[0][2]); r = int.from_bytes(b[:self.c.get('regbytes', 2)], 'big'); v = b[self.c.get('regbytes', 2):]
                for i, x in enumerate(v): self.sreg[r + i] = x
                self.swr.append((r, v.hex()))
            elif n == 2:
                r = int.from_bytes(self.e.read(ms[0][3], ms[0][2]), 'big'); self.log.append(('i2c', 'read %#x' % r)); self.e.write(ms[1][3], bytes(self.sreg.get(r + i, self.c['chip'].get(r + i, 0)) for i in range(ms[1][2])))
            return n
        T('i2c_transfer', xfer); T('capable', lambda *_: 1)

    def nested(self, f, *a):
        """call into the module from inside a kernel model"""
        e = self.e; uc = e.uc; ctx = uc.context_save(); st = (e.stop, e.jump); sp = e.get_reg(UC_MIPS_REG_SP) - 512
        for r, v in zip(ARGS, a): uc.reg_write(r, v & M)
        uc.reg_write(UC_MIPS_REG_SP, sp); uc.reg_write(UC_MIPS_REG_RA, ko_emu.STUB); uc.reg_write(UC_MIPS_REG_T9, f); e.stop = None; e.jump = 0
        try: uc.emu_start(f, ko_emu.STUB, count=e.max_insns)
        except Exception as x: raise_ = '%s at %s' % (e.stop or x, self.where(uc.reg_read(UC_MIPS_REG_PC))); self.bug('callback %s stopped: %s' % (self.where(f), raise_))
        else:       # the instruction limit ends emu_start without an error
            pc = uc.reg_read(UC_MIPS_REG_PC)
            if e.stop or pc != ko_emu.STUB: raise Stopped('%s: callback %s stopped: %s at %s' % (self.name, self.where(f), e.stop or 'does not end', self.where(pc)))
        r = uc.reg_read(UC_MIPS_REG_V0); uc.context_restore(ctx); e.stop, e.jump = st
        return r

    # ---- user side ----
    def node(self, name):
        p = next((p for p, n in self.res['misc device'].items() if n == name), None)
        if p is None: raise Stopped('no device node ' + name)
        return self.r32(p + self.o['miscdevice.fops']), p

    def open(self, name):
        fo, p = self.node(name); f = self.raw(512); ino = self.raw(1024); self.w32(f + self.o['file.private_data'], p); self.w32(f + self.o['file.f_inode'], ino)
        d = self.raw(512); q = self.raw(32); self.put(q, name); self.w32(d + self.o['dentry.d_name.name'], q); self.w32(f + self.o['file.f_path.dentry'], d)
        r = s32(self.call(self.r32(fo + self.o['file_operations.open']), ino, f)) if self.r32(fo + self.o['file_operations.open']) else 0
        if r: raise Stopped('open %s returns %d' % (name, r))
        self.fd[name] = (fo, f, ino)

    def close(self, name):
        fo, f, ino = self.fd.pop(name); rel = self.r32(fo + self.o['file_operations.release'])
        if rel: self.call(rel, ino, f)

    def ioctl(self, name, cmd, data=b'', out=0):
        """data = what the pointer argument points at; returns (ret, the bytes after the call)"""
        fo, f, _ = self.fd[name]; self.e.write(self.user, bytes(4096)); self.e.write(self.user, data or b'\0')
        r = s32(self.call(self.r32(fo + self.o['file_operations.unlocked_ioctl']), f, cmd, self.user)); return r, self.e.read(self.user, out or max(len(data), 4))

    def boot(self):
        self.fd = {}; self.adap = self.raw(1024); self.sreg = {}; self.swr = []
        fw = os.environ.get('FLOW_FW', '').split()          # parameters of the image; the stock module gets those it has
        if fw: from load import params; params(self); self.set_params(' '.join(x for x in fw if self.STRICT or x.split('=')[0] in self.param))
        for f in ('init_module', 'flow_sensor_init'):
            r = self.load() if f == 'init_module' else s32(self.call(f))
            if r: raise Stopped('%s returns %d' % (f, r))
        for name, v in self.c.get('poke', {}).items(): self.w32(self.e.symaddr[name], v)

    def must(self, what, r):
        if r[0] < 0 and r[0] != -515: raise Stopped('%s returns %d; log %s' % (what, r[0], [x[1][:110] for x in self.log if x[0] != 'ioremap'][-6:]))
        return r
