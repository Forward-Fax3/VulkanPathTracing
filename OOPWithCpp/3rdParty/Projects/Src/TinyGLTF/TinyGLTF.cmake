set(TINYGLTF_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/OOPWithCpp/3rdParty/Projects/Src/TinyGLTF)

foreach (Target TinyGLTF_SSE4_2 TinyGLTF_AVX2 TinyGLTF_AVX512)
    add_library(${Target} STATIC
            ${TINYGLTF_SOURCE_DIR}/tiny_gltf_v3.c
            ${TINYGLTF_SOURCE_DIR}/tiny_gltf_v3.h
            ${TINYGLTF_SOURCE_DIR}/tinygltf_json_c.h
    )

    target_include_directories(${Target} PUBLIC
            ${TINYGLTF_SOURCE_DIR}
    )

    target_compile_definitions(${Target} PRIVATE
            TINYGLTF3_ENABLE_FS
    )

    set_target_properties(${Target} PROPERTIES
            OUTPUT_NAME ${Target}
            ARCHIVE_OUTPUT_DIRECTORY ${OUTPUT_DIR}/TinyGLTF
            LIBRARY_OUTPUT_DIRECTORY ${OUTPUT_DIR}/TinyGLTF
            RUNTIME_OUTPUT_DIRECTORY ${OUTPUT_DIR}/TinyGLTF
            POSITION_INDEPENDENT_CODE True
            INTERPROCEDURAL_OPTIMIZATION ${LTO_ENABLED}
    )

    target_link_options(${Target} PRIVATE
            ${Polly_LINK_FLAGS}
    )

    if (MINGW AND LTO_ENABLED)
        set_target_properties(${Target} PROPERTIES
                INTERPROCEDURAL_OPTIMIZATION false
        )
        target_compile_options(${Target} PRIVATE -flto=thin)
    endif()
endforeach()

target_compile_options(TinyGLTF_SSE4_2 PRIVATE ${SSE42_FLAGS})
target_compile_options(TinyGLTF_AVX2 PRIVATE ${AVX2_FLAGS})
target_compile_options(TinyGLTF_AVX512 PRIVATE ${AVX512_FLAGS})
