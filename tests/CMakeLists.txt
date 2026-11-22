# ================================================================================================
# Layout tests
# ================================================================================================

add_executable(result_layout_tests
        layout_tests.cpp
)

target_link_libraries(result_layout_tests
        PRIVATE
        cpp::result
)

# The library targets C++17, so the layout contract is asserted at that baseline rather than at
# whatever the toolchain happens to default to.
target_compile_features(result_layout_tests PRIVATE cxx_std_17)

# ================================================================================================
# clang-tidy
# ================================================================================================

if (CPP_RESULT_ENABLE_CLANG_TIDY)
    set_target_properties(result_layout_tests
            PROPERTIES
            CXX_CLANG_TIDY "${CPP_RESULT_CLANG_TIDY_EXE}"
    )
endif ()

# ================================================================================================
# Sanitizers
# ================================================================================================

if (CPP_RESULT_ENABLE_SANITIZERS)
    if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(result_layout_tests
                PRIVATE
                -fsanitize=address,undefined
                -fno-omit-frame-pointer
        )

        target_link_options(result_layout_tests
                PRIVATE
                -fsanitize=address,undefined
        )
    else ()
        message(WARNING
                "CPP_RESULT_ENABLE_SANITIZERS is currently supported only with GCC and Clang"
        )
    endif ()
endif ()

# ================================================================================================
# CTest registration
# ================================================================================================

add_test(
        NAME result.layout
        COMMAND result_layout_tests
)
