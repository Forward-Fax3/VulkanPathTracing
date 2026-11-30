add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/OOPWithCpp/3rdParty/Projects/git/RTXDI EXCLUDE_FROM_ALL)

get_target_property(RTXDI_SOURCE_DIR Rtxdi SOURCE_DIR)
get_target_property(RTXDI_RAW_SOURCES Rtxdi SOURCES)

set(RTXDI_SOURCES "")
foreach (src ${RTXDI_RAW_SOURCES})
    # leave generator expressions and absolute paths alone
    if (src MATCHES "^\\$<" OR IS_ABSOLUTE "${src}")
        list(APPEND RTXDI_SOURCES "${src}")
    else ()
        list(APPEND RTXDI_SOURCES "${RTXDI_SOURCE_DIR}/${src}")
    endif ()
endforeach ()

foreach (Target RTXDI_SSE4_2 RTXDI_AVX2 RTXDI_AVX512)
    add_library(${Target} STATIC ${RTXDI_SOURCES})

    target_include_directories(${Target} PUBLIC
            ${RTXDI_SOURCE_DIR}/Include)

    target_compile_features(${Target} PRIVATE cxx_std_17)

    set_target_properties(${Target} PROPERTIES
            POSITION_INDEPENDENT_CODE True
            INTERPROCEDURAL_OPTIMIZATION ${LTO_ENABLED}
            OUTPUT_NAME ${Target}
            ARCHIVE_OUTPUT_DIRECTORY ${OUTPUT_DIR}/RTXDI)
endforeach ()

target_compile_options(RTXDI_SSE4_2 PRIVATE ${SSE42_FLAGS})
target_compile_options(RTXDI_AVX2   PRIVATE ${AVX2_FLAGS})
target_compile_options(RTXDI_AVX512 PRIVATE ${AVX512_FLAGS})
