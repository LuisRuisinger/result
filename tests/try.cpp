// SPDX-License-Identifier: MIT
//
// CPP_RESULT_TRY: early return of the error; otherwise the value initializes or is assigned to the
// first argument. Standard C++, so this runs with every compiler. Bodies marked TEST_CONSTEXPR
// also run at compile time on C++20, Err paths included.

#include <string>
#include <type_traits>
#include <utility>

#include "support/check.hpp"
#include "support/tracked.hpp"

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
    CPP_RESULT_TRY(const int h, half(v));
    CPP_RESULT_TRY(const int q, half(h));
    return Ok(q);
}

TEST_CONSTEXPR Result<void, long> check_even(int v)
{
    if (v % 2 != 0)
        return Err(static_cast<long>(v));
    return Ok();
}

TEST_CONSTEXPR Result<int, long> checked_double(int v)
{
    CPP_RESULT_TRY(check_even(v));  // a Result<void, E>: propagates only
    CPP_RESULT_TRY(half(v));        // a value Result: the value is discarded
    return Ok(v * 2);
}

// The error converts implicitly into the enclosing function's error type.
TEST_CONSTEXPR Result<long, long long> widened(int v)
{
    CPP_RESULT_TRY(const int h, half(v));
    return Ok(static_cast<long>(h));
}

TEST_CONSTEXPR Result<int, void> maybe(bool ok)
{
    if (ok)
        return Ok(1);
    return Err();
}

TEST_CONSTEXPR Result<int, void> void_error(bool ok)
{
    CPP_RESULT_TRY(const int v, maybe(ok));
    return Ok(v + 1);
}

// Each use gets its own hidden name, so several may share a line (no redefinition, no -Wshadow).
TEST_CONSTEXPR Result<int, long> same_line(int v)
{
    // clang-format off
    CPP_RESULT_TRY(const int a, half(v)); CPP_RESULT_TRY(const int b, half(a));
    // clang-format on
    return Ok(a + b);
}

// Assigning to an existing variable or member instead of declaring one.
struct settings {
    int port = 0;
};

TEST_CONSTEXPR Result<int, long> assigned(int v)
{
    int      value = -1;
    settings s;
    CPP_RESULT_TRY(value, half(v));
    CPP_RESULT_TRY(s.port, half(value));
    return Ok(value + s.port);
}

// A declaration with a comma goes in parentheses.
struct pair {
    int first;
    int second;
};

TEST_CONSTEXPR Result<pair, long> split(int v)
{
    if (v < 0)
        return Err(static_cast<long>(v));
    return Ok(pair{v / 10, v % 10});
}

TEST_CONSTEXPR Result<int, long> digit_sum(int v)
{
    CPP_RESULT_TRY((auto [tens, ones]), split(v));
    return Ok(tens + ones);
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

    auto line_ok = same_line(8);
    auto line_err = same_line(6);
    CHECK(line_ok.unwrap_ref() == 6);
    CHECK(line_err.unwrap_err_ref() == 3L);

    auto set = assigned(8);
    auto unset = assigned(5);
    CHECK(set.unwrap_ref() == 6);
    CHECK(unset.unwrap_err_ref() == 5L);

    auto digits = digit_sum(47);
    auto negative = digit_sum(-1);
    CHECK(digits.unwrap_ref() == 11);
    CHECK(negative.unwrap_err_ref() == -1L);

    return true;
}

CONSTEXPR_CHECK(values());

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

// A reference declaration binds to the referent itself.
Result<int *, long> address_of_found(bool ok)
{
    CPP_RESULT_TRY(int &found, find(ok));
    found += 10;
    return Ok(&found);
}

// auto & deduces the referent's type, const included.
Result<void, long> deduced_references()
{
    CPP_RESULT_TRY(auto &held, find(true));
    static_assert(std::is_same_v<decltype(held), int &>);
    held += 1;

    CPP_RESULT_TRY(auto &constant, find_point());
    static_assert(std::is_same_v<decltype(constant), const point &>);
    if (&constant != &origin)
        return Err(-1L);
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
    auto held = deduced_references();
    CHECK(held.is_ok());
    CHECK(target == 1);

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
    CPP_RESULT_TRY(const int v, counted(5));
    return Ok(v);
}

Result<std::size_t, int> length_of(const Result<std::string, int> &named)
{
    CPP_RESULT_TRY(const std::string copy, named);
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
    auto in_lambda = [](int v) -> Result<int, long> {
        CPP_RESULT_TRY(const int h, half(v));
        return Ok(h + 1);
    };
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
    CPP_RESULT_TRY(tracked value, make(ok));
    return Ok(std::move(value));
}

// A const payload is stored unqualified, so it still moves out of a temporary.
Result<const tracked, int> make_const()
{
    return Ok(tracked(3));
}

bool moves()
{
    // Building the Result inside make() costs 2 moves (temporary -> wrapper -> storage).
    test::reset_tracking();
    {
        tracked value = []() -> both {
            CPP_RESULT_TRY(tracked t, make(true));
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
            CPP_RESULT_TRY(tracked t, make(true));
            return Ok(t.value);
        }();
        CHECK(unwrapped.unwrap_ref() == 1);
        CHECK(tracking().moves == 3);
    }
    CHECK(tracking().copies == 0 && tracking().alive() == 0);

    test::reset_tracking();
    {
        auto unwrapped = []() -> Result<int, int> {
            CPP_RESULT_TRY(tracked t, make_const());
            return Ok(t.value);
        }();
        CHECK(unwrapped.unwrap_ref() == 3);
    }
    CHECK(tracking().copies == 0 && tracking().alive() == 0);

    return true;
}

}  // namespace

int main()
{
    values();
    references();
    evaluation_and_lvalues();
    moves();

    return test::report();
}
