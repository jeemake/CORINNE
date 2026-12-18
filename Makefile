CXX ?= c++
CXXFLAGS ?= -O3 -Wall -Wextra -pedantic

film: film.cpp
	$(CXX) $(CXXFLAGS) -std=c++17 $< -o $@

.PHONY: demo test
demo: film
	bash demo.sh demo
	bash render.sh demo 16 demo.mp4

test: film
	bash test.sh
