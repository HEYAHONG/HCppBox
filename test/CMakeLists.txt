
cmake_minimum_required(VERSION 3.21)

find_package(Git)

if(GIT_FOUND)
    message(STATUS "Git found:${GIT_EXECUTABLE}")
    execute_process(COMMAND ${GIT_EXECUTABLE} pull
        WORKING_DIRECTORY	${CMAKE_SOURCE_DIR})
    execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
        WORKING_DIRECTORY 	${CMAKE_SOURCE_DIR}
        OUTPUT_VARIABLE PROJECT_VERSION)
    message(STATUS "Project Version:${PROJECT_VERSION}")
endif()

project(test C CXX ASM)

#启用测试,使各组件通过add_test注册的测试可被ctest发现
enable_testing()

# 交叉编译时不使用 pkg-config 查找软件包：置空 PKG_CONFIG_EXECUTABLE 后，
# FindPkgConfig 不会搜索宿主机上的 pkg-config，pkg_check_modules() 均返回
# 未找到，避免把宿主机（native）的库误用于交叉编译目标。
if(CMAKE_CROSSCOMPILING)
    set(PKG_CONFIG_EXECUTABLE "" CACHE FILEPATH
        "pkg-config is disabled when cross compiling" FORCE)
    message(STATUS "Cross compiling: pkg-config is disabled")
endif()

add_compile_definitions(HRUNTIME_USING_SYMBOL_TABLE=1 )

if(CYGWIN OR MSYS)
    add_compile_definitions( _GNU_SOURCE=1 )
endif()

#设定HRC文件系统目录为fs
set(HRC_FS_ROOT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/fs/)

#hbox单元测试需要RC资源时使用test/fs
set(HBOX_UNITTEST_WITH_RC ON)

#包含库文件
add_subdirectory(../ HCppBox)

#非交叉编译时将hbox/hrc/hcppbox的测试执行目标加入all目标
#交叉编译时测试程序可能无法在宿主机运行,因此不将ctest执行加入all
#本地若希望“先构建、再单独并行跑ctest”，可设置 -DHBOX_UNITTEST_CTEST_IN_ALL=OFF 避免构建期重复执行测试。
if(NOT CMAKE_CROSSCOMPILING)
    if(NOT DEFINED HBOX_UNITTEST_CTEST_IN_ALL)
        set(HBOX_UNITTEST_CTEST_IN_ALL ON)
    endif()
    if(HBOX_UNITTEST_CTEST_IN_ALL)
        foreach(HBOX_UNITTEST_CTEST_TARGET hbox_ctest hrc_ctest hcppbox_ctest)
            if(TARGET ${HBOX_UNITTEST_CTEST_TARGET})
                set_target_properties(${HBOX_UNITTEST_CTEST_TARGET} PROPERTIES EXCLUDE_FROM_ALL FALSE)
            endif()
        endforeach()
    endif()
endif()

if(MSVC)
    add_compile_options(-utf-8 )
endif()

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/toolchain.cmake.in ${CMAKE_BINARY_DIR}/toolchain.cmake @ONLY)

if(NOT DEFINED TEST_INSTALL_DIR)
    set(TEST_INSTALL_DIR ${CMAKE_BINARY_DIR}/test)
endif()


file(GLOB TESTS *)
foreach(TEST ${TESTS})
    if(IS_DIRECTORY ${TEST})
        if(EXISTS "${TEST}/CMakeLists.txt")
            file(RELATIVE_PATH TESTNAME ${CMAKE_CURRENT_SOURCE_DIR}/ ${TEST})
            message(STATUS "Add Test ${TESTNAME}")
            add_subdirectory(${TEST})
            if(DEFINED TEST_INSTALL_DIR)
                install(    TARGETS ${TESTNAME}
                    RUNTIME DESTINATION ${TEST_INSTALL_DIR}/bin
                    LIBRARY DESTINATION ${TEST_INSTALL_DIR}/lib
                    ARCHIVE DESTINATION ${TEST_INSTALL_DIR}/lib
                    )
            endif()
        endif()
    endif()
endforeach()

if(NOT MSVC)

    if(NOT DEFINED SOFTPLC_INSTALL_DIR)
        set(SOFTPLC_INSTALL_DIR ${TEST_INSTALL_DIR}/SoftPLC)
    endif()

    include(${CMAKE_CURRENT_SOURCE_DIR}/../hbox/cmake/FindMATIEC.cmake)

    if(MATIEC_IEC2C_FOUND)

        file(GLOB SOFTPLCS SoftPLC/*)
        foreach(SOFTPLC ${SOFTPLCS})
            if(IS_DIRECTORY ${SOFTPLC})
                if(EXISTS "${SOFTPLC}/CMakeLists.txt")
                    file(RELATIVE_PATH SOFTPLCNAME ${CMAKE_CURRENT_SOURCE_DIR}/SoftPLC ${SOFTPLC})
                    message(STATUS "Add SoftPLC ${SOFTPLCNAME}")
                    add_custom_target(${SOFTPLCNAME}_softplc ALL  ${CMAKE_COMMAND} -E make_directory ${SOFTPLCNAME}-softplc  && ${CMAKE_COMMAND} -DCMAKE_TOOLCHAIN_FILE=${CMAKE_BINARY_DIR}/toolchain.cmake  -DSOFTPLC_INSTALL_DIR=${SOFTPLC_INSTALL_DIR}  -S ${SOFTPLC} -B ${SOFTPLCNAME}-softplc && ${CMAKE_COMMAND} --build ${SOFTPLCNAME}-softplc  -t install
                        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/
                        USES_TERMINAL)
                endif()
            endif()
        endforeach()

    endif()

endif()
