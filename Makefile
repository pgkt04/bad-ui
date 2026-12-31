CXX := clang++
CXXFLAGS := -std=c++11 -Wall -Wextra -Wno-unused-parameter
BUILD_DIR := build
MACOS_APP := $(BUILD_DIR)/bad-ui-macos
COMMON_SRC := src/demo.cpp $(filter-out src/ui_win_input.cpp,$(wildcard src/ui_*.cpp))
OBJECTS := $(patsubst src/%.cpp,$(BUILD_DIR)/%.o,$(COMMON_SRC))
TESTS := $(patsubst tests/%.cpp,$(BUILD_DIR)/%,$(wildcard tests/*_repro.cpp))

.PHONY: macos clean test

macos: $(MACOS_APP)

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/%.o: src/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR)/main_macos.o: src/main_macos.mm | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(MACOS_APP): $(BUILD_DIR)/main_macos.o $(OBJECTS)
	$(CXX) $^ -framework Cocoa -o $@

$(BUILD_DIR)/%_repro: tests/%_repro.cpp $(OBJECTS) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $< $(OBJECTS) -o $@

test: $(TESTS)
	@set -e; for test in $(TESTS); do echo "$$test"; "$$test"; done

clean:
	rm -rf $(BUILD_DIR)

-include $(OBJECTS:.o=.d) $(BUILD_DIR)/main_macos.d
