# Compiler options shared by all our targets.
# Set per target (PRIVATE), so they never reach third-party code.

function(small_caliber_set_compiler_options target)
    target_compile_options(${target} PRIVATE
        /W4                     # High warning level
        /WX                     # Warnings are errors
        /permissive-            # Strict standard conformance
        /utf-8                  # Source and execution character sets are UTF-8
        /Zc:__cplusplus         # Report the real standard in __cplusplus
        /external:anglebrackets # Headers included with <...> are external...
        /external:W0            # ...and produce no warnings
        /MP                     # Compile source files in parallel

        # Useful warnings that are off even at /W4. "/w1NNNN" turns warning NNNN on.
        /w14062                 # A switch over an enum misses a value and has no default
        /w14242                 # Conversion that may lose data
        /w14254                 # The same for bit fields
        /w14263                 # A function looks like an override but does not override anything
        /w14265                 # A class with virtual functions has no virtual destructor
        /w14287                 # An unsigned value compared with a negative constant
        /w14296                 # A comparison that is always true or always false
        /w14826                 # A conversion that extends the sign unexpectedly
        /w15038                 # Members are initialized in another order than they are written
    )

    target_compile_definitions(${target} PRIVATE
        NOMINMAX            # <Windows.h> defines no macros min and max, which break std::min and std::max
        WIN32_LEAN_AND_MEAN # <Windows.h> leaves out its rarely used parts
        UNICODE             # Windows functions take UTF-16 text
        _UNICODE
    )
endfunction()
