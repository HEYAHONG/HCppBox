cmake_minimum_required(VERSION 3.20)
set(PROJECT_NAME imageresourcegenerate)
project(${PROJECT_NAME}
    VERSION 1.0.0.0
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD 99)
if(WIN32)
    if(MSVC)
        add_compile_options(-utf-8)
    endif()
endif()

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../../common/3rdparty/astyle/ ${CMAKE_CURRENT_SOURCE_DIR}/ )
file(GLOB C_CXX_FILES *.h *.cpp *.c *.hpp *.cxx
    ../../common/3rdparty/astyle/ASBeautifier.cpp
    ../../common/3rdparty/astyle/ASEnhancer.cpp
    ../../common/3rdparty/astyle/ASFormatter.cpp
    ../../common/3rdparty/astyle/ASLocalizer.cpp
    ../../common/3rdparty/astyle/ASResource.cpp
    )
add_executable(${PROJECT_NAME}  ${C_CXX_FILES})
#添加线程库
find_package(Threads REQUIRED)
target_link_libraries(${PROJECT_NAME}  ${CMAKE_THREAD_LIBS_INIT})

#设定HCppBox使用纯C++
set(HCPPBOX_USE_PURE_CPLUSPLUS ON)

#设定HRC文件系统目录为fs
set(HRC_FS_ROOT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/fs/)
#添加HCppBox
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../common/  common)
#启用HCppBox、HRC
target_link_libraries(${PROJECT_NAME} htools_hcppbox)
hrc_enable(${PROJECT_NAME})

include(FindPkgConfig)
#添加OpenCV
find_package( OpenCV REQUIRED )
include_directories( ${OpenCV_INCLUDE_DIRS} )
target_link_libraries( ${PROJECT_NAME} ${OpenCV_LIBS} )

include(GNUInstallDirs)
if(NOT DEFINED HTOOLS_INSTALL_DIR)
    set(HTOOLS_INSTALL_DIR ${CMAKE_INSTALL_PREFIX})
endif()
if(DEFINED HTOOLS_INSTALL_DIR)
    install(TARGETS ${PROJECT_NAME}
        RUNTIME DESTINATION ${HTOOLS_INSTALL_DIR}/bin
        LIBRARY DESTINATION ${HTOOLS_INSTALL_DIR}/lib
        ARCHIVE DESTINATION ${HTOOLS_INSTALL_DIR}/lib
        )
endif()

