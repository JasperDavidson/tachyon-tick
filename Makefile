# tachyon-tick build
#
# Usage:
#   make                                    # builds build/release/parse from the default SRCS
#   make NAME=foo SRCS="src/a.cpp src/b.cpp" # builds build/release/foo
#   make MODE=debug NAME=foo SRCS=...        # -O0 -g + ASan/UBSan, into build/debug/
#   make run NAME=foo ARGS="data/raw/S120825.slice500M.itch"
#   make clean                              # removes build/
#
# Override the compiler with e.g. make CXX=/opt/homebrew/opt/llvm/bin/clang++

NAME ?= parse
SRCS ?= src/main.cpp src/oracle_book.cpp src/validator.cpp src/planner.cpp src/feature_layer.cpp
MODE ?= release

# make predefines CXX=c++, so a plain ?= would never take effect
ifeq ($(origin CXX),default)
CXX := clang++
endif

BUILD_DIR := build/$(MODE)
OBJ_DIR   := $(BUILD_DIR)/obj/$(NAME)
TARGET    := $(BUILD_DIR)/$(NAME)
OBJS      := $(patsubst %.cpp,$(OBJ_DIR)/%.o,$(SRCS))
DEPS      := $(OBJS:.o=.d)

CXXFLAGS_COMMON := -std=c++26 -Iinc -Wall -Wextra -Wpedantic -Wshadow -MMD -MP

ifeq ($(MODE),debug)
CXXFLAGS_MODE := -O0 -g3 -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS_MODE  := -fsanitize=address,undefined
else ifeq ($(MODE),release)
CXXFLAGS_MODE := -O3 -g -DNDEBUG
LDFLAGS_MODE  :=
else
$(error MODE must be 'debug' or 'release', got '$(MODE)')
endif

CXXFLAGS += $(CXXFLAGS_COMMON) $(CXXFLAGS_MODE)
LDFLAGS  += $(LDFLAGS_MODE)

.PHONY: all run clean

all: $(TARGET)

$(TARGET): $(OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(OBJS) $(LDFLAGS) -o $@

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET) $(ARGS)

clean:
	rm -rf build

-include $(DEPS)
