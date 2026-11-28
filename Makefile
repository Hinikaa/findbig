CXX ?= g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Wpedantic
PREFIX ?= /usr/local

OBJS = findbig.o scanner.o

all: findbig

findbig: $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJS)

test_unit: test_unit.o scanner.o
	$(CXX) $(CXXFLAGS) -o $@ test_unit.o scanner.o

%.o: %.cpp findbig.hpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: findbig test_unit
	./test_unit
	./test.sh

install: findbig
	install -d "$(DESTDIR)$(PREFIX)/bin"
	install -m 755 findbig "$(DESTDIR)$(PREFIX)/bin/findbig"

clean:
	rm -f findbig test_unit *.o

.PHONY: all test install clean
