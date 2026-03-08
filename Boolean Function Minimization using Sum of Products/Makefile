CXX ?= g++
CXXFLAGS ?= -O3 -march=native -flto -pipe -std=gnu++17 -DNDEBUG -Wall -Wextra

TARGET = sop
SRC    = sop.cpp

.PHONY: all clean
all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) -o $@ $<

clean:
	$(RM) $(TARGET)
