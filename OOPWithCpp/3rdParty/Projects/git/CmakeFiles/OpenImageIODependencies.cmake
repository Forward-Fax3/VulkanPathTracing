# OpenImageIO configures these dependencies in separate CMake processes.
if (NOT "$ENV{OIIO_PARENT_TOOLCHAIN}" STREQUAL "")
    include("$ENV{OIIO_PARENT_TOOLCHAIN}")
endif()

if (PROJECT_NAME STREQUAL "libdeflate" AND "$ENV{OIIO_COMPILER}" MATCHES "^Clang-([0-9]+)")
    # libdeflate 1.23 uses the obsolete evex512 attribute for two dispatch paths.
    if (CMAKE_MATCH_1 GREATER_EQUAL 22)
        set(CMAKE_C_FLAGS_INIT "-DLIBDEFLATE_ASSEMBLER_DOES_NOT_SUPPORT_AVX512VNNI -DLIBDEFLATE_ASSEMBLER_DOES_NOT_SUPPORT_VPCLMULQDQ")
    endif()
elseif (PROJECT_NAME STREQUAL "minizip-ng")
    # Use the ZLIB supplied by OpenImageIO. Only minizip-ng ships FindZLIBNG.cmake,
    # so consumers cannot resolve its exported ZLIBNG dependency on some hosts.
    set(CMAKE_DISABLE_FIND_PACKAGE_ZLIBNG ON)
elseif (PROJECT_NAME STREQUAL "YAML_CPP" AND NOT "$ENV{OIIO_COMPILER}" MATCHES "^MSVC-")
    # yaml-cpp 0.8 assumes the standard library includes cstdint transitively.
    set(CMAKE_CXX_FLAGS_INIT "-include cstdint")
elseif (PROJECT_NAME STREQUAL "OpenColorIO" AND "$ENV{OIIO_MINGW}")
    # MinGW's std::ifstream lacks the std::wstring overload used by OCIO 2.5.
    set(file_transform "${CMAKE_SOURCE_DIR}/src/OpenColorIO/transforms/FileTransform.cpp")
    file(READ "${file_transform}" source)
    string(REPLACE "Platform::filenameToUTF(filepath), mode"
                   "Platform::filenameToUTF(filepath).c_str(), mode" fixed "${source}")
    if (NOT source STREQUAL fixed)
        file(WRITE "${file_transform}" "${fixed}")
    endif()
endif()
