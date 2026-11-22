cmake_minimum_required(VERSION 3.23)

# The version lives in the header only; read it from there so the two can't drift.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/include/cpp/result/result.hpp" _cpp_result_header)
foreach (_part MAJOR MINOR PATCH)
    string(REGEX MATCH "#define CPP_RESULT_VERSION_${_part} +([0-9]+)" _ "${_cpp_result_header}")
    set(_cpp_result_${_part} "${CMAKE_MATCH_1}")
endforeach ()
unset(_cpp_result_header)

project(cpp_result
        VERSION ${_cpp_result_MAJOR}.${_cpp_result_MINOR}.${_cpp_result_PATCH}
        DESCRIPTION "A Rust-inspired Result<T, E> type for C++17 and later"
        HOMEPAGE_URL "https://github.com/LuisRuisinger/cpp_result"
        LANGUAGES CXX
)

# ==================================================================================================
# Library
# ==================================================================================================

add_library(result INTERFACE)
add_library(cpp::result ALIAS result)

target_sources(result
        INTERFACE FILE_SET HEADERS
        BASE_DIRS include
        FILES include/cpp/result/result.hpp
)

target_compile_features(result INTERFACE cxx_std_17)

# ==================================================================================================
# Development
# ==================================================================================================

if (PROJECT_IS_TOP_LEVEL)
    option(CPP_RESULT_ENABLE_CLANG_TIDY "Enable clang-tidy" OFF)
    option(CPP_RESULT_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

    if (CPP_RESULT_ENABLE_CLANG_TIDY)
        find_program(CPP_RESULT_CLANG_TIDY_EXE NAMES clang-tidy REQUIRED)
    endif ()

    include(CTest)
    if (BUILD_TESTING)
        add_subdirectory(tests)
    endif ()
endif ()

# ==================================================================================================
# Install / package config
# ==================================================================================================

option(CPP_RESULT_INSTALL "Generate install rules for cpp_result" ${PROJECT_IS_TOP_LEVEL})

if (CPP_RESULT_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)

    # Header-only and therefore architecture independent, so the package config belongs under
    # share/ rather than a (possibly multiarch-suffixed) lib/ directory.
    set(_cpp_result_cmake_dir ${CMAKE_INSTALL_DATADIR}/cmake/cpp_result)

    install(TARGETS result EXPORT result_targets FILE_SET HEADERS)

    install(EXPORT result_targets
            FILE cpp_resultTargets.cmake
            NAMESPACE cpp::
            DESTINATION ${_cpp_result_cmake_dir}
    )

    configure_package_config_file(cmake/cpp_resultConfig.cmake.in
            ${PROJECT_BINARY_DIR}/cpp_resultConfig.cmake
            INSTALL_DESTINATION ${_cpp_result_cmake_dir}
    )

    # Pre-1.0 has no cross-minor compatibility guarantee, so require a matching minor version.
    write_basic_package_version_file(${PROJECT_BINARY_DIR}/cpp_resultConfigVersion.cmake
            COMPATIBILITY SameMinorVersion
            ARCH_INDEPENDENT
    )

    install(FILES
            ${PROJECT_BINARY_DIR}/cpp_resultConfig.cmake
            ${PROJECT_BINARY_DIR}/cpp_resultConfigVersion.cmake
            DESTINATION ${_cpp_result_cmake_dir}
    )

    install(FILES ${PROJECT_SOURCE_DIR}/LICENSE
            DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/licenses/cpp_result
    )
endif ()
