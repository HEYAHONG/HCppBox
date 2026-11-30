cmake_minimum_required(VERSION 3.22.1)

project(handroid_htools_build LANGUAGES C CXX)

# 使用 test/htools 中的 htools 目标
if(NOT DEFINED HTOOLS_DIR)
    set(HTOOLS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../../htools")
endif()

add_subdirectory(${HTOOLS_DIR} htools)
