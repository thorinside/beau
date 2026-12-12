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

.PHONY: v4 test-v4
v4: test-v4 .build/cello .build/teacher
	python3 -Bu listen_v4.py

test-v4: test .build/test_ribbon
	.build/test_ribbon

.build/teacher .build/test_ribbon: ribbon.hpp musician.hpp

.build/profile: teacher.cpp ribbon.hpp musician.hpp coupled.hpp model.hpp Makefile
	mkdir -p .build
	$(CXX) $(FLAGS) -DV4_PROFILE $< -o $@

.PHONY: v4-player v4-bench
v4-player: .build/teacher
	python3 -Bu benchmark_v4.py controls

v4-bench: .build/teacher .build/profile
	python3 -Bu benchmark_v4.py measure
