#!/usr/bin/env bash
# Build every Android project under test/Android.
#
# A subdirectory is considered an Android project when it contains a Gradle
# settings file, a Gradle build file and the Gradle wrapper. Only the release
# variant is built; the native code for all common Android ABIs is packed into
# a single universal APK per project:
#
#   <project>-snapshot-release.apk
#
# Unsigned release APKs are signed with the local Android debug keystore.
#
# This file is meant to be *sourced* after setup-android-sdk.sh:
#     source .workflow/scripts/build-android-projects.sh
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "${script_dir}/../.." && pwd)"
android_dir="${repo_root}/test/Android"
dist_dir="${repo_root}/dist"

: "${ANDROID_SDK_ROOT:?ANDROID_SDK_ROOT is not set; source setup-android-sdk.sh first}"
: "${ANDROID_BUILD_TOOLS:=34.0.0}"

mkdir -p "${dist_dir}"
rm -f "${dist_dir}"/*.apk

work_dir="$(mktemp -d)"
trap 'rm -rf "${work_dir}"' EXIT

# A debug keystore is used to sign the snapshot release APKs.
keystore="${HOME}/.android/debug.keystore"
if [ ! -f "${keystore}" ]; then
    mkdir -p "$(dirname "${keystore}")"
    keytool -genkeypair -keystore "${keystore}" \
        -storepass android -keypass android \
        -alias androiddebugkey \
        -dname "CN=Android Debug,O=Android,C=US" \
        -keyalg RSA -keysize 2048 -validity 10000 >/dev/null 2>&1
fi
apksigner="${ANDROID_SDK_ROOT}/build-tools/${ANDROID_BUILD_TOOLS}/apksigner"

project_count=0
apk_count=0

for project_dir in "${android_dir}"/*/; do
    project_dir="${project_dir%/}"
    project_name="$(basename "${project_dir}")"

    # An Android project has a Gradle settings file, a build file and the
    # Gradle wrapper.
    if [ ! -f "${project_dir}/settings.gradle" ] && [ ! -f "${project_dir}/settings.gradle.kts" ]; then
        continue
    fi
    if [ ! -f "${project_dir}/build.gradle" ] && [ ! -f "${project_dir}/build.gradle.kts" ]; then
        continue
    fi
    if [ ! -f "${project_dir}/gradlew" ]; then
        continue
    fi

    project_count=$((project_count + 1))
    echo "== Building Android project: ${project_name}"
    chmod +x "${project_dir}/gradlew"

    # A single release build without ABI splits produces one universal APK
    # containing the native libraries of every ABI supported by the NDK.
    built=0
    for attempt in 1 2 3; do
        echo "Gradle build attempt ${attempt} of 3"
        if (cd "${project_dir}" && ./gradlew --no-daemon clean assembleRelease); then
            built=1
            break
        fi
        sleep $((attempt * 20))
    done
    if [ "${built}" -ne 1 ]; then
        echo "Failed to build Android project ${project_name}" >&2
        exit 1
    fi

    release_apk="$(find "${project_dir}" -type f \
        -path "*/build/outputs/apk/release/*-release.apk" -print -quit)"
    unsigned_apk="$(find "${project_dir}" -type f \
        -path "*/build/outputs/apk/release/*-release-unsigned.apk" -print -quit)"

    if [ -n "${release_apk}" ]; then
        cp "${release_apk}" "${dist_dir}/${project_name}-snapshot-release.apk"
        apk_count=$((apk_count + 1))
    elif [ -n "${unsigned_apk}" ]; then
        signed_apk="${work_dir}/${project_name}-release.apk"
        "${apksigner}" sign --ks "${keystore}" \
            --ks-pass pass:android --key-pass pass:android \
            --out "${signed_apk}" "${unsigned_apk}"
        mv "${signed_apk}" "${dist_dir}/${project_name}-snapshot-release.apk"
        apk_count=$((apk_count + 1))
    else
        echo "No release APK produced for Android project ${project_name}" >&2
        exit 1
    fi
done

if [ "${project_count}" -eq 0 ]; then
    echo "No Android projects found under ${android_dir}" >&2
    exit 1
fi
if [ "${apk_count}" -eq 0 ]; then
    echo "No APKs were produced" >&2
    exit 1
fi

echo "Built ${apk_count} APK(s):"
ls -l "${dist_dir}"

# Publish all APKs as a single archive.
package="${dist_dir}/test-android-snapshot.tar.gz"
rm -f "${package}"
(
    cd "${dist_dir}"
    # Use gzip's maximum compression level for the published archive.
    GZIP=-9 tar -czf "$(basename "${package}")" ./*.apk
)
echo "Package: ${package}"
tar -tzf "${package}"
