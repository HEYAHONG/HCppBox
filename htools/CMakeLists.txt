
if(NOT DEFINED HTOOLS_INSTALL_DIR)
    set(HTOOLS_INSTALL_DIR ${CMAKE_BINARY_DIR}/htools)
endif()

include(${CMAKE_CURRENT_LIST_DIR}/common/CheckExternalLibrariesAndTools.cmake)


add_subdirectory(hgui_tools)

add_subdirectory(hnet_tools)

add_subdirectory(hcrypto_tools)

add_subdirectory(hsimulator_tools)

add_subdirectory(hsoftplc_tools)

add_subdirectory(hmisc_tools)

if(DEFINED ENV{HTOOLS_ANDROID_SKIP_3RDPARTY})
    message(STATUS "Disable 3rdparty_tools (HTOOLS_ANDROID_SKIP_3RDPARTY)")
    set(HTOOLS_3RDPARTY_TARGET "")
else()
    add_subdirectory(3rdparty_tools)
    set(HTOOLS_3RDPARTY_TARGET 3rdparty_tools)
endif()

add_custom_target(htools
    DEPENDS  hgui_tools hnet_tools hcrypto_tools hsimulator_tools hsoftplc_tools hmisc_tools ${HTOOLS_3RDPARTY_TARGET})

