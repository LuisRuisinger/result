# ==================================================================================================
# Test suite: one executable per file and standard, registered as result.<name>.cxx<std>.
# static.cpp passes by compiling; the others also return non-zero on a failed CHECK.
# ==================================================================================================

set(CPP_RESULT_TEST_STANDARDS 17 23 CACHE STRING "C++ standards to build the test suite for")
option(CPP_RESULT_WARNINGS_AS_ERRORS "Treat warnings as errors in the test suite" ON)

add_library(cpp_result_test_options INTERFACE)
target_link_libraries(cpp_result_test_options INTERFACE cpp::result)
target_include_directories(cpp_result_test_options INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

if (MSVC)
    target_compile_options(cpp_result_test_options INTERFACE /W4 /permissive- /Zc:__cplusplus
            $<$<BOOL:${CPP_RESULT_WARNINGS_AS_ERRORS}>:/WX>)
else ()
    target_compile_options(cpp_result_test_options INTERFACE
            -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wold-style-cast
            # GCC's optimizer cannot see that a union member is only read behind its discriminator
            # (the same false positive std::optional triggers); sanitizer runs cover real cases.
            $<$<CXX_COMPILER_ID:GNU>:-Wno-maybe-uninitialized>
            $<$<BOOL:${CPP_RESULT_WARNINGS_AS_ERRORS}>:-Werror>)
endif ()

if (CPP_RESULT_ENABLE_SANITIZERS)
    target_compile_options(cpp_result_test_options INTERFACE
            -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    target_link_options(cpp_result_test_options INTERFACE -fsanitize=address,undefined)
endif ()

if (CPP_RESULT_ENABLE_CLANG_TIDY)
    find_program(CPP_RESULT_CLANG_TIDY_EXE NAMES clang-tidy REQUIRED)
endif ()

set(_cpp_result_tests static behavior ownership niche failure)
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    list(APPEND _cpp_result_tests freestanding)
endif ()

foreach (_name IN LISTS _cpp_result_tests)
    foreach (_std IN LISTS CPP_RESULT_TEST_STANDARDS)
        set(_target result_${_name}_cxx${_std})

        add_executable(${_target} ${_name}.cpp)
        target_link_libraries(${_target} PRIVATE cpp_result_test_options)
        set_target_properties(${_target} PROPERTIES
                CXX_STANDARD ${_std}
                CXX_STANDARD_REQUIRED ON
                CXX_EXTENSIONS OFF
        )
        if (_name STREQUAL "freestanding")
            target_compile_options(${_target} PRIVATE -ffreestanding)
        endif ()
        if (CPP_RESULT_ENABLE_CLANG_TIDY)
            set_target_properties(${_target} PROPERTIES CXX_CLANG_TIDY "${CPP_RESULT_CLANG_TIDY_EXE}")
        endif ()

        add_test(NAME result.${_name}.cxx${_std} COMMAND ${_target})
    endforeach ()
endforeach ()
