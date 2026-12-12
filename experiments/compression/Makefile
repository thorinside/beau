CXX ?= c++
FLAGS = -std=c++17 -Wall -Wextra -Wpedantic -ffp-contract=off
HEADERS = contact.hpp train.hpp decision.hpp walk.hpp hybrid.hpp
SOURCES = experiment.cpp $(HEADERS) generated.hpp checks.inc

.PHONY: test bench sanitize clean
test: check-generated experiment
	./experiment

bench: check-generated experiment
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
	rm -rf experiment-san.dSYM .build

.PHONY: generate check-generated
.build/generate: generate.cpp $(HEADERS) Makefile
	mkdir -p .build
	$(CXX) $(FLAGS) -O3 generate.cpp -o $@

generate: .build/generate
	./.build/generate > .build/generated.hpp
	mv .build/generated.hpp generated.hpp

check-generated: .build/generate
	./.build/generate > .build/generated.hpp
	cmp .build/generated.hpp generated.hpp

.PHONY: m7 m7-replay
m7: check-generated
	python3 m7.py

m7-replay: check-generated experiment
	./experiment --vectors > .build/vectors.log
	PYTHONPATH=.build/python python3 -u m7.py --replay

.PHONY: listen
listen: .build/listen nominal.csv listen.py
	python3 listen.py

.build/listen: listen.cpp contact.hpp train.hpp Makefile
	mkdir -p .build
	$(CXX) $(FLAGS) -O3 listen.cpp -o $@
