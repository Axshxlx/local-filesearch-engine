cmake_minimum_required(VERSION 3.20)
project(local_filesearch_engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The tokenizer uses ICU for NFKC.
find_package(ICU REQUIRED COMPONENTS uc)

# text module
add_library(tokenizer text/tokenizer.cpp)
target_include_directories(tokenizer PUBLIC text)
target_link_libraries(tokenizer PUBLIC ICU::uc)
target_compile_options(tokenizer PRIVATE -Wall -Wextra -Wpedantic)

# extract module (runs pdftotext, from poppler-utils)
add_library(extract extract/extract_pages.cpp)
target_include_directories(extract PUBLIC extract)
target_compile_options(extract PRIVATE -Wall -Wextra -Wpedantic)

# index module
add_library(index index/index.cpp)
target_include_directories(index PUBLIC index)
target_compile_options(index PRIVATE -Wall -Wextra -Wpedantic)

# rank module
add_library(rank rank/rank.cpp)
target_include_directories(rank PUBLIC rank)    
target_link_libraries(rank PUBLIC index)     
target_compile_options(rank PRIVATE -Wall -Wextra -Wpedantic)

# ignore file rules, used by cli
add_library(ignore ignore/ignore.cpp)
target_include_directories(ignore PUBLIC ignore)
target_compile_options(ignore PRIVATE -Wall -Wextra -Wpedantic)

# CLI
add_library(cli cli/cli.cpp)
target_include_directories(cli PUBLIC cli)
target_link_libraries(cli PUBLIC extract tokenizer index rank ignore)
target_compile_options(cli PRIVATE -Wall -Wextra -Wpedantic)

# Tests
include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()
include(GoogleTest)

add_executable(tokenizer_test tests/tokenizer_test.cpp)
target_link_libraries(tokenizer_test PRIVATE tokenizer GTest::gtest_main)
target_compile_options(tokenizer_test PRIVATE -Wall -Wextra -Wpedantic)
gtest_discover_tests(tokenizer_test)

add_executable(extract_test tests/extract_test.cpp)
target_link_libraries(extract_test PRIVATE extract GTest::gtest_main)
target_compile_options(extract_test PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(extract_test PRIVATE
    FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")

# The timeout turns a hang (a pipe nobody reads) into a failure.
gtest_discover_tests(extract_test PROPERTIES TIMEOUT 30)

add_executable(index_test tests/index_test.cpp)
target_link_libraries(index_test PRIVATE index GTest::gtest_main)
target_compile_options(index_test PRIVATE -Wall -Wextra -Wpedantic)
gtest_discover_tests(index_test)

add_executable(rank_test tests/rank_test.cpp)
target_link_libraries(rank_test PRIVATE rank GTest::gtest_main)
target_compile_options(rank_test PRIVATE -Wall -Wextra -Wpedantic)
gtest_discover_tests(rank_test)

add_executable(cli_test tests/cli_test.cpp)
target_link_libraries(cli_test PRIVATE cli GTest::gtest_main)
target_compile_options(cli_test PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(cli_test PRIVATE
    FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
gtest_discover_tests(cli_test PROPERTIES TIMEOUT 30)

add_executable(ignore_test tests/ignore_test.cpp)
target_link_libraries(ignore_test PRIVATE ignore GTest::gtest_main)
target_compile_options(ignore_test PRIVATE -Wall -Wextra -Wpedantic)
gtest_discover_tests(ignore_test PROPERTIES TIMEOUT 60)

add_executable(filesearch main.cpp)
target_link_libraries(filesearch PRIVATE cli)
