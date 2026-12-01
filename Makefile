# Host tests and static analysis for LoRa-E5.
#   make test     build and run every test/test_*.cpp against the Wio-E5 simulator
#   make lint     cppcheck + the '=+' rule
#   make clean
# Variables:
#   UNITY_DIR=../Unity   path to a clone of ThrowTheSwitch/Unity
#   SAN=1                AddressSanitizer + UBSan (default on Linux/WSL; MinGW has no ASan)
#   WERROR=1             treat warnings as errors (turn on once the warnings are fixed)

UNITY_DIR ?= ../Unity
CXX       ?= g++
CC        ?= gcc
BUILD     := build

ifeq ($(OS),Windows_NT)
  EXE := .exe
  SAN ?= 0
else
  EXE :=
  SAN ?= 1
endif

WARN := -Wall -Wextra -Wno-write-strings
ifeq ($(WERROR),1)
  WARN += -Werror
endif
ifeq ($(SAN),1)
  # bounds-strict catches overflows inside an object (recv_buf -> cmd), which ASan cannot see
  SANFLAGS := -fsanitize=address,undefined,bounds-strict -fno-sanitize-recover=all -fno-omit-frame-pointer
endif

INC      := -Isrc -Itest -Itest/stubs -I$(UNITY_DIR)/src
CXXFLAGS := -std=c++17 -g -O0 $(WARN) $(SANFLAGS) $(INC)
CFLAGS   := -std=c99 -g -O0 $(SANFLAGS) -I$(UNITY_DIR)/src

SUPPORT_SRC := src/LoRa-E5.cpp test/stubs/Arduino.cpp test/sim/WioE5Sim.cpp
SUPPORT_OBJ := $(patsubst %.cpp,$(BUILD)/%.o,$(SUPPORT_SRC)) $(BUILD)/unity.o
TESTS       := $(patsubst test/%.cpp,$(BUILD)/%$(EXE),$(wildcard test/test_*.cpp))

.PHONY: test lint clean
.SECONDARY:
test: $(TESTS)
	@fail=0; for t in $(TESTS); do echo "== $$t"; timeout 60 ./$$t || fail=1; done; exit $$fail

$(BUILD)/%$(EXE): $(BUILD)/test/%.o $(SUPPORT_OBJ)
	$(CXX) $(CXXFLAGS) $^ -o $@ -lm

$(BUILD)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/unity.o: $(UNITY_DIR)/src/unity.c
	@if [ ! -f $< ]; then echo "Unity not found at $(UNITY_DIR): clone it or pass UNITY_DIR=..."; exit 1; fi
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

lint:
	@status=0; \
	cppcheck --enable=warning,style,portability --check-level=exhaustive --inline-suppr \
	  --error-exitcode=1 --suppress=missingIncludeSystem --suppress="*:test/stubs/*" \
	  -Itest/stubs src/ || status=1; \
	if grep -nE '=\+[A-Za-z_(]' src/*.cpp src/*.h; then \
	  echo "error: '=+' found (did you mean '+=' ?)"; status=1; fi; \
	exit $$status

clean:
	rm -rf $(BUILD)
