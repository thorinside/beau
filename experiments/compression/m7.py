"""Standalone size audit and optional bare Thumb FP replay. Run via Make."""
from pathlib import Path
import re
import struct
import subprocess
import sys

build = Path(".build")
flags = ["-std=c++17", "-mcpu=cortex-m7", "-mthumb", "-mfpu=fpv5-d16",
         "-mfloat-abi=hard", "-Os", "-fno-rtti", "-fno-unwind-tables",
         "-fno-asynchronous-unwind-tables"]
base = 0x10000


def arm(command, *args):
    return subprocess.check_output(["arm-none-eabi-" + command, *args], text=True)


def audit(model, options, path):
    obj = path.with_suffix(".o")
    arm("g++", *options, "-c", "m7.cpp", "-o", obj)
    sections = arm("size", "-A", obj).splitlines()
    code = data = 0
    for line in sections:
        if line.startswith(".text"):
            code += int(line.split()[1])
        if line.startswith((".rodata", ".data", ".bss")):
            data += int(line.split()[1])
    if model == "guarded":
        # Replace the measurement-only constant with the actual resident bytes.
        marker = path.with_suffix(".resident")
        arm("objcopy", "-O", "binary", "-j", ".rodata", obj, marker)
        data += struct.unpack("<I", marker.read_bytes())[0] - 4
    asm = arm("objdump", "-drC", obj)
    path.with_suffix(".asm").write_text(asm)
    fused = len(re.findall(r"\bvfn?m[as]\.f32", asm))
    print(f"{path.name} text {code} data {data} total {code+data} fused sites {fused}")
    if (not code or not data or ("-ffp-contract=off" in options and fused)):
        raise RuntimeError("unexpected kernel layout or contraction")


def link(options, path):
    elf = path.with_suffix(".elf")
    binary = path.with_suffix(".bin")
    arm("g++", *options, "-DREPLAY", "-nostdlib",
        f"-Wl,-Ttext={base:#x},-e,run", "m7.cpp", path.with_suffix(".o"), "-o", elf)
    arm("objcopy", "-O", "binary", elf, binary)
    entry = int(re.search(r"^(\w+) T run$", arm("nm", elf), re.M)[1], 16)
    return entry, binary.read_bytes()


def replay(entry, image, rows, feedback):
    from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS
    from unicorn import arm_const as reg

    cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    cpu.ctl_set_cpu_model(reg.UC_CPU_ARM_CORTEX_M7)
    cpu.reg_write(reg.UC_ARM_REG_C1_C0_2, 0xf << 20)
    cpu.reg_write(reg.UC_ARM_REG_FPSCR, 0)
    stop, ring, buf = 0x20000, 0x20000000, 0x20010000
    cpu.mem_map(base, 0x20000)
    cpu.mem_write(base, image)
    cpu.mem_map(ring, 0x10000 + ((len(rows)+4095) & ~4095))
    cpu.reg_write(reg.UC_ARM_REG_SP, buf)
    cpu.reg_write(reg.UC_ARM_REG_LR, stop | 1)
    cpu.reg_write(reg.UC_ARM_REG_R0, buf)
    cpu.reg_write(reg.UC_ARM_REG_R1, len(rows)//12)
    cpu.reg_write(reg.UC_ARM_REG_R2, ring if feedback else 0)
    # Poison the result column before emulation so a no-op cannot pass.
    words = memoryview(bytearray(rows)).cast("I")
    for i in range(2, len(words), 3):
        words[i] = 0x7fc00000
    cpu.mem_write(buf, words.tobytes())
    cpu.emu_start(entry | 1, stop, timeout=60_000_000)
    if cpu.reg_read(reg.UC_ARM_REG_PC) != stop:
        raise RuntimeError("replay failed to return")
    return memoryview(cpu.mem_read(buf, len(rows))).cast("I")[2::3]


def main():
    print(arm("g++", "--version").splitlines()[0], *flags)
    emulate = "--replay" in sys.argv
    if emulate:
        import unicorn
        print("Unicorn", unicorn.__version__)
    for mode in ("off", "default"):
        reference = {}
        for model in ("original", "guarded", "static", "hybrid"):
            path = build / f"{mode}-{model}"
            options = flags + ["-D" + model.upper()]
            if model != "guarded":
                options.append("-fno-exceptions")
            if mode == "off":
                options.append("-ffp-contract=off")
            audit(model, options, path)
            if not emulate or model == "guarded":
                continue
            entry, image = link(options, path)
            for dataset in ("raw", "loop"):
                rows = (build / (dataset + ".bin")).read_bytes()
                if not rows or len(rows)%12:
                    raise ValueError("bad fixture")
                host = memoryview(rows).cast("I")[2::3]
                actual = replay(entry, image, rows, dataset == "loop")
                original = reference.setdefault(dataset, actual)
                diff = sum(x != y for x, y in zip(actual, host))
                same_build = sum(x != y for x, y in zip(actual, original))
                print(f"  {dataset} {len(actual)} bit differences vs host {diff} "
                      f"vs ARM original {same_build}")
                if mode == "off" and diff:
                    raise RuntimeError("strict FP regression")


if __name__ == "__main__":
    main()
