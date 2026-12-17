// SPDX-License-Identifier: MIT
//
// Niche storage keeps the branch in a spare representation of the payload. Edge values must
// round-trip and keep the right branch.

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <stdexcept>

#include "support/check.hpp"

namespace {

using cpp::result::Err;
using cpp::result::Ok;
using cpp::result::Result;

// In an anonymous namespace on purpose: regression for Clang, whose spelling of these enumerators
// ("(anonymous namespace)::color::red") was once mistaken for unnamed values.
enum class color : std::uint8_t {
    red,
    green,
    blue
};
enum class flags : std::uint8_t {
    read = 1,
    write = 2,
    exec = 4
};

template <typename T>
bool round_trip(std::initializer_list<T> values)
{
    bool ok = true;
    for (const T &value : values) {
        Result<T, void> as_ok = Ok(value);
        Result<void, T> as_err = Err(value);
        ok = ok && as_ok.is_ok() && std::memcmp(&as_ok.unwrap_ref(), &value, sizeof(T)) == 0;
        ok = ok && as_err.is_err() && std::memcmp(&as_err.unwrap_err_ref(), &value, sizeof(T)) == 0;
    }
    return ok;
}

bool edge_values_round_trip()
{
    using f = std::numeric_limits<float>;
    using d = std::numeric_limits<double>;

    int  array[2] = {};
    int *null = nullptr;

    CHECK(round_trip({false, true}));
    CHECK(round_trip<float>({0.0F, -0.0F, f::infinity(), f::quiet_NaN(), f::signaling_NaN()}));
    CHECK(round_trip<double>({0.0, -0.0, d::infinity(), d::quiet_NaN(), d::signaling_NaN()}));
    CHECK(round_trip<int *>({null, &array[0], array + 2}));
    CHECK(round_trip({color::red, color::green, color::blue, static_cast<color>(200)}));
    CHECK(round_trip({flags::read, static_cast<flags>(7)}));

    return true;
}

// Float, enum and null-pointer niches are constant-evaluable from C++20; bool and pointer niches
// are runtime-only by design.
TEST_CONSTEXPR bool constexpr_niches()
{
    Result<float, void> f = Ok(1.5F);
    CHECK(f.unwrap_ref() == 1.5F);
    f = Err();
    CHECK(f.is_err());

    Result<void, double> d = Err(std::numeric_limits<double>::quiet_NaN());
    CHECK(d.is_err());

    Result<color, void> c = Ok(color::blue);
    c = Err();
    c = Ok(color::red);
    CHECK(c.unwrap_ref() == color::red);

    int                       target = 0;
    Result<const int &, void> r = Ok(target);
    CHECK(&r.unwrap_ref() == &target);

    return true;
}

CONSTEXPR_CHECK(constexpr_niches());

// The sentinel is a hashed unnamed value of the underlying type. Every value other than that one
// round-trips, including the unnamed values a linear search used to pick (color{3}, flags{}). The
// sentinel value itself cannot be stored; that is inherent to the niche and reported at runtime.
template <typename T>
bool rejected(T value)
{
    try {
        Result<T, void> r = Ok(value);
        static_cast<void>(r);
    } catch (const std::logic_error &) {
        return true;
    }
    return false;
}

bool sentinel_choice()
{
    CHECK(round_trip({static_cast<color>(3)}));
    CHECK(round_trip({flags{}, static_cast<flags>(3)}));

    namespace storage = cpp::result::detail::storage;
    CHECK(rejected(static_cast<color>(storage::automatic_sentinel<color>::value)));
    CHECK(rejected(static_cast<flags>(storage::automatic_sentinel<flags>::value)));

    return true;
}

}  // namespace

int main()
{
    edge_values_round_trip();
    constexpr_niches();
    sentinel_choice();

    return test::report();
}
