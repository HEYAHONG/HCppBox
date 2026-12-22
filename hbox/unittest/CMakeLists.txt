cmake_minimum_required(VERSION 3.16)

include(ProcessorCount)
ProcessorCount(HBOX_UNITTEST_PROCESSORS)
if(HBOX_UNITTEST_PROCESSORS EQUAL 0)
    set(HBOX_UNITTEST_PROCESSORS 1)
endif()

# hbox 单元测试
#
# 目录结构按照 hbox 原组件目录结构组织,每个组件(子组件)一个 C/C++ 测试源文件。
# 每个测试源文件均生成一个独立的测试可执行文件,并通过 add_test 注册一个测试。

# 辅助源文件:由测试源文件引用,不单独作为测试可执行文件。
set(HBOX_UNITTEST_COROUTINE_SUPPORT_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/hruntime/hstacklesscoroutine/stacklesscoroutine_c.c
    ${CMAKE_CURRENT_SOURCE_DIR}/hruntime/hstacklesscoroutine/stacklesscoroutine_cpp.cpp
)
set(HBOX_UNITTEST_SUPPORT_FILES
    ${HBOX_UNITTEST_COROUTINE_SUPPORT_FILES}
    ${CMAKE_CURRENT_SOURCE_DIR}/hnet/htls_test_wolfssl.c
    ${CMAKE_CURRENT_SOURCE_DIR}/hhsm/hhsm_pkcs11_mock.c
)

# 收集所有测试源文件
file(GLOB_RECURSE HBOX_UNITTEST_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
)
if(HBOX_UNITTEST_SUPPORT_FILES)
    list(REMOVE_ITEM HBOX_UNITTEST_SOURCES ${HBOX_UNITTEST_SUPPORT_FILES})
endif()
# htls_test拆分为多个组目标，单独在下方创建。
list(REMOVE_ITEM HBOX_UNITTEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/hnet/htls_test.cpp)
# htls_hsm_test使用OpenSSL仅用于测试证书/密钥生成与互操作对端。
list(REMOVE_ITEM HBOX_UNITTEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/hnet/htls_hsm_test.cpp)
# hpkcs7 OAEP混合摘要互操作测试依赖OpenSSL库。
list(REMOVE_ITEM HBOX_UNITTEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/hcrypto/hpkcs7/hpkcs7_oaep_interop_test.cpp)
# hgf2m宏组合测试使用独立编译单元，单独在下方创建多个目标。
list(REMOVE_ITEM HBOX_UNITTEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/hcrypto/hgf2m/hgf2m_macro_test.c)

# 带第三方依赖的测试:依赖不存在时仅移除对应测试,不能影响其余测试编译。
# htls互操作测试依赖OpenSSL与Threads
find_package(OpenSSL QUIET)
find_package(Threads QUIET)
find_package(PkgConfig QUIET)

# OpenSSL 3.0.x没有OPENSSL_NO_QUIC宏但没有QUIC API，按实际能力探测。
include(CheckCSourceCompiles)
if(OPENSSL_FOUND)
    set(CMAKE_REQUIRED_INCLUDES ${OPENSSL_INCLUDE_DIR})
    set(CMAKE_REQUIRED_LIBRARIES OpenSSL::SSL OpenSSL::Crypto)
    check_c_source_compiles("
        #include <openssl/ssl.h>
        #include <openssl/quic.h>
        int main(void) {
            const SSL_METHOD *method = OSSL_QUIC_client_method();
            return method == 0;
        }
    " HBOX_HTLS_OPENSSL_HAS_QUIC)
    unset(CMAKE_REQUIRED_INCLUDES)
    unset(CMAKE_REQUIRED_LIBRARIES)
endif()
if(HBOX_HTLS_OPENSSL_HAS_QUIC)
    message(STATUS "htls_test: OpenSSL QUIC interop enabled")
else()
    message(STATUS "htls_test: OpenSSL has no QUIC API; QUIC interop tests will skip")
endif()

# 第三方互操作后端可由构建选项强制关闭，用于验证“缺库仅跳过”路径。
if(NOT DEFINED HBOX_HTLS_DISABLE_NGTCP2)
    set(HBOX_HTLS_DISABLE_NGTCP2 OFF)
endif()
if(NOT DEFINED HBOX_HTLS_NGTCP2_PREFER_STATIC)
    set(HBOX_HTLS_NGTCP2_PREFER_STATIC ON)
endif()
if(NOT DEFINED HBOX_HTLS_DISABLE_WOLFSSL)
    set(HBOX_HTLS_DISABLE_WOLFSSL OFF)
endif()
if(NOT (OPENSSL_FOUND AND Threads_FOUND))
    message(STATUS "htls_test disabled: OpenSSL or Threads not found")
    list(REMOVE_ITEM HBOX_UNITTEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/hnet/htls_test.cpp)
endif()
if(OPENSSL_FOUND AND Threads_FOUND)
    add_executable(htls_hsm_test ${CMAKE_CURRENT_SOURCE_DIR}/hnet/htls_hsm_test.cpp)
    set_property(TARGET htls_hsm_test PROPERTY CXX_STANDARD 23)
    set_property(TARGET htls_hsm_test PROPERTY C_STANDARD 23)
    hbox_enable(htls_hsm_test)
    target_sources(htls_hsm_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/hhsm/hhsm_pkcs11_mock.c)
    target_link_libraries(htls_hsm_test OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
    if(WIN32)
        target_link_libraries(htls_hsm_test ws2_32)
    endif()
    add_test(NAME htls_hsm_test COMMAND htls_hsm_test)
else()
    message(STATUS "htls_hsm_test disabled: OpenSSL or Threads not found")
endif()
if(OPENSSL_FOUND)
    add_executable(hpkcs7_oaep_interop_test ${CMAKE_CURRENT_SOURCE_DIR}/hcrypto/hpkcs7/hpkcs7_oaep_interop_test.cpp)
    set_property(TARGET hpkcs7_oaep_interop_test PROPERTY CXX_STANDARD 23)
    set_property(TARGET hpkcs7_oaep_interop_test PROPERTY C_STANDARD 23)
    hbox_enable(hpkcs7_oaep_interop_test)
    target_link_libraries(hpkcs7_oaep_interop_test OpenSSL::Crypto)
    add_test(NAME hpkcs7_oaep_interop_test COMMAND hpkcs7_oaep_interop_test)
else()
    message(STATUS "hpkcs7_oaep_interop_test disabled: OpenSSL not found")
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

    # 需要RC资源的测试链接hrc(使用test/fs中的资源)
    if(HBOX_UNITTEST_WITH_RC AND (HBOX_UNITTEST_TARGET STREQUAL "hasn1_test" OR HBOX_UNITTEST_TARGET STREQUAL "hasn1_file_pem_test" OR HBOX_UNITTEST_TARGET STREQUAL "hrsa_test" OR HBOX_UNITTEST_TARGET STREQUAL "hrsa_dynamic_test" OR HBOX_UNITTEST_TARGET STREQUAL "hrsa_blinding_test" OR HBOX_UNITTEST_TARGET STREQUAL "mcs_51_test"))
        target_link_libraries(${HBOX_UNITTEST_TARGET} RC)
        target_include_directories(${HBOX_UNITTEST_TARGET} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../hrc)
        target_compile_definitions(${HBOX_UNITTEST_TARGET} PRIVATE HBOX_UNITTEST_WITH_RC=1)
    endif()

    # 无栈协程测试需要额外的辅助源文件
    if(HBOX_UNITTEST_TARGET STREQUAL "hstacklesscoroutine_test")
        target_sources(${HBOX_UNITTEST_TARGET} PRIVATE ${HBOX_UNITTEST_COROUTINE_SUPPORT_FILES})
    endif()

    # 每个组件单独注册一个测试
    add_test(NAME ${HBOX_UNITTEST_TARGET} COMMAND ${HBOX_UNITTEST_TARGET})

    list(APPEND HBOX_UNITTEST_TARGETS ${HBOX_UNITTEST_TARGET})
endforeach()

if(TARGET htls_ops_test)
    target_compile_definitions(HBox PRIVATE HTLS_ENABLE_INTERNAL_TEST_API=1)
    target_compile_definitions(htls_ops_test PRIVATE HTLS_ENABLE_INTERNAL_TEST_API=1)
endif()
if(TARGET htls_hsm_test)
    list(APPEND HBOX_UNITTEST_TARGETS htls_hsm_test)
endif()
if(TARGET hpkcs7_oaep_interop_test)
    list(APPEND HBOX_UNITTEST_TARGETS hpkcs7_oaep_interop_test)
endif()

# htls锁回调独立测试使用线程与标准互斥量。
if(TARGET htls_lock_test)
    if(TARGET Threads::Threads)
        target_link_libraries(htls_lock_test Threads::Threads)
    endif()
    set_tests_properties(htls_lock_test PROPERTIES TIMEOUT 180)
endif()

# 可选PKCS#11适配层mock模块(共享库用于动态装载测试,同时编入测试可执行文件用于直接函数表测试)。
set(HBOX_HHSM_PKCS11_MOCK_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/hhsm/hhsm_pkcs11_mock.c)
if(TARGET hhsm_pkcs11_fuzz_test)
    target_sources(hhsm_pkcs11_fuzz_test PRIVATE ${HBOX_HHSM_PKCS11_MOCK_SOURCE})
    set_tests_properties(hhsm_pkcs11_fuzz_test PROPERTIES TIMEOUT 120)
endif()
if(TARGET hhsm_pkcs11_test)
    target_sources(hhsm_pkcs11_test PRIVATE ${HBOX_HHSM_PKCS11_MOCK_SOURCE})
    # 静态链接(如-static或静态交叉工具链)时禁止构建共享mock模块，避免以-shared链接静态libc。
    set(HBOX_UNITTEST_LINK_FLAGS "")
    foreach(HBOX_UNITTEST_LINK_FLAGS_VAR CMAKE_EXE_LINKER_FLAGS CMAKE_SHARED_LINKER_FLAGS CMAKE_MODULE_LINKER_FLAGS)
        if(DEFINED ${HBOX_UNITTEST_LINK_FLAGS_VAR})
            string(REPLACE ";" " " HBOX_UNITTEST_LINK_FLAGS_ITEM "${${HBOX_UNITTEST_LINK_FLAGS_VAR}}")
            string(APPEND HBOX_UNITTEST_LINK_FLAGS " ${HBOX_UNITTEST_LINK_FLAGS_ITEM}")
        endif()
    endforeach()
    if(DEFINED ENV{LDFLAGS})
        string(REPLACE ";" " " HBOX_UNITTEST_LINK_FLAGS_ITEM "$ENV{LDFLAGS}")
        string(APPEND HBOX_UNITTEST_LINK_FLAGS " ${HBOX_UNITTEST_LINK_FLAGS_ITEM}")
    endif()
    separate_arguments(HBOX_UNITTEST_LINK_FLAGS_LIST UNIX_COMMAND "${HBOX_UNITTEST_LINK_FLAGS}")
    set(HBOX_UNITTEST_STATIC_LINK OFF)
    if("-static" IN_LIST HBOX_UNITTEST_LINK_FLAGS_LIST)
        set(HBOX_UNITTEST_STATIC_LINK ON)
    endif()
    if(NOT EMSCRIPTEN AND NOT HBOX_UNITTEST_STATIC_LINK)
        add_library(hhsm_pkcs11_mock_module SHARED EXCLUDE_FROM_ALL ${HBOX_HHSM_PKCS11_MOCK_SOURCE})
        set_property(TARGET hhsm_pkcs11_mock_module PROPERTY C_STANDARD 11)
        set_property(TARGET hhsm_pkcs11_mock_module PROPERTY POSITION_INDEPENDENT_CODE ON)
        add_library(hhsm_pkcs11_mock_nosym_module SHARED EXCLUDE_FROM_ALL ${HBOX_HHSM_PKCS11_MOCK_SOURCE})
        set_property(TARGET hhsm_pkcs11_mock_nosym_module PROPERTY C_STANDARD 11)
        set_property(TARGET hhsm_pkcs11_mock_nosym_module PROPERTY POSITION_INDEPENDENT_CODE ON)
        target_compile_definitions(hhsm_pkcs11_mock_nosym_module PRIVATE HHSM_PKCS11_MOCK_NO_ENTRY=1)
        add_dependencies(hhsm_pkcs11_test hhsm_pkcs11_mock_module hhsm_pkcs11_mock_nosym_module)
        target_compile_definitions(hhsm_pkcs11_test PRIVATE
            HHSM_PKCS11_MOCK_MODULE_PATH="$<TARGET_FILE:hhsm_pkcs11_mock_module>"
            HHSM_PKCS11_MOCK_NOSYM_PATH="$<TARGET_FILE:hhsm_pkcs11_mock_nosym_module>"
        )
    else()
        message(STATUS "hhsm_pkcs11_test: shared mock modules disabled (static or unsupported build)")
    endif()
endif()

# 可选真实PKCS#11模块互操作测试:支持通过CMake变量/环境变量指定模块，或探测SoftHSM2/OpenSC常见路径。
set(HHSM_PKCS11_REAL_MODULE "" CACHE FILEPATH "Optional real PKCS#11 module path for hhsm_pkcs11_real_test")
set(HBOX_HHSM_PKCS11_REAL_MODULE_DEFAULT "")
if(HHSM_PKCS11_REAL_MODULE)
    if(EXISTS "${HHSM_PKCS11_REAL_MODULE}")
        set(HBOX_HHSM_PKCS11_REAL_MODULE_DEFAULT "${HHSM_PKCS11_REAL_MODULE}")
    else()
        message(WARNING "hhsm_pkcs11_real_test: HHSM_PKCS11_REAL_MODULE=${HHSM_PKCS11_REAL_MODULE} does not exist")
    endif()
else()
    if(DEFINED ENV{HHSM_PKCS11_REAL_MODULE} AND EXISTS "$ENV{HHSM_PKCS11_REAL_MODULE}")
        set(HBOX_HHSM_PKCS11_REAL_MODULE_DEFAULT "$ENV{HHSM_PKCS11_REAL_MODULE}")
    elseif(DEFINED ENV{PKCS11_MODULE_PATH} AND EXISTS "$ENV{PKCS11_MODULE_PATH}")
        set(HBOX_HHSM_PKCS11_REAL_MODULE_DEFAULT "$ENV{PKCS11_MODULE_PATH}")
    else()
        foreach(HBOX_HHSM_PKCS11_REAL_MODULE_CANDIDATE
            /usr/lib/softhsm/libsofthsm2.so
            /usr/lib/x86_64-linux-gnu/softhsm/libsofthsm2.so
            /usr/lib64/softhsm/libsofthsm2.so
            /usr/local/lib/softhsm/libsofthsm2.so
            /usr/lib/x86_64-linux-gnu/opensc-pkcs11.so
            /usr/lib/aarch64-linux-gnu/opensc-pkcs11.so
            /usr/lib/opensc-pkcs11.so
            /usr/lib64/opensc-pkcs11.so
            /usr/lib/x86_64-linux-gnu/pkcs11/opensc-pkcs11.so
            /usr/lib/pkcs11/opensc-pkcs11.so)
            if(EXISTS "${HBOX_HHSM_PKCS11_REAL_MODULE_CANDIDATE}")
                set(HBOX_HHSM_PKCS11_REAL_MODULE_DEFAULT "${HBOX_HHSM_PKCS11_REAL_MODULE_CANDIDATE}")
                break()
            endif()
        endforeach()
    endif()
endif()
if(TARGET hhsm_pkcs11_real_test)
    if(HBOX_HHSM_PKCS11_REAL_MODULE_DEFAULT)
        message(STATUS "hhsm_pkcs11_real_test: default PKCS#11 module ${HBOX_HHSM_PKCS11_REAL_MODULE_DEFAULT}")
        target_compile_definitions(hhsm_pkcs11_real_test PRIVATE
            HHSM_PKCS11_REAL_MODULE_DEFAULT="${HBOX_HHSM_PKCS11_REAL_MODULE_DEFAULT}")
    else()
        message(STATUS "hhsm_pkcs11_real_test: no default PKCS#11 module found; runtime environment may provide one")
    endif()
    set_tests_properties(hhsm_pkcs11_real_test PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
endif()

# hhsm回调/并发单元测试使用线程与标准互斥量。
if(TARGET hhsm_api_test)
    if(TARGET Threads::Threads)
        target_link_libraries(hhsm_api_test Threads::Threads)
    endif()
endif()
if(TARGET hhsm_soft_test)
    if(TARGET Threads::Threads)
        target_link_libraries(hhsm_soft_test Threads::Threads)
    endif()
endif()
if(TARGET hhsm_pq_stateful_test)
    if(TARGET Threads::Threads)
        target_link_libraries(hhsm_pq_stateful_test Threads::Threads)
    endif()
endif()
if(TARGET hhsm_fault_concurrency_test)
    if(TARGET Threads::Threads)
        target_link_libraries(hhsm_fault_concurrency_test Threads::Threads)
    endif()
    set_tests_properties(hhsm_fault_concurrency_test PROPERTIES TIMEOUT 180)
endif()
if(TARGET hhsm_fuzz_test)
    set_tests_properties(hhsm_fuzz_test PROPERTIES TIMEOUT 120)
endif()

# hgf2m独立宏组合编译与路径一致性测试。
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/hcrypto/hgf2m/hgf2m_macro_test.c)
    set(HBOX_HGF2M_MACRO_CONFIGS "default;bin_off;bin_on_ct_off;ct_off")
    foreach(HBOX_HGF2M_MACRO_CONFIG ${HBOX_HGF2M_MACRO_CONFIGS})
        set(HBOX_HGF2M_MACRO_TARGET hgf2m_macro_${HBOX_HGF2M_MACRO_CONFIG}_test)
        add_executable(${HBOX_HGF2M_MACRO_TARGET}
            ${CMAKE_CURRENT_SOURCE_DIR}/hcrypto/hgf2m/hgf2m_macro_test.c
            ${CMAKE_CURRENT_SOURCE_DIR}/../hcrypto/hgf2m.c)
        set_property(TARGET ${HBOX_HGF2M_MACRO_TARGET} PROPERTY C_STANDARD 11)
        target_include_directories(${HBOX_HGF2M_MACRO_TARGET} PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/..
            ${CMAKE_CURRENT_SOURCE_DIR}/../hcrypto)
        target_compile_definitions(${HBOX_HGF2M_MACRO_TARGET} PRIVATE
            HCRYPTO_ENABLE_INTERNAL_TEST_API=1)
        if(HBOX_HGF2M_MACRO_CONFIG STREQUAL "default")
            target_compile_definitions(${HBOX_HGF2M_MACRO_TARGET} PRIVATE
                HGF2M_TEST_EXPECT_BIN=1 HGF2M_TEST_EXPECT_HCRYPTO=1)
        elseif(HBOX_HGF2M_MACRO_CONFIG STREQUAL "bin_off")
            target_compile_definitions(${HBOX_HGF2M_MACRO_TARGET} PRIVATE
                HECDSA_BIN_CONSTANT_TIME=0
                HGF2M_TEST_EXPECT_BIN=0 HGF2M_TEST_EXPECT_HCRYPTO=1)
        elseif(HBOX_HGF2M_MACRO_CONFIG STREQUAL "bin_on_ct_off")
            target_compile_definitions(${HBOX_HGF2M_MACRO_TARGET} PRIVATE
                HCRYPTO_CONSTANT_TIME=0 HECDSA_BIN_CONSTANT_TIME=1
                HGF2M_TEST_EXPECT_BIN=1 HGF2M_TEST_EXPECT_HCRYPTO=0)
        elseif(HBOX_HGF2M_MACRO_CONFIG STREQUAL "ct_off")
            target_compile_definitions(${HBOX_HGF2M_MACRO_TARGET} PRIVATE
                HCRYPTO_CONSTANT_TIME=0
                HGF2M_TEST_EXPECT_BIN=0 HGF2M_TEST_EXPECT_HCRYPTO=0)
        endif()
        add_test(NAME ${HBOX_HGF2M_MACRO_TARGET} COMMAND ${HBOX_HGF2M_MACRO_TARGET})
        list(APPEND HBOX_UNITTEST_TARGETS ${HBOX_HGF2M_MACRO_TARGET})
    endforeach()
endif()

# hpkcs7外部配置宏覆盖测试:仅对该测试目标定义HBOX_CONFIG_HEADER。
if(TARGET hpkcs7_config_header_test)
    target_compile_definitions(hpkcs7_config_header_test PRIVATE HBOX_CONFIG_HEADER=hpkcs7_config_header_test.h)
    target_include_directories(hpkcs7_config_header_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/hcrypto/hpkcs7)
endif()

# hasn1_ber扩展外部配置宏覆盖测试:仅对该测试目标定义HBOX_CONFIG_HEADER。
if(TARGET hasn1_ber_config_header_test)
    target_compile_definitions(hasn1_ber_config_header_test PRIVATE HBOX_CONFIG_HEADER=hasn1_ber_config_header_test.h)
    target_include_directories(hasn1_ber_config_header_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/hcrypto/hasn1)
endif()

# hcrypto常量时间内部测试接口:单独编译带统计钩子的hcrypto实现,不影响HBox库。
if(TARGET hcrypto_constant_time_test)
    target_sources(hcrypto_constant_time_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../hcrypto.c)
    target_compile_definitions(hcrypto_constant_time_test PRIVATE HCRYPTO_ENABLE_INTERNAL_TEST_API=1)
endif()

# hcrypto AES-NI内部测试接口:单独编译带路径统计/强制切换钩子的hcrypto实现。
if(TARGET haes_aesni_test)
    target_sources(haes_aesni_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../hcrypto.c)
    target_compile_definitions(haes_aesni_test PRIVATE HCRYPTO_ENABLE_INTERNAL_TEST_API=1)
    if(TARGET Threads::Threads)
        target_link_libraries(haes_aesni_test Threads::Threads)
    endif()
endif()

# hcrypto摘要内部测试接口:单独编译带长度计数钩子的hcrypto实现。
if(TARGET hdigest_update_test)
    target_sources(hdigest_update_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../hcrypto.c)
    target_compile_definitions(hdigest_update_test PRIVATE HCRYPTO_ENABLE_INTERNAL_TEST_API=1)
endif()

# htls动态RSA独立测试使用内部测试接口(不依赖OpenSSL库/可执行文件)。
if(TARGET htls_dynamic_rsa_test)
    target_compile_definitions(HBox PRIVATE HTLS_ENABLE_INTERNAL_TEST_API=1)
    target_compile_definitions(htls_dynamic_rsa_test PRIVATE HTLS_ENABLE_INTERNAL_TEST_API=1)
    # 测试使用std::this_thread::sleep_for,显式链接线程库。
    if(TARGET Threads::Threads)
        target_link_libraries(htls_dynamic_rsa_test Threads::Threads)
    endif()
endif()

# htls测试按协议/模块拆分为多个独立可执行文件。
if(OPENSSL_FOUND AND Threads_FOUND)
    target_compile_definitions(HBox PRIVATE HTLS_ENABLE_INTERNAL_TEST_API=1)

    set(HBOX_HTLS_HAVE_NGTCP2 FALSE)
    set(HBOX_HTLS_NGTCP2_STATIC FALSE)
    if(PkgConfig_FOUND AND NOT HBOX_HTLS_DISABLE_NGTCP2 AND NOT WIN32)
        pkg_check_modules(NGTCP2 QUIET IMPORTED_TARGET libngtcp2)
        pkg_check_modules(NGTCP2_CRYPTO_OSSL QUIET IMPORTED_TARGET libngtcp2_crypto_ossl)
        if(NGTCP2_FOUND AND NGTCP2_CRYPTO_OSSL_FOUND)
            set(HBOX_HTLS_HAVE_NGTCP2 TRUE)
            # 优先直接链接静态库，避免 crypto_ossl 动态库携带的 libssl/libcrypto
            # 与所选用 OpenSSL 主版本不一致时在同一进程混用。
            if(HBOX_HTLS_NGTCP2_PREFER_STATIC)
                find_file(HBOX_HTLS_NGTCP2_LIBRARY
                    NAMES libngtcp2.a
                    PATHS ${NGTCP2_LIBRARY_DIRS} ${NGTCP2_LIBDIR}
                    NO_DEFAULT_PATH)
                find_file(HBOX_HTLS_NGTCP2_CRYPTO_OSSL_LIBRARY
                    NAMES libngtcp2_crypto_ossl.a
                    PATHS ${NGTCP2_CRYPTO_OSSL_LIBRARY_DIRS} ${NGTCP2_CRYPTO_OSSL_LIBDIR}
                    NO_DEFAULT_PATH)
                if(HBOX_HTLS_NGTCP2_LIBRARY AND HBOX_HTLS_NGTCP2_CRYPTO_OSSL_LIBRARY)
                    set(HBOX_HTLS_NGTCP2_STATIC TRUE)
                endif()
            endif()
            if(HBOX_HTLS_NGTCP2_STATIC)
                message(STATUS "htls_test: libngtcp2 interop enabled (${NGTCP2_VERSION}, static)")
            else()
                message(STATUS "htls_test: libngtcp2 interop enabled (${NGTCP2_VERSION})")
            endif()
        else()
            message(STATUS "htls_test: libngtcp2 not found; QUIC ngtcp2 interop tests will skip")
        endif()
    endif()

    set(HBOX_HTLS_HAVE_WOLFSSL FALSE)
    if(PkgConfig_FOUND AND NOT HBOX_HTLS_DISABLE_WOLFSSL AND NOT WIN32)
        pkg_check_modules(WOLFSSL QUIET IMPORTED_TARGET wolfssl)
        if(WOLFSSL_FOUND)
            # The DTLS 1.3 interop test needs wolfSSL built with WOLFSSL_DTLS13.
            # Some distributions ship wolfSSL without it, so probe the API
            # instead of enabling the test merely because the library exists.
            include(CheckCSourceCompiles)
            set(CMAKE_REQUIRED_INCLUDES ${WOLFSSL_INCLUDE_DIRS})
            set(CMAKE_REQUIRED_LIBRARIES PkgConfig::WOLFSSL)
            check_c_source_compiles("
                #include <wolfssl/options.h>
                #include <wolfssl/ssl.h>
                int main(void) {
                    const WOLFSSL_METHOD *method = wolfDTLSv1_3_client_method();
                    return method == 0;
                }
            " HBOX_HTLS_WOLFSSL_HAS_DTLS13)
            unset(CMAKE_REQUIRED_INCLUDES)
            unset(CMAKE_REQUIRED_LIBRARIES)
        endif()
        if(WOLFSSL_FOUND AND HBOX_HTLS_WOLFSSL_HAS_DTLS13)
            set(HBOX_HTLS_HAVE_WOLFSSL TRUE)
            message(STATUS "htls_test: wolfSSL interop enabled (${WOLFSSL_VERSION})")
        elseif(WOLFSSL_FOUND)
            message(STATUS "htls_test: wolfSSL ${WOLFSSL_VERSION} has no DTLS 1.3 support; DTLS 1.3 wolfSSL interop tests will skip")
        else()
            message(STATUS "htls_test: wolfSSL not found; DTLS 1.3 wolfSSL interop tests will skip")
        endif()
    endif()

    set(HBOX_HTLS_TEST_GROUPS
        tls12_core tls12_interop
        tls13_core tls13_interop
        dtls12_core dtls12_interop
        dtls13_core dtls13_interop
        quic_core quic_interop
        ech crypto misc
    )
    # 默认使用全部核心（组内多线程 + 组间并行）。可用变量覆盖：
    #   -DHBOX_HTLS_TEST_THREADS=N -DHBOX_HTLS_TEST_SERIAL=ON
    if(NOT DEFINED HBOX_HTLS_TEST_THREADS)
        set(HBOX_HTLS_TEST_THREADS ${HBOX_UNITTEST_PROCESSORS})
    endif()
    if(NOT DEFINED HBOX_HTLS_TEST_INTEROP_THREADS)
        set(HBOX_HTLS_TEST_INTEROP_THREADS 2)
        if(HBOX_HTLS_TEST_INTEROP_THREADS GREATER HBOX_UNITTEST_PROCESSORS)
            set(HBOX_HTLS_TEST_INTEROP_THREADS ${HBOX_UNITTEST_PROCESSORS})
        endif()
    endif()
    if(NOT DEFINED HBOX_HTLS_TEST_SERIAL)
        set(HBOX_HTLS_TEST_SERIAL OFF)
    endif()
    if(NOT DEFINED HBOX_HTLS_TEST_INTEROP_SERIAL)
        set(HBOX_HTLS_TEST_INTEROP_SERIAL OFF)
    endif()
    foreach(HBOX_HTLS_TEST_GROUP ${HBOX_HTLS_TEST_GROUPS})
        set(HBOX_HTLS_TEST_TARGET htls_test_${HBOX_HTLS_TEST_GROUP})
        add_executable(${HBOX_HTLS_TEST_TARGET} ${CMAKE_CURRENT_SOURCE_DIR}/hnet/htls_test.cpp)
        set_property(TARGET ${HBOX_HTLS_TEST_TARGET} PROPERTY CXX_STANDARD 23)
        set_property(TARGET ${HBOX_HTLS_TEST_TARGET} PROPERTY C_STANDARD 23)
        hbox_enable(${HBOX_HTLS_TEST_TARGET})
        target_compile_definitions(${HBOX_HTLS_TEST_TARGET} PRIVATE
            HTLS_ENABLE_INTERNAL_TEST_API=1
            HTLS_TEST_GROUP="${HBOX_HTLS_TEST_GROUP}"
        )
        if(HBOX_HTLS_OPENSSL_HAS_QUIC)
            target_compile_definitions(${HBOX_HTLS_TEST_TARGET} PRIVATE HTLS_HAVE_OPENSSL_QUIC=1)
        else()
            target_compile_definitions(${HBOX_HTLS_TEST_TARGET} PRIVATE HTLS_HAVE_OPENSSL_QUIC=0)
        endif()
        target_link_libraries(${HBOX_HTLS_TEST_TARGET} OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
        if(WIN32)
            target_link_libraries(${HBOX_HTLS_TEST_TARGET} ws2_32)
        endif()
        if(HBOX_HTLS_HAVE_NGTCP2)
            target_compile_definitions(${HBOX_HTLS_TEST_TARGET} PRIVATE HTLS_HAVE_NGTCP2=1)
            if(HBOX_HTLS_NGTCP2_STATIC)
                target_include_directories(${HBOX_HTLS_TEST_TARGET} PRIVATE
                    ${NGTCP2_INCLUDE_DIRS} ${NGTCP2_CRYPTO_OSSL_INCLUDE_DIRS})
                if(NGTCP2_CFLAGS_OTHER OR NGTCP2_CRYPTO_OSSL_CFLAGS_OTHER)
                    target_compile_options(${HBOX_HTLS_TEST_TARGET} PRIVATE
                        ${NGTCP2_CFLAGS_OTHER} ${NGTCP2_CRYPTO_OSSL_CFLAGS_OTHER})
                endif()
                target_link_libraries(${HBOX_HTLS_TEST_TARGET}
                    ${HBOX_HTLS_NGTCP2_CRYPTO_OSSL_LIBRARY}
                    ${HBOX_HTLS_NGTCP2_LIBRARY}
                    OpenSSL::SSL OpenSSL::Crypto)
            else()
                target_link_libraries(${HBOX_HTLS_TEST_TARGET} PkgConfig::NGTCP2 PkgConfig::NGTCP2_CRYPTO_OSSL)
            endif()
        endif()
        if(HBOX_HTLS_HAVE_WOLFSSL)
            target_compile_definitions(${HBOX_HTLS_TEST_TARGET} PRIVATE HTLS_HAVE_WOLFSSL=1)
            target_link_libraries(${HBOX_HTLS_TEST_TARGET} PkgConfig::WOLFSSL)
            target_sources(${HBOX_HTLS_TEST_TARGET} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/hnet/htls_test_wolfssl.c)
        endif()
        add_test(NAME ${HBOX_HTLS_TEST_TARGET} COMMAND ${HBOX_HTLS_TEST_TARGET})
        # 互操作组并发会额外占用 OpenSSL 对端线程/套接字，默认使用较少线程；
        # 纯内存组使用全部核心。
        if(HBOX_HTLS_TEST_GROUP MATCHES "_interop$")
            set(HBOX_HTLS_TEST_GROUP_THREADS ${HBOX_HTLS_TEST_INTEROP_THREADS})
        else()
            set(HBOX_HTLS_TEST_GROUP_THREADS ${HBOX_HTLS_TEST_THREADS})
        endif()
        set_tests_properties(${HBOX_HTLS_TEST_TARGET} PROPERTIES
            PROCESSORS ${HBOX_UNITTEST_PROCESSORS}
            TIMEOUT 3600
            SKIP_RETURN_CODE 77
            ENVIRONMENT "HTLS_TEST_THREADS=${HBOX_HTLS_TEST_GROUP_THREADS}"
        )
        # 互操作组默认独占运行（避免与纯内存组争抢 CPU/对端线程）；纯内存组仍并行。
        if(HBOX_HTLS_TEST_SERIAL OR (HBOX_HTLS_TEST_INTEROP_SERIAL AND HBOX_HTLS_TEST_GROUP MATCHES "_interop$"))
            set_tests_properties(${HBOX_HTLS_TEST_TARGET} PROPERTIES RUN_SERIAL TRUE)
        endif()
        list(APPEND HBOX_UNITTEST_TARGETS ${HBOX_HTLS_TEST_TARGET})
    endforeach()
endif()

# 多配置生成器(Visual Studio/Xcode/Ninja Multi-Config)下 ctest 必须显式指定配置
set(HBOX_UNITTEST_CTEST_CONFIG_ARGS)
if(CMAKE_CONFIGURATION_TYPES)
    set(HBOX_UNITTEST_CTEST_CONFIG_ARGS -C $<CONFIG>)
endif()

# hbox_ctest目标:构建并运行所有单元测试
add_custom_target(hbox_ctest
    COMMAND ${CMAKE_CTEST_COMMAND} ${HBOX_UNITTEST_CTEST_CONFIG_ARGS} -j ${HBOX_UNITTEST_PROCESSORS} --output-on-failure
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    DEPENDS ${HBOX_UNITTEST_TARGETS}
    USES_TERMINAL
)
