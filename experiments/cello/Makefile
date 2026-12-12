FLAGS = -std=c++17 -Wall -Wextra -Wpedantic -ffp-contract=off -O3

.PHONY: listen test
listen: test .build/cello
	python3 -B listen_cello.py

test: .build/test
	.build/test

.build/%: %.cpp model.hpp Makefile
	mkdir -p .build
	$(CXX) $(FLAGS) $< -o $@
