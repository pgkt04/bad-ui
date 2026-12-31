CXX := clang++
BUILD_DIR := build
MACOS_APP := $(BUILD_DIR)/bad-ui-macos

COMMON_SRC := \
	src/demo.cpp \
	src/ui_object.cpp \
	src/ui_parent.cpp \
	src/ui_form.cpp \
	src/ui_tab.cpp \
	src/ui_group.cpp \
	src/ui_columns.cpp \
	src/ui_checkbox.cpp \
	src/ui_button.cpp \
	src/ui_text.cpp \
	src/ui_plot.cpp \
	src/ui_frame_stats.cpp \
	src/ui_separator.cpp \
	src/ui_swatch.cpp \
	src/ui_node.cpp \
	src/ui_canvas.cpp \
	src/ui_slider.cpp \
	src/ui_dropdown.cpp \
	src/ui_color_picker.cpp

.PHONY: macos clean

macos: $(MACOS_APP)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(MACOS_APP): src/main_macos.mm $(COMMON_SRC) $(wildcard src/*.h) | $(BUILD_DIR)
	$(CXX) -std=c++11 -Wall -Wextra -Wno-unused-parameter \
		src/main_macos.mm $(COMMON_SRC) \
		-framework Cocoa -o $(MACOS_APP)

clean:
	rm -rf $(BUILD_DIR)
