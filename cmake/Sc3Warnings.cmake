# Compiler flags of the portable build.
#
# Two of them are not negotiable, because they define the value model that the
# reconstructed sources were written in (Watcom C/C++ 10.0a):
#   * C11                     - 32-bit int, fixed-width types, no surprises
#   * unsigned char           - wcc386 `char` semantics  (/J on MSVC, -funsigned-char elsewhere)
# sc3_types.h has a static assertion that fails loudly when the second is missing.

function(sc3_apply_flags target)
    set_property(TARGET ${target} PROPERTY C_STANDARD 11)
    set_property(TARGET ${target} PROPERTY C_STANDARD_REQUIRED ON)
    set_property(TARGET ${target} PROPERTY C_EXTENSIONS OFF)

    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /J /utf-8)
        target_compile_definitions(${target} PRIVATE
            _CRT_SECURE_NO_WARNINGS
            _CRT_NONSTDC_NO_WARNINGS
            WIN32_LEAN_AND_MEAN
            NOMINMAX)
        if(SC3_WERROR)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wshadow -Wpointer-arith -Wcast-align
            -funsigned-char
            -fno-strict-aliasing)
        if(SC3_32BIT)
            target_compile_options(${target} PRIVATE -m32)
            target_link_options(${target} PRIVATE -m32)
        endif()
        if(SC3_WERROR)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()
