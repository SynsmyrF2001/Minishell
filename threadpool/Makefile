CXX       = g++
CXXFLAGS  = -std=c++17 -Wall -Wextra -Wpedantic -g -pthread
TSAN      = -fsanitize=thread
INCLUDE   = -Iinclude
SRC       = src/main.cpp
TEST_SRC  = tests/test_pool.cpp
TARGET    = threadpool_demo
TEST_BIN  = test_pool
CATCH2_URL = https://github.com/catchorg/Catch2/releases/download/v2.13.10/catch.hpp

.PHONY: all test tsan clean fetch-catch2

all: fetch-catch2 $(TARGET)

$(TARGET): $(SRC) include/thread_pool.hpp
	$(CXX) $(CXXFLAGS) $(INCLUDE) -o $@ $<

test: fetch-catch2
	$(CXX) $(CXXFLAGS) $(INCLUDE) -o $(TEST_BIN) $(TEST_SRC)
	./$(TEST_BIN)

tsan: fetch-catch2
	$(CXX) $(CXXFLAGS) $(TSAN) $(INCLUDE) -o $(TEST_BIN)_tsan $(TEST_SRC)
	./$(TEST_BIN)_tsan

fetch-catch2:
	@mkdir -p include/catch2
	@if [ ! -f include/catch2/catch.hpp ]; then \
		echo "Fetching Catch2..."; \
		curl -sSL $(CATCH2_URL) -o include/catch2/catch.hpp; \
	fi

clean:
	rm -f $(TARGET) $(TEST_BIN) $(TEST_BIN)_tsan
