"""kmod.py -- one ISP kernel module in the emulator, with a small model of the kernel around it.

The module is entered only through what a kernel sees: init_module, the callbacks it registers (probe, remove, file
operations, interrupt handlers, work and thread functions) and cleanup_module.  No name of an internal function is needed,
so the tests survive renames and work for the stripped module that ships.  Everything the module takes from the kernel is
kept in self.res by kind; what is left after cleanup_module is a leak.  A kernel function without a model is an error
("no kernel model for X"), never a silent 0.
"""
import collections, os, re, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools', 'ko_emu'))
import ko_emu
from ko_emu import KoEmu, HEAP
from unicorn import UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from unicorn.mips_const import *
M = 0xffffffff
KSEG0 = 0x80000000
ARGS = (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)
ARENA, ARENA_SZ = 0x81000000, 0x03000000      # kernel heap, DMA memory included
IOPHYS, IOSZ = 0x10000000, 0x03800000         # register space (KSEG1 view): CPM at 0x10000000, the ISP at 0x133x0000
ISPPHYS, ISPSZ = 0x13300000, 0x00100000
ko_emu.BASE = 0x08000000                       # the module sits below the registers
DATA = 0x8e200000                              # kernel data symbols a module reads
KSTACK = 0x8e100000
TRAMP = 0x8e2c0000                              # jumps from the kernel's own objects (cam20.py) to the models
NATIVE = 0x8e2f0000
s32 = lambda v: v - (1 << 32) if v & 0x80000000 else v


class Missing(Exception):
    """an input of the test is absent: red, never a skip"""


class Stopped(Exception):
    """the module ran into something that would be an oops or a hang"""


class Kseg0(KoEmu):
    """module, data and stack at KSEG0 addresses, like a loaded module"""
    def _symbols(self):
        KoEmu._symbols(self); self.tramp = {}
        self.syms = [(n, None if a is None else a | KSEG0) for n, a in self.syms]
        self.symaddr = {n: a | KSEG0 for n, a in self.symaddr.items()}

    def set_reg(self, r, v):
        if r == UC_MIPS_REG_SP and 0x7ef00000 <= v <= 0x7f000000:
            v = v - 0x7f000000 + KSTACK
        if r == UC_MIPS_REG_PC and self.jump: v, self.jump = self.jump, 0      # a kernel model continues in a callback
        self.uc.reg_write(r, v)
    jump = 0

    def _relocate_rel(self, data, base, size):
        KoEmu._relocate_rel(self, data, base, size)         # the kernel calls with jal, which does not reach the stubs
        for off, info in struct.iter_unpack('<II', data):
            n, a = self.syms[info >> 8]
            if info & 255 != 4 or a is not None: continue
            t = self.tramp.setdefault(n, TRAMP + 16 * len(self.tramp)); w = struct.unpack('<I', self.uc.mem_read(base + off, 4))[0]
            self.uc.mem_write(base + off, struct.pack('<I', w & 0xfc000000 | t >> 2 & 0x3ffffff))

    native = {}         # kernel function -> address of MIPS code in NATIVE (cam32.py): much faster than a call of a Python model

    def _stub(self, name):
        if name in self.native: return self.native[name]
        if name not in KDATA: return KoEmu._stub(self, name)
        self.kdata = getattr(self, 'kdata', {})
        if name == 'mips_dma_map_ops':       # struct dma_map_ops *: alloc, free, then everything that only touches caches
            a = DATA + 0x1000 * list(KDATA).index(name); f = [KoEmu._stub(self, n) for n in ('dma_ops_alloc', 'dma_ops_free', 'dma_ops_nop')]
            KDATA[name] = struct.pack('<20I', a + 16, 0, 0, 0, f[0], f[1], *[f[2]] * 14)
        if name in CACHEOP: KDATA[name] = struct.pack('<I', KoEmu._stub(self, 'dma_ops_nop'))
        return self.kdata.setdefault(name, DATA + 0x1000 * list(KDATA).index(name))


def _ctype():
    def c(i):
        ch = chr(i); r = 0
        if i > 127: return 0
        if ch.isupper(): r |= 1
        if ch.islower(): r |= 2
        if ch.isdigit(): r |= 4
        if i < 32 or i == 127: r |= 8
        if 32 < i < 127 and not ch.isalnum(): r |= 16
        if ch in ' \t\n\r\v\f': r |= 32
        if ch in 'abcdefABCDEF': r |= 64
        return r | (128 if i == 32 else 0)
    return bytes(c(i) for i in range(256))


CACHES = 0x8e2e0000                           # cookie of the kmalloc cache with index i: CACHES + 16 * i
KDATA = {'_ctype': _ctype(), 'jiffies': struct.pack('<I', 30000), 'jiffies_64': struct.pack('<Q', 30000), 'hex_asc': b'0123456789abcdef',
         'kmalloc_caches': b''.join(struct.pack('<I', CACHES + 16 * i) for i in range(32)), 'system_wq': b'', 'system_freezable_wq': b'', 'system_unbound_wq': b'',
         'iomem_resource': b'', 'ioport_resource': b'', 'init_mm': b'', 'cpu_data': b'', 'init_net': b'', 'platform_bus_type': b'', 'i2c_bus_type': b'', 'mem_map': b'',
         'contig_page_data': b'', 'cpu_online_mask': b'', 'nr_cpu_ids': struct.pack('<I', 1), 'mips_dma_map_ops': b'', 'param_ops_int': b'', 'param_ops_uint': b'', 'high_memory': b'', '__stack_chk_guard': b''}
CACHEOP = ('_dma_cache_wback_inv', '_dma_cache_wback', '_dma_cache_inv', 'flush_data_cache_page')      # pointers to cache functions
KDATA.update((n, b'') for n in CACHEOP)
RMEM, RMEMSZ = 0x04000000, 0x03f00000         # memory reserved for the hardware (T32 / T33 modules touch it, the others only pass addresses on)
KDATA.update(rmem_base=struct.pack('<I', RMEM), rmem_size=struct.pack('<I', RMEMSZ), ispmem_base=bytes(4), ispmem_size=bytes(4), param_ops_bool=b'', param_ops_charp=b'', param_array_ops=b'')


# kernel functions that only have an effect a single CPU without preemption never sees
NOP = '''mutex_lock mutex_unlock mutex_lock_nested mutex_lock_interruptible mutex_lock_killable _raw_spin_lock _raw_spin_unlock
_raw_spin_lock_bh _raw_spin_unlock_bh _raw_spin_unlock_irqrestore _raw_spin_unlock_irq _raw_spin_lock_irq preempt_schedule
_raw_spin_lock_irqsave __mutex_init __raw_spin_lock_init __init_waitqueue_head init_timer_key lockdep_init_map
_cond_resched __cond_resched __might_sleep might_sleep msleep usleep_range udelay __udelay __const_udelay __ndelay schedule yield
down up down_read up_read down_write up_write __init_rwsem finish_wait prepare_to_wait prepare_to_wait_event
add_wait_queue remove_wait_queue dma_cache_sync __dma_cache_sync dma_sync_single_for_cpu dma_sync_single_for_device flush_icache_range printk_emit dump_stack
set_user_nice sched_setscheduler set_freezable local_irq_enable local_irq_disable arch_local_irq_restore arch_local_irq_disable
arch_local_irq_enable arch_local_irq_save __wake_up __wake_up_sync wake_up_process enable_irq disable_irq
disable_irq_nosync synchronize_irq synchronize_sched synchronize_rcu clk_prepare clk_unprepare __add_preempt_count __sub_preempt_count add_preempt_count sub_preempt_count
rcu_read_lock rcu_read_unlock __rcu_read_lock __rcu_read_unlock kobject_uevent kobject_uevent_env sysfs_notify poll_wait add_taint
device_init_wakeup complete_all private_nop __local_bh_enable_ip local_bh_disable local_bh_enable module_layout
dev_err dev_warn dev_info _dev_info jz_flush_cache_all __flush_cache_all flush_cache_all up_wakeup refrigerator __refrigerator
mark_page_accessed autoremove_wake_function kernel_mxu_begin_partial kernel_mxu_end remap_pfn_range io_remap_pfn_range set_current_state trace_hardirqs_on trace_hardirqs_off'''.split()


# functions that may sleep -> number of the argument with the allocation flags (then only with the flag WAITS), or None
SLEEPS = dict.fromkeys('''mutex_lock mutex_lock_nested mutex_lock_interruptible mutex_lock_killable msleep usleep_range schedule schedule_timeout down down_interruptible down_timeout
down_read down_write wait_for_completion wait_for_completion_timeout wait_for_completion_interruptible_timeout vmalloc vzalloc kthread_stop free_irq synchronize_irq disable_irq
cancel_work_sync flush_work request_firmware filp_open vfs_read vfs_write i2c_transfer cancel_delayed_work_sync flush_delayed_work flush_workqueue destroy_workqueue
__might_sleep _cond_resched msleep_interruptible schedule_hrtimeout schedule_hrtimeout_range wait_for_completion_interruptible wait_for_completion_killable_timeout clk_prepare clk_set_rate
request_threaded_irq misc_register misc_deregister kthread_create_on_node i2c_new_device i2c_unregister_device kernel_read filp_close del_timer_sync'''.split())
SLEEPS.update(__kmalloc=1, kmalloc_order=1, kmalloc_order_trace=1, __kmalloc_track_caller=1, kmem_cache_alloc=1, kmem_cache_alloc_trace=1, kmemdup=2, krealloc=2, __get_free_pages=0, get_zeroed_page=0, dma_alloc_coherent=3, dma_alloc_noncoherent=3)


class Kernel:
    # STRICT (ours; the stock modules break these rules themselves): a sleep with interrupts off or a spin lock held, a lock taken twice, a call that
    # returns with a lock held, and every access to memory after it was given back is a fault.  Freed memory is filled and stays unused for a while
    STRICT = False
    QUAR = 8, 0x600000          # so many blocks of a size and so many bytes in all wait before they are used again

    def __init__(self, path, offs, name='ours', max_insns=80_000_000, extra=None, strict=None):
        if strict is not None: self.STRICT = strict
        self.WAITS = 0x400000 if name in ('t40', 't41') else 0x10          # __GFP_DIRECT_RECLAIM of kernel 4.4, __GFP_WAIT of 3.10
        if not os.path.isfile(path): raise Missing(path)
        self.o = offs; self.name = name; self.log = []; self.unknown = collections.Counter()
        self.e = e = Kseg0(path, max_insns=max_insns, count_insns=False)
        uc = e.uc
        for a, n in ((ARENA & 0x1fffffff, ARENA_SZ), (IOPHYS, IOSZ), (0x0e000000, 0x300000), (RMEM, RMEMSZ)): uc.mem_map(a, n)
        if e.native: e.write(NATIVE, e.code)
        for n, t in e.tramp.items(): a = e._stub(n); e.write(t, struct.pack('<4I', 0x3c190000 | a >> 16, 0x37390000 | a & 65535, 0x03200008, 0))      # lui, ori, jr t9
        self.guards = {}
        if self.STRICT: uc.hook_add(UC_HOOK_MEM_WRITE, lambda *_: None, None, 4, 4)          # so that the code is made with the checks a later hook needs
        self.img = [(b, bytes(uc.mem_read(b, e.elf.get_section(i)['sh_size']))) for i, b in e.secbase.items()
                    if e.elf.get_section(i)['sh_flags'] & 1 and e.elf.get_section(i)['sh_size']]
        self._models()
        if self.STRICT:
            user = e.hle['__copy_user']; e.hle['__copy_user'] = lambda x: (self.atomic('__copy_user'), user(x))[1]          # user memory that is not there yet makes the CPU wait
        for n, f in (extra or {}).items(): self.trap(n, f)
        for n in list(e.stubs):
            if n not in e.hle: self.trap(n, self._nomodel(n))
        self.reset()

    # ---- memory ----
    def reset(self):
        for b, d in self.img: self.e.uc.mem_write(b, d)
        self.e.write(ARENA, bytes(ARENA_SZ)); self.e.uc.mem_write(IOPHYS, bytes(IOSZ)); self.hwinit()
        for n, a in getattr(self.e, 'kdata', {}).items(): self.e.write(a, KDATA[n].ljust(0x400, b'\0'))
        self.ptr = ARENA + 0x10000; self.freed = collections.defaultdict(list); self.quar = []; self.guard(); self.res = collections.defaultdict(dict)
        self.who = {}; self.pending = collections.OrderedDict(); self.threads = []; self.log = []; self.clock = 1_000_000_000; self.seq = 0
        self.e.gp = self.raw(8192, 8192); self.user = self.raw(0x40000, 4096); self.desc = self.raw(1024); self.common = self.raw(1024); [self.w32(self.common + x, self.e.stubs.get('printk', 0)) for x in (0, 360)]; self.fault = None
        # thread_info.task -> a zeroed task; addr_limit 0x7fffffff at the usual place is not needed: copies are modelled
        self.task = self.raw(0x2000, 64); self.w32(self.e.gp, self.task); self.w32(self.task + 4, self.e.gp)

    def hwinit(self):
        """the few registers that answer: CPM soft reset, a stop request is acknowledged at once (bit 21 -> 20)"""
        if getattr(self, '_hw', 0): return
        self._hw = 1; self.poll = {0x100000c4: lambda v: v | (v >> 1 & 0x100000) if v & 0x200000 else v & ~0x100000}; self.poll.update(self.hwmodel()); uc = self.e.uc

        def rd(u, acc, a, n, v, ud):
            f = self.poll.get(a & 0x1ffffffc)
            if f: p = a & 0x1ffffffc; u.mem_write(p, struct.pack('<I', f(struct.unpack('<I', u.mem_read(p, 4))[0]) & M))
        self.polled = set()

        def hook():          # again after more registers were added to self.poll
            for p in set(self.poll) - self.polled:
                for k in (0, 0x80000000, 0xa0000000): uc.hook_add(UC_HOOK_MEM_READ, rd, None, p | k, (p | k) + 3)
            self.polled |= set(self.poll)
        self.hook_polls = hook; hook()

    def hwmodel(self): return {}

    def raw(self, n, al=64):
        a = (self.ptr + al - 1) & ~(al - 1); self.ptr = a + n
        if self.ptr > ARENA + ARENA_SZ: raise Stopped('emulated kernel heap is full')
        return a

    def alloc(self, n, kind='kmalloc', al=None):
        if n <= 0 or n > 0x2000000: return 0
        al = al or (4096 if n >= 4096 else 128)
        q = self.freed[n]; a = q.pop() if q else self.raw(n, al)
        self.e.write(a, bytes(n)); self.res[kind][a] = n; self.who[a] = self.e.get_reg(UC_MIPS_REG_RA)
        return a

    def free(self, kind, a):
        if not a: return 0
        n = self.res[kind].pop(a, None)
        if n is None: self.bug('%s free of %#x, which is not allocated%s' % (kind, a, ' any more' * any(x[0] == a for x in self.quar)))
        elif not self.STRICT: self.freed[n].append(a)
        else:
            self.e.write(a, b'\x6b' * n); self.quar.append((a, n, kind, self.where(self.e.get_reg(UC_MIPS_REG_RA)))); q = self.quar
            while sum(x[1] for x in q) > self.QUAR[1] or sum(x[1] == n for x in q) > self.QUAR[0]:
                x = next(x for x in q if x[1] == n) if sum(x[1] for x in q) <= self.QUAR[1] else q[0]; self.untouched(x); q.remove(x); self.freed[x[1]].append(x[0])
            self.guard()
        return 0

    def guard(self):
        """a hook on every block that was given back"""
        uc = self.e.uc; now = {x[0]: x for x in self.quar}
        for a in [a for a, (x, _) in self.guards.items() if now.get(a) is not x]: [uc.hook_del(h) for h in self.guards.pop(a)[1]]
        for a, x in now.items():
            if a not in self.guards: self.guards[a] = x, [uc.hook_add(t, self.stale, x, b, b + x[1] - 1) for t in (UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE) for b in (a & 0x1fffffff, a, a | 0x20000000)]

    def stale(self, u, acc, a, n, v, x):
        self.bug('%s of freed memory at %s: +%#x of %s block of %d bytes, given back by %s' % ('read' if acc == 16 else 'write', self.where(self.e.uc.reg_read(UC_MIPS_REG_PC)), (a & 0x1fffffff) - (x[0] & 0x1fffffff), x[2], x[1], x[3]))

    def untouched(self, x):
        """what the kernel or the hardware wrote into a block after it was given back"""
        d = self.e.read(x[0], x[1])
        if d != b'\x6b' * x[1]: self.bug('written after it was freed: +%#x of a %s block of %d bytes, given back by %s' % (len(d) - len(d.lstrip(b'\x6b')), x[2], x[1], x[3]))

    def tick(self, n):
        """n jiffies (10 ms) have passed"""
        self.clock += n * 10_000_000
        for a in (v for k, v in getattr(self.e, 'kdata', {}).items() if k in ('jiffies', 'jiffies_64')): self.w32(a, self.r32(a) + n)

    def twice(self, what, name, among, r=-17):
        """a name that is taken: the kernel refuses it (sysfs, -EEXIST) and the caller gets the error; the module under test never does that"""
        if name not in among: return 0
        self.bug('%s %s is registered twice, the kernel returns %d' % (what, name, r)); return r & M

    def faults(self): return list(dict.fromkeys(x[1] for x in self.log if x[0] == 'BUG'))[:12] or [self.fault]
    def bug(self, t): self.log.append(('BUG', t)); self.fault = self.fault or t; return 0
    def r32(self, a): return struct.unpack('<I', self.e.read(a, 4))[0]
    def w32(self, a, v): self.e.write(a, struct.pack('<I', v & M))

    def cstr(self, p, n=400):
        b = b''
        while b'\0' not in b and len(b) < n:
            try: b += self.e.read(p + len(b), 16)
            except Exception: break
        return b.split(b'\0')[0].decode('latin1')

    # ---- calls ----
    def trap(self, n, f):
        """f(a0, a1, a2, a3) -> value; returning ('jump', pc, args...) continues in the module (a callback)"""
        e = self.e

        sleeps, gfp = n in SLEEPS, SLEEPS.get(n)

        def h(emu):
            if sleeps and self.STRICT and (gfp is None or emu.get_reg(ARGS[gfp]) & self.WAITS): self.atomic(n)
            r = f(*[emu.get_reg(x) for x in ARGS])
            if isinstance(r, tuple) and r and r[0] == 'jump':
                for x, v in zip(ARGS, r[2:]): emu.uc.reg_write(x, v & M)
                e.jump = r[1]; emu.uc.reg_write(UC_MIPS_REG_T9, r[1])
                return (0, 0)
            return ((r if isinstance(r, int) else 0) & M, emu.get_reg(UC_MIPS_REG_V1))
        e.hle[n] = h
        if n in e.symaddr: e.stubname[e.symaddr[n]] = n

    def atomic(self, n):
        """the kernel was built with CONFIG_PREEMPT: a spin lock counts in thread_info, spin_lock_irqsave clears the interrupt flag"""
        c = self.r32(self.e.gp + self.o['thread_info.preempt_count']); on = self.e.uc.reg_read(UC_MIPS_REG_CP0_STATUS) & 1
        if c or not on: self.bug('%s may sleep, called from %s with interrupts %s, preempt count %#x' % (n, self.where(self.e.get_reg(UC_MIPS_REG_RA)), 'on' if on else 'off', c))

    def _nomodel(self, n):
        def f(*a): self.unknown[n] += 1; return 0
        return f

    def call(self, f, *a, stack=(), ok=False, irqs=1):
        # a driver looks at the interrupt flag of the CPU before it sleeps; irqs=0: called as an interrupt handler
        if not hasattr(self, '_ctx'):                    # e.call starts every call from this saved context
            uc = self.e.uc; now = uc.context_save(); self._ctx = [self.e._ctx0]; uc.context_restore(self.e._ctx0)
            uc.reg_write(UC_MIPS_REG_CP0_STATUS, uc.reg_read(UC_MIPS_REG_CP0_STATUS) | 1); self._ctx.append(uc.context_save()); uc.context_restore(now)
        self.e._ctx0 = self._ctx[irqs]
        pc = self.e.gp + self.o.get('thread_info.preempt_count', 0); c0 = self.r32(pc)
        r = self.e.call(f, *a, stack_args=stack); e = self.e
        if r.stop or e.uc.reg_read(UC_MIPS_REG_PC) != ko_emu.STUB:
            pc, ra = (self.where(e.uc.reg_read(x)) for x in (UC_MIPS_REG_PC, UC_MIPS_REG_RA))
            raise Stopped('%s: %s stopped: %s at %s, called from %s' % (self.name, f if isinstance(f, str) else self.where(f),
                                                                       r.stop or 'does not end', pc, ra))
        if self.unknown: raise Missing('no kernel model for %s: add it to tests/flow/kmod.py' % ' '.join(sorted(self.unknown)))
        if self.STRICT and (self.r32(pc) != c0 or irqs and not e.uc.reg_read(UC_MIPS_REG_CP0_STATUS) & 1):
            self.bug('%s returns with %s' % (f if isinstance(f, str) else self.where(f), 'interrupts off' if self.r32(pc) == c0 else 'preempt count %#x instead of %#x' % (self.r32(pc), c0))); self.w32(pc, c0); self.held = []
        return r.v0

    def where(self, a):
        if not hasattr(self, '_fn'):
            self._fn = sorted((self.e.symaddr[y.name], y.name) for y in self.e.elf.get_section_by_name('.symtab').iter_symbols()
                              if y['st_info']['type'] == 'STT_FUNC' and y.name in self.e.symaddr)
        import bisect
        i = bisect.bisect(self._fn, (a, '\xff')) - 1
        return '%s+%#x' % (self._fn[i][1], a - self._fn[i][0]) if i >= 0 and a - self._fn[i][0] < 0x20000 else '%#x' % a

    def stk(self, n, off=16): return list(struct.unpack('<%dI' % n, self.e.read(self.e.get_reg(UC_MIPS_REG_SP) + off, 4 * n)))

    # ---- text ----
    def fmt(self, f, av):
        av = iter(av)

        def g(m):
            c = m.group(0)
            if c == '%%': return '%'
            t = c[-1]
            if c == '%pV': q = next(av, 0); return self.fmt(self.r32(q), struct.unpack('<16I', self.e.read(self.r32(self.r32(q + 4)), 64)))
            if '*' in c: next(av, 0)
            v = next(av, 0)
            if t == 's': return self.cstr(v) if v else '(null)'
            if t == 'c': return chr(v & 255)
            fl = re.match(r'%([-+ #0]*\d*(?:\.\d+)?)', c).group(1)
            if t in 'di': return ('%' + fl + 'd') % s32(v)
            if t == 'u': return ('%' + fl + 'd') % v
            if t == 'p': return '%08x' % v
            return ('%' + fl + t) % v
        return re.sub(r'%pV|%[-+ #0]*(?:\d+|\*)?(?:\.\d+)?(?:hh|h|ll|l|z)?[diouxXcsp]|%%', g, self.cstr(f))

    def put(self, d, t, n=1 << 20):
        b = t.encode('latin1', 'replace')
        if n: self.e.write(d, b[:n - 1] + b'\0')
        return len(b)

    # ---- resources ----
    def take(self, kind, key, val=1): self.res[kind][key] = val; return 0

    def give(self, kind, key):
        if key not in self.res[kind]: return self.bug('%s: %r released but not held' % (kind, key))
        del self.res[kind][key]; return 0

    def left(self): return {k: v for k, v in self.res.items() if v}

    def _models(self):
        o, T = self.o, self.trap
        for n in NOP: T(n, lambda *_: 0)
        T('mutex_trylock', lambda *_: 1); T('mutex_is_locked', lambda *_: 0); T('_raw_spin_trylock', lambda *_: 1); T('down_trylock', lambda *_: 0)
        T('down_interruptible', lambda *_: 0); T('down_timeout', lambda *_: 0); T('___ratelimit', lambda *_: 1); T('__ratelimit', lambda *_: 1); T('__printk_ratelimit', lambda *_: 1)
        T('printk', lambda f, a, b, c: self.log.append(('printk', self.fmt(f, [a, b, c] + self.stk(8)).strip())) or 0)
        for n in ('warn_slowpath_fmt', 'warn_slowpath_null', '__warn_printk'):
            T(n, lambda f, l, *_: self.bug('WARN at %s:%d from %s' % (self.cstr(f).split('/')[-1], l, self.where(self.e.get_reg(UC_MIPS_REG_RA)))))
        T('panic', lambda f, *_: self.bug('panic: ' + self.cstr(f)))
        if self.STRICT:
            def ie(on=None):
                uc = self.e.uc; v = uc.reg_read(UC_MIPS_REG_CP0_STATUS)
                if on is not None: uc.reg_write(UC_MIPS_REG_CP0_STATUS, v & ~1 | on)
                return v
            pc = lambda: self.e.gp + o['thread_info.preempt_count']
            def lock(l, save=None, d=1):          # out of line on a kernel for two CPUs, the others count in the module itself
                r = ie(save) if save is not None and d > 0 else 0; h = self.held
                if d > 0:
                    if l in h: self.bug('spin lock %#x taken twice, again by %s' % (l, self.where(self.e.get_reg(UC_MIPS_REG_RA))))
                    h.append(l)
                elif l in h: h.remove(l)
                else: self.bug('spin lock %#x released but not held' % l)
                self.w32(pc(), self.r32(pc()) + d)
                if d < 0 and save is not None: ie(save & 1)
                return r
            self.held = []
            for n in ('_raw_spin_lock', '_raw_spin_lock_bh'): T(n, lambda l, *_: lock(l))
            for n in ('_raw_spin_lock_irqsave', '_raw_spin_lock_irq'): T(n, lambda l, *_: lock(l, 0))
            for n in ('_raw_spin_unlock', '_raw_spin_unlock_bh'): T(n, lambda l, *_: lock(l, None, -1) * 0)
            T('_raw_spin_unlock_irqrestore', lambda l, f, *_: lock(l, f & 1, -1) * 0); T('_raw_spin_unlock_irq', lambda l, *_: lock(l, 1, -1) * 0)
            T('arch_local_irq_save', lambda *_: ie(0)); T('arch_local_irq_disable', lambda *_: ie(0) * 0); T('arch_local_irq_enable', lambda *_: ie(1) * 0); T('arch_local_irq_restore', lambda f, *_: ie(f & 1) * 0)
        # memory
        z = lambda n, *_: self.alloc(n)
        for n in ('__kmalloc', 'kmalloc', 'kmalloc_order', 'kmalloc_order_trace', 'kzalloc', '__kmalloc_track_caller'): T(n, z)
        T('kmem_cache_alloc', lambda c, *_: self.alloc({1: 96, 2: 192}.get(c - CACHES >> 4, 1 << (c - CACHES >> 4 & 31)))); T('kmem_cache_alloc_trace', lambda c, g, n, _: self.alloc(n))
        for n in ('kfree', 'kzfree'): T(n, lambda a, *_: self.free('kmalloc', a))
        for n in ('vmalloc', 'vzalloc', '__vmalloc', 'vmalloc_user'): T(n, lambda n, *_: self.alloc(n, 'vmalloc', 4096))
        T('vfree', lambda a, *_: self.free('vmalloc', a))
        T('kvfree', lambda a, *_: self.free('vmalloc' if a in self.res['vmalloc'] else 'kmalloc', a))
        T('kmemdup', lambda p, n, *_: (lambda a: (self.e.write(a, self.e.read(p, n)), a)[1])(self.alloc(n)))
        T('kstrdup', lambda p, *_: (lambda t: (lambda a: (self.put(a, t), a)[1])(self.alloc(len(t) + 1)))(self.cstr(p)) if p else 0)
        T('__get_free_pages', lambda g, k, *_: self.alloc(4096 << k, 'kmalloc' if g & 0x4000 else 'pages', 4096))        # __GFP_COMP: a large kmalloc of 3.10; T('get_zeroed_page', lambda *_: self.alloc(4096, 'pages', 4096))
        T('free_pages', lambda a, *_: self.free('pages', a))

        def dma(d, n, h, *_):
            a = self.alloc((n + 4095) & ~4095, 'dma', 4096)
            if a: self.w32(h, a & 0x1fffffff)
            return a and a | 0x20000000
        T('dma_alloc_coherent', dma); T('dma_alloc_noncoherent', dma); T('mips_dma_alloc_coherent', dma)
        T('dma_free_coherent', lambda d, n, a, *_: self.free('dma', a & ~0x20000000)); T('dma_free_noncoherent', lambda d, n, a, *_: self.free('dma', a & ~0x20000000))
        T('mips_dma_map', lambda *_: 0); T('dma_alloc_from_coherent', lambda *_: 0); T('dma_release_from_coherent', lambda *_: 0)
        T('dma_ops_alloc', dma); T('dma_ops_free', lambda d, n, a, *_: self.free('dma', a & ~0x20000000)); T('dma_ops_nop', lambda *_: 0)
        # strings
        T('__sw_hweight32', lambda v, *_: bin(v).count('1'))
        self.e.hle['atomic64_add'] = lambda e: (e.write(e.get_reg(ARGS[2]), struct.pack('<Q', struct.unpack('<Q', e.read(e.get_reg(ARGS[2]), 8))[0] + (e.get_reg(ARGS[0]) | e.get_reg(ARGS[1]) << 32) & (1 << 64) - 1)), (0, 0))[1]
        T('strlen', lambda p, *_: len(self.cstr(p))); T('strnlen', lambda p, n, *_: min(n, len(self.cstr(p))))
        cmp = lambda a, b: (a > b) - (a < b)
        T('strcmp', lambda a, b, *_: cmp(self.cstr(a), self.cstr(b))); T('strncmp', lambda a, b, n, _: cmp(self.cstr(a)[:n], self.cstr(b)[:n]))
        T('strcasecmp', lambda a, b, *_: cmp(self.cstr(a).lower(), self.cstr(b).lower())); T('strncasecmp', lambda a, b, n, _: cmp(self.cstr(a)[:n].lower(), self.cstr(b)[:n].lower()))
        T('memcmp', lambda a, b, n, _: cmp(self.e.read(a, n), self.e.read(b, n)) if n else 0)
        T('strcpy', lambda d, p, *_: (self.put(d, self.cstr(p)), d)[1]); T('strncpy', lambda d, p, n, _: (self.e.write(d, self.cstr(p).encode('latin1')[:n].ljust(n, b'\0')), d)[1])
        T('strlcpy', lambda d, p, n, _: self.put(d, self.cstr(p), n)); T('strscpy', lambda d, p, n, _: self.put(d, self.cstr(p), n))
        T('strcat', lambda d, p, *_: (self.put(d, self.cstr(d) + self.cstr(p)), d)[1]); T('strlcat', lambda d, p, n, _: self.put(d, self.cstr(d) + self.cstr(p), n))
        T('strstr', lambda a, b, *_: (lambda i: a + i if i >= 0 else 0)(self.cstr(a).find(self.cstr(b))))
        T('strchr', lambda a, c, *_: (lambda i: a + i if i >= 0 else 0)(self.cstr(a).find(chr(c & 255)))); T('strrchr', lambda a, c, *_: (lambda i: a + i if i >= 0 else 0)(self.cstr(a).rfind(chr(c & 255))))
        T('sprintf', lambda d, f, a, b: self.put(d, self.fmt(f, [a, b] + self.stk(16)))); T('snprintf', lambda d, n, f, a: self.put(d, self.fmt(f, [a] + self.stk(16)), n))
        T('scnprintf', lambda d, n, f, a: min(self.put(d, self.fmt(f, [a] + self.stk(16)), n), max(n - 1, 0)))
        va = lambda p, n=16: struct.unpack('<%dI' % n, self.e.read(p, 4 * n))
        T('vsnprintf', lambda d, n, f, p: self.put(d, self.fmt(f, va(p)), n)); T('vscnprintf', lambda d, n, f, p: min(self.put(d, self.fmt(f, va(p)), n), max(n - 1, 0)))
        T('vprintk', lambda f, p, *_: self.log.append(('printk', self.fmt(f, va(p)).strip())) or 0)

        def strtol(p, base, out, *_):
            try: self.w32(out, int(self.cstr(p).strip(), base or 0)); return 0
            except ValueError: return -22
        for n in ('kstrtoint', 'kstrtouint', 'kstrtoul', 'kstrtol'): T(n, strtol)
        T('__bzero', lambda p, n, *_: (self.e.write(p, bytes(n)), p)[1])
        cp = lambda d, s, n, *_: (self.e.write(d, self.e.read(s, n)) if n else None, 0)[1]
        for n in ('__copy_user', '__copy_user_inatomic', 'copy_to_user', 'copy_from_user', '_copy_to_user', '_copy_from_user', '__copy_from_user', '__copy_to_user', 'memcpy_fromio', 'memcpy_toio'): T(n, cp)
        self.e.hle['__copy_user'] = lambda e: (self.e.write(e.get_reg(ARGS[0]), self.e.read(e.get_reg(ARGS[1]), e.get_reg(ARGS[2]))) if e.get_reg(ARGS[2]) else None, e.uc.reg_write(ARGS[2], 0), (e.get_reg(UC_MIPS_REG_V0), e.get_reg(UC_MIPS_REG_V1)))[2]      # assembler: keeps v0 / v1, a2 = bytes left

        def pkr(d, a, n, *_):
            try: self.e.write(d, self.e.read(a, n)); return 0
            except Exception: return -14
        T('probe_kernel_read', pkr); T('probe_kernel_write', pkr)
        # 64 bit division
        q = lambda e, a, b: e.get_reg(ARGS[a]) | e.get_reg(ARGS[b]) << 32
        r64 = lambda v: (v & M, v >> 32 & M)
        sg = lambda x: x - (1 << 64) if x >> 63 else x
        self.e.hle['div64_u64'] = lambda e: r64(q(e, 0, 1) // max(1, q(e, 2, 3)))
        self.e.hle['div64_s64'] = self.e.hle['__divdi3'] = lambda e: r64((lambda n, d: abs(n) // max(1, abs(d)) * (1 if (n < 0) == (d < 0) else -1))(sg(q(e, 0, 1)), sg(q(e, 2, 3))) & (1 << 64) - 1)

        self.e.hle['__ashldi3'] = lambda e: r64(q(e, 0, 1) << (e.get_reg(ARGS[2]) & 63)); self.e.hle['__lshrdi3'] = lambda e: r64(q(e, 0, 1) >> (e.get_reg(ARGS[2]) & 63))
        self.e.hle['__ashrdi3'] = lambda e: r64(sg(q(e, 0, 1)) >> (e.get_reg(ARGS[2]) & 63))

        def d32(p, base, *_):
            n = struct.unpack('<Q', self.e.read(p, 8))[0]; self.e.write(p, struct.pack('<Q', n // base)); return n % base
        T('__div64_32', d32)
        # time: moves 1 us per reading, so nothing depends on the host
        def ns(*_): self.clock += 1000; return self.clock
        self.e.hle['sched_clock'] = self.e.hle['ktime_get'] = self.e.hle['ktime_get_ns'] = self.e.hle['ktime_get_raw_ns'] = lambda e: r64(ns())
        ts = lambda d: lambda p, *_: (self.e.write(p, struct.pack('<2I', *(lambda n: (n // 10**9, n % 10**9 // d))(ns()))), 0)[1]
        for n in ('getnstimeofday', 'getrawmonotonic', 'ktime_get_ts', 'do_posix_clock_monotonic_gettime', 'getboottime'): T(n, ts(1))
        T('do_gettimeofday', ts(1000))
        for n in ('getrawmonotonic64', 'ktime_get_ts64', 'getnstimeofday64'): T(n, lambda p, *_: (self.e.write(p, struct.pack('<QI', ns() // 10**9, self.clock % 10**9)), 0)[1])
        T('msecs_to_jiffies', lambda a, *_: (a + 9) // 10); T('__msecs_to_jiffies', lambda a, *_: (a + 9) // 10); T('usecs_to_jiffies', lambda a, *_: (a + 9999) // 10000); T('jiffies_to_msecs', lambda a, *_: a * 10)
        # platform devices: a driver whose name equals the device name is bound at once
        pd = {}
        key = lambda p: self.cstr(self.r32(p + o['platform_device.name']))

        def bind(p):
            d = next((x for x in self.res['platform driver'] if self.cstr(self.r32(x + o['platform_driver.driver'] + o['device_driver.name'])) == key(p)), None)
            if d is None or p in self.bound: return 0
            self.w32(p + o['platform_device.dev'] + o['device.driver'], d + o['platform_driver.driver'])
            self.bound[p] = d; pr = self.r32(d + o['platform_driver.probe'])
            return ('jump', pr, p) if pr else 0

        def devreg(p, *_):
            i = s32(self.r32(p + o['platform_device.id'])) if 'platform_device.id' in o else -1; n = key(p) + ('' if i == -1 else '.%d' % i); self.pdevname = {x: v for x, v in getattr(self, 'pdevname', {}).items() if x in self.res['platform device']}
            r = self.twice('platform device', n, self.pdevname.values()); self.pdevname[p] = n
            if r: return r
            if 'device.kobj.name' in o: self.w32(p + o['platform_device.dev'] + o['device.kobj.name'], self.r32(p + o['platform_device.name']))      # dev_name()
            self.take('platform device', p, key(p)); return bind(p)

        def drvreg(d, *_):
            r = self.twice('platform driver', self.cstr(self.r32(d + o['platform_driver.driver'] + o['device_driver.name'])), [self.cstr(self.r32(x + o['platform_driver.driver'] + o['device_driver.name'])) for x in self.res['platform driver']], -16)
            if r: return r
            self.take('platform driver', d, 1); n = self.cstr(self.r32(d + o['platform_driver.driver'] + o['device_driver.name']))
            p = next((x for x, v in self.res['platform device'].items() if v == n and x not in self.bound), None)
            r = bind(p) if p else 0
            if isinstance(r, tuple): self.after_probe(p)
            return r

        def unbind(p):
            d = self.bound.pop(p, None); rm = d and self.r32(d + o['platform_driver.remove'])
            return ('jump', rm, p) if rm else 0

        def devunreg(p, *_): self.give('platform device', p); return unbind(p)

        def drvunreg(d, *_):
            self.give('platform driver', d); p = next((x for x, v in self.bound.items() if v == d), None)
            return unbind(p) if p else 0
        for n in ('platform_device_register', 'platform_device_add'): T(n, devreg)
        for n in ('platform_driver_register', '__platform_driver_register'): T(n, drvreg)
        for n in ('platform_device_unregister', 'platform_device_del'): T(n, devunreg)
        T('platform_driver_unregister', drvunreg); T('platform_device_put', lambda *_: 0)

        def pres(p, typ, idx, *_):
            r, n = self.r32(p + o['platform_device.resource']), self.r32(p + o['platform_device.num_resources'])
            for i in range(n):
                a = r + i * o['resource']
                if self.r32(a + o['resource.flags']) & 0x1f00 == typ:
                    if idx == 0: return a
                    idx -= 1
            return 0
        T('platform_get_resource', pres); T('platform_get_irq', lambda p, i, *_: (lambda a: self.r32(a + o['resource.start']) if a else -6)(pres(p, 0x400, i)))
        T('dev_set_drvdata', lambda d, v, *_: self.drvdata.__setitem__(d, v) or 0); T('dev_get_drvdata', lambda d, *_: self.drvdata.get(d, 0))
        T('dev_name', lambda d, *_: self.r32(d)); T('dev_driver_string', lambda *_: 0)

        def region(par, start, n, name, *_):
            for (s, e) in self.res['io region']:
                if start < e and s < start + n: return 0
            self.take('io region', (start, start + n)); a = self.raw(o['resource']); self.w32(a + o['resource.start'], start); self.w32(a + o['resource.end'], start + n - 1); return a
        T('__request_region', region); T('__release_region', lambda p, s, n, *_: self.give('io region', (s, s + n)))

        def ioremap(phys, n, *_):
            phys &= 0x1fffffff
            if not IOPHYS <= phys < IOPHYS + IOSZ: self.log.append(('ioremap', '%#x+%#x' % (phys, n)))
            return phys | 0xa0000000
        for n in ('__ioremap', 'ioremap', 'ioremap_nocache'): T(n, ioremap)
        for n in ('__iounmap', 'iounmap'): T(n, lambda *_: 0)
        # clocks and power

        def clk(d, name, *_):
            n = self.cstr(name) if name else 'device clock'; a = next((x for x, v in self.clkname.items() if v == n), 0)
            if a: self.res['clock'][a] = n; self.clkref[a] += 1; return a
            a = self.raw(64); self.clkref[a] = 1; self.w32(a, 1); self.w32(a + 4, a + 8); self.put(a + 8, n[:40]); self.clkname[a] = n; self.take('clock', a, n); return a

        def clkput(a):
            if not a or a > M - 4096: return 0
            self.clkref[a] -= 1
            return self.give('clock', a) if self.clkref[a] <= 0 else 0
        T('clk_get', clk); T('devm_clk_get', clk); T('devm_clk_put', lambda d, a, *_: clkput(a)); T('clk_put', lambda a, *_: clkput(a)); T('clk_set_parent', lambda *_: 0)
        T('clk_set_rate', lambda a, r, *_: self.rates.__setitem__(a, r) or 0); T('clk_get_rate', lambda a, *_: self.rates.get(a, 300000000)); T('clk_get_parent', lambda a, *_: a); T('clk_is_enabled', lambda a, *_: int(self.clk_on.get(a, 0) > 0))

        def clk_en(k):
            def f(a, *_):
                self.clk_on[a] = self.clk_on.get(a, 0) + k
                if self.clk_on[a] < 0: self.bug('clock %s switched off more often than on' % self.clkname.get(a, hex(a)))
                return 0
            return f
        T('clk_enable', clk_en(1)); T('clk_disable', clk_en(-1))
        # interrupts

        def irq(n, h, th, fl):
            name, dev = self.stk(2)
            if n in self.res['irq']: return -16
            return self.take('irq', n, (h, th, dev))
        T('request_threaded_irq', irq); T('request_irq', lambda n, h, fl, nm: -16 if n in self.res['irq'] else self.take('irq', n, (h, 0, self.stk(1)[0])))
        T('free_irq', lambda n, d, *_: self.give('irq', n))
        # char / misc / proc nodes
        def misc(p, *_):
            r = self.twice('misc device', self.cstr(self.r32(p + o['miscdevice.name'])), self.res['misc device'].values())
            if r: return r
            if 'miscdevice.this_device' in o: self.w32(p + o['miscdevice.this_device'], self.raw(1024))
            self.take('misc device', p, self.cstr(self.r32(p + o['miscdevice.name'])))
            links(p, *[self.raw(8)] * 2); return 0          # the kernel puts the device into its list; the T30 module asks that before it gives it back (openimp #2757)
        def links(p, *v): [self.w32(p + o['miscdevice.name'] + 8 + 4 * i, x) for i, x in enumerate(v)]          # name, fops, list
        T('misc_register', misc); T('misc_deregister', lambda p, *_: (links(p, 0x100100, 0x200200), self.give('misc device', p))[1])

        # char devices with their own number (the stock module)
        def chrdev(d, base, n, name): self.nchr = getattr(self, 'nchr', 0) + 1; v = (240 + self.nchr) << 20; self.w32(d, v); return self.take('chrdev region', v)
        T('alloc_chrdev_region', chrdev); T('register_chrdev_region', lambda v, *_: self.take('chrdev region', v)); T('unregister_chrdev_region', lambda v, *_: self.give('chrdev region', v))
        T('cdev_init', lambda *_: 0); T('cdev_add', lambda c, *_: self.take('cdev', c)); T('cdev_del', lambda c, *_: self.give('cdev', c))

        def klass(o_, nm, *_): a = self.twice('class', self.cstr(nm), self.res['class'].values()) or self.raw(256); a < M - 4096 and self.take('class', a, self.cstr(nm)); return a
        T('__class_create', klass); T('class_destroy', lambda a, *_: self.give('class', a))

        def create(c, p, v, d):
            n = self.fmt(self.stk(1)[0], self.stk(8, 20)); r = self.twice('class device', n, self.res['class device'].values())
            return r or self.take('class device', (c, v), n) or self.raw(1024)
        T('device_create', create); T('device_destroy', lambda c, v, *_: self.give('class device', (c, v)))

        def proc(name, par, fops=0, data=0):
            nm = self.cstr(name)
            # the sensor driver of the T41 kit is the one of the stock image and makes /proc/jz/sensor itself: the kernel refuses that one, and its files go into ours.  The sensor drivers of our images ask our module instead (tx_isp_sinfo_driver_add, openimp #2753)
            if nm != 'jz/sensor' and self.twice('/proc node', nm, [v[0] for v in self.res['proc node'].values() if v[1] == par]) and self.name in ('t40', 't41'): return 0          # 3.10 warns and goes on
            a = self.raw(256); self.take('proc node', a, (nm, par, fops, data)); return a
        T('proc_mkdir', lambda n, p, *_: proc(n, p)); T('proc_mkdir_data', lambda n, m, p, d: proc(n, p, 0, d)); T('jz_proc_mkdir', lambda n, *_: proc(n, 0))
        T('proc_create_data', lambda n, m, p, f: proc(n, p, f, self.stk(1)[0])); T('proc_create', lambda n, m, p, f: proc(n, p, f))

        def premove(a, *_):
            for c in [c for c, v in self.res['proc node'].items() if v[1] == a]: premove(c)
            return self.give('proc node', a) if a else 0

        def prm(tree):
            def f(name, par, *_):
                nm = self.cstr(name); k = next((a for a, v in self.res['proc node'].items() if v[0] == nm and v[1] == par), None)
                if k is None: self.log.append(('proc', 'remove of missing /proc %s' % nm)); return -2
                if not tree and any(v[1] == k for v in self.res['proc node'].values()): self.bug('/proc %s removed while it has entries' % nm)
                return premove(k)
            return f
        T('remove_proc_entry', prm(0)); T('remove_proc_subtree', prm(1)); T('proc_remove', premove); T('PDE_DATA', lambda i, *_: self.pde.get(i, 0))
        T('debugfs_create_dir', lambda *_: 0); T('debugfs_remove_recursive', lambda *_: 0); T('debugfs_create_file', lambda *_: 0)
        # work, timers, threads: queued here, run by run_work() between two entries
        def wq(*_): a = self.raw(128); self.take('workqueue', a); return a
        for n in ('__alloc_workqueue_key', 'alloc_workqueue', '__create_workqueue_key'): T(n, wq)
        T('destroy_workqueue', lambda a, *_: self.give('workqueue', a))

        def qw(w): r = int(w not in self.pending); self.pending[w] = self.pending.get(w, 0); return r
        T('queue_work_on', lambda c, q, w, _: qw(w)); T('queue_work', lambda q, w, *_: qw(w)); T('schedule_work', lambda w, *_: qw(w)); T('schedule_work_on', lambda c, w, *_: qw(w))
        T('queue_delayed_work_on', lambda c, q, w, d: qw(w)); T('mod_delayed_work_on', lambda c, q, w, d: qw(w)); T('schedule_delayed_work', lambda w, d, *_: qw(w)); T('queue_delayed_work', lambda q, w, d, _: qw(w))
        cw = lambda w, *_: int(self.pending.pop(w, None) is not None)
        for n in ('cancel_work_sync', 'cancel_delayed_work_sync', 'cancel_delayed_work', 'cancel_work'): T(n, cw)

        def fl(w, *_): return ('jump', self.r32(w + o['work_struct.func']), w) if self.pending.pop(w, None) is not None else 0
        T('flush_work', fl); T('flush_delayed_work', fl); T('flush_workqueue', lambda *_: 0); T('delayed_work_timer_fn', lambda *_: 0); T('flush_scheduled_work', lambda *_: 0)
        T('mod_timer', lambda t, *_: self.take('timer', t) or 1); T('add_timer', lambda t, *_: self.take('timer', t))
        for n in ('del_timer', 'del_timer_sync'): T(n, lambda t, *_: int(self.res['timer'].pop(t, None) is not None))

        def thr(fn, data, *_): a = self.raw(4096); self.threads.append([a, fn, data]); self.take('kthread', a, fn); return a
        T('kthread_create_on_node', lambda f, d, *_: thr(f, d)); T('kthread_stop', lambda a, *_: self.give('kthread', a)); T('kthread_should_stop', lambda *_: 1); T('kthread_should_park', lambda *_: 0)
        # waits: the event is there when somebody completed it, else the timeout ends
        T('complete', lambda c, *_: self.w32(c, self.r32(c) + 1) or 0)
        T('complete_all', lambda c, *_: self.w32(c, self.r32(c) + 0x1000) or 0)

        def wait(c, t=1, *_):
            n = self.r32(c)
            if n: self.w32(c, n - 1); return t or 1
            self.log.append(('wait', 'timeout at ' + self.where(self.e.get_reg(UC_MIPS_REG_RA)))); return 0
        for n in ('wait_for_completion_timeout', 'wait_for_completion_interruptible_timeout', 'wait_for_completion_killable_timeout'): T(n, wait)
        T('wait_for_completion', lambda c, *_: (wait(c), 0)[1]); T('wait_for_completion_interruptible', lambda c, *_: (wait(c), 0)[1]); T('try_wait_for_completion', lambda c, *_: wait(c)); T('completion_done', lambda c, *_: int(self.r32(c) != 0))
        T('schedule_timeout', lambda *_: 0); T('schedule_timeout_interruptible', lambda *_: 0); T('schedule_timeout_uninterruptible', lambda *_: 0); T('schedule_hrtimeout', lambda *_: 0); T('schedule_hrtimeout_range', lambda *_: 0); T('msleep_interruptible', lambda *_: 0)
        # modules, notifiers, network, files
        T('__module_address', lambda a, *_: self.e.symaddr.get('__this_module', 0)); T('device_find_child', lambda *_: 0); T('get_driver_common_interfaces', lambda *_: self.common); T('try_module_get', lambda *_: 1); T('module_put', lambda *_: 0); T('__module_get', lambda *_: 0); T('module_refcount', lambda *_: 1); T('__symbol_get', lambda *_: 0); T('symbol_put_addr', lambda *_: 0); T('__symbol_put', lambda *_: 0)
        T('__request_module', lambda *_: 0); T('register_reboot_notifier', lambda n, *_: self.take('notifier', n)); T('unregister_reboot_notifier', lambda n, *_: self.give('notifier', n))
        for n in ('module', 'i2c', 'cpufreq', 'oom', 'pm'):
            T('register_%s_notifier' % n, lambda n, *_: self.take('notifier', n)); T('unregister_%s_notifier' % n, lambda n, *_: self.give('notifier', n))
        T('bus_register_notifier', lambda b, n, *_: self.take('notifier', n)); T('bus_unregister_notifier', lambda b, n, *_: self.give('notifier', n))
        T('kmsg_dump_register', lambda n, *_: self.take('kmsg dumper', n)); T('kmsg_dump_unregister', lambda n, *_: self.give('kmsg dumper', n))
        T('irq_modify_status', lambda *_: 0); T('irq_to_desc', lambda *_: self.desc); T('irq_get_irq_data', lambda *_: self.desc); T('__clk_get_name', lambda a, *_: self.r32(a + 4))
        T('register_shrinker', lambda n, *_: self.take('shrinker', n)); T('unregister_shrinker', lambda n, *_: self.give('shrinker', n))

        def nl(*_): a = self.raw(1024); self.take('netlink socket', a); return a
        T('__netlink_kernel_create', nl); T('netlink_kernel_release', lambda a, *_: self.give('netlink socket', a)); T('netlink_unicast', lambda *_: 0); T('__alloc_skb', lambda *_: 0)
        T('gpio_request', lambda n, *_: self.take('gpio', n)); T('gpio_free', lambda n, *_: self.res['gpio'].pop(n, 0) and 0); T('gpio_direction_output', lambda *_: 0); T('gpio_direction_input', lambda *_: 0); T('__gpio_get_value', lambda *_: 0); T('__gpio_set_value', lambda *_: 0); T('jzgpio_set_func', lambda *_: 0); T('gpio_to_desc', lambda n, *_: n); T('gpiod_direction_output_raw', lambda *_: 0); T('gpiod_direction_input', lambda *_: 0); T('gpiod_set_raw_value', lambda *_: 0); T('gpiod_get_raw_value', lambda *_: 0)

        def memparse(p, end, *_):
            m = re.match(r'(0[xX][0-9a-fA-F]+|\d+)([kKmMgG]?)', self.cstr(p)) or re.match('()()', ''); v = int(m[1], 0) if m[1] else 0
            if end: self.w32(end, p + m.end())
            self.e.uc.reg_write(UC_MIPS_REG_V1, 0); return v << {'': 0, 'k': 10, 'm': 20, 'g': 30}[m[2].lower()]
        T('memparse', memparse)

        def strtoull(p, end, base, *_):
            t = self.cstr(p); m = re.match(r'0[xX][0-9a-fA-F]+' if base in (0, 16) and t[:2].lower() == '0x' else '[0-9a-fA-F]*' if base == 16 else r'\d*', t)
            if end: self.w32(end, p + m.end())
            v = int(m[0] or '0', base if base else 16 if m[0][:2].lower() == '0x' else 10) if m else 0
            self.e.uc.reg_write(UC_MIPS_REG_V1, v >> 32); return v & M
        T('simple_strtoull', strtoull)
        T('memchr_inv', lambda a, c, n, *_: next((a + i for i, x in enumerate(self.e.read(a, n)) if x != c & 255), 0) if n else 0)
        T('kern_path', lambda p, *_: 0 if any(self.cstr(p).endswith(k) for k in self.files) else -2); T('path_put', lambda *_: 0)
        T('filp_open', lambda p, *_: self.fopen(self.cstr(p))); T('filp_close', lambda f, *_: self.give('open file', f))
        T('vfs_read', self.vread); T('kernel_read', lambda f, _, off, hi: self.fread(f, *self.stk(2), off))      # (file, loff_t in a2:a3, buf, count)
        self.files = {}; self.cache = {}

    def after_probe(self, p): pass

    # ---- files the module reads (the tuning bin) ----
    def fopen(self, path):
        d = next((v for k, v in self.files.items() if path.endswith(k)), None)
        self.log.append(('open', path + ('' if d is not None else ' (absent)')))
        if d is None: return -2
        f = self.raw(512); ino = self.raw(1024); self.take('open file', f, [d, 0])
        if 'dentry.d_inode' in self.o: q = self.raw(512); self.w32(f + self.o['file.f_path.dentry'], q); self.w32(q + self.o['dentry.d_inode'], ino)
        self.w32(f + self.o['file.f_inode'], ino); self.e.write(ino + self.o['inode.i_size'], struct.pack('<Q', len(d))); return f

    def fread(self, f, b, n, off=None):
        h = self.res['open file'].get(f)
        if h is None: return -9
        p = h[1] if off is None else off; d = h[0][p:p + n]; self.e.write(b, d)
        if off is None: h[1] += len(d)
        return len(d)

    def vread(self, f, b, n, p):
        if not p: return self.fread(f, b, n)
        r = self.fread(f, b, n, self.r32(p))
        if r > 0: self.w32(p, self.r32(p) + r)
        return r

    # ---- module parameters ----
    def set_params(self, line):
        """name=value ... as insmod gets them (ints and strings)"""
        p = self.param
        for x in line.split():
            n, v = x.split('=', 1)
            if n not in p: raise Missing('module parameter %s (set by the firmware) does not exist' % n)
            a, t = p[n]
            if t == 'charp': q = self.raw(64); self.put(q, v); self.w32(a, q)
            elif t in ('bool', 'byte'): self.e.write(a, bytes([int(v, 0) & 255]))
            else: self.w32(a, int(v, 0))

    # ---- what a kernel does with the module ----
    def load(self):
        self.bound = {}; self.clkname = {}; self.clkref = collections.Counter(); self.rates = {}; self.clk_on = {}; self.pde = {}; self.drvdata = {}
        return s32(self.call('init_module'))

    def unload(self): self.call('cleanup_module'); return self.left()

    def run_work(self, cap=200):
        n = 0
        while self.pending and n < cap:
            w, _ = self.pending.popitem(last=False); self.call(self.r32(w + self.o['work_struct.func']), w); n += 1
        if n >= cap: raise Stopped('%s: work never drains, last %s' % (self.name, self.where(self.r32(w + self.o['work_struct.func']))))
        return n


def offsets(path):
    if not os.path.isfile(path): raise Missing(path)
    return {l.split()[0]: int(l.split()[1], 0) for l in open(path) if l.strip()}
