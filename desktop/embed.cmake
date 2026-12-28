function(embed_office target assets fonts)
    file(GLOB office LIST_DIRECTORIES false CONFIGURE_DEPENDS
        "${assets}/*.png" "${assets}/*.jpg" "${assets}/*.ogg")
    if(NOT EXISTS "${assets}/inside.ogg" OR NOT EXISTS "${assets}/founder.jpg")
        message(FATAL_ERROR "Missing office images or recordings in ${assets}")
    endif()
    set(inputs ${office}
        "${fonts}/DejaVuSans.ttf"
        "${fonts}/DejaVuSansCondensed-Bold.ttf"
        "${fonts}/DejaVuSansMono.ttf")

    if(APPLE)
        set(assembly ".section __TEXT,__const\n")
        set(visibility ".private_extern")
        set(prefixSymbol "_")
    else()
        set(assembly ".section .rodata.office,\"a\",@progbits\n")
        set(visibility ".hidden")
        set(prefixSymbol "")
    endif()
    set(declarations "")
    set(entries "")
    set(index 0)
    foreach(path IN LISTS inputs)
        if(NOT EXISTS "${path}" OR IS_DIRECTORY "${path}")
            message(FATAL_ERROR "Missing office file: ${path}")
        endif()
        get_filename_component(name "${path}" NAME)
        if(path IN_LIST office)
            set(prefix office)
        else()
            set(prefix fonts)
        endif()
        string(REPLACE "\\" "\\\\" source "${path}")
        string(REPLACE "\"" "\\\"" source "${source}")
        string(REPLACE "\\" "\\\\" name "${name}")
        string(REPLACE "\"" "\\\"" name "${name}")
        set(symbol "sa_asset_${index}")
        set(label "${prefixSymbol}${symbol}")
        string(APPEND assembly
            ".balign 8\n"
            ".globl ${label}_size\n.globl ${label}\n"
            "${visibility} ${label}_size\n${visibility} ${label}\n"
            "${label}_size: .quad Lend_${index} - ${label}\n"
            "${label}: .incbin \"${source}\"\n"
            "Lend_${index}:\n")
        string(APPEND declarations
            "extern const unsigned char ${symbol}[];\n"
            "extern const std::uint64_t ${symbol}_size;\n")
        string(APPEND entries "    {\"${prefix}/${name}\", ${symbol}, &${symbol}_size},\n")
        math(EXPR index "${index} + 1")
    endforeach()
    if(NOT APPLE)
        string(APPEND assembly ".section .note.GNU-stack,\"\",@progbits\n")
    endif()

    set(output "${CMAKE_CURRENT_BINARY_DIR}/${target}-office")
    file(CONFIGURE OUTPUT "${output}/assets.s" CONTENT "@assembly@" @ONLY)
    file(CONFIGURE OUTPUT "${output}/assets.inc" CONTENT
        "extern \"C\" {\n@declarations@}\nconstexpr Asset assets[] = {\n@entries@};\n" @ONLY)
    # Assemblers do not consistently list .incbin inputs in their dependency files.
    set_source_files_properties("${output}/assets.s" PROPERTIES OBJECT_DEPENDS "${inputs}")
    target_sources(${target} PRIVATE "${output}/assets.s"
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/assets.cpp")
    target_include_directories(${target} PRIVATE "${output}")
    target_compile_definitions(${target} PRIVATE SA_EMBEDDED_ASSETS=1 SA_ASSET_DIRECTORY="office" SA_FONT_DIRECTORY="fonts")
endfunction()
