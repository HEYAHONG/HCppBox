cmake_minimum_required(VERSION 3.24)
if(POLICY CMP0079 )
    cmake_policy(SET CMP0079 NEW)
endif()

#动态库需要位置无关代码
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

#htools默认使用纯C++模式构建HCppBox
if(NOT DEFINED HCPPBOX_USE_PURE_CPLUSPLUS)
    set(HCPPBOX_USE_PURE_CPLUSPLUS ON)
endif()

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../hbox hbox)


add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../hcppbox hcppbox)


add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../hrc hrc)


if(NOT DEFINED ENV{HTOOLS_USING_FREERTOS})
    set(HTOOLS_USING_FREERTOS OFF)
else()
    set(HTOOLS_USING_FREERTOS $ENV{HTOOLS_USING_FREERTOS})
endif()

if(${HTOOLS_USING_FREERTOS})

    add_library(FreeRTOSPort STATIC)

    if(WIN32 OR CYGWIN)
        target_include_directories(FreeRTOSPort PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS/)
        target_include_directories(FreeRTOSPort PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS/win32/)
        target_include_directories(FreeRTOSPort PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../../hbox/)
        target_include_directories(FreeRTOSPort PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../../hbox/cpp/)
        file(GLOB  FREERTOS_PORT_SOURCE FreeRTOS/win32/*.c FreeRTOS/win32/*.s)
        target_sources(FreeRTOSPort PRIVATE ${FREERTOS_PORT_SOURCE})
        target_link_libraries(FreeRTOSPort winmm)
    else()
        target_include_directories(FreeRTOSPort PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS/)
        target_include_directories(FreeRTOSPort PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS/posix/)
        target_include_directories(FreeRTOSPort PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../../hbox/)
        target_include_directories(FreeRTOSPort PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../../hbox/cpp/)
        file(GLOB  FREERTOS_PORT_SOURCE FreeRTOS/posix/*.c FreeRTOS/posix/*.s FreeRTOS/posix/utils/*.c)
        target_sources(FreeRTOSPort PRIVATE ${FREERTOS_PORT_SOURCE})
    endif()
    target_compile_definitions(FreeRTOSPort PUBLIC -DFREERTOS_KERNEL=1 )

    #HBox设置
    if(WIN32 OR CYGWIN)
        target_include_directories(HBox PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS/win32/)
    else()
        target_include_directories(HBox PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS/posix/)
    endif()
    target_include_directories(HBox PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS/)
    target_compile_definitions(HBox PUBLIC -DFREERTOS_KERNEL=1 )
    target_link_libraries(HBox FreeRTOSPort)

endif()

if(NOT DEFINED ENV{HTOOLS_USING_RVVM})
    set(HTOOLS_USING_RVVM OFF)
else()
    set(HTOOLS_USING_RVVM $ENV{HTOOLS_USING_RVVM})
endif()



if(${HTOOLS_USING_RVVM})

    #rvvm设置
    if (LINUX OR BSD OR CMAKE_SYSTEM_NAME STREQUAL "SunOS")
        check_library_exists(X11 XInitThreads ""  HAVE_X11)
        if(HAVE_X11)
            message(STATUS "X11:ON")
            set(USE_X11 ON)
        else()
            message(STATUS "X11:OFF")
            set(USE_X11 OFF)
        endif()
    endif()

    if (LINUX)
        check_library_exists(wayland-client wl_display_connect ""  HAVE_WAYLAND)
        if(HAVE_WAYLAND)
            message(STATUS "wayland:ON")
            set(USE_WAYLAND ON)
        else()
            message(STATUS "wayland:OFF")
            set(USE_WAYLAND OFF)
        endif()
    endif()
    add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/3rdparty/rvvm/ rvvm EXCLUDE_FROM_ALL)
    #默认不构建动态库
    set(BUILD_SHARED_LIBS OFF)

endif()

#递归收集目标依赖的静态库与外部链接库
function(htools_collect_link_libraries targetname)
    if(NOT TARGET ${targetname})
        return()
    endif()

    get_property(_visited GLOBAL PROPERTY HTOOLS_HCPPBOX_VISITED_TARGETS)
    if("${targetname}" IN_LIST _visited)
        return()
    endif()
    list(APPEND _visited "${targetname}")
    set_property(GLOBAL PROPERTY HTOOLS_HCPPBOX_VISITED_TARGETS "${_visited}")

    get_target_property(_type ${targetname} TYPE)
    if("${_type}" STREQUAL "STATIC_LIBRARY")
        get_property(_static_libs GLOBAL PROPERTY HTOOLS_HCPPBOX_STATIC_LIBS)
        list(APPEND _static_libs "${targetname}")
        set_property(GLOBAL PROPERTY HTOOLS_HCPPBOX_STATIC_LIBS "${_static_libs}")
    else()
        get_property(_external_libs GLOBAL PROPERTY HTOOLS_HCPPBOX_EXTERNAL_LIBS)
        list(APPEND _external_libs "${targetname}")
        set_property(GLOBAL PROPERTY HTOOLS_HCPPBOX_EXTERNAL_LIBS "${_external_libs}")
    endif()

    get_target_property(_deps ${targetname} INTERFACE_LINK_LIBRARIES)
    if(_deps)
        foreach(_dep IN LISTS _deps)
            if("${_dep}" MATCHES "^\\$<LINK_ONLY:(.+)>$")
                set(_dep "${CMAKE_MATCH_1}")
            endif()
            if(TARGET ${_dep})
                htools_collect_link_libraries(${_dep})
            elseif(NOT "${_dep}" MATCHES "^\\$<")
                get_property(_external_libs GLOBAL PROPERTY HTOOLS_HCPPBOX_EXTERNAL_LIBS)
                list(APPEND _external_libs "${_dep}")
                set_property(GLOBAL PROPERTY HTOOLS_HCPPBOX_EXTERNAL_LIBS "${_external_libs}")
            endif()
        endforeach()
    endif()
endfunction()

set_property(GLOBAL PROPERTY HTOOLS_HCPPBOX_VISITED_TARGETS "")
set_property(GLOBAL PROPERTY HTOOLS_HCPPBOX_STATIC_LIBS "")
set_property(GLOBAL PROPERTY HTOOLS_HCPPBOX_EXTERNAL_LIBS "")
htools_collect_link_libraries(HBox)
htools_collect_link_libraries(HCppBox)
get_property(HTOOLS_HCPPBOX_STATIC_LIBS GLOBAL PROPERTY HTOOLS_HCPPBOX_STATIC_LIBS)
get_property(HTOOLS_HCPPBOX_EXTERNAL_LIBS GLOBAL PROPERTY HTOOLS_HCPPBOX_EXTERNAL_LIBS)
if(HTOOLS_HCPPBOX_EXTERNAL_LIBS)
    list(REMOVE_DUPLICATES HTOOLS_HCPPBOX_EXTERNAL_LIBS)
endif()

#根据FreeRTOS配置确定动态库名称
if(${HTOOLS_USING_FREERTOS})
    set(HTOOLS_HCPPBOX_LIBRARY_NAME htools_hcppbox_freertos)
else()
    set(HTOOLS_HCPPBOX_LIBRARY_NAME htools_hcppbox)
endif()

#新增htools_hcppbox动态库，导出HBox与HCppBox静态库的所有符号
add_library(${HTOOLS_HCPPBOX_LIBRARY_NAME} SHARED ${CMAKE_CURRENT_SOURCE_DIR}/htools_hcppbox.cpp)
set_property(TARGET ${HTOOLS_HCPPBOX_LIBRARY_NAME} PROPERTY CXX_STANDARD 23)
set_property(TARGET ${HTOOLS_HCPPBOX_LIBRARY_NAME} PROPERTY C_STANDARD 23)

set(_htools_hcppbox_whole_archive_libs "")
foreach(_lib IN LISTS HTOOLS_HCPPBOX_STATIC_LIBS)
    list(APPEND _htools_hcppbox_whole_archive_libs "$<LINK_LIBRARY:WHOLE_ARCHIVE,${_lib}>")
endforeach()
target_link_libraries(${HTOOLS_HCPPBOX_LIBRARY_NAME} PRIVATE ${_htools_hcppbox_whole_archive_libs})
if(HTOOLS_HCPPBOX_EXTERNAL_LIBS)
    target_link_libraries(${HTOOLS_HCPPBOX_LIBRARY_NAME} INTERFACE ${HTOOLS_HCPPBOX_EXTERNAL_LIBS})
endif()

#传播HBox与HCppBox的头文件目录、宏定义
target_include_directories(${HTOOLS_HCPPBOX_LIBRARY_NAME} PUBLIC
    $<TARGET_PROPERTY:HBox,INTERFACE_INCLUDE_DIRECTORIES>
    $<TARGET_PROPERTY:HCppBox,INTERFACE_INCLUDE_DIRECTORIES>
    )
target_compile_definitions(${HTOOLS_HCPPBOX_LIBRARY_NAME} PUBLIC
    HBOX_ENABLE=1
    HCPPBOX_ENABLE=1
    $<TARGET_PROPERTY:HBox,INTERFACE_COMPILE_DEFINITIONS>
    $<TARGET_PROPERTY:HCppBox,INTERFACE_COMPILE_DEFINITIONS>
    )
target_compile_options(${HTOOLS_HCPPBOX_LIBRARY_NAME} PUBLIC
    $<TARGET_PROPERTY:HBox,INTERFACE_COMPILE_OPTIONS>
    $<TARGET_PROPERTY:HCppBox,INTERFACE_COMPILE_OPTIONS>
    )

#Windows下导出所有符号
if(WIN32)
    set_property(TARGET ${HTOOLS_HCPPBOX_LIBRARY_NAME} PROPERTY WINDOWS_EXPORT_ALL_SYMBOLS ON)
    if(NOT MSVC AND (MINGW OR CYGWIN))
        target_link_options(${HTOOLS_HCPPBOX_LIBRARY_NAME} PRIVATE "-Wl,--export-all-symbols")
    endif()
    if(MSVC)
        #WINDOWS_EXPORT_ALL_SYMBOLS只扫描目标自身的目标文件，
        #静态库中的符号需要生成.def文件后合并导出。
        get_filename_component(_htools_linker_dir "${CMAKE_LINKER}" DIRECTORY)
        find_program(HTOOLS_DUMPBIN NAMES dumpbin PATHS "${_htools_linker_dir}" NO_DEFAULT_PATH)
        if(NOT HTOOLS_DUMPBIN)
            find_program(HTOOLS_DUMPBIN NAMES dumpbin)
        endif()
        if(NOT HTOOLS_DUMPBIN)
            message(FATAL_ERROR "dumpbin is required to export symbols from static libraries on MSVC")
        endif()

        set(_htools_hcppbox_lib_files "")
        foreach(_lib IN LISTS HTOOLS_HCPPBOX_STATIC_LIBS)
            list(APPEND _htools_hcppbox_lib_files "$<TARGET_FILE:${_lib}>")
        endforeach()
        string(REPLACE ";" "|" _htools_hcppbox_libs_arg "${_htools_hcppbox_lib_files}")

        if(CMAKE_SIZEOF_VOID_P EQUAL 4)
            set(_htools_hcppbox_arch_bits 32)
        else()
            set(_htools_hcppbox_arch_bits 64)
        endif()
        set(HTOOLS_HCPPBOX_DEF ${CMAKE_CURRENT_BINARY_DIR}/${HTOOLS_HCPPBOX_LIBRARY_NAME}.def)
        add_custom_command(
            OUTPUT ${HTOOLS_HCPPBOX_DEF}
            COMMAND ${CMAKE_COMMAND}
                "-DDUMPBIN=${HTOOLS_DUMPBIN}"
                "-DOUTPUT=${HTOOLS_HCPPBOX_DEF}"
                "-DLIBS=${_htools_hcppbox_libs_arg}"
                "-DARCH_BITS=${_htools_hcppbox_arch_bits}"
                -P ${CMAKE_CURRENT_SOURCE_DIR}/htools_hcppbox_exports.cmake
            DEPENDS ${HTOOLS_HCPPBOX_STATIC_LIBS}
            VERBATIM
            )
        target_sources(${HTOOLS_HCPPBOX_LIBRARY_NAME} PRIVATE ${HTOOLS_HCPPBOX_DEF})
        add_dependencies(${HTOOLS_HCPPBOX_LIBRARY_NAME} ${HTOOLS_HCPPBOX_STATIC_LIBS})
    endif()
endif()

#Unix下安装后相对动态库目录查找动态库
if(UNIX AND NOT APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
    target_link_options(${HTOOLS_HCPPBOX_LIBRARY_NAME} INTERFACE "-Wl,-rpath,\$ORIGIN/../lib")
elseif(APPLE)
    target_link_options(${HTOOLS_HCPPBOX_LIBRARY_NAME} INTERFACE "-Wl,-rpath,@loader_path/../lib")
endif()

#安装到HTOOLS_INSTALL_DIR
include(GNUInstallDirs)
if(NOT DEFINED HTOOLS_INSTALL_DIR)
    if(DEFINED CMAKE_INSTALL_PREFIX AND NOT "${CMAKE_INSTALL_PREFIX}" STREQUAL "")
        set(HTOOLS_INSTALL_DIR ${CMAKE_INSTALL_PREFIX})
    else()
        set(HTOOLS_INSTALL_DIR ${CMAKE_BINARY_DIR}/htools)
    endif()
endif()
if(DEFINED HTOOLS_INSTALL_DIR)
    install(TARGETS ${HTOOLS_HCPPBOX_LIBRARY_NAME}
        RUNTIME DESTINATION ${HTOOLS_INSTALL_DIR}/bin
        LIBRARY DESTINATION ${HTOOLS_INSTALL_DIR}/lib
        ARCHIVE DESTINATION ${HTOOLS_INSTALL_DIR}/lib
        )
endif()

#子工具统一链接htools_hcppbox，FreeRTOS模式下映射到htools_hcppbox_freertos
if(NOT "${HTOOLS_HCPPBOX_LIBRARY_NAME}" STREQUAL "htools_hcppbox")
    add_library(htools_hcppbox ALIAS ${HTOOLS_HCPPBOX_LIBRARY_NAME})
endif()
