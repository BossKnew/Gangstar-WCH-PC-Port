"""Differential Thumb tests. Install unicorn==2.1.4 for this check only.

Run python tools/check_lift.py with the usual 3.1.2 build inputs. Generate
a temporary image and execute the ARM and translated snippets in Unicorn.
"""
import os
from pathlib import Path
from struct import pack, pack_into, unpack
from tempfile import TemporaryDirectory

from unicorn import Uc, UC_ARCH_ARM, UC_ARCH_X86, UC_MODE_THUMB, UC_MODE_64
from unicorn import arm_const as arm, x86_const as x86


# Keep the normal build intact when importing the offline compiler.
def compiler():
    original = Path.cwd()
    with TemporaryDirectory() as tmp:
        try:
            os.chdir(tmp)
            import lift
            return lift
        finally:
            os.chdir(original)


def sequences():
    for op in range(16):  # low-register ALU operations, including Rs == Rd
        for d, s in ((0, 1), (7, 1), (1, 1)):
            yield (0x4000 | op << 6 | s << 3 | d,)
    for op in range(3):   # LSL #0 is MOVS, LSR/ASR #0 encode a shift of 32
        for amount in (0, 1, 2, 31):
            yield (op << 11 | amount << 6 | 7,)
    yield (0x2000,)
    yield (0x27ff,)
    yield (0x2001, 0x414a)  # MOVS, ADCS
    yield (0x4088, 0x418a)  # LSLS, SBCS
    yield (0x4008, 0x4602, 0x414a)  # ANDS, MOV, ADCS
    yield (0x4308, 0x2000, 0x2800)  # overwritten flags
    yield (0x1a40, 0x4342)  # SUBS, MULS
    yield (0x4684, 0x448c, 0x4662)  # move through r12
    yield (0xb503, 0xbd0c)  # PUSH r0,r1,lr / POP r2,r3,pc
    yield (0x5160, 0x5761, 0x5f62)  # STR, LDRSB, LDRSH
    yield (0xc407, 0x3c0c, 0xcc0e)  # STM, rewind, LDM
    for cond in range(14):  # flag-dependent branches over MOVS
        yield (0xd000 | cond << 8, 0x2301)


def saved_flags(nzcv):
    # CPU.flags stores SF/ZF/CF in the high byte and OF in the low byte.
    return (nzcv & 12) << 12 | (~nzcv & 2) << 7 | (nzcv & 1)


def check_veneers(lift, ref, host, base, cpu):
    def translated(pc):
        return base + lift.offsets[(pc - lift.start) // 2]

    ref.mem_map(0x100000, 0x300000)
    ref.mem_write(lift.start, lift.text.data())
    host.reg_write(x86.UC_X86_REG_RBP, cpu)
    total = 0
    for pc, end in zip(lift.order, lift.order[1:]):
        if lift.tags[pc] != '$a' or end - pc != 16:
            continue
        ref.reg_write(arm.UC_ARM_REG_R0, 0x10)
        ref.emu_start(pc, 0, count=4)
        target = translated(ref.reg_read(arm.UC_ARM_REG_PC))
        host.reg_write(x86.UC_X86_REG_EAX, 0x10)
        host.mem_write(cpu + 48, bytes(4))
        host.emu_start(translated(pc), target, count=8)
        if (host.reg_read(x86.UC_X86_REG_RIP) != target
                or host.reg_read(x86.UC_X86_REG_EAX) != ref.reg_read(arm.UC_ARM_REG_R0)
                or host.mem_read(cpu + 48, 4) != pack('<I', ref.reg_read(arm.UC_ARM_REG_R12))):
            raise AssertionError(f'ARM veneer at {pc:#x}')
        total += 1
    print(f'OK  {total} ARM veneers')


def check_f2iz(lift, host, base, cpu, table):
    # Stop after a real BLX __aeabi_f2iz or let armRun return to the host
    # for exceptional inputs. The latter must retain the raw float in r0.
    pc = 0x1b699e
    index = (pc - lift.start) // 2
    host.mem_write(table + 4 * pc, pack('<Q', base + lift.offsets[index]))
    cases = ((0.0, 0), (3.75, 3), (-3.75, -3), (2147483520.0, 2147483520),
             (2**31, None), (-2**31, None), (float('nan'), None),
             (float('inf'), None), (float('-inf'), None))
    for value, result in cases:
        host.mem_write(cpu, pack('<f56xIQQI', value, pc | 1, 0, table, 0x100))
        host.reg_write(x86.UC_X86_REG_RCX, cpu)
        host.reg_write(x86.UC_X86_REG_RSP, cpu + 0x1000)
        end = cpu + 0x2000 if result is None else base + lift.offsets[index + 2]
        host.emu_start(base, end, count=128)
        if result is None:
            expected = pack('<II', pc + 5, lift.traps['__aeabi_f2iz'])
            ok = host.mem_read(cpu, 4) == pack('<f', value) and host.mem_read(cpu + 56, 8) == expected
        else:
            ok = host.reg_read(x86.UC_X86_REG_EAX) == result & 0xffffffff
        if not ok or host.reg_read(x86.UC_X86_REG_RIP) != end:
            raise AssertionError(f'__aeabi_f2iz({value})')
    print('OK  inline and host __aeabi_f2iz paths')


def check():
    lift = compiler()
    ref = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    host = Uc(UC_ARCH_X86, UC_MODE_64)
    base, table, ram, cpu = 0x1000000, 0x2000000, 0x3000000, 0x4000000
    stop, data = 0xe000, 0xf000
    ref.mem_map(0x1000, 0xf000)
    host.mem_map(table, 0x1000000)
    host.mem_map(ram + data, 0x1000)
    host.mem_map(cpu, 0x3000)
    host.mem_write(cpu + 0x1000, pack('<Q', cpu + 0x2000))  # host return
    host.mem_write(table + 4 * stop, pack('<Q', base + lift.leave))
    # Link short test programs to the real armRun prologue and dispatcher.
    addresses = {}
    programs = {}
    first_fixup = len(lift.fixups)
    for i, ops in enumerate(sequences()):
        pc = 0x1000 + i * 16
        programs[pc] = ops
        raw = pack(f'<{len(ops)+1}H', *ops, 0x4770)  # BX LR
        ref.mem_write(pc, raw)
        end = pc + len(raw)
        lift.img[pc:end] = raw
        for address in range(pc, end, 2):
            lift.pc = address
            addresses[address] = len(lift.code)
            lift.thumb(lift.half(address), end)
        host.mem_write(table + 4 * pc, pack('<Q', base + addresses[pc]))
    for loc, target in lift.fixups[first_fixup:]:
        pack_into('<i', lift.code, loc, addresses[target] - loc - 4)
    host.mem_map(base, 0x1000000)
    host.mem_write(base, bytes(lift.code))

    regs = [arm.UC_ARM_REG_R0 + i for i in range(13)] + [arm.UC_ARM_REG_SP, arm.UC_ARM_REG_LR]
    counts = (0, 1, 2, 30, 31, 32, 33, 63, 64, 127, 255, 256, 257, 288, 0xffffffff)
    values = (0, 1, 0x40000002, 0x7fffffff, 0x80000000, 0x80000001, 0xffffffff)
    memory = bytes(range(256))
    total = 0
    for pc, ops in programs.items():
        for i, amount in enumerate(counts):
            for flags in range(16):
                value = values[(i + flags // 4) % len(values)]
                initial = [value, amount, ~value & 0xffffffff, 3, data, 4, 6, value,
                           8, 9, 10, 11, 12, data + 128, stop | 1]
                for reg, word in zip(regs, initial):
                    ref.reg_write(reg, word)
                ref.reg_write(arm.UC_ARM_REG_APSR, flags << 28)
                ref.mem_write(data, memory)
                ref.emu_start(pc | 1, stop, count=16)
                expected = [ref.reg_read(reg) for reg in regs] + [ref.reg_read(arm.UC_ARM_REG_PC)]
                nzcv = ref.reg_read(arm.UC_ARM_REG_APSR) >> 28

                host.mem_write(cpu, pack('<16IQQI', *initial, pc | 1, ram, table, saved_flags(flags)))
                host.mem_write(ram + data, memory)
                host.reg_write(x86.UC_X86_REG_RCX, cpu)
                host.reg_write(x86.UC_X86_REG_RSP, cpu + 0x1000)
                host.emu_start(base, cpu + 0x2000, count=256)
                actual = unpack('<16IQQI', host.mem_read(cpu, 84))
                if (list(actual[:16]) != expected or actual[-1] & 0xc101 != saved_flags(nzcv)
                        or host.mem_read(ram + data, 256) != ref.mem_read(data, 256)
                        or host.reg_read(x86.UC_X86_REG_RSP) != cpu + 0x1008):
                    raise AssertionError(f'{ops=} {initial=} {flags=:x} {expected=} {nzcv=:x} {actual=}')
                total += 1
    print(f'OK  {total:,} Thumb/x64 register, flag, memory and dispatch comparisons')
    check_veneers(lift, ref, host, base, cpu)
    check_f2iz(lift, host, base, cpu, table)


if __name__ == '__main__':
    check()
