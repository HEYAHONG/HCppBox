
add_custom_target(hnet_tools)


if(wxWidgets_FOUND AND LIBSERIALPORT_FOUND)
    #添加hmodbushelper工具构建
    add_custom_target(hmodbushelper_tool  ${CMAKE_COMMAND} -E make_directory hmodbushelper && ${CMAKE_COMMAND}  -DHTOOLS_INSTALL_DIR=${HTOOLS_INSTALL_DIR}  -S ${CMAKE_CURRENT_SOURCE_DIR}/hmodbushelper/ -B hmodbushelper && ${CMAKE_COMMAND} --build hmodbushelper -t install
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/
        USES_TERMINAL)
    add_dependencies(hnet_tools hmodbushelper_tool)
    message(STATUS "Enable hmodbushelper_tool!" )
else()
    message(STATUS "Disable hmodbushelper_tool!" )
endif()

if(LIBSERIALPORT_FOUND AND LIBEVENT_FOUND AND LIBEVENT_CORE_FOUND AND LIBEVENT_EXTRA_FOUND)
    #添加hmodbustcpgateway工具构建
    add_custom_target(hmodbustcpgateway_tool  ${CMAKE_COMMAND} -E make_directory hmodbustcpgateway && ${CMAKE_COMMAND}  -DHTOOLS_INSTALL_DIR=${HTOOLS_INSTALL_DIR} -S ${CMAKE_CURRENT_SOURCE_DIR}/hmodbustcpgateway/ -B hmodbustcpgateway && ${CMAKE_COMMAND} --build hmodbustcpgateway -t install
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/
        USES_TERMINAL)
    add_dependencies(hnet_tools hmodbustcpgateway_tool)
    message(STATUS "Enable hmodbustcpgateway_tool!" )
else()
    message(STATUS "Disable hmodbustcpgateway_tool!" )
endif()


#添加hsntp工具构建
add_custom_target(hsntp_tool  ${CMAKE_COMMAND} -E make_directory hsntp && ${CMAKE_COMMAND}  -DHTOOLS_INSTALL_DIR=${HTOOLS_INSTALL_DIR} -S ${CMAKE_CURRENT_SOURCE_DIR}/hsntp/ -B hsntp && ${CMAKE_COMMAND} --build hsntp -t install
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/
    USES_TERMINAL)
add_dependencies(hnet_tools hsntp_tool)
message(STATUS "Enable hsntp_tool!" )

#添加hsntpd工具构建
add_custom_target(hsntpd_tool  ${CMAKE_COMMAND} -E make_directory hsntpd && ${CMAKE_COMMAND}  -DHTOOLS_INSTALL_DIR=${HTOOLS_INSTALL_DIR} -S ${CMAKE_CURRENT_SOURCE_DIR}/hsntpd/ -B hsntpd && ${CMAKE_COMMAND} --build hsntpd -t install
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/
    USES_TERMINAL)
add_dependencies(hnet_tools hsntpd_tool)
message(STATUS "Enable hsntpd_tool!" )

#添加hdns工具构建
add_custom_target(hdns_tool  ${CMAKE_COMMAND} -E make_directory hdns && ${CMAKE_COMMAND}  -DHTOOLS_INSTALL_DIR=${HTOOLS_INSTALL_DIR} -S ${CMAKE_CURRENT_SOURCE_DIR}/hdns/ -B hdns && ${CMAKE_COMMAND} --build hdns -t install
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/
    USES_TERMINAL)
add_dependencies(hnet_tools hdns_tool)
message(STATUS "Enable hdns_tool!" )

#添加hhttp工具构建
add_custom_target(hhttp_tool  ${CMAKE_COMMAND} -E make_directory hhttp && ${CMAKE_COMMAND}  -DHTOOLS_INSTALL_DIR=${HTOOLS_INSTALL_DIR} -S ${CMAKE_CURRENT_SOURCE_DIR}/hhttp/ -B hhttp && ${CMAKE_COMMAND} --build hhttp -t install
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/
    USES_TERMINAL)
add_dependencies(hnet_tools hhttp_tool)
message(STATUS "Enable hhttp_tool!" )

#添加hhttpd工具构建
add_custom_target(hhttpd_tool  ${CMAKE_COMMAND} -E make_directory hhttpd && ${CMAKE_COMMAND}  -DHTOOLS_INSTALL_DIR=${HTOOLS_INSTALL_DIR} -S ${CMAKE_CURRENT_SOURCE_DIR}/hhttpd/ -B hhttpd && ${CMAKE_COMMAND} --build hhttpd -t install
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/
    USES_TERMINAL)
add_dependencies(hnet_tools hhttpd_tool)
message(STATUS "Enable hhttpd_tool!" )
