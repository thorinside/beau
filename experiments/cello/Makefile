FLAGS = -std=c++17 -Wall -Wextra -Wpedantic -ffp-contract=off -O3

.PHONY: listen test feedback
listen: test .build/cello
	python3 -B listen_cello.py

feedback: test .build/cello
	python3 -B listen_feedback.py

test: .build/test
	.build/test

.build/%: %.cpp model.hpp player.hpp Makefile
	mkdir -p .build
	$(CXX) $(FLAGS) $< -o $@
