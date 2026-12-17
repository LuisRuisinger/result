// SPDX-License-Identifier: MIT
//
// Built with -ffreestanding: the header must pick its freestanding path on its own, avoid hosted
// headers, and still provide the full non-throwing API through its compat layer.

#include "support/check.hpp"

static_assert(!CPP_RESULT_HOSTED, "this test must be built with -ffreestanding");
static_assert(!CPP_RESULT_HAS_EXCEPTIONS);  // the hosted library's exceptions are off...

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

    Result<state, void> one_sided = Ok(state::busy);
    CHECK(one_sided.unwrap_ref() == state::busy);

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
    CHECK(half(6).map_or_else([](long e) { return e; }, [](int v) { return long{v}; }) == 3L);
    CHECK(half(7).or_else([](long) { return half(2); }).unwrap() == 1);
    CHECK(half(2) == Ok(1));

    Result<state, void> one_sided = Ok(state::busy);
    CHECK(one_sided.is_ok() && one_sided.unwrap_ref() == state::busy);

    int                  target = 0;
    Result<int &, int &> ref = Ok(target);
    CHECK(&ref.unwrap_ref() == &target);

    Result<void, void> unit = Err();
    CHECK(unit.is_err());

    return true;
}

#if defined(__cpp_exceptions) || defined(__EXCEPTIONS)
// ...but the language's are usually still on. A switch of branches whose construction throws must
// then restore the old payload, as in a hosted build; it used to skip the rollback and leave the
// Result naming a payload it had already destroyed.
int owners_alive = 0;

struct owner {
    int value;
    explicit owner(int v) noexcept
        : value(v)
    {
        ++owners_alive;
    }
    owner(owner &&other) noexcept
        : value(other.value)
    {
        ++owners_alive;
    }
    owner(const owner &other) noexcept
        : value(other.value)
    {
        ++owners_alive;
    }
    owner &operator=(const owner &) = delete;
    ~owner()
    {
        --owners_alive;
    }
};

bool fragile_throws = false;

struct fragile {
    int value;
    explicit fragile(int v) noexcept
        : value(v)
    {
    }
    fragile(const fragile &other)
        : value(other.value)
    {
        if (fragile_throws)
            throw 42;
    }
    fragile &operator=(const fragile &) = default;
};

bool rollback_without_the_hosted_library()
{
    {
        Result<fragile, owner> a = Err(owner(1));
        Result<fragile, owner> b = Ok(fragile(2));
        fragile_throws = true;
        bool caught = false;
        try {
            a = b;
        } catch (int) {
            caught = true;
        }
        fragile_throws = false;
        CHECK(caught);
        CHECK(a.is_err() && a.unwrap_err_ref().value == 1);
    }
    CHECK(owners_alive == 0);  // every owner destroyed exactly once

    return true;
}
#else
bool rollback_without_the_hosted_library()
{
    return true;
}
#endif

}  // namespace

// Freestanding, main has no special meaning to the compiler: clang mangles it like any other
// function unless it is given C linkage.
extern "C" int main()
{
    constant_evaluation();
    exercise();
    rollback_without_the_hosted_library();
    return test::report();
}
