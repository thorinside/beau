"""Bare Cortex-M7 replay of the linked target object, not firmware timing."""
from pathlib import Path
from array import array
import math
import ctypes
import struct
import subprocess
import re
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_CODE
from unicorn import arm_const as reg

build=Path('.build')
symbols=subprocess.check_output(['arm-none-eabi-nm',build/'replay.elf'],text=True)
entry=int(re.search(r'^(\w+) T play$',symbols,re.M)[1],16)
stop,buffer=0x80000,0x20010000


# Re-run a divergent phrase with the native sine function to distinguish
# library rounding from any other difference in the compiled voice.
host_sin = ctypes.CDLL(None).sinf
host_sin.argtypes = [ctypes.c_float]
host_sin.restype = ctypes.c_float


def native_sine(cpu, pc, size, data):
    bits = cpu.reg_read(reg.UC_ARM_REG_S0)
    value = struct.unpack('f', struct.pack('I', bits))[0]
    result = struct.unpack('I', struct.pack('f', host_sin(value)))[0]
    cpu.reg_write(reg.UC_ARM_REG_S0, result)
    cpu.reg_write(reg.UC_ARM_REG_PC, cpu.reg_read(reg.UC_ARM_REG_LR))


def run(blocks,profile,count=False,match_sine=False):
    cpu=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
    cpu.ctl_set_cpu_model(reg.UC_CPU_ARM_CORTEX_M7)
    cpu.reg_write(reg.UC_ARM_REG_C1_C0_2,0xf<<20)
    cpu.reg_write(reg.UC_ARM_REG_FPSCR,0)
    cpu.mem_map(0x10000,0x80000)
    cpu.mem_write(0x10000,(build/'replay.bin').read_bytes())
    cpu.mem_map(0x20000000,0x80000)
    cpu.reg_write(reg.UC_ARM_REG_SP,buffer)
    cpu.reg_write(reg.UC_ARM_REG_LR,stop|1)
    cpu.reg_write(reg.UC_ARM_REG_R0,buffer)
    cpu.reg_write(reg.UC_ARM_REG_R1,blocks)
    cpu.reg_write(reg.UC_ARM_REG_R2,profile)
    instructions=0
    if match_sine:
        addr = int(re.search(r'^(\w+) T sinf$', symbols, re.M)[1], 16)
        cpu.hook_add(UC_HOOK_CODE, native_sine, begin=addr, end=addr)
    def hook(*_):
        nonlocal instructions
        instructions+=1
    if count: cpu.hook_add(UC_HOOK_CODE,hook)
    try: cpu.emu_start(entry|1,stop,timeout=90000000)
    except Exception:
        print(hex(cpu.reg_read(reg.UC_ARM_REG_PC)))
        raise
    assert cpu.reg_read(reg.UC_ARM_REG_PC)==stop
    if count: return instructions
    print('ARM SRAM',cpu.reg_read(reg.UC_ARM_REG_R0))
    return array('f',cpu.mem_read(buffer,blocks*256))


previous=[]
for profile, name in enumerate(['dry', 'wet', 'sweep', 'body', 'image', 'timed', 'gate', 'vibrato', 'attack']):
    actual=run(620,profile)
    args=[] if name == 'dry' else [name]
    expected=array('f',subprocess.check_output([build/'native', *args]))
    assert len(actual)==len(expected)==620*64
    start = {'sweep': 8, 'timed': 5, 'gate': 5}.get(name, 1)
    print(name,'M7 instructions/frame (automated or steady callback)',
          (run(start+1,profile,True)-run(start,profile,True))/64)
    if name in ('timed', 'vibrato', 'attack'):
        # The attack phrase has a quieter reference during the pressure ramp.
        # Bound both individual peaks and total error relative to the reference.
        error = [a - b for a, b in zip(actual, expected)]
        residual = sum(e * e for e in error) / sum(b * b for b in expected)
        limit_db = -80 if name == 'attack' else -85
        assert max(map(abs, error)) < .0002 and residual < 10 ** (limit_db / 10)
        assert run(620, profile, match_sine=True).tobytes() == expected.tobytes()
        print(name, 'peak error (V)', max(map(abs, error)), 'relative power', residual)
    else:
        assert actual.tobytes() == expected.tobytes()
    assert all(math.isfinite(x) and abs(x)<=5 for x in actual)
    assert not any(actual[600*64:])
    if name in ('timed', 'gate'):
        assert not any(actual[:4*64]) and any(actual[500*64:600*64])
    if name == 'body':
        dry, wet = previous[:2]
        assert max(abs(a + b - c) for a, b, c in zip(dry, actual, wet)) < 1e-5
    assert all(actual != variant for variant in previous)
    previous.append(actual)
    print('Verified', len(actual), 'samples; peak V', max(map(abs,actual)))
