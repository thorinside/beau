DSP=../experiments/cello/student
COMMON=-std=c++20 -ffp-contract=off -fPIC -fno-rtti -fno-exceptions -fno-math-errno -Wall -Wextra -Werror -Iinclude -I.build
ARM=$(COMMON) -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard -mthumb -Os -fno-tree-loop-distribute-patterns -fno-unwind-tables -fno-asynchronous-unwind-tables
SRC=beau.cpp .build/model.inc $(DSP)/voice.hpp $(DSP)/body.inc include/distingnt/api.h Makefile
.PHONY: all inspect
all: .build/BEAU.o .build/BEAU.dylib
.build/model.inc: $(DSP)/export.py $(DSP)/checkpoints/selected.* $(DSP)/locked.sha256 $(DSP)/voice.hpp $(DSP)/body.inc
	mkdir -p .build
	python3 -B $(DSP)/export.py
.build/BEAU.o: $(SRC)
	arm-none-eabi-g++ $(ARM) -fstack-usage -c beau.cpp -o $@
.build/BEAU.dylib: $(SRC)
	$(CXX) $(COMMON) -O3 -dynamiclib -undefined dynamic_lookup beau.cpp -o $@
inspect: .build/BEAU.o
	arm-none-eabi-readelf -h $<
	arm-none-eabi-size -A $<
	arm-none-eabi-nm -S --size-sort -C $<
	arm-none-eabi-nm -u $<

.build/replay.elf: .build/BEAU.o replay.cpp
	arm-none-eabi-g++ $(ARM) -mfpu=fpv5-sp-d16 -nostdlib -Wl,-Ttext=0x10000,-e,play replay.cpp $< -lm -lc -lgcc -o $@
	arm-none-eabi-objcopy -O binary $@ .build/replay.bin

.build/native: .build/BEAU.dylib replay.cpp
	$(CXX) $(COMMON) -DHOST -O3 -Wl,-export_dynamic replay.cpp $< -o $@
	$@ > .build/native.f32

.PHONY: check sanitize emulate
.build/host-%: host.cpp .build/BEAU.dylib
	$(CXX) $(COMMON) -DRATE=$* -O3 -Wl,-export_dynamic $^ -o $@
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
	python3 -B demo.py
	mkdir -p builds
	cp .build/BEAU.o .build/BEAU.dylib builds/
	$(MAKE) inspect > builds/inspection.txt
	arm-none-eabi-size builds/BEAU.o
	shasum -a 256 builds/BEAU.o builds/BEAU.dylib > builds/SHA256SUMS
