# Each renderer loads an OpenImageIO build for a specific x86-64 level.
# Use the target level, never the build machine's CPU, for its fixed features.
function(configure_oiio_platform)
    if (NOT USE_SIMD MATCHES "^x86-64-v([234])$")
        message(FATAL_ERROR "Unsupported OpenImageIO SIMD level: ${USE_SIMD}")
    endif()
    set(level "${CMAKE_MATCH_1}")
    set(v2 sse2 sse3 ssse3 sse41 sse42 popcnt)
    set(v3 fma avx f16c avx2)
    set(v4 avx512f avx512dq avx512cd avx512bw avx512vl)
    set(optional rdrand avx512ifma avx512pf avx512er)

    set(source "${CMAKE_SOURCE_DIR}/src/include/OpenImageIO/platform.h")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
    file(READ "${source}" header)
    foreach (feature IN LISTS v2 v3 v4 optional)
        set(pattern "inline bool cpu_has_${feature} *\\(\\) *\\{[^\n]*\\}")
        if (NOT header MATCHES "${pattern}")
            message(FATAL_ERROR "OpenImageIO platform.h changed at cpu_has_${feature}()")
        endif()
        if (level EQUAL 4 AND feature IN_LIST optional)
            # Preserve OIIO's own runtime probes and its disabled ER stub.
            continue()
        endif()
        set(enabled false)
        if (feature IN_LIST v2 OR (level GREATER_EQUAL 3 AND feature IN_LIST v3)
                OR (level EQUAL 4 AND feature IN_LIST v4))
            set(enabled true)
        endif()
        string(REGEX REPLACE "${pattern}"
            "inline constexpr bool cpu_has_${feature}() { return ${enabled}; }"
            header "${header}")
    endforeach()

    # Use the same header for the two archives and their installed consumers.
    set(root "${CMAKE_BINARY_DIR}/platform")
    file(CONFIGURE OUTPUT "${root}/OpenImageIO/platform.h" CONTENT "@header@" @ONLY)
    foreach (library OpenImageIO OpenImageIO_Util)
        target_include_directories(${library} BEFORE PRIVATE "${root}")
    endforeach()
    install(FILES "${root}/OpenImageIO/platform.h"
            DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/OpenImageIO" COMPONENT developer)
endfunction()
