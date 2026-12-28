# Compiles HLSL together with the game: a mistake in a shader stops the build and not the running game.
#
#   small_caliber_add_shaders(<target> <folder> <file.hlsl>... [VERTEX_ONLY <file.hlsl>...] [SHARED <file.hlsli>...])
#
# Creates a target that compiles every file with DXC. One file holds all stages of one pass, so it gives several
# compiled files: Mesh.hlsl becomes Mesh.Vertex.cso and Mesh.Pixel.cso in the folder. All of them are listed in the property
# COMPILED_FILES of the target. The files after VERTEX_ONLY have no pixel shader, because they draw nothing but depth.
# Those after SHARED are included by the others: when one of them changes, everything is compiled again.

function(small_caliber_add_shaders target output_dir)
    cmake_parse_arguments(PARSE_ARGV 2 ARG "" "" "VERTEX_ONLY;SHARED")
    set(SOURCES ${ARG_UNPARSED_ARGUMENTS} ${ARG_VERTEX_ONLY})

    set(OPTIONS
        -nologo
        -WX                             # Warnings are errors
        -HV 2021                        # The newest finished version of the language
        -fdiagnostics-format=msvc       # Errors in the form of Visual Studio: a double click opens the line
        $<IF:$<CONFIG:Debug>,-Od,-O3>   # No optimization in Debug...
        $<$<CONFIG:Debug>:-Zi>          # ...and debug information inside the file, so that RenderDoc and PIX show the
        $<$<CONFIG:Debug>:-Qembed_debug> # source code
    )

    set(SHARED_PATHS ${ARG_SHARED})
    list(TRANSFORM SHARED_PATHS PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/)

    set(COMPILED_FILES)
    foreach(SOURCE IN LISTS SOURCES)
        cmake_path(ABSOLUTE_PATH SOURCE OUTPUT_VARIABLE SOURCE_PATH)
        cmake_path(GET SOURCE STEM NAME)
        set(VERTEX_FILE ${output_dir}/${NAME}.Vertex.cso)

        set(PIXEL_FILE)
        set(PIXEL_COMMAND)
        if(NOT SOURCE IN_LIST ARG_VERTEX_ONLY)
            set(PIXEL_FILE ${output_dir}/${NAME}.Pixel.cso)
            set(PIXEL_COMMAND COMMAND ${DIRECTX_DXC_TOOL} ${OPTIONS} -T ps_6_6 -E PixelMain -Fo ${PIXEL_FILE} ${SOURCE_PATH})
        endif()

        add_custom_command(
            OUTPUT ${VERTEX_FILE} ${PIXEL_FILE}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${output_dir}
            COMMAND ${DIRECTX_DXC_TOOL} ${OPTIONS} -T vs_6_6 -E VertexMain -Fo ${VERTEX_FILE} ${SOURCE_PATH}
            ${PIXEL_COMMAND}
            DEPENDS ${SOURCE_PATH} ${SHARED_PATHS}
            COMMENT "Compiling ${NAME}.hlsl"
            COMMAND_EXPAND_LISTS
            VERBATIM
        )
        list(APPEND COMPILED_FILES ${VERTEX_FILE} ${PIXEL_FILE})
    endforeach()

    add_custom_target(${target} DEPENDS ${COMPILED_FILES} SOURCES ${SOURCES} ${ARG_SHARED})
    set_target_properties(${target} PROPERTIES COMPILED_FILES "${COMPILED_FILES}")
    # Visual Studio would compile the files a second time with its own, older compiler.
    set_source_files_properties(${SOURCES} PROPERTIES VS_TOOL_OVERRIDE None)
endfunction()
