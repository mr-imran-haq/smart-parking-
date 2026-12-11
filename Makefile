# Smart Parking & Traffic Management System
#   make        -> build ./smart_parking
#   make run    -> build and start
#   make test   -> build and run the unit tests
#   make clean
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS += -Iinclude
LDFLAGS  += -pthread

SRC      := $(shell find src -name '*.cpp')
LIB_SRC  := $(filter-out src/main.cpp,$(SRC))
OBJ      := $(SRC:src/%.cpp=build/%.o)
LIB_OBJ  := $(LIB_SRC:src/%.cpp=build/%.o)
TARGET   := smart_parking

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

build/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -pthread -c $< -o $@

build/tests: $(LIB_OBJ) tests/tests.cpp
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $^ -o $@ $(LDFLAGS)

run: $(TARGET)
	./$(TARGET)

test: build/tests
	./build/tests

clean:
	rm -rf build $(TARGET) reports

.PHONY: all run test clean
