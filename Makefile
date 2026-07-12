CXX ?= g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra

findbig: findbig.cpp
	$(CXX) $(CXXFLAGS) -o findbig findbig.cpp

test: findbig
	./test.sh

clean:
	rm -f findbig

.PHONY: test clean
