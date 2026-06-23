CC ?= gcc

BIN := czip

SRC_DIR := src
INC_DIR := include
TEST_DIR := tests
BUILD_DIR := build

CPPFLAGS := -I$(INC_DIR)
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
LDFLAGS ?=
LDLIBS := -lm

SRCS := $(wildcard $(SRC_DIR)/*.c)
OBJS := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(SRCS))

TEST_SRCS := $(wildcard $(TEST_DIR)/*.c)
TEST_OBJS := $(patsubst $(TEST_DIR)/%.c,$(BUILD_DIR)/tests_%.o,$(TEST_SRCS))
LIB_OBJS := $(filter-out $(BUILD_DIR)/main.o,$(OBJS))

.PHONY: all clean test

ifeq ($(OS),Windows_NT)
MKDIR_P := powershell -NoProfile -Command "New-Item -ItemType Directory -Force -Path '$(BUILD_DIR)' | Out-Null"
RM_RF := powershell -NoProfile -Command "if (Test-Path '$(BUILD_DIR)') { Remove-Item -Recurse -Force '$(BUILD_DIR)' } ; if (Test-Path '$(BIN)') { Remove-Item -Force '$(BIN)' }"
EXE := .exe
else
MKDIR_P := mkdir -p $(BUILD_DIR)
RM_RF := rm -rf $(BUILD_DIR) $(BIN)
EXE :=
endif

all: $(BIN)

$(BIN): $(OBJS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@$(EXE)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/tests_%.o: $(TEST_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR):
	$(MKDIR_P)

test: $(BUILD_DIR)/czip_tests
	./$(BUILD_DIR)/czip_tests$(EXE)

$(BUILD_DIR)/czip_tests: $(TEST_OBJS) $(LIB_OBJS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@$(EXE)

clean:
	$(RM_RF)
