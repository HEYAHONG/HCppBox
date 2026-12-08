cmake_minimum_required(VERSION 3.16)

# hrc 单元测试
#
# 目录结构按照 hrc 原组件目录组织,每个组件(子组件)一个 C/C++ 测试源文件。
# 每个测试源文件均生成一个独立的测试可执行文件,并通过 add_test 注册一个测试。

# 辅助源文件:由测试源文件引用,不单独作为测试可执行文件。
set(HRC_UNITTEST_SUPPORT_FILES "")

file(GLOB_RECURSE HRC_UNITTEST_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
)
if(HRC_UNITTEST_SUPPORT_FILES)
    list(REMOVE_ITEM HRC_UNITTEST_SOURCES ${HRC_UNITTEST_SUPPORT_FILES})
endif()

set(HRC_UNITTEST_TARGETS "")

foreach(HRC_UNITTEST_SOURCE ${HRC_UNITTEST_SOURCES})
    get_filename_component(HRC_UNITTEST_TARGET ${HRC_UNITTEST_SOURCE} NAME_WE)

    add_executable(${HRC_UNITTEST_TARGET} ${HRC_UNITTEST_SOURCE})

    set_property(TARGET ${HRC_UNITTEST_TARGET} PROPERTY CXX_STANDARD 23)
    set_property(TARGET ${HRC_UNITTEST_TARGET} PROPERTY C_STANDARD 23)

    hrc_enable(${HRC_UNITTEST_TARGET})

    add_test(NAME ${HRC_UNITTEST_TARGET} COMMAND ${HRC_UNITTEST_TARGET})

    list(APPEND HRC_UNITTEST_TARGETS ${HRC_UNITTEST_TARGET})
endforeach()

# 多配置生成器(Visual Studio/Xcode/Ninja Multi-Config)下 ctest 必须显式指定配置
set(HRC_UNITTEST_CTEST_CONFIG_ARGS)
if(CMAKE_CONFIGURATION_TYPES)
    set(HRC_UNITTEST_CTEST_CONFIG_ARGS -C $<CONFIG>)
endif()

# hrc_ctest目标:构建并运行所有单元测试
add_custom_target(hrc_ctest
    COMMAND ${CMAKE_CTEST_COMMAND} ${HRC_UNITTEST_CTEST_CONFIG_ARGS} --output-on-failure
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    DEPENDS ${HRC_UNITTEST_TARGETS}
    USES_TERMINAL
)
