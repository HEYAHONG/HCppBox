cmake_minimum_required(VERSION 3.24)
if(POLICY CMP0079 )
    cmake_policy(SET CMP0079 NEW)
endif()

#允许通过命令行显式关闭动态库，例如-DHTOOLS_USE_SHARED_LIBRARIES=OFF
option(HTOOLS_USE_SHARED_LIBRARIES "Use shared libraries for htools_* when supported" ON)
message(STATUS "htools use shared libraries: ${HTOOLS_USE_SHARED_LIBRARIES}")

#检测目标平台是否支持动态库，不支持时回退为静态库且不安装
get_property(HTOOLS_TARGET_SUPPORTS_SHARED_LIBS GLOBAL PROPERTY TARGET_SUPPORTS_SHARED_LIBS)
if(NOT DEFINED HTOOLS_TARGET_SUPPORTS_SHARED_LIBS OR "${HTOOLS_TARGET_SUPPORTS_SHARED_LIBS}" STREQUAL "")
    set(HTOOLS_TARGET_SUPPORTS_SHARED_LIBS ON)
endif()
if("${CMAKE_SYSTEM_NAME}" STREQUAL "Emscripten" OR "${CMAKE_SYSTEM_NAME}" STREQUAL "Generic")
    set(HTOOLS_TARGET_SUPPORTS_SHARED_LIBS OFF)
endif()
if(DEFINED CMAKE_EXECUTABLE_FORMAT)
    string(TOUPPER "${CMAKE_EXECUTABLE_FORMAT}" _htools_executable_format_upper)
    if(_htools_executable_format_upper MATCHES "FLAT|WASM")
        set(HTOOLS_TARGET_SUPPORTS_SHARED_LIBS OFF)
    endif()
    unset(_htools_executable_format_upper)
endif()
if(NOT HTOOLS_USE_SHARED_LIBRARIES)
    set(HTOOLS_TARGET_SUPPORTS_SHARED_LIBS OFF)
endif()
if(HTOOLS_TARGET_SUPPORTS_SHARED_LIBS)
    set(HTOOLS_LIBRARY_TYPE SHARED)
    #动态库需要位置无关代码
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
else()
    set(HTOOLS_LIBRARY_TYPE STATIC)
    set(CMAKE_POSITION_INDEPENDENT_CODE OFF)
endif()
message(STATUS "htools library type: ${HTOOLS_LIBRARY_TYPE}")

add_compile_definitions(HRUNTIME_USING_SYMBOL_TABLE=1 )

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../hbox hbox)


add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../hcppbox hcppbox)

#hcppbox中SDL的导入目标仅在hcppbox目录可见，在common中重新检测供动态库链接使用
if(NOT DEFINED HCPPBOX_USE_PURE_CPLUSPLUS AND NOT DEFINED ENV{HCPPBOX_USE_PURE_CPLUSPLUS})
    include(FindPkgConfig)
    if(PKG_CONFIG_FOUND)
        pkg_check_modules(HTOOLS_SDL IMPORTED_TARGET sdl)
        pkg_check_modules(HTOOLS_SDL2 IMPORTED_TARGET sdl2)
        pkg_check_modules(HTOOLS_SDL3 IMPORTED_TARGET sdl3)
    endif()
endif()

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
            foreach(_sdl IN ITEMS SDL SDL2 SDL3)
                if("${_dep}" STREQUAL "PkgConfig::${_sdl}" AND TARGET PkgConfig::HTOOLS_${_sdl})
                    set(_dep "PkgConfig::HTOOLS_${_sdl}")
                    break()
                endif()
            endforeach()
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

#递归将目标及其依赖的编译属性应用到目标
function(htools_apply_target_compile_properties dst src)
    if(NOT TARGET ${src})
        return()
    endif()
    get_property(_visited GLOBAL PROPERTY HTOOLS_HCPPBOX_COMPILE_VISITED_TARGETS)
    if("${src}" IN_LIST _visited)
        return()
    endif()
    list(APPEND _visited "${src}")
    set_property(GLOBAL PROPERTY HTOOLS_HCPPBOX_COMPILE_VISITED_TARGETS "${_visited}")

    foreach(_prop INCLUDE_DIRECTORIES INTERFACE_INCLUDE_DIRECTORIES)
        get_target_property(_values ${src} ${_prop})
        if(_values)
            target_include_directories(${dst} PRIVATE ${_values})
        endif()
    endforeach()
    foreach(_prop COMPILE_DEFINITIONS INTERFACE_COMPILE_DEFINITIONS)
        get_target_property(_values ${src} ${_prop})
        if(_values)
            target_compile_definitions(${dst} PRIVATE ${_values})
        endif()
    endforeach()
    foreach(_prop COMPILE_OPTIONS INTERFACE_COMPILE_OPTIONS)
        get_target_property(_values ${src} ${_prop})
        if(_values)
            target_compile_options(${dst} PRIVATE ${_values})
        endif()
    endforeach()

    #复制目标所在目录上的宏定义、头文件目录及编译选项(如SDL相关宏定义)
    get_target_property(_src_dir ${src} SOURCE_DIR)
    if(_src_dir)
        get_directory_property(_dir_defs DIRECTORY "${_src_dir}" COMPILE_DEFINITIONS)
        if(_dir_defs)
            target_compile_definitions(${dst} PRIVATE ${_dir_defs})
        endif()
        get_directory_property(_dir_includes DIRECTORY "${_src_dir}" INCLUDE_DIRECTORIES)
        if(_dir_includes)
            target_include_directories(${dst} PRIVATE ${_dir_includes})
        endif()
        get_directory_property(_dir_options DIRECTORY "${_src_dir}" COMPILE_OPTIONS)
        if(_dir_options)
            target_compile_options(${dst} PRIVATE ${_dir_options})
        endif()
    endif()

    get_target_property(_deps ${src} INTERFACE_LINK_LIBRARIES)
    if(_deps)
        foreach(_dep IN LISTS _deps)
            if("${_dep}" MATCHES "^\\$<LINK_ONLY:(.+)>$")
                set(_dep "${CMAKE_MATCH_1}")
            endif()
            foreach(_sdl IN ITEMS SDL SDL2 SDL3)
                if("${_dep}" STREQUAL "PkgConfig::${_sdl}" AND TARGET PkgConfig::HTOOLS_${_sdl})
                    set(_dep "PkgConfig::HTOOLS_${_sdl}")
                    break()
                endif()
            endforeach()
            if(TARGET ${_dep})
                htools_apply_target_compile_properties(${dst} ${_dep})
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

#将静态库源文件编译为对象库，使动态库目标自身包含全部符号，
#Windows(MSVC)可由CMake自动生成导出表，无需维护额外.def文件。
set(_htools_hcppbox_object_libraries "")
foreach(_lib IN LISTS HTOOLS_HCPPBOX_STATIC_LIBS)
    set(_obj_target htools_hcppbox_obj_${_lib})
    add_library(${_obj_target} OBJECT)
    get_target_property(_lib_sources ${_lib} SOURCES)
    target_sources(${_obj_target} PRIVATE ${_lib_sources})
    set_property(GLOBAL PROPERTY HTOOLS_HCPPBOX_COMPILE_VISITED_TARGETS "")
    htools_apply_target_compile_properties(${_obj_target} ${_lib})
    get_target_property(_cxx_std ${_lib} CXX_STANDARD)
    if(_cxx_std)
        set_property(TARGET ${_obj_target} PROPERTY CXX_STANDARD ${_cxx_std})
    endif()
    get_target_property(_c_std ${_lib} C_STANDARD)
    if(_c_std)
        set_property(TARGET ${_obj_target} PROPERTY C_STANDARD ${_c_std})
    endif()
    get_target_property(_cxx_ext ${_lib} CXX_EXTENSIONS)
    if(NOT "${_cxx_ext}" STREQUAL "_cxx_ext-NOTFOUND" AND NOT "${_cxx_ext}" STREQUAL "")
        set_property(TARGET ${_obj_target} PROPERTY CXX_EXTENSIONS ${_cxx_ext})
    endif()
    get_target_property(_c_ext ${_lib} C_EXTENSIONS)
    if(NOT "${_c_ext}" STREQUAL "_c_ext-NOTFOUND" AND NOT "${_c_ext}" STREQUAL "")
        set_property(TARGET ${_obj_target} PROPERTY C_EXTENSIONS ${_c_ext})
    endif()
    list(APPEND _htools_hcppbox_object_libraries "$<TARGET_OBJECTS:${_obj_target}>")
endforeach()

#新增htools_hcppbox动态库(不支持动态库时为静态库)，导出HBox与HCppBox静态库的所有符号
add_library(${HTOOLS_HCPPBOX_LIBRARY_NAME} ${HTOOLS_LIBRARY_TYPE}
    ${CMAKE_CURRENT_SOURCE_DIR}/htools_hcppbox.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/hcppbox_sdl1_patch.c
    ${_htools_hcppbox_object_libraries}
    )
set_property(TARGET ${HTOOLS_HCPPBOX_LIBRARY_NAME} PROPERTY CXX_STANDARD 23)
set_property(TARGET ${HTOOLS_HCPPBOX_LIBRARY_NAME} PROPERTY C_STANDARD 23)
if(HTOOLS_HCPPBOX_EXTERNAL_LIBS)
    target_link_libraries(${HTOOLS_HCPPBOX_LIBRARY_NAME} PUBLIC ${HTOOLS_HCPPBOX_EXTERNAL_LIBS})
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

if(HTOOLS_LIBRARY_TYPE STREQUAL "SHARED")
    #Windows下导出所有符号
    if(WIN32)
        set_property(TARGET ${HTOOLS_HCPPBOX_LIBRARY_NAME} PROPERTY WINDOWS_EXPORT_ALL_SYMBOLS ON)
        if(NOT MSVC AND (MINGW OR CYGWIN))
            target_link_options(${HTOOLS_HCPPBOX_LIBRARY_NAME} PRIVATE "-Wl,--export-all-symbols")
        endif()
    endif()

    #Unix下安装后相对动态库目录查找动态库
    if(UNIX AND NOT APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
        target_link_options(${HTOOLS_HCPPBOX_LIBRARY_NAME} INTERFACE "-Wl,-rpath,\$ORIGIN/../lib")
    elseif(APPLE)
        target_link_options(${HTOOLS_HCPPBOX_LIBRARY_NAME} INTERFACE "-Wl,-rpath,@loader_path/../lib")
    endif()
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
if(HTOOLS_LIBRARY_TYPE STREQUAL "SHARED" AND DEFINED HTOOLS_INSTALL_DIR)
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

#有特殊宏定义的独立组件保持原有静态库，仅将其对HBox的依赖改为htools_hcppbox，
#避免不同宏定义下生成的动态库相互覆盖。
set(HTOOLS_HSTANDALONE_STATIC_COMPONENTS hopenblt)
foreach(_component IN LISTS HTOOLS_HSTANDALONE_STATIC_COMPONENTS)
    if(TARGET ${_component})
        foreach(_prop LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
            get_target_property(_libs ${_component} ${_prop})
            if(_libs)
                list(REMOVE_ITEM _libs HBox)
                list(APPEND _libs ${HTOOLS_HCPPBOX_LIBRARY_NAME})
                list(REMOVE_DUPLICATES _libs)
                set_property(TARGET ${_component} PROPERTY ${_prop} "${_libs}")
            endif()
        endforeach()
    endif()
endforeach()

#将hstandalone独立组件动态化为htools_[独立组件名]，并依赖htools_hcppbox
set(HTOOLS_HSTANDALONE_COMPONENTS hsunriseandsunset hsoftplc hflashdb hsimplegui)
foreach(_component IN LISTS HTOOLS_HSTANDALONE_COMPONENTS)
    if(TARGET ${_component})
        get_target_property(_component_sources ${_component} SOURCES)
        if(_component_sources)
            add_library(htools_${_component} ${HTOOLS_LIBRARY_TYPE} ${_component_sources})
            set_property(TARGET htools_${_component} PROPERTY C_STANDARD 99)
            if(HTOOLS_LIBRARY_TYPE STREQUAL "SHARED")
                set_property(TARGET htools_${_component} PROPERTY POSITION_INDEPENDENT_CODE ON)
            endif()

            get_target_property(_component_includes ${_component} INTERFACE_INCLUDE_DIRECTORIES)
            if(_component_includes)
                target_include_directories(htools_${_component} PUBLIC ${_component_includes})
            endif()
            get_target_property(_component_defs ${_component} INTERFACE_COMPILE_DEFINITIONS)
            if(_component_defs)
                target_compile_definitions(htools_${_component} PUBLIC ${_component_defs})
            endif()
            get_target_property(_component_opts ${_component} INTERFACE_COMPILE_OPTIONS)
            if(_component_opts)
                target_compile_options(htools_${_component} PUBLIC ${_component_opts})
            endif()

            target_link_libraries(htools_${_component} PUBLIC htools_hcppbox)

            if(HTOOLS_LIBRARY_TYPE STREQUAL "SHARED")
                if(WIN32)
                    set_property(TARGET htools_${_component} PROPERTY WINDOWS_EXPORT_ALL_SYMBOLS ON)
                    if(NOT MSVC AND (MINGW OR CYGWIN))
                        target_link_options(htools_${_component} PRIVATE "-Wl,--export-all-symbols")
                    endif()
                endif()

                if(UNIX AND NOT APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
                    target_link_options(htools_${_component} PRIVATE "-Wl,-rpath,\$ORIGIN")
                elseif(APPLE)
                    target_link_options(htools_${_component} PRIVATE "-Wl,-rpath,@loader_path")
                endif()
            endif()

            if(HTOOLS_LIBRARY_TYPE STREQUAL "SHARED" AND DEFINED HTOOLS_INSTALL_DIR)
                install(TARGETS htools_${_component}
                    RUNTIME DESTINATION ${HTOOLS_INSTALL_DIR}/bin
                    LIBRARY DESTINATION ${HTOOLS_INSTALL_DIR}/lib
                    ARCHIVE DESTINATION ${HTOOLS_INSTALL_DIR}/lib
                    )
            endif()
        endif()
    endif()
endforeach()
