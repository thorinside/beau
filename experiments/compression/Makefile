CXX ?= c++
FLAGS = -std=c++17 -Wall -Wextra -Wpedantic -ffp-contract=off
SOURCES = experiment.cpp contact.hpp train.hpp decision.hpp checks.inc

.PHONY: test bench sanitize clean
test: experiment
	./experiment

bench: experiment
	./experiment --bench

experiment: $(SOURCES) Makefile
	$(CXX) $(FLAGS) -O3 experiment.cpp -o $@

# Apple Clang control for the isolated throughput comparison.
experiment-scalar: $(SOURCES) Makefile
	$(CXX) $(FLAGS) -O3 -fno-vectorize -fno-slp-vectorize experiment.cpp -o $@

sanitize: $(SOURCES)
	$(CXX) $(FLAGS) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all experiment.cpp -o experiment-san
	./experiment-san

clean:
	rm -f experiment experiment-san experiment-scalar
	rm -rf experiment-san.dSYM
