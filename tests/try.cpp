// SPDX-License-Identifier: MIT
//
// CPP_RESULT_TRY: early return of the error, the unwrapped value (or a try_reference) otherwise.
// GCC and Clang only (GNU statement expressions). Bodies marked TEST_CONSTEXPR also run at compile
// time on C++20.

#include <string>
#include <type_traits>
#include <utility>

#include "support/check.hpp"
#include "support/tracked.hpp"

#ifndef CPP_RESULT_TRY
#    error "CPP_RESULT_TRY must be available with GCC and Clang"
#endif

namespace {

using cpp::result::Err;
using cpp::result::Ok;
using cpp::result::Result;

TEST_CONSTEXPR Result<int, long> half(int v)
{
    if (v % 2 != 0)
        return Err(static_cast<long>(v));
    return Ok(v / 2);
}

// -------------------------------------------------------------------------------------------------
// Values, void payloads and error conversion
// -------------------------------------------------------------------------------------------------

TEST_CONSTEXPR Result<int, long> quarter(int v)
{
    const int h = CPP_RESULT_TRY(half(v));
    return Ok(CPP_RESULT_TRY(half(h)));
}

TEST_CONSTEXPR Result<void, long> check_even(int v)
{
    if (v % 2 != 0)
        return Err(static_cast<long>(v));
    return Ok();
}

TEST_CONSTEXPR Result<int, long> checked_double(int v)
{
    CPP_RESULT_TRY(check_even(v));
    return Ok(v * 2);
}

// The error converts into the enclosing function's error type.
TEST_CONSTEXPR Result<long, long long> widened(int v)
{
    return Ok(static_cast<long>(CPP_RESULT_TRY(half(v))));
}

TEST_CONSTEXPR Result<int, void> maybe(bool ok)
{
    if (ok)
        return Ok(1);
    return Err();
}

TEST_CONSTEXPR Result<int, void> void_error(bool ok)
{
    return Ok(CPP_RESULT_TRY(maybe(ok)) + 1);
}

// Nested uses get distinct hidden names (no -Wshadow).
TEST_CONSTEXPR Result<int, long> nested(int v)
{
    return Ok(CPP_RESULT_TRY(half(CPP_RESULT_TRY(half(v)))));
}

TEST_CONSTEXPR bool values()
{
    auto ok = quarter(8);
    auto stopped = quarter(6);  // 6 -> 3, then 3 is odd
    CHECK(ok.unwrap_ref() == 2);
    CHECK(stopped.unwrap_err_ref() == 3L);

    auto even = checked_double(4);
    auto odd = checked_double(5);
    CHECK(even.unwrap_ref() == 8);
    CHECK(odd.unwrap_err_ref() == 5L);

    auto wide = widened(3);
    CHECK(wide.unwrap_err_ref() == 3LL);

    auto some = void_error(true);
    auto none = void_error(false);
    CHECK(some.unwrap_ref() == 2);
    CHECK(none.is_err());

    auto deep = nested(8);
    auto shallow = nested(6);
    CHECK(deep.unwrap_ref() == 2);
    CHECK(shallow.unwrap_err_ref() == 3L);

    return true;
}

// In a constant expression only the Ok path works: GCC and Clang cannot evaluate a return from
// inside a statement expression, so an Err there makes the evaluation non-constant.
TEST_CONSTEXPR bool values_at_compile_time()
{
    CHECK(quarter(8).unwrap() == 2);
    CHECK(checked_double(4).unwrap() == 8);
    CHECK(void_error(true).unwrap() == 2);
    CHECK(nested(8).unwrap() == 2);
    return true;
}

CONSTEXPR_CHECK(values_at_compile_time());

// -------------------------------------------------------------------------------------------------
// References
// -------------------------------------------------------------------------------------------------

int  target = 1;
long error_target = 2;

Result<int &, long> find(bool ok)
{
    if (ok)
        return Ok(target);
    return Err(3L);
}

struct point {
    int x = 0;
};

point origin;

Result<const point &, long> find_point()
{
    return Ok(origin);
}

void bump(int &v)
{
    v += 100;
}

// T &x = CPP_RESULT_TRY(...) binds to the referent itself.
Result<int *, long> address_of_found(bool ok)
{
    int &found = CPP_RESULT_TRY(find(ok));
    found += 10;
    return Ok(&found);
}

// auto deduces the holder; get(), operator*, operator-> and conversion reach the referent.
Result<void, long> through_the_holder()
{
    auto held = CPP_RESULT_TRY(find(true));
    static_assert(std::is_same_v<decltype(held), cpp::result::try_reference<int>>);
    held.get() += 1;
    *held += 1;
    bump(held);  // converts to int&

    auto constant = CPP_RESULT_TRY(find_point());
    static_assert(std::is_same_v<decltype(constant), cpp::result::try_reference<const point>>);
    static_assert(std::is_same_v<decltype(constant->x), int>);
    const point &same = constant;
    if (&same != &origin || &constant.get() != &origin)
        return cpp::result::Err(-1L);
    return Ok();
}

Result<int, long &> fails_by_reference()
{
    return Err(error_target);
}

Result<void, long &> forwards_reference_error()
{
    CPP_RESULT_TRY(fails_by_reference());
    return Ok();
}

bool references()
{
    target = 1;
    auto found = address_of_found(true);
    CHECK(found.unwrap_ref() == &target);
    CHECK(target == 11);  // the referent itself was modified, not a copy

    auto missing = address_of_found(false);
    CHECK(missing.unwrap_err_ref() == 3L);

    target = 0;
    auto held = through_the_holder();
    CHECK(held.is_ok());
    CHECK(target == 102);  // every write reached the referent

    auto forwarded = forwards_reference_error();
    CHECK(&forwarded.unwrap_err_ref() == &error_target);

    return true;
}

// -------------------------------------------------------------------------------------------------
// Evaluation, named Results and lambdas
// -------------------------------------------------------------------------------------------------

int evaluations = 0;

Result<int, long> counted(int v)
{
    ++evaluations;
    return Ok(v);
}

Result<int, long> evaluate_once()
{
    return Ok(CPP_RESULT_TRY(counted(5)));
}

Result<std::size_t, int> length_of(const Result<std::string, int> &named)
{
    const std::string copy = CPP_RESULT_TRY(named);
    return Ok(copy.size());
}

bool evaluation_and_lvalues()
{
    evaluations = 0;
    auto r = evaluate_once();
    CHECK(r.unwrap_ref() == 5 && evaluations == 1);

    // A named Result is copied from, not moved from.
    Result<std::string, int> named = Ok(std::string("value"));
    auto                     length = length_of(named);
    CHECK(length.unwrap_ref() == 5U);
    CHECK(named.unwrap_ref() == "value");

    Result<std::string, int> failed = Err(7);
    auto                     failure = length_of(failed);
    CHECK(failure.unwrap_err_ref() == 7);

    // A lambda using the macro needs an explicit return type: the hidden return of the error and
    // the lambda's own return would deduce different types.
    auto in_lambda = [](int v) -> Result<int, long> { return Ok(CPP_RESULT_TRY(half(v)) + 1); };
    auto lambda_ok = in_lambda(4);
    auto lambda_err = in_lambda(5);
    CHECK(lambda_ok.unwrap_ref() == 3);
    CHECK(lambda_err.unwrap_err_ref() == 5L);

    return true;
}

// -------------------------------------------------------------------------------------------------
// Moves: the value and the error each move exactly once out of the unwrapped temporary
// -------------------------------------------------------------------------------------------------

using test::tracked;
using test::tracking;
using both = Result<tracked, tracked>;

both make(bool ok)
{
    if (ok)
        return Ok(tracked(1));
    return Err(tracked(2));
}

both forward_through(bool ok)
{
    tracked value = CPP_RESULT_TRY(make(ok));
    return Ok(std::move(value));
}

bool moves()
{
    // Building the Result inside make() costs 2 moves (temporary -> wrapper -> storage).
    test::reset_tracking();
    {
        tracked value = []() -> both {
            tracked t = CPP_RESULT_TRY(make(true));
            return Ok(std::move(t));
        }()
                                    .unwrap();
        CHECK(value.value == 1);
    }
    CHECK(tracking().alive() == 0);
    CHECK(tracking().copies == 0);

    // Err: 2 moves in make(), 1 into the enclosing function's Result.
    test::reset_tracking();
    {
        auto r = forward_through(false);
        CHECK(r.unwrap_err_ref().value == 2);
        CHECK(tracking().moves == 3);
    }
    CHECK(tracking().copies == 0);

    // Ok: 2 moves in make(), 1 out of the macro.
    test::reset_tracking();
    {
        auto unwrapped = []() -> Result<int, tracked> {
            tracked t = CPP_RESULT_TRY(make(true));
            return Ok(t.value);
        }();
        CHECK(unwrapped.unwrap_ref() == 1);
        CHECK(tracking().moves == 3);
    }
    CHECK(tracking().copies == 0 && tracking().alive() == 0);

    return true;
}

}  // namespace

int main()
{
    values();
    values_at_compile_time();
    references();
    evaluation_and_lvalues();
    moves();

    return test::report();
}
