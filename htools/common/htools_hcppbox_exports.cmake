# 使用dumpbin从静态库提取全部外部符号，生成MSVC可用的模块定义文件(.def)。
# 参数:
#   DUMPBIN   - dumpbin可执行文件路径
#   OUTPUT    - 生成的.def文件路径
#   LIBS      - 静态库路径列表，使用"|"分隔
#   ARCH_BITS - 目标架构位数(32或64)

if(NOT DEFINED DUMPBIN OR NOT DEFINED OUTPUT OR NOT DEFINED LIBS)
    message(FATAL_ERROR "Usage: cmake -DDUMPBIN=... -DOUTPUT=... -DLIBS=... -DARCH_BITS=... -P htools_hcppbox_exports.cmake")
endif()

if(NOT DEFINED ARCH_BITS)
    set(ARCH_BITS 64)
elseif("${ARCH_BITS}" EQUAL "4" OR "${ARCH_BITS}" EQUAL "8")
    math(EXPR ARCH_BITS "${ARCH_BITS} * 8")
endif()

string(REPLACE "|" ";" _libs "${LIBS}")
set(_symbols "")

foreach(_lib IN LISTS _libs)
    execute_process(
        COMMAND "${DUMPBIN}" /nologo /symbols "${_lib}"
        OUTPUT_VARIABLE _out
        ERROR_VARIABLE _err
        RESULT_VARIABLE _res
        )
    if(NOT _res EQUAL 0)
        message(FATAL_ERROR "dumpbin failed for ${_lib}: ${_err}")
    endif()

    string(REPLACE "\r\n" "\n" _out "${_out}")
    string(REPLACE "\n" ";" _lines "${_out}")
    foreach(_line IN LISTS _lines)
        if(_line MATCHES "^[ \t]*[0-9A-Fa-f]+[ \t]+[0-9A-Fa-f]+[ \t]+(SECT[0-9A-Fa-f]+|COM)[ \t]+[^|]*External[ \t]+\\|[ \t]*(.+)$")
            set(_sym "${CMAKE_MATCH_2}")
            string(STRIP "${_sym}" _sym)
            if(NOT _sym STREQUAL "")
                # x86下C符号带有前导下划线，.def中需要去掉该下划线。
                if("${ARCH_BITS}" EQUAL "32" AND NOT _sym MATCHES "^\\?")
                    string(SUBSTRING "${_sym}" 0 1 _first)
                    if(_first STREQUAL "_")
                        string(SUBSTRING "${_sym}" 1 -1 _sym)
                    endif()
                endif()
                list(APPEND _symbols "${_sym}")
            endif()
        endif()
    endforeach()
endforeach()

if(_symbols)
    list(REMOVE_DUPLICATES _symbols)
    list(SORT _symbols)
endif()

set(_content "EXPORTS\n")
foreach(_sym IN LISTS _symbols)
    string(APPEND _content "    ${_sym}\n")
endforeach()

file(WRITE "${OUTPUT}" "${_content}")
