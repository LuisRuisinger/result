// SPDX-License-Identifier: MIT
//
// Built with -ffreestanding: the header must pick its freestanding path on its own, avoid hosted
// headers, and still provide the full non-throwing API through its compat layer.

#include "support/check.hpp"

static_assert(!CPP_RESULT_HOSTED, "this test must be built with -ffreestanding");
static_assert(!CPP_RESULT_HAS_EXCEPTIONS);

namespace {

using cpp::result::Err;
using cpp::result::Ok;
using cpp::result::Result;

enum class state : unsigned char {
    idle,
    busy
};

Result<int, long> half(int v)
{
    if (v % 2 != 0)
        return Err(static_cast<long>(v));
    return Ok(v / 2);
}

// Constant evaluation in a freestanding build (std::construct_at from <memory> where available).
TEST_CONSTEXPR bool constant_evaluation()
{
    CHECK(Result<int, long>(Ok(4)).map([](int v) { return v / 2; }).unwrap() == 2);

    Result<state, void> niche = Ok(state::busy);
    CHECK(niche.unwrap_ref() == state::busy);

    Result<void, long> err = Err(1L);
    CHECK(err.unwrap_err_ref() == 1L);

    return true;
}

CONSTEXPR_CHECK(constant_evaluation());

bool exercise()
{
    CHECK(half(8).and_then(half).unwrap() == 2);
    CHECK(half(3).unwrap_err() == 3L);
    CHECK(half(4).map([](int v) { return v + 1; }).unwrap_or(0) == 3);
    CHECK(half(5).map_err([](long e) { return e * 2; }).unwrap_err() == 10L);
    CHECK(half(6).map_or_else([](int v) { return long{v}; }, [](long e) { return e; }) == 3L);
    CHECK(half(7).or_else([](long) { return half(2); }).unwrap() == 1);
    CHECK(half(2) == Ok(1));

    Result<state, void> niche = Ok(state::busy);
    CHECK(niche.is_ok() && niche.unwrap_ref() == state::busy);

    int                  target = 0;
    Result<int &, int &> ref = Ok(target);
    CHECK(&ref.unwrap_ref() == &target);

    Result<void, void> unit = Err();
    CHECK(unit.is_err());

    return true;
}

}  // namespace

// Freestanding, main has no special meaning to the compiler: clang mangles it like any other
// function unless it is given C linkage.
extern "C" int main()
{
    constant_evaluation();
    exercise();
    return test::report();
}
