cmake_minimum_required(VERSION 3.20)
project(axiovar VERSION 0.3.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(axiovar_rt STATIC
    runtime/axiovar_rt/rt_numeric.c
    runtime/axiovar_rt/rt_core.c
    runtime/axiovar_rt/rt_stdlib.c
)
target_include_directories(axiovar_rt PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime/axiovar_rt
)
target_link_libraries(axiovar_rt PUBLIC pthread m dl)

add_library(axiovar_compiler STATIC
    compiler/source/source_manager.cpp
    compiler/diagnostics/diagnostic.cpp
    compiler/lexer/lexer.cpp
    compiler/ast/ast_printer.cpp
    compiler/parser/parser.cpp
    compiler/semantic/semantic.cpp
    compiler/ownership/ownership_checker.cpp
    compiler/ir/ir.cpp
    compiler/ir/ir_builder.cpp
    compiler/optimizer/optimizer.cpp
    compiler/modules/module_resolver.cpp
    compiler/packages/manifest.cpp
    backends/c23/c23_codegen.cpp
    backends/llvm/llvm_codegen.cpp
)
target_include_directories(axiovar_compiler PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/compiler
    ${CMAKE_CURRENT_SOURCE_DIR}/backends
)

add_executable(axv compiler/driver/main.cpp)
target_link_libraries(axv PRIVATE axiovar_compiler)

add_executable(axfmt tools/axfmt/main.cpp)
target_link_libraries(axfmt PRIVATE axiovar_compiler)

add_executable(axlint tools/axlint/main.cpp)
target_link_libraries(axlint PRIVATE axiovar_compiler)

add_executable(axpm tools/axpm/main.cpp)
target_link_libraries(axpm PRIVATE axiovar_compiler)

add_executable(axiovar-lsp tools/lsp/main.cpp)
target_link_libraries(axiovar-lsp PRIVATE axiovar_compiler)

enable_testing()

add_executable(test_lexer tests/lexer/test_lexer.cpp)
target_link_libraries(test_lexer PRIVATE axiovar_compiler)
add_test(NAME LexerTests COMMAND test_lexer)

add_executable(test_parser tests/parser/test_parser.cpp)
target_link_libraries(test_parser PRIVATE axiovar_compiler)
add_test(NAME ParserTests COMMAND test_parser)

add_executable(test_semantics tests/semantics/test_semantics.cpp)
target_link_libraries(test_semantics PRIVATE axiovar_compiler)
add_test(NAME SemanticsTests COMMAND test_semantics)

add_executable(test_arithmetic tests/arithmetic/test_arithmetic.cpp)
target_link_libraries(test_arithmetic PRIVATE axiovar_compiler axiovar_rt)
add_test(NAME ArithmeticTests COMMAND test_arithmetic)

add_executable(test_ownership tests/ownership/test_ownership.cpp)
target_link_libraries(test_ownership PRIVATE axiovar_compiler)
add_test(NAME OwnershipTests COMMAND test_ownership)

add_executable(test_runtime tests/runtime/test_runtime.cpp)
target_link_libraries(test_runtime PRIVATE axiovar_rt)
add_test(NAME RuntimeTests COMMAND test_runtime)

add_executable(test_stdlib tests/stdlib/test_stdlib.cpp)
target_link_libraries(test_stdlib PRIVATE axiovar_rt)
add_test(NAME StdlibTests COMMAND test_stdlib)

add_executable(test_integration tests/integration/test_integration.cpp)
add_test(NAME IntegrationTests COMMAND test_integration WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
