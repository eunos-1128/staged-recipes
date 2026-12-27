#!/usr/bin/env bash
set -euo pipefail

port=ladybird/Meta/CMake/vcpkg/overlay-ports/angle
cp "$port"/cmake-buildsystem/*.cmake "$port"/cmake-buildsystem/CMakeLists.txt .
cp -r "$port"/cmake-buildsystem/cmake .
cp "$port"/unofficial-angle-config.cmake .
cp include-CMakeLists.txt include/CMakeLists.txt

# Use ANGLE's checked-in generated sources, with WebKit's upstream GN-to-CMake converter.
python gni-to-cmake.py src/compiler.gni Compiler.cmake
python gni-to-cmake.py src/libGLESv2.gni GLESv2.cmake
for backend in d3d gl metal; do
    name="${backend}"
    case "$backend" in
        d3d) name=D3D ;;
        gl) name=GL ;;
        metal) name=Metal ;;
    esac
    path="src/libANGLE/renderer/$backend"
    python gni-to-cmake.py "$path/BUILD.gn" "$name.cmake" --prepend "$path/"
done

mkdir -p third_party/zlib/google
for name in compression_utils_portable.cc compression_utils_portable.h; do
    base64 -d < "$name.base64" > "third_party/zlib/google/$name"
done

# ANGLE normally generates these from the Git checkout. A source tarball has no .git.
commit_hash="${ANGLE_COMMIT:0:12}"
cat > angle_commit.h <<COMMIT
#define ANGLE_COMMIT_HASH "$commit_hash"
#define ANGLE_COMMIT_HASH_SIZE 12
#define ANGLE_COMMIT_DATE "2025-08-19"
#define ANGLE_REVISION ${PKG_VERSION}
COMMIT
cat > ANGLEShaderProgramVersion.h <<COMMIT
#define ANGLE_PROGRAM_VERSION "$commit_hash"
#define ANGLE_PROGRAM_VERSION_HASH_SIZE 12
COMMIT
cp angle_commit.h ANGLEShaderProgramVersion.h src/common/

case "$target_platform" in
    linux-*) options=(-DPORT=Linux -DUSE_METAL=OFF) ;;
    osx-*) options=(-DPORT=Mac -DUSE_METAL=ON) ;;
    win-*) options=(-DPORT=Win -DUSE_METAL=OFF -DANGLE_USE_D3D11_COMPOSITOR_NATIVE_WINDOW=ON) ;;
esac

cmake -S . -B build -G Ninja ${CMAKE_ARGS} \
    -DBUILD_SHARED_LIBS=ON \
    -DANGLE_IS_64_BIT_CPU=1 \
    "${options[@]}"
cmake --build build --parallel "${CPU_COUNT}"
cmake --install build
