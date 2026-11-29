#!/usr/bin/env bash
# Build every Emscripten project under test/emscripten.
#
# A direct subdirectory containing CMakeLists.txt is considered an Emscripten
# project. Each project is configured with emcmake, built with CMake and then
# installed; the files installed into <build>/wasm are collected into a
# directory named after the project. The result is packed as:
#
#   dist/test-emscripten-snapshot.tar.gz
#
#   <project>/
#     <project>.html
#     <project>.js
#     <project>.wasm
#
# HTML minification is disabled (-sMINIFY_HTML=0): some distribution emscripten
# packages are built without the html-minifier-terser wrapper and fail while
# generating the .html output.
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "${script_dir}/../.." && pwd)"
emscripten_dir="${repo_root}/test/emscripten"
dist_dir="${repo_root}/dist"
staging_dir="${dist_dir}/emscripten-staging"
package="${dist_dir}/test-emscripten-snapshot.tar.gz"

if ! command -v emcmake >/dev/null 2>&1; then
    echo "emcmake not found; install emscripten before running this script" >&2
    exit 1
fi

rm -rf "${staging_dir}" "${package}"
mkdir -p "${staging_dir}"

project_count=0

for project_dir in "${emscripten_dir}"/*/; do
    project_dir="${project_dir%/}"
    if [ ! -f "${project_dir}/CMakeLists.txt" ]; then
        continue
    fi

    project_name="$(basename "${project_dir}")"
    project_count=$((project_count + 1))
    build_dir="${project_dir}/build"
    echo "== Building Emscripten project: ${project_name}"
    rm -rf "${build_dir}"

    built=0
    for attempt in 1 2 3; do
        echo "Build attempt ${attempt} of 3"
        if emcmake cmake -S "${project_dir}" -B "${build_dir}" \
                -DCMAKE_BUILD_TYPE=Release \
                -DCMAKE_INSTALL_PREFIX="${build_dir}" \
                -DCMAKE_EXE_LINKER_FLAGS="-sMINIFY_HTML=0" \
            && cmake --build "${build_dir}" --parallel "$(nproc)" \
            && cmake --install "${build_dir}" --prefix "${build_dir}"; then
            built=1
            break
        fi
        sleep $((attempt * 20))
    done
    if [ "${built}" -ne 1 ]; then
        echo "Failed to build Emscripten project ${project_name}" >&2
        exit 1
    fi

    if [ ! -d "${build_dir}/wasm" ]; then
        echo "Project ${project_name} did not install files into ${build_dir}/wasm" >&2
        exit 1
    fi
    mkdir -p "${staging_dir}/${project_name}"
    cp -a "${build_dir}/wasm/." "${staging_dir}/${project_name}/"
done

if [ "${project_count}" -eq 0 ]; then
    echo "No Emscripten projects found under ${emscripten_dir}" >&2
    exit 1
fi

# Use gzip's maximum compression level for the published archive.
GZIP=-9 tar -C "${staging_dir}" -czf "${package}" .
echo "Package: ${package}"
tar -tzf "${package}" | head -n 20
