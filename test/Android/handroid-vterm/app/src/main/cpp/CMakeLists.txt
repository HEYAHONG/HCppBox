# For more information about using CMake with Android Studio, read the
# documentation: https://d.android.com/studio/projects/add-native-code.html.

cmake_minimum_required(VERSION 3.22.1)

project("handroid_vterm")


add_library(${CMAKE_PROJECT_NAME} SHARED
    native-lib.cpp
    android_hgui_driver.cpp
    app_main.cpp)

# HCppBox不链接SDL等外部库
set(HCPPBOX_USE_PURE_CPLUSPLUS TRUE)

# 直接链接hbox
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../../ HCppBox EXCLUDE_FROM_ALL)

# hlibvterm包装位于hbox/h3rdparty/port/libvterm
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../../hbox/h3rdparty/port/libvterm)


target_link_libraries(${CMAKE_PROJECT_NAME}
    HBox
    h3rdparty_libvterm
    android
    log
    dl)
