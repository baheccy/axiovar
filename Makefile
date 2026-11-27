CXX := g++
CC := gcc
AR := ar

CXXFLAGS := -std=c++23 -Wall -Wextra -Wpedantic -O2 -Icompiler -Ibackends -Iruntime/axiovar_rt
CFLAGS := -std=c2x -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -Iruntime/axiovar_rt

BUILD_DIR := build
OBJ_DIR := $(BUILD_DIR)/obj
BIN_DIR := $(BUILD_DIR)/bin

LIB_SRCS := \
	compiler/source/source_manager.cpp \
	compiler/diagnostics/diagnostic.cpp \
	compiler/lexer/lexer.cpp \
	compiler/ast/ast_printer.cpp \
	compiler/parser/parser.cpp \
	compiler/semantic/semantic.cpp \
	compiler/ownership/ownership_checker.cpp \
	compiler/ir/ir.cpp \
	compiler/ir/ir_builder.cpp \
	compiler/optimizer/optimizer.cpp \
	compiler/modules/module_resolver.cpp \
	compiler/packages/manifest.cpp \
	backends/c23/c23_codegen.cpp \
	backends/llvm/llvm_codegen.cpp

RT_SRCS := \
	runtime/axiovar_rt/rt_numeric.c \
	runtime/axiovar_rt/rt_core.c \
	runtime/axiovar_rt/rt_stdlib.c

LIB_OBJS := $(patsubst %.cpp,$(OBJ_DIR)/%.o,$(LIB_SRCS))
RT_OBJS := $(patsubst %.c,$(OBJ_DIR)/%.o,$(RT_SRCS))

COMPILER_LIB := $(BUILD_DIR)/libaxiovar_compiler.a
RUNTIME_LIB := $(BUILD_DIR)/libaxiovar_rt.a

AXV_BIN := $(BIN_DIR)/axv
AXFMT_BIN := $(BIN_DIR)/axfmt
AXLINT_BIN := $(BIN_DIR)/axlint
AXPM_BIN := $(BIN_DIR)/axpm
LSP_BIN := $(BIN_DIR)/axiovar-lsp

TEST_LEXER_BIN := $(BIN_DIR)/test_lexer
TEST_PARSER_BIN := $(BIN_DIR)/test_parser
TEST_SEMANTICS_BIN := $(BIN_DIR)/test_semantics
TEST_ARITH_BIN := $(BIN_DIR)/test_arithmetic
TEST_OWN_BIN := $(BIN_DIR)/test_ownership
TEST_RT_BIN := $(BIN_DIR)/test_runtime
TEST_STD_BIN := $(BIN_DIR)/test_stdlib
TEST_INT_BIN := $(BIN_DIR)/test_integration

ALL_BINS := $(AXV_BIN) $(AXFMT_BIN) $(AXLINT_BIN) $(AXPM_BIN) $(LSP_BIN)
ALL_TESTS := $(TEST_LEXER_BIN) $(TEST_PARSER_BIN) $(TEST_SEMANTICS_BIN) \
             $(TEST_ARITH_BIN) $(TEST_OWN_BIN) $(TEST_RT_BIN) $(TEST_STD_BIN) $(TEST_INT_BIN)

RT_LDFLAGS := -lpthread -lm -ldl

.PHONY: all clean test test-asan

all: $(COMPILER_LIB) $(RUNTIME_LIB) $(ALL_BINS)

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJ_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(COMPILER_LIB): $(LIB_OBJS)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(RUNTIME_LIB): $(RT_OBJS)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(AXV_BIN): compiler/driver/main.cpp $(COMPILER_LIB) $(RUNTIME_LIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $< $(COMPILER_LIB) -o $@

$(AXFMT_BIN): tools/axfmt/main.cpp $(COMPILER_LIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(AXLINT_BIN): tools/axlint/main.cpp $(COMPILER_LIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(AXPM_BIN): tools/axpm/main.cpp $(COMPILER_LIB) $(AXV_BIN)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $< $(COMPILER_LIB) -o $@

$(LSP_BIN): tools/lsp/main.cpp $(COMPILER_LIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_LEXER_BIN): tests/lexer/test_lexer.cpp $(COMPILER_LIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_PARSER_BIN): tests/parser/test_parser.cpp $(COMPILER_LIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_SEMANTICS_BIN): tests/semantics/test_semantics.cpp $(COMPILER_LIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_ARITH_BIN): tests/arithmetic/test_arithmetic.cpp $(COMPILER_LIB) $(RUNTIME_LIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $< $(COMPILER_LIB) $(RUNTIME_LIB) $(RT_LDFLAGS) -o $@

$(TEST_OWN_BIN): tests/ownership/test_ownership.cpp $(COMPILER_LIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_RT_BIN): tests/runtime/test_runtime.cpp $(RUNTIME_LIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $< $(RUNTIME_LIB) $(RT_LDFLAGS) -o $@

$(TEST_STD_BIN): tests/stdlib/test_stdlib.cpp $(RUNTIME_LIB) $(AXV_BIN)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $< $(RUNTIME_LIB) $(RT_LDFLAGS) -o $@

$(TEST_INT_BIN): tests/integration/test_integration.cpp $(ALL_BINS) $(RUNTIME_LIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $< -o $@

test: all $(ALL_TESTS)
	@echo "=== Running Lexer Tests ==="
	@$(TEST_LEXER_BIN)
	@echo "=== Running Parser Tests ==="
	@$(TEST_PARSER_BIN)
	@echo "=== Running Semantics Tests ==="
	@$(TEST_SEMANTICS_BIN)
	@echo "=== Running Arithmetic & Optimizer Differential Tests ==="
	@$(TEST_ARITH_BIN)
	@echo "=== Running Ownership & Borrow Tests ==="
	@$(TEST_OWN_BIN)
	@echo "=== Running Runtime Tests (alloc/101/utf8/vec/pthreads) ==="
	@$(TEST_RT_BIN)
	@echo "=== Running Stdlib Tests (core/math/fs/json/sqlite/time/ODR-003) ==="
	@$(TEST_STD_BIN)
	@echo "=== Running Full Integration Tests (C23 binaries/FFI/LLVM/tools/LSP) ==="
	@$(TEST_INT_BIN)
	@echo "=== Checking std/*.axv & examples/*.axv ==="
	@for f in std/*/*.axv examples/*.axv; do echo "Checking $$f"; $(AXV_BIN) check "$$f" || exit 1; done
	@echo "ALL AXIOVAR TEST SUITES PASSED"

test-asan: all
	@echo "=== Running Runtime & Arithmetic Tests with AddressSanitizer ==="
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) -fsanitize=address -fno-omit-frame-pointer -c runtime/axiovar_rt/rt_numeric.c -o $(OBJ_DIR)/rt_num_asan.o
	$(CC) $(CFLAGS) -fsanitize=address -fno-omit-frame-pointer -c runtime/axiovar_rt/rt_core.c -o $(OBJ_DIR)/rt_core_asan.o
	$(CC) $(CFLAGS) -fsanitize=address -fno-omit-frame-pointer -c runtime/axiovar_rt/rt_stdlib.c -o $(OBJ_DIR)/rt_std_asan.o
	$(CXX) $(CXXFLAGS) -fsanitize=address -fno-omit-frame-pointer tests/runtime/test_runtime.cpp $(OBJ_DIR)/rt_num_asan.o $(OBJ_DIR)/rt_core_asan.o $(OBJ_DIR)/rt_std_asan.o $(RT_LDFLAGS) -o $(BIN_DIR)/test_runtime_asan
	ASAN_OPTIONS=detect_leaks=0 $(BIN_DIR)/test_runtime_asan
	@echo "ASAN RUNTIME CHECK PASSED"

clean:
	rm -rf $(BUILD_DIR)
