cmake_minimum_required(VERSION 3.23)

# The version lives in the header only; read it from there so the two can't drift.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/include/result/result.hpp" _result_header)
foreach (_part MAJOR MINOR PATCH)
    string(REGEX MATCH "#define CPP_RESULT_VERSION_${_part} +([0-9]+)" _ "${_result_header}")
    set(_result_${_part} "${CMAKE_MATCH_1}")
endforeach ()

project(result
        VERSION ${_result_MAJOR}.${_result_MINOR}.${_result_PATCH}
        LANGUAGES CXX
)

# ================================================================================================
# Library
# ================================================================================================

add_library(result INTERFACE)
add_library(lsr::result ALIAS result)

target_sources(result
        INTERFACE FILE_SET HEADERS
        BASE_DIRS include
        FILES include/result/result.hpp
)

target_compile_features(result INTERFACE cxx_std_17)

# ================================================================================================
# Development (only when result is the top-level project, never for FetchContent consumers)
# ================================================================================================

if (PROJECT_IS_TOP_LEVEL)
    option(RESULT_ENABLE_CLANG_TIDY "Enable clang-tidy" OFF)
    option(RESULT_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

    if (RESULT_ENABLE_CLANG_TIDY)
        find_program(CLANG_TIDY_EXE NAMES clang-tidy REQUIRED)
    endif ()

    include(CTest)
    if (BUILD_TESTING)
        add_subdirectory(tests)
    endif ()
endif ()

# ================================================================================================
# Install / package config
# ================================================================================================

option(RESULT_INSTALL "Generate install rules for result" ${PROJECT_IS_TOP_LEVEL})

if (RESULT_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)

    set(_result_cmake_dir ${CMAKE_INSTALL_LIBDIR}/cmake/result)

    install(TARGETS result EXPORT result_targets FILE_SET HEADERS)

    # No dependencies, so the exported targets file is the whole package config.
    install(EXPORT result_targets
            FILE resultConfig.cmake
            NAMESPACE lsr::
            DESTINATION ${_result_cmake_dir}
    )

    write_basic_package_version_file(${PROJECT_BINARY_DIR}/resultConfigVersion.cmake
            COMPATIBILITY SameMajorVersion
            ARCH_INDEPENDENT
    )

    install(FILES ${PROJECT_BINARY_DIR}/resultConfigVersion.cmake
            DESTINATION ${_result_cmake_dir}
    )
endif ()
