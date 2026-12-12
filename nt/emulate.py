"""Bare Cortex-M7 replay of the linked target object, not firmware timing."""
from pathlib import Path
from array import array
import math
import subprocess
import re
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_CODE
from unicorn import arm_const as reg

build=Path('.build')
symbols=subprocess.check_output(['arm-none-eabi-nm',build/'replay.elf'],text=True)
entry=int(re.search(r'^(\w+) T play$',symbols,re.M)[1],16)
stop,buffer=0x80000,0x20010000


def run(blocks,count=False):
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
    instructions=0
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


actual=run(620)
expected=array('f',(build/'native.f32').read_bytes())
assert len(actual)==len(expected)==620*64
print('M7 instructions per frame (second callback)',(run(2,True)-run(1,True))/64)
for i,j in [(0,140),(140,310),(310,480),(480,600)]:
    diff=[a-b for a,b in zip(actual[i*64:j*64],expected[i*64:j*64])]
    error=math.sqrt(sum(x*x for x in diff)/len(diff))
    rms=math.sqrt(sum(x*x for x in actual[i*64:j*64])/len(diff))
    print(i,j,'RMS V',rms,'difference RMS',error,'peak',max(map(abs,diff)))
    assert .02<rms<3 and error<.01
assert max(map(abs,actual))<5 and not any(actual[600*64:])
