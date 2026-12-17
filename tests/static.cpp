// SPDX-License-Identifier: MIT
//
// Compile-time contracts: storage sizes, conversions that would dangle, and the value category
// each accessor returns. Passes by compiling.

#include <cpp/result/result.hpp>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

// Only named in unevaluated operands, like std::declval.
template <typename R>
R &lvalue() noexcept;

template <typename R>
R &&rvalue() noexcept;

namespace {

using cpp::result::Result;
using cpp::result::wrapper::Err;
using cpp::result::wrapper::Ok;

enum class scoped : std::uint8_t {
    a,
    b
};

struct base {};
struct derived : base {};

struct aligned {
    int value;
};

#pragma pack(push, 1)
struct packed {
    char tag;
    int  value;
};
#pragma pack(pop)

struct incomplete;

// -------------------------------------------------------------------------------------------------
// Layout
// -------------------------------------------------------------------------------------------------

// Niche: a one-sided Result is the size of its payload when the payload type has a representation
// no valid value uses: bool (0xfe), references (null), and pointers to types aligned to 2 or more
// (the misaligned address 1).
static_assert(sizeof(Result<bool, void>) == sizeof(bool));
static_assert(sizeof(Result<int *, void>) == sizeof(int *));
static_assert(sizeof(Result<const aligned *, void>) == sizeof(aligned *));
static_assert(sizeof(Result<void, int *>) == sizeof(int *));
static_assert(sizeof(Result<int &, void>) == sizeof(int *));

// No niche where any representation can be a valid value: floating point, enums, std::byte, and
// pointers whose pointee is aligned to 1 (char, std::byte, void, packed structs). A separate flag.
static_assert(sizeof(Result<double, void>) == 2 * sizeof(double));
static_assert(sizeof(Result<void, scoped>) == 2 * sizeof(scoped));
static_assert(sizeof(Result<std::byte, void>) == 2 * sizeof(std::byte));
static_assert(sizeof(Result<char *, void>) == 2 * sizeof(char *));
static_assert(sizeof(Result<const char *, void>) == 2 * sizeof(char *));
static_assert(sizeof(Result<void *, void>) == 2 * sizeof(void *));
static_assert(sizeof(Result<packed *, void>) == 2 * sizeof(packed *));
static_assert(sizeof(Result<int (*)(int), void>) == 2 * sizeof(int (*)(int)));

// Two-sided: union plus discriminator.
static_assert(sizeof(Result<int, void>) == 2 * sizeof(int));
static_assert(sizeof(Result<std::uint64_t, std::uint8_t>) == 16U);
static_assert(sizeof(Result<void, void>) == sizeof(bool));

// References: the flag lives in the pointer's low bit, unless the referent has alignment 1.
static_assert(sizeof(Result<int &, int &>) == sizeof(int *));
static_assert(sizeof(Result<char &, char &>) > sizeof(char *));

// Incomplete types: only a layout that depends on the referent's alignment needs it complete. A
// Result<incomplete *, void> is a compile error rather than a layout that differs between files.
static_assert(sizeof(Result<incomplete &, void>) == sizeof(void *));
static_assert(sizeof(Result<void, incomplete &>) == sizeof(void *));
static_assert(sizeof(Result<incomplete *, int>) == 2 * sizeof(void *));
static_assert(sizeof(Result<incomplete &, std::string>) > sizeof(std::string));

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

// -------------------------------------------------------------------------------------------------
// const payloads: stored unqualified, lent as const, handed over plain when consumed
// -------------------------------------------------------------------------------------------------

using const_value = Result<const std::string, const long>;

static_assert(std::is_same_v<decltype(lvalue<const_value>().unwrap_ref()), const std::string &>);
static_assert(std::is_same_v<decltype(lvalue<const_value>().unwrap()), const std::string &>);
static_assert(std::is_same_v<decltype(lvalue<const_value>().unwrap_err_ref()), const long &>);
static_assert(std::is_same_v<decltype(rvalue<const_value>().unwrap()), std::string>);
static_assert(std::is_same_v<decltype(rvalue<const_value>().unwrap_err()), long>);
static_assert(std::is_same_v<decltype(rvalue<const_value>().unwrap_or_default()), std::string>);
static_assert(std::is_copy_assignable_v<const_value> && std::is_move_assignable_v<const_value>);
static_assert(std::is_trivially_copy_assignable_v<Result<const int, const int>>);
static_assert(sizeof(Result<const bool, void>) == sizeof(bool));
static_assert(sizeof(Result<const int *, void>) == sizeof(int *));
static_assert(std::is_same_v<decltype(lvalue<Result<const int &, int>>().unwrap_ref()), const int &>);

// -------------------------------------------------------------------------------------------------
// Conversions: explicit constructors need direct-initialization, as with std::expected
// -------------------------------------------------------------------------------------------------

static_assert(std::is_constructible_v<Result<std::unique_ptr<int>, int>, Ok<int *>>);
static_assert(!std::is_convertible_v<Ok<int *>, Result<std::unique_ptr<int>, int>>);
static_assert(std::is_constructible_v<Result<std::vector<int>, int>, Ok<int>>);
static_assert(!std::is_convertible_v<Ok<int>, Result<std::vector<int>, int>>);
static_assert(!std::is_convertible_v<Err<int>, Result<int, std::vector<int>>>);
static_assert(std::is_convertible_v<Ok<const char *>, Result<std::string, int>>);
static_assert(std::is_convertible_v<Ok<int>, Result<long, int>>);

// unwrap_or takes a fallback that converts implicitly, like std::expected::value_or.
template <typename R, typename U, typename = void>
struct has_unwrap_or : std::false_type {};

template <typename R, typename U>
struct has_unwrap_or<R, U, std::void_t<decltype(std::declval<R>().unwrap_or(std::declval<U>()))>>
    : std::true_type {};

static_assert(has_unwrap_or<Result<std::string, int>, const char *>::value);
static_assert(!has_unwrap_or<Result<std::unique_ptr<int>, int>, int *>::value);

// A view built from a wrapper that owns what it would view dangles at the end of the
// full-expression: rejected. Views of what the caller owns are fine.
static_assert(!std::is_constructible_v<Result<std::string_view, int>, Ok<std::string>>);
static_assert(!std::is_constructible_v<Result<int, std::string_view>, Err<std::string>>);
static_assert(std::is_constructible_v<Result<std::string_view, int>, Ok<std::string &>>);
static_assert(std::is_constructible_v<Result<std::string_view, int>, Ok<const char *>>);

// -------------------------------------------------------------------------------------------------
// Assignment: deleted when a throw could leave neither branch behind; noexcept only when true
// -------------------------------------------------------------------------------------------------

struct throwing_copy {
    throwing_copy() = default;
    throwing_copy(const throwing_copy &) noexcept(false) {}
    throwing_copy(throwing_copy &&) noexcept(false) {}
    throwing_copy &operator=(const throwing_copy &) noexcept(false) { return *this; }
    throwing_copy &operator=(throwing_copy &&) noexcept(false) { return *this; }
};

struct pinned {
    explicit pinned(int) {}
    pinned(const pinned &) = delete;
    pinned &operator=(const pinned &) = delete;
};

struct frozen {
    int value;
    explicit frozen(int v) : value(v) {}
    frozen(const frozen &) = default;
    frozen &operator=(const frozen &) = delete;
};

struct throwing_move_assign {
    throwing_move_assign() = default;
    throwing_move_assign(throwing_move_assign &&) noexcept = default;
    throwing_move_assign &operator=(throwing_move_assign &&) noexcept(false) { return *this; }
};

// Switching branches destroys one payload before building the other: with neither payload nothrow
// movable, a throw would leave nothing behind (std::expected deletes this case too).
static_assert(!std::is_copy_assignable_v<Result<throwing_copy, throwing_copy>>);
static_assert(std::is_copy_assignable_v<Result<throwing_copy, int>>);
static_assert(!std::is_copy_assignable_v<Result<pinned, int>>);
// A payload without operator= is rebuilt in place within its branch.
static_assert(std::is_copy_assignable_v<Result<frozen, int>>);
static_assert(std::is_move_assignable_v<Result<std::unique_ptr<int>, int>>);
static_assert(std::is_trivially_copy_assignable_v<Result<int, int>>);
// noexcept follows the payload's own operations.
static_assert(!std::is_nothrow_move_assignable_v<Result<throwing_move_assign, int>>);
static_assert(!std::is_nothrow_move_assignable_v<Result<throwing_move_assign, void>>);
static_assert(!std::is_nothrow_move_constructible_v<Result<throwing_copy, void>>);
static_assert(std::is_nothrow_move_assignable_v<Result<std::string, int>>);

// Building from a wrapper is noexcept exactly when building the payload is.
static_assert(std::is_nothrow_constructible_v<Result<int *, void>, Ok<int *>>);
static_assert(std::is_nothrow_constructible_v<Result<std::string, int>, Ok<std::string>>);
static_assert(!std::is_nothrow_constructible_v<Result<std::string, int>, Ok<const char *>>);
static_assert(!std::is_nothrow_constructible_v<Result<int, throwing_copy>, Err<throwing_copy>>);

}  // namespace

int main()
{
    return 0;
}
