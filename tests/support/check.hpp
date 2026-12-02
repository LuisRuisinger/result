// SPDX-License-Identifier: MIT
//
// Minimal check harness. No framework: every test file is its own executable, and a test passes
// when it compiles (static checks) and its main() returns 0 (runtime checks).
//
// Test bodies are written once and run twice where possible:
//
//     TEST_CONSTEXPR bool some_test() { ...; CHECK(x); ...; return true; }
//     CONSTEXPR_CHECK(some_test());   // at compile time on C++20+: UB becomes a compile error
//     int main() { some_test(); return test::report(); }   // at runtime, under sanitizers in CI
//
// CHECK inside a constant evaluation calls a non-constexpr function on failure, so a failing check
// there is a compile error rather than a silent pass.

#ifndef CPP_RESULT_TESTS_SUPPORT_CHECK_HPP_
#define CPP_RESULT_TESTS_SUPPORT_CHECK_HPP_

#include <cpp/result/result.hpp>

#if CPP_RESULT_HOSTED
#    include <cstdio>
#endif

#if CPP_RESULT_AT_LEAST_CPP20 && CPP_RESULT_HOSTED
#    define TEST_CONSTEXPR             constexpr
#    define CONSTEXPR_CHECK(...)       static_assert(__VA_ARGS__)
#    define TEST_HAS_CONSTEXPR_RESULTS 1
#else
#    define TEST_CONSTEXPR
#    define CONSTEXPR_CHECK(...)       static_assert(true)
#    define TEST_HAS_CONSTEXPR_RESULTS 0
#endif

namespace test {

inline int &failure_count() noexcept
{
    static int count = 0;
    return count;
}

inline void fail(const char *expression, const char *file, int line) noexcept
{
#if CPP_RESULT_HOSTED
    std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", file, line, expression);
#else
    (void) expression;
    (void) file;
    (void) line;
#endif
    ++failure_count();
}

inline int report() noexcept
{
#if CPP_RESULT_HOSTED
    if (failure_count() != 0)
        std::fprintf(stderr, "%d check(s) failed\n", failure_count());
#endif
    return failure_count() == 0 ? 0 : 1;
}

}  // namespace test

#define CHECK(...) \
    ((__VA_ARGS__) ? static_cast<void>(0) : ::test::fail(#__VA_ARGS__, __FILE__, __LINE__))

#endif  // CPP_RESULT_TESTS_SUPPORT_CHECK_HPP_
