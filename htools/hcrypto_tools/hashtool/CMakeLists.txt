cmake_minimum_required(VERSION 3.20)
set(PROJECT_NAME hashtool)
project(${PROJECT_NAME}
    VERSION 1.0.0.0
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_C_STANDARD 99)

if(WIN32)
    if(MSVC)
        add_compile_options(-utf-8)
    endif()
endif()


#添加线程库
find_package(Threads REQUIRED)

#设定HCppBox使用纯C++
set(HCPPBOX_USE_PURE_CPLUSPLUS ON)

#设定HRC文件系统目录为fs
set(HRC_FS_ROOT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/fs/)
#添加HCppBox
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../common/  common)

#hmd4sum
add_executable(hmd4sum  hmd4sum.cpp)
target_link_libraries(hmd4sum htools_hcppbox)
hrc_enable(hmd4sum)
target_link_libraries(hmd4sum  ${CMAKE_THREAD_LIBS_INIT})

#hmd5sum
add_executable(hmd5sum  hmd5sum.cpp)
target_link_libraries(hmd5sum htools_hcppbox)
hrc_enable(hmd5sum)
target_link_libraries(hmd5sum  ${CMAKE_THREAD_LIBS_INIT})

#hsha1sum
add_executable(hsha1sum  hsha1sum.cpp)
target_link_libraries(hsha1sum htools_hcppbox)
hrc_enable(hsha1sum)
target_link_libraries(hsha1sum  ${CMAKE_THREAD_LIBS_INIT})

#hsha224sum
add_executable(hsha224sum  hsha224sum.cpp)
target_link_libraries(hsha224sum htools_hcppbox)
hrc_enable(hsha224sum)
target_link_libraries(hsha224sum  ${CMAKE_THREAD_LIBS_INIT})

#hsha256sum
add_executable(hsha256sum  hsha256sum.cpp)
target_link_libraries(hsha256sum htools_hcppbox)
hrc_enable(hsha256sum)
target_link_libraries(hsha256sum  ${CMAKE_THREAD_LIBS_INIT})

#hsha384sum
add_executable(hsha384sum  hsha384sum.cpp)
target_link_libraries(hsha384sum htools_hcppbox)
hrc_enable(hsha384sum)
target_link_libraries(hsha384sum  ${CMAKE_THREAD_LIBS_INIT})

#hsha512sum
add_executable(hsha512sum  hsha512sum.cpp)
target_link_libraries(hsha512sum htools_hcppbox)
hrc_enable(hsha512sum)
target_link_libraries(hsha512sum  ${CMAKE_THREAD_LIBS_INIT})

#hsha3sum224
add_executable(hsha3sum224  hsha3sum224.cpp)
target_link_libraries(hsha3sum224 htools_hcppbox)
hrc_enable(hsha3sum224)
target_link_libraries(hsha3sum224  ${CMAKE_THREAD_LIBS_INIT})

#hsha3sum256
add_executable(hsha3sum256  hsha3sum256.cpp)
target_link_libraries(hsha3sum256 htools_hcppbox)
hrc_enable(hsha3sum256)
target_link_libraries(hsha3sum256  ${CMAKE_THREAD_LIBS_INIT})

#hsha3sum384
add_executable(hsha3sum384  hsha3sum384.cpp)
target_link_libraries(hsha3sum384 htools_hcppbox)
hrc_enable(hsha3sum384)
target_link_libraries(hsha3sum384  ${CMAKE_THREAD_LIBS_INIT})

#hsha3sum512
add_executable(hsha3sum512  hsha3sum512.cpp)
target_link_libraries(hsha3sum512 htools_hcppbox)
hrc_enable(hsha3sum512)
target_link_libraries(hsha3sum512  ${CMAKE_THREAD_LIBS_INIT})

#hripemd160sum
add_executable(hripemd160sum  hripemd160sum.cpp)
target_link_libraries(hripemd160sum htools_hcppbox)
hrc_enable(hripemd160sum)
target_link_libraries(hripemd160sum  ${CMAKE_THREAD_LIBS_INIT})

#hsm3sum
add_executable(hsm3sum  hsm3sum.cpp)
target_link_libraries(hsm3sum htools_hcppbox)
hrc_enable(hsm3sum)
target_link_libraries(hsm3sum  ${CMAKE_THREAD_LIBS_INIT})



#hsha256_192sum
add_executable(hsha256_192sum  hsha256_192sum.cpp)
target_link_libraries(hsha256_192sum htools_hcppbox)
hrc_enable(hsha256_192sum)
target_link_libraries(hsha256_192sum  ${CMAKE_THREAD_LIBS_INIT})

#hsha512_224sum
add_executable(hsha512_224sum  hsha512_224sum.cpp)
target_link_libraries(hsha512_224sum htools_hcppbox)
hrc_enable(hsha512_224sum)
target_link_libraries(hsha512_224sum  ${CMAKE_THREAD_LIBS_INIT})

#hsha512_256sum
add_executable(hsha512_256sum  hsha512_256sum.cpp)
target_link_libraries(hsha512_256sum htools_hcppbox)
hrc_enable(hsha512_256sum)
target_link_libraries(hsha512_256sum  ${CMAKE_THREAD_LIBS_INIT})

#hmd5sha1sum
add_executable(hmd5sha1sum  hmd5sha1sum.cpp)
target_link_libraries(hmd5sha1sum htools_hcppbox)
hrc_enable(hmd5sha1sum)
target_link_libraries(hmd5sha1sum  ${CMAKE_THREAD_LIBS_INIT})

#hblake2b512sum
add_executable(hblake2b512sum  hblake2b512sum.cpp)
target_link_libraries(hblake2b512sum htools_hcppbox)
hrc_enable(hblake2b512sum)
target_link_libraries(hblake2b512sum  ${CMAKE_THREAD_LIBS_INIT})

#hblake2s256sum
add_executable(hblake2s256sum  hblake2s256sum.cpp)
target_link_libraries(hblake2s256sum htools_hcppbox)
hrc_enable(hblake2s256sum)
target_link_libraries(hblake2s256sum  ${CMAKE_THREAD_LIBS_INIT})

#hcksum
add_executable(hcksum  hcksum.cpp)
target_link_libraries(hcksum htools_hcppbox)
hrc_enable(hcksum)
target_link_libraries(hcksum  ${CMAKE_THREAD_LIBS_INIT})

include(GNUInstallDirs)
if(NOT DEFINED HTOOLS_INSTALL_DIR)
    set(HTOOLS_INSTALL_DIR ${CMAKE_INSTALL_PREFIX})
endif()
if(DEFINED HTOOLS_INSTALL_DIR)
    install(TARGETS hmd4sum hmd5sum hsha1sum  hsha224sum hsha256sum hsha384sum hsha512sum hsha512_224sum hsha512_256sum hsha256_192sum hmd5sha1sum hblake2b512sum hblake2s256sum hsha3sum224 hsha3sum256 hsha3sum384 hsha3sum512 hripemd160sum hsm3sum hcksum
        RUNTIME DESTINATION ${HTOOLS_INSTALL_DIR}/bin
        LIBRARY DESTINATION ${HTOOLS_INSTALL_DIR}/lib
        ARCHIVE DESTINATION ${HTOOLS_INSTALL_DIR}/lib
        )
endif()
