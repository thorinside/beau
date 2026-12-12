DSP=../experiments/cello/student
COMMON=-std=c++20 -ffp-contract=off -fPIC -fno-rtti -fno-exceptions -fno-math-errno -Wall -Wextra -Werror -Iinclude -I.build -I$(DSP)
ARM=$(COMMON) -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard -mthumb -Os -fno-tree-loop-distribute-patterns -fno-unwind-tables -fno-asynchronous-unwind-tables
SRC=beau.cpp cello_body.hpp .build/model.inc .build/nt_voice.hpp $(DSP)/body.inc include/distingnt/api.h Makefile
.PHONY: all hardware inspect release-package
all: hardware
hardware: .build/Beau.o
ifeq ($(shell uname -s),Darwin)
all: .build/BEAU.dylib
HOST_PLUGIN=.build/BEAU.dylib
HOST_LINK=-Wl,-export_dynamic
else
HOST_PLUGIN=beau.cpp
endif
.build/model.inc: $(DSP)/export.py $(DSP)/checkpoints/selected.* $(DSP)/locked.sha256 $(DSP)/voice.hpp $(DSP)/body.inc
	mkdir -p .build
	python3 -B $(DSP)/export.py
.build/nt_voice.hpp: .build/model.inc performance.patch Makefile
	patch -s -F 0 -o $@ $(DSP)/voice.hpp < performance.patch
.build/Beau.o: $(SRC)
	arm-none-eabi-g++ $(ARM) -fstack-usage -c beau.cpp -o $@
.build/BEAU.dylib: $(SRC)
	$(CXX) $(COMMON) -O3 -dynamiclib -undefined dynamic_lookup beau.cpp -o $@
inspect: .build/Beau.o
	arm-none-eabi-readelf -h $<
	arm-none-eabi-size -A $<
	arm-none-eabi-nm -S --size-sort -C $<
	arm-none-eabi-nm -u $<
	python3 -B -c 'import collections, subprocess, sys; obj = sys.argv[1]; allow = {"NT_algorithmIndex", "NT_parameterOffset", "NT_setParameterGrayedOut", "NT_globals", "_GLOBAL_OFFSET_TABLE_", "expf", "memset", "sinf"}; undef = {line.split()[-1] for line in subprocess.check_output(["arm-none-eabi-nm", "-u", obj], text=True).splitlines() if line.strip()}; extra = sorted(undef - allow); assert not extra, f"Disallowed undefined symbols: {extra}"; defs = subprocess.check_output(["arm-none-eabi-nm", "-g", "--defined-only", obj], text=True).splitlines(); assert any(p[-2:] == ["T", "pluginEntry"] for p in (l.split() for l in defs)), "Missing exported T pluginEntry"; rels = collections.defaultdict(set); [rels[p[4]].add(p[2]) for l in subprocess.check_output(["arm-none-eabi-readelf", "-W", "-r", obj], text=True).splitlines() for p in [l.split()] if len(p) >= 5 and p[2].startswith("R_ARM_")]; bad = {k: sorted(v) for k, v in rels.items() if "R_ARM_GOT_BREL" in v and len(v) > 1}; assert not bad, f"Mixed GOT/non-GOT relocations: {bad}"; print("ELF import and relocation checks passed:", sorted(undef))' $<

.build/replay.elf: .build/Beau.o replay.cpp
	arm-none-eabi-g++ $(ARM) -mfpu=fpv5-sp-d16 -nostdlib -Wl,-Ttext=0x10000,-e,play replay.cpp $< -lm -lc -lgcc -o $@
	arm-none-eabi-objcopy -O binary $@ .build/replay.bin

.build/native: $(HOST_PLUGIN) replay.cpp $(SRC)
	$(CXX) $(COMMON) -DHOST -O3 $(HOST_LINK) replay.cpp $(HOST_PLUGIN) -o $@
	$@ > .build/native.f32

.PHONY: check sanitize emulate
.build/host-%: host.cpp $(HOST_PLUGIN) $(SRC)
	$(CXX) $(COMMON) -DRATE=$* -O3 $(HOST_LINK) host.cpp $(HOST_PLUGIN) -o $@
check: .build/host-48000 .build/host-44100 .build/host-96000
	.build/host-44100
	.build/host-96000
	.build/host-48000
sanitize: $(SRC) host.cpp
	$(CXX) $(COMMON) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all host.cpp beau.cpp -o .build/sanitize
	.build/sanitize
emulate: .build/replay.elf .build/native
	.build/env/bin/python emulate.py

.PHONY: evidence
evidence: all sanitize check emulate
	mkdir -p .build/evidence
	cp .build/Beau.o .build/BEAU.dylib .build/evidence/
	$(MAKE) inspect > .build/evidence/inspection.txt
	arm-none-eabi-size .build/evidence/Beau.o
	cd .build/evidence && shasum -a 256 Beau.o BEAU.dylib > SHA256SUMS

release-package: inspect
	python3 package.py
