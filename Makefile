CXX = clang++
CXXFLAGS = -std=c++20 -O2 -Wall -Wextra

# Try different standard library options
ifeq ($(shell uname), Darwin)
    # macOS
    CXXFLAGS += -stdlib=libc++
else
    # Linux
    CXXFLAGS += -fcoroutines
endif

TARGET = symmetric_hash_join
SOURCE = symmetric_hash_join.cpp

all: $(TARGET)

$(TARGET): $(SOURCE)
	$(CXX) $(CXXFLAGS) $(SOURCE) -o $(TARGET)

clean:
	rm -f $(TARGET)

test: $(TARGET)
	./$(TARGET)

.PHONY: all clean test