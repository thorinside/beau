FLAGS=-O3 -std=c++17 -ffp-contract=off -Wall -Wextra
.PHONY: stress train audit

train:
	python3 -B scores.py
	shasum -a 256 -c frozen.sha256
	python3 -B prepare.py
	python3 -B run.py train val reg
	python3 -B fit.py
	python3 -B train.py

audit:
	shasum -a 256 -c locked.sha256
	python3 -B prepare.py
	python3 -B run.py test
	python3 -B audit.py

stress: .build/stress
	.build/stress

.build/stress: stress.cpp export.py voice.hpp body.inc locked.sha256 checkpoints/selected.txt Makefile
	mkdir -p .build
	python3 -B export.py
	$(CXX) $(FLAGS) -I.build stress.cpp -o $@
