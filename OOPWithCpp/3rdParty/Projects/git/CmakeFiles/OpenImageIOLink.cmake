# Request CMake's resolved link line for a static OpenImageIO consumer. The
# enabled image formats and their libraries depend on the host installation.
if (NOT CMAKE_SCRIPT_MODE_FILE)
    include("${CMAKE_CURRENT_LIST_DIR}/OpenImageIOPlatform.cmake")
    cmake_language(DEFER CALL configure_oiio_platform)

    function(oiio_link_probe)
        # OpenImageIO 3.3's JPEG XL reader rejects valid images under 128 bytes.
        # Check the actual signature length without changing the submodule.
        set(jxl_input "${CMAKE_SOURCE_DIR}/src/jpegxl.imageio/jxlinput.cpp")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${jxl_input}")
        file(READ "${jxl_input}" reader)
        if (reader MATCHES "magic\\[128\\]")
            string(REPLACE "if (numRead != sizeof(magic))" "if (numRead < 2)" reader "${reader}")
            string(REPLACE "JxlSignatureCheck(magic, sizeof(magic))" "JxlSignatureCheck(magic, numRead)" reader "${reader}")
            set(jxl_input "${CMAKE_BINARY_DIR}/jxlinput.cpp")
            file(CONFIGURE OUTPUT "${jxl_input}" CONTENT "@reader@" @ONLY)
            get_target_property(sources OpenImageIO SOURCES)
            list(FILTER sources EXCLUDE REGEX "/jpegxl.imageio/jxlinput.cpp$")
            set_property(TARGET OpenImageIO PROPERTY SOURCES ${sources} "${jxl_input}")
        endif()
        if (WIN32 AND NOT JXL_BUILD_SHARED_LIBS)
            # FindJXL supplies library paths without libjxl's static export definitions.
            set_source_files_properties(
                "${jxl_input}"
                "${CMAKE_SOURCE_DIR}/src/jpegxl.imageio/jxloutput.cpp"
                TARGET_DIRECTORY OpenImageIO
                PROPERTIES COMPILE_DEFINITIONS "JXL_STATIC_DEFINE;JXL_THREADS_STATIC_DEFINE;JXL_CMS_STATIC_DEFINE")
        endif()
        file(WRITE "${CMAKE_BINARY_DIR}/probe.cpp" "int main() { return 0; }\n")
        add_executable(oiio_link_probe EXCLUDE_FROM_ALL "${CMAKE_BINARY_DIR}/probe.cpp")
        target_link_libraries(oiio_link_probe PRIVATE OpenImageIO)
    endfunction()
    cmake_file_api(QUERY API_VERSION 1 CODEMODEL 2)
    cmake_language(DEFER CALL oiio_link_probe)
    return()
endif()

cmake_minimum_required(VERSION 4.1)
file(GLOB probes "${build}/.cmake/api/v1/reply/target-oiio_link_probe-${config}-*.json")
list(GET probes 0 probe)
file(READ "${probe}" model)
string(JSON fragments GET "${model}" link commandFragments)
string(JSON count LENGTH "${fragments}")
math(EXPR last "${count} - 1")
set(libraries "")
foreach (i RANGE ${last})
    string(JSON role GET "${fragments}" ${i} role)
    string(JSON item GET "${fragments}" ${i} fragment)
    string(REPLACE "\\" "/" item "${item}")
    if (role STREQUAL "libraries" AND NOT item MATCHES "^lib/(lib)?OpenImageIO")
        # MinGW package configs may prefer DLL import libraries even when
        # the corresponding static archive is installed beside them.
        if (mingw AND item MATCHES "/(lib[^/]+)\\.dll\\.a$")
            set(name "${CMAKE_MATCH_1}")
            get_filename_component(dir "${item}" DIRECTORY)
            foreach (candidate "${deps}/${name}.a" "${deps}/${name}static.a" "${dir}/${name}.a")
                if (EXISTS "${candidate}")
                    set(item "\"${candidate}\"")
                    break()
                endif()
            endforeach()
        endif()
        # GNU-style linkers read this response file directly, bypassing the compiler driver.
        if (item MATCHES "^-Wl,(.*)$")
            string(REPLACE "," "\n" item "${CMAKE_MATCH_1}")
        endif()
        string(APPEND libraries "${item}\n")
    endif()
endforeach()
file(CONFIGURE OUTPUT "${output}" CONTENT "@libraries@" @ONLY)
