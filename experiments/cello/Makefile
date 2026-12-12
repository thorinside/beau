FLAGS = -std=c++17 -Wall -Wextra -Wpedantic -ffp-contract=off -O3

.PHONY: listen test feedback v3
listen: test .build/cello
	python3 -B listen_cello.py

feedback: test .build/cello
	python3 -B listen_feedback.py

v3: test .build/cello
	python3 -B listen_v3.py

test: .build/test .build/test_coupled
	.build/test
	.build/test_coupled

.build/%: %.cpp model.hpp coupled.hpp player.hpp Makefile
	mkdir -p .build
	$(CXX) $(FLAGS) $< -o $@
