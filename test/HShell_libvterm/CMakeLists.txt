cmake_minimum_required(VERSION 3.14)


#添加可执行文件
add_executable(HShell_libvterm)

#设置C/C++标准
set_property(TARGET HShell_libvterm PROPERTY CXX_STANDARD 23)
set_property(TARGET HShell_libvterm PROPERTY C_STANDARD 23)

#启用HCppBox
hcppbox_enable(HShell_libvterm)

#添加源代码
file(GLOB  HSHELL_LIBVTERM_CPP_C_FILES *.cpp *.CPP *.c *.C *.h)
target_sources(HShell_libvterm PUBLIC ${HSHELL_LIBVTERM_CPP_C_FILES})
