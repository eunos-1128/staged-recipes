set -euo pipefail
source "$RECIPE_DIR/gn-system-deps.sh"

cat > build/config/gclient_args.gni <<'GN'
checkout_angle_internal = false
checkout_angle_mesa = false
checkout_angle_restricted_traces = false
generate_location_tags = false
GN

# GN's GCC toolchain uses unprefixed command names. Select the conda compilers.
mkdir -p conda-toolchain
cat > conda-toolchain/conda-compiler <<'SH'
#!/usr/bin/env bash
if [[ "${0##*/}" == gcc ]]; then
    compiler="$CC"
    compile_flags="$CFLAGS"
else
    compiler="$CXX"
    compile_flags="$CXXFLAGS"
fi
link_flags="$LDFLAGS"
for arg in "$@"; do
    case "$arg" in
        -c|-E|-S|-M|-MM) link_flags=; break ;;
    esac
done
# The activation flags are shell-separated compiler arguments.
exec "$compiler" $CPPFLAGS $compile_flags $link_flags "$@"
SH
chmod +x conda-toolchain/conda-compiler
ln -s conda-compiler conda-toolchain/gcc
ln -s conda-compiler conda-toolchain/g++
ln -s "$(command -v "$AR")" conda-toolchain/ar
ln -s "$(command -v "$NM")" conda-toolchain/nm
ln -s "$(command -v "${READELF:-readelf}")" conda-toolchain/readelf
export PATH="$PWD/conda-toolchain:$PATH"

# Native standalone ANGLE GN build, mirroring the features of the verified CMake package.
gn gen out --args='
    is_clang=false
    is_official_build=true
    is_component_build=true
    is_debug=false
    symbol_level=0
    use_sysroot=false
    use_glib=false
    use_custom_libcxx=false
    use_safe_libstdcxx=true
    use_siso=false
    use_lld=false
    use_thin_lto=false
    chrome_pgo_phase=0
    is_cfi=false
    treat_warnings_as_errors=false
    angle_build_tests=false
    build_angle_deqp_tests=false
    angle_enable_abseil=false
    angle_has_astc_encoder=false
    angle_has_rapidjson=false
    angle_enable_renderdoc=false
    angle_enable_swiftshader=false
    angle_enable_wgpu=false
    angle_enable_vulkan=true
    angle_use_wayland=true
    angle_use_gbm=true
    angle_use_x11=true
    use_libpci=false
    angle_libs_suffix="_angle"
'
ninja -C out -j "$CPU_COUNT" libEGL libGLESv2

mkdir -p "$PREFIX/lib" "$PREFIX/include/angle" "$PREFIX/share/unofficial-angle" "$PREFIX/lib/pkgconfig"
install -m 755 out/libEGL_angle.so out/libGLESv2_angle.so "$PREFIX/lib/"
cp -R include/EGL include/GLES include/GLES2 include/GLES3 include/KHR "$PREFIX/include/angle/"
cat > "$PREFIX/share/unofficial-angle/unofficial-angle-config.cmake" <<'CMAKE'
get_filename_component(_angle_prefix "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
foreach(_library IN ITEMS EGL GLESv2)
    if(NOT TARGET unofficial::angle::lib${_library})
        add_library(unofficial::angle::lib${_library} SHARED IMPORTED)
        set_target_properties(unofficial::angle::lib${_library} PROPERTIES
            IMPORTED_LOCATION "${_angle_prefix}/lib/lib${_library}_angle.so"
            INTERFACE_INCLUDE_DIRECTORIES "${_angle_prefix}/include/angle")
    endif()
endforeach()
CMAKE
cat > "$PREFIX/lib/pkgconfig/angle.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include/angle
Name: angle
Description: OpenGL ES implementation
Version: 7258
Libs: -L${libdir} -lEGL_angle -lGLESv2_angle
Cflags: -I${includedir}
PC
# Preserve the license notices of the system header/source components compiled into ANGLE.
sed '/^#ifndef /,$d' "$PREFIX/include/vma/vk_mem_alloc.h" > LICENSE.vma
sed -n '/^ \* Copyright (c) /,$p' "$PREFIX/include/volk.h" > LICENSE.volk
