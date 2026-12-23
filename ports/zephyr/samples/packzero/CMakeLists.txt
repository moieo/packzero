cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(packzero_sample)

# The sample compiles the single packzero source directly, so it also works
# without registering the module in west.yml.
target_sources(app PRIVATE
    main.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/packzero.c)

target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
