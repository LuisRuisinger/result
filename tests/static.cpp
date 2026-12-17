// SPDX-License-Identifier: MIT
//
// Compile-time contracts: storage sizes, conversions that would dangle, and the value category
// each accessor returns. Passes by compiling.

#include <cpp/result/result.hpp>
#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>

namespace {

using cpp::result::Result;
using cpp::result::wrapper::Ok;

enum class scoped : std::uint8_t {
    a,
    b
};

struct base {};
struct derived : base {};

// -------------------------------------------------------------------------------------------------
// Layout
// -------------------------------------------------------------------------------------------------

// Niche: one-sided Results are the size of their payload.
static_assert(sizeof(Result<bool, void>) == sizeof(bool));
static_assert(sizeof(Result<double, void>) == sizeof(double));
static_assert(sizeof(Result<int *, void>) == sizeof(int *));
static_assert(sizeof(Result<int &, void>) == sizeof(int *));
static_assert(sizeof(Result<void, scoped>) == sizeof(scoped));

// No niche: a separate flag. Two-sided: union plus discriminator.
static_assert(sizeof(Result<int, void>) == 2 * sizeof(int));
static_assert(sizeof(Result<std::uint64_t, std::uint8_t>) == 16U);
static_assert(sizeof(Result<void, void>) == sizeof(bool));

// References: the flag lives in the pointer's low bit, unless the referent has alignment 1.
static_assert(sizeof(Result<int &, int &>) == sizeof(int *));
static_assert(sizeof(Result<char &, char &>) > sizeof(char *));

// Enum sentinels must not depend on the compiler: Results crossing between objects built by GCC,
// Clang and MSVC have to agree on the empty representation.
static_assert(cpp::result::detail::storage::automatic_sentinel<scoped>::value == 10);

static_assert(std::is_trivially_copyable_v<Result<int, int>>);
static_assert(!std::is_trivially_destructible_v<Result<int, std::string>>);

// -------------------------------------------------------------------------------------------------
// Reference binding: lvalues only, never dropping const, only safe pointer conversions
// -------------------------------------------------------------------------------------------------

static_assert(std::is_constructible_v<Result<const int &, int>, Ok<int &>>);
static_assert(std::is_constructible_v<Result<base &, int>, Ok<derived &>>);
static_assert(!std::is_constructible_v<Result<const int &, int>, Ok<int>>);  // would dangle
static_assert(!std::is_constructible_v<Result<int &, int>, Ok<const int &>>);
static_assert(!std::is_constructible_v<Result<derived &, int>, Ok<base &>>);

// -------------------------------------------------------------------------------------------------
// Accessor return types
// -------------------------------------------------------------------------------------------------

template <typename R>
R &lvalue();

template <typename R>
R &&rvalue();

using value = Result<std::string, long>;
using reference = Result<int &, long>;

// Borrowing returns into the Result; consuming moves out by value.
static_assert(std::is_same_v<decltype(lvalue<value>().unwrap_ref()), std::string &>);
static_assert(std::is_same_v<decltype(rvalue<value>().unwrap()), std::string>);
static_assert(std::is_same_v<decltype(rvalue<Result<std::string, void>>().unwrap()), std::string>);
static_assert(
    std::is_same_v<decltype(rvalue<Result<void, std::string>>().unwrap_err()), std::string>);

// Borrowing is for lvalues only: a reference into a temporary would dangle once bound.
template <typename R, typename = void>
struct can_borrow : std::false_type {};

template <typename R>
struct can_borrow<R, std::void_t<decltype(std::declval<R>().unwrap_ref())>> : std::true_type {};

template <typename R, typename = void>
struct can_borrow_err : std::false_type {};

template <typename R>
struct can_borrow_err<R, std::void_t<decltype(std::declval<R>().unwrap_err_ref())>>
    : std::true_type {};

static_assert(can_borrow<value &>::value && can_borrow<const value &>::value);
static_assert(!can_borrow<value>::value && !can_borrow<const value>::value);
static_assert(can_borrow_err<value &>::value && !can_borrow_err<value>::value);

// Reference payloads yield the referent; the Result's constness is shallow.
static_assert(std::is_same_v<decltype(std::as_const(lvalue<reference>()).unwrap_ref()), int &>);
static_assert(std::is_same_v<decltype(rvalue<reference>().unwrap()), int &>);

}  // namespace

int main()
{
    return 0;
}
