CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
.PHONY: all clean submission
all: bin/solution bin/baseline
bin:
	mkdir -p bin
bin/solution: src/main.cpp src/strategy.cpp include/strategy.hpp include/metrics.hpp ../algorithms/baseline_hybrid.cpp | bin
	$(CXX) $(CXXFLAGS) -Iinclude src/main.cpp src/strategy.cpp -o $@
bin/baseline: tools/baseline_v1_1.cpp | bin
	$(CXX) $(CXXFLAGS) $< -o $@
submission:
	python3 tools/make_submission.py
clean:
	rm -rf bin submission.cpp
