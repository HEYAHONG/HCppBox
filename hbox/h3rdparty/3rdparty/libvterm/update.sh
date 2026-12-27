#!/bin/bash

#检查工具是否存在,$1为待检查的工具名。
function CheckTool
{
	[  -n "$1"  ] ||
	{
		echo -e  "\033[41;37mCheckTool 参数错误!!\r\n\033[40;37m";
		return 255;
	};
	ToolPath=`which $1`;
	[ -e "$ToolPath" ] ||
	{
		 echo -e "\033[41;37m$1 不存在，请先安装此工具\r\n\033[40;37m";
		 return 255;
	};
	return 0;
}

CheckTool git
[ $? -eq 0 ] || exit;
CheckTool mkdir
[ $? -eq 0 ] || exit;
CheckTool rsync
[ $? -eq 0 ] || exit;


#获取当前目录
slef_path=
# shellcheck disable=SC2128  # ignore array expansion warning
if [ -n "${BASH_SOURCE-}" ]
then
        self_path="${BASH_SOURCE}"
elif [ -n "${ZSH_VERSION-}" ]
then
        self_path="${(%):-%x}"
else
        return 1
fi
# shellcheck disable=SC2169,SC2169,SC2039  # unreachable with 'dash'
if [[ "$OSTYPE" == "darwin"* ]]; then
        # convert possibly relative path to absolute
        script_dir="$(realpath_int "${self_path}")"
        # resolve any ../ references to make the path shorter
        script_dir="$(cd "${script_dir}" || exit 1; pwd)"
else
        # convert to full path and get the directory name of that
        script_name="$(readlink -f "${self_path}")"
        script_dir="$(dirname "${script_name}")"
fi

echo 当前目录为${script_dir}.

if [ -d "${script_dir}/libvterm" ]
then
	pushd "${script_dir}/libvterm"
	git pull
	popd
else
	git clone  https://github.com/neovim/libvterm.git "${script_dir}/libvterm"
fi


if [ -f "${script_dir}/libvterm/LICENSE" ]
then
	rsync -rl --progress  "${script_dir}/libvterm/LICENSE" "${script_dir}/"
	rsync -rl --progress  "${script_dir}/libvterm/include/" "${script_dir}/"
	rsync -rl --progress  "${script_dir}/libvterm/src/" "${script_dir}/"
	#修复PE格式平台（Windows/MinGW/Cygwin/MSYS2）不支持GCC visibility("internal")属性
	#（这些平台可能已定义__GNUC__，但该属性不适用），仅在非PE平台启用INTERNAL属性。
	sed -i 's/^#if defined(__GNUC__)$/#if defined(__GNUC__) \&\& !defined(_WIN32) \&\& !defined(__CYGWIN__) \&\& !defined(__MSYS__)/' "${script_dir}/vterm_internal.h"
	#Windows SDK（rpcndr.h）将small定义为char的宏，会使libvterm头文件中的small位域
	#以及rect.h中的small参数在MSVC下报C2632错误（'int' followed by 'char' is illegal）。
	#此处将头文件与源代码中的small标识符统一重命名为smallfont，避免与外部头文件
	#（windows.h等）的宏定义冲突，同时也使直接包含vterm.h的外部代码不再受影响。
	for src_file in "${script_dir}"/*.c "${script_dir}"/*.h
	do
		[ -f "${src_file}" ] || continue
		sed -i 's/\bsmall\b/smallfont/g' "${src_file}"
	done
	#修复-Wmissing-field-initializers警告（keycodes_s结构体缺少csinum字段初始化）
	sed -i -E 's/^([[:space:]]*\{[[:space:]]*KEYCODE_[A-Z0-9_]+,[[:space:]]*[^,}[:space:]]+)[[:space:]]*\},/\1, 0 },/' "${script_dir}/keyboard.c"
	sed -i -E 's/^([[:space:]]*\{[[:space:]]*KEYCODE_[A-Z0-9_]+)[[:space:]]*\},/\1, 0, 0 },/' "${script_dir}/keyboard.c"
	#修复-Wempty-body警告（DEBUG_LOG在非DEBUG模式下为空宏）
	sed -i '/^[[:space:]]*if(!done)[[:space:]]*$/{N;s/^\([[:space:]]*\)if(!done)[[:space:]]*\n[[:space:]]*\(DEBUG_LOG([^;]*);\)[[:space:]]*$/\1if(!done) {\n\1  \2\n\1}/;}' "${script_dir}/pen.c"
	#修复-Wimplicit-fallthrough警告（CSI参数解析状态切换后继续处理）
	sed -i '/^[[:space:]]*vt->parser\.state = CSI_INTERMED;[[:space:]]*$/a\      /* fallthrough */' "${script_dir}/parser.c"
	#修复-Wmaybe-uninitialized警告（string_start未在所有分支初始化）
	sed -i 's/^\([[:space:]]*\)const char \*string_start;$/\1const char *string_start = NULL;/' "${script_dir}/parser.c"
	#修复-Wmaybe-uninitialized警告（DECSCUSR应答的reply未在所有分支初始化）
	sed -i '/Query DECSCUSR/,/int reply;/ s/int reply;/int reply = 2;/' "${script_dir}/state.c"
	for c_file in `ls *.c`
	do
		cp "libvterm_template_c" "../../h3rdparty_libvterm_${c_file}"
		sed -i "s/libvterm_filename/${c_file}/g"  "../..//h3rdparty_libvterm_${c_file}"
	done
fi
