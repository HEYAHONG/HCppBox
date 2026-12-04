cmake_minimum_required(VERSION 3.16)

# hbox 单元测试
#
# 目录结构按照 hbox 原组件目录结构组织,每个组件(子组件)一个 C/C++ 测试源文件。
# 每个测试源文件均生成一个独立的测试可执行文件,并通过 add_test 注册一个测试。

# 辅助源文件:由测试源文件引用,不单独作为测试可执行文件。
set(HBOX_UNITTEST_SUPPORT_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/hruntime/hstacklesscoroutine/stacklesscoroutine_c.c
    ${CMAKE_CURRENT_SOURCE_DIR}/hruntime/hstacklesscoroutine/stacklesscoroutine_cpp.cpp
)

# 收集所有测试源文件
file(GLOB_RECURSE HBOX_UNITTEST_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
)
if(HBOX_UNITTEST_SUPPORT_FILES)
    list(REMOVE_ITEM HBOX_UNITTEST_SOURCES ${HBOX_UNITTEST_SUPPORT_FILES})
endif()

# 带第三方依赖的测试:依赖不存在时仅移除对应测试,不能影响其余测试编译。
# htls互操作测试依赖OpenSSL与Threads
find_package(OpenSSL QUIET)
find_package(Threads QUIET)
if(NOT (OPENSSL_FOUND AND Threads_FOUND))
    message(STATUS "htls_test disabled: OpenSSL or Threads not found")
    list(REMOVE_ITEM HBOX_UNITTEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/hnet/htls_test.cpp)
endif()

# 记录所有单元测试目标
set(HBOX_UNITTEST_TARGETS "")

foreach(HBOX_UNITTEST_SOURCE ${HBOX_UNITTEST_SOURCES})
    # 以源文件名(不含扩展名)作为测试目标名,如 hmemoryheap_test
    get_filename_component(HBOX_UNITTEST_TARGET ${HBOX_UNITTEST_SOURCE} NAME_WE)

    add_executable(${HBOX_UNITTEST_TARGET} ${HBOX_UNITTEST_SOURCE})

    # 设置C/C++标准
    set_property(TARGET ${HBOX_UNITTEST_TARGET} PROPERTY CXX_STANDARD 23)
    set_property(TARGET ${HBOX_UNITTEST_TARGET} PROPERTY C_STANDARD 23)

    # 启用HBox
    hbox_enable(${HBOX_UNITTEST_TARGET})

    # htls互操作测试链接OpenSSL
    if(HBOX_UNITTEST_TARGET STREQUAL "htls_test")
        target_link_libraries(${HBOX_UNITTEST_TARGET} OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
        if(WIN32)
            target_link_libraries(${HBOX_UNITTEST_TARGET} ws2_32)
        endif()
    endif()

    # 需要RC资源的测试链接hrc(使用test/fs中的资源)
    if(HBOX_UNITTEST_WITH_RC AND (HBOX_UNITTEST_TARGET STREQUAL "hasn1_test" OR HBOX_UNITTEST_TARGET STREQUAL "hasn1_file_pem_test" OR HBOX_UNITTEST_TARGET STREQUAL "hrsa_test" OR HBOX_UNITTEST_TARGET STREQUAL "mcs_51_test"))
        target_link_libraries(${HBOX_UNITTEST_TARGET} RC)
        target_include_directories(${HBOX_UNITTEST_TARGET} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../hrc)
        target_compile_definitions(${HBOX_UNITTEST_TARGET} PRIVATE HBOX_UNITTEST_WITH_RC=1)
    endif()

    # 无栈协程测试需要额外的辅助源文件
    if(HBOX_UNITTEST_TARGET STREQUAL "hstacklesscoroutine_test")
        target_sources(${HBOX_UNITTEST_TARGET} PRIVATE ${HBOX_UNITTEST_SUPPORT_FILES})
    endif()

    # 每个组件单独注册一个测试
    add_test(NAME ${HBOX_UNITTEST_TARGET} COMMAND ${HBOX_UNITTEST_TARGET})

    list(APPEND HBOX_UNITTEST_TARGETS ${HBOX_UNITTEST_TARGET})
endforeach()

# hbox_ctest目标:构建并运行所有单元测试
add_custom_target(hbox_ctest
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    DEPENDS ${HBOX_UNITTEST_TARGETS}
    USES_TERMINAL
)
