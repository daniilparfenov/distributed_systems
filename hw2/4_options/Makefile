BUILD_DIR = ../../build
INCLUDE_DIR = include
SRC_DIR = src

# Boost.Math and Boost.Random only require headers. Use CPPFLAGS for a custom include path.
CXX = clang++
CXXFLAGS = -Wall -Wextra -O3 -std=c++20 -fopenmp

SOURCES = $(wildcard $(SRC_DIR)/*.cpp)
HEADERS = $(wildcard $(INCLUDE_DIR)/*.h)
TEST_SOURCES = tests/test_sampling.cpp $(SRC_DIR)/rng.cpp $(SRC_DIR)/normal.cpp
PRICING_TEST_SOURCES = tests/test_pricing.cpp $(filter-out $(SRC_DIR)/main.cpp $(SRC_DIR)/benchmark.cpp,$(SOURCES))
TARGET = $(BUILD_DIR)/option_pricing.elf
TEST_TARGET = $(BUILD_DIR)/option_pricing-tests.elf
PRICING_TEST_TARGET = $(BUILD_DIR)/option_pricing-monte-carlo-tests.elf

.PHONY: all test clean

all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS) Makefile
	@mkdir -p $(BUILD_DIR)
	$(CXX) -I$(INCLUDE_DIR) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) $(SOURCES) -o $@ $(LDLIBS)

test: $(TEST_TARGET) $(PRICING_TEST_TARGET)
	$(TEST_TARGET)
	$(PRICING_TEST_TARGET)

$(TEST_TARGET): $(TEST_SOURCES) $(INCLUDE_DIR)/rng.h $(INCLUDE_DIR)/normal.h Makefile
	@mkdir -p $(BUILD_DIR)
	$(CXX) -I$(INCLUDE_DIR) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) $(TEST_SOURCES) -o $@ $(LDLIBS)

$(PRICING_TEST_TARGET): $(PRICING_TEST_SOURCES) $(HEADERS) Makefile
	@mkdir -p $(BUILD_DIR)
	$(CXX) -I$(INCLUDE_DIR) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) $(PRICING_TEST_SOURCES) -o $@ $(LDLIBS)

clean:
	rm -f $(TARGET) $(TEST_TARGET) $(PRICING_TEST_TARGET)
