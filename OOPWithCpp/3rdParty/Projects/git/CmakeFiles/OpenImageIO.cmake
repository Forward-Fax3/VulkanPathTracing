include(ExternalProject)

# OpenImageIO configures SIMD and generates headers for one architecture per build tree.
function(add_openimageio_variant arch simd)
    set(target OpenImageIO_${arch})
    set(prefix "${OUTPUT_DIR}/OpenImageIO/${arch}")
    set(deps "${CMAKE_BINARY_DIR}/oiio/deps")
    if (CMAKE_BUILD_TYPE MATCHES "_Debug$")
        set(config Debug)
    elseif (CMAKE_BUILD_TYPE MATCHES "_Debug_Optimized$")
        set(config RelWithDebInfo)
    else()
        set(config Release)
    endif()

    set(lib_prefix "${CMAKE_STATIC_LIBRARY_PREFIX}")
    set(lib_suffix "${CMAKE_STATIC_LIBRARY_SUFFIX}")
    if (config STREQUAL "Debug")
        # Match OpenImageIO's CMAKE_DEBUG_POSTFIX for both installed archives.
        set(lib_suffix "_d${lib_suffix}")
    endif()
    set(link_file "${prefix}/lib/${target}.rsp")
    set(main "${prefix}/lib/${lib_prefix}${target}${lib_suffix}")
    set(util "${prefix}/lib/${lib_prefix}OpenImageIO_Util_${arch}${lib_suffix}")

    string(REPLACE ";" "|" prefix_path "${CMAKE_PREFIX_PATH}")

    # OpenImageIO invokes CMake itself to build missing dependencies during configure.
    # Serialize those steps so the three builds can reuse one dependency installation.
    ExternalProject_Add(${target}_build
        SOURCE_DIR "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../OpenImageIO"
        PREFIX "${CMAKE_BINARY_DIR}/oiio/${arch}"
        BINARY_DIR "${CMAKE_BINARY_DIR}/oiio/${arch}/build"
        INSTALL_DIR "${prefix}"
        STEP_TARGETS configure
        LIST_SEPARATOR |
        CONFIGURE_COMMAND "${CMAKE_COMMAND}" -E env
            "CMAKE_GENERATOR=${CMAKE_GENERATOR}" "CC=${CMAKE_C_COMPILER}" "CXX=${CMAKE_CXX_COMPILER}"
            "CMAKE_TOOLCHAIN_FILE=${CMAKE_CURRENT_FUNCTION_LIST_DIR}/OpenImageIODependencies.cmake"
            "OIIO_PARENT_TOOLCHAIN=${CMAKE_TOOLCHAIN_FILE}"
            "OIIO_MINGW=${MINGW}" "OIIO_COMPILER=${CMAKE_C_COMPILER_ID}-${CMAKE_C_COMPILER_VERSION}"
            "${CMAKE_COMMAND}" -S <SOURCE_DIR> -B <BINARY_DIR>
            "-DCMAKE_BUILD_TYPE=${config}" "-DCMAKE_INSTALL_PREFIX=<INSTALL_DIR>"
            "-DCMAKE_PREFIX_PATH=${prefix_path}" -DCMAKE_INSTALL_LIBDIR=lib
            "-DOpenImageIO_LOCAL_DEPS_ROOT=${deps}"
            -DOpenImageIO_REQUIRED_DEPS=WebP,PNG,GIF,JXL
            -DOpenImageIO_BUILD_MISSING_DEPS=required,libjpeg-turbo,pystring,WebP,PNG,GIF,JXL
            "-DCMAKE_PROJECT_OpenImageIO_INCLUDE=${CMAKE_CURRENT_FUNCTION_LIST_DIR}/OpenImageIOLink.cmake"
            -DBUILD_SHARED_LIBS=OFF -DLOCAL_BUILD_SHARED_LIBS_DEFAULT=OFF -DZLIB_USE_STATIC_LIBS=ON
            -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DEMBEDPLUGINS=ON
            -DOIIO_LIBNAME_SUFFIX=_${arch} -DUSE_SIMD=${simd}
            -DSTOP_ON_WARNING=OFF -DUSE_TBB=OFF
            -DOIIO_BUILD_TOOLS=OFF -DOIIO_BUILD_TESTS=OFF -DUSE_PYTHON=OFF -DUSE_QT=OFF
            -DBUILD_DOCS=OFF -DINSTALL_DOCS=OFF -DINSTALL_FONTS=OFF
        BUILD_ALWAYS TRUE
        BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --config ${config}
        INSTALL_COMMAND "${CMAKE_COMMAND}" --install <BINARY_DIR> --config ${config}
                COMMAND "${CMAKE_COMMAND}" "-Dbuild=<BINARY_DIR>" "-Doutput=${link_file}"
                        "-Dconfig=${config}" "-Dmingw=${MINGW}" "-Ddeps=${deps}/dist/lib"
                        -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/OpenImageIOLink.cmake"
        INSTALL_BYPRODUCTS "${main}" "${util}" "${link_file}"
    )

    ExternalProject_Add_StepDependencies(${target}_build install
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/OpenImageIOLink.cmake")

    add_library(${target} INTERFACE)
    add_dependencies(${target} ${target}_build)
    target_include_directories(${target} SYSTEM INTERFACE "${prefix}/include" "${deps}/dist/include")
    target_compile_definitions(${target} INTERFACE OIIO_STATIC_DEFINE=1)
    set_property(TARGET ${target} PROPERTY INTERFACE_LINK_DEPENDS "${link_file}")
    target_link_libraries(${target} INTERFACE "${main}" "${util}")
    if (MSVC)
        target_link_options(${target} INTERFACE "@${link_file}")
    else()
        # Keep the format dependencies after both archives for GNU-style linkers.
        target_link_libraries(${target} INTERFACE "-Wl,@${link_file}")
    endif()
endfunction()

add_openimageio_variant(SSE4_2 x86-64-v2)
add_openimageio_variant(AVX2 x86-64-v3)
add_openimageio_variant(AVX512 x86-64-v4)
add_dependencies(OpenImageIO_AVX2_build-configure OpenImageIO_SSE4_2_build-configure)
add_dependencies(OpenImageIO_AVX512_build-configure OpenImageIO_AVX2_build-configure)
