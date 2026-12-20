CXX ?= g++
PKG_CONFIG ?= pkg-config

LIBPQ_CFLAGS ?= $(shell $(PKG_CONFIG) --cflags libpq 2>/dev/null || echo -I/usr/include/postgresql)
LIBPQ_LIBS ?= $(shell $(PKG_CONFIG) --libs libpq 2>/dev/null || echo -lpq)

CXXFLAGS ?= -std=c++17 -Wall -Wextra -O2

.PHONY: all run clean

all: food_delivery

food_delivery: main.cpp
	$(CXX) $(CXXFLAGS) $(LIBPQ_CFLAGS) main.cpp -o $@ $(LIBPQ_LIBS)

run: food_delivery
	./food_delivery

clean:
	rm -f food_delivery
