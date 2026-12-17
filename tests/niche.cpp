// SPDX-License-Identifier: MIT
//
// One-sided Results keep the branch in a spare representation of the payload where the type has
// one (bool, references, pointers to types aligned to 2 or more), and in a separate flag otherwise.
// Every value must round-trip and keep the right branch either way.

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>

#include "support/check.hpp"

namespace {

using cpp::result::Err;
using cpp::result::Ok;
using cpp::result::Result;

// In an anonymous namespace on purpose: enums once had a niche found by reflection, which Clang's
// spelling ("(anonymous namespace)::color::red") confused. They use a flag now; the values stay.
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

#pragma pack(push, 1)
struct packed {
    char         tag;
    std::int32_t value;
};
#pragma pack(pop)

struct alignas(8) holder {
    packed inner;  // starts 8-aligned, so inner.value sits at an odd address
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
    CHECK(round_trip({flags{}, flags::read, static_cast<flags>(3), static_cast<flags>(255)}));

    return true;
}

// Only the single value 1 is reserved, not every pointer with the low bit set: a real pointer to a
// member of a packed struct is odd and must still round-trip. Pointers to types aligned to 1 have
// no free bit and use a flag, so any address works for them.
bool pointers_round_trip()
{
    holder h{};
    auto  *odd = &h.inner.value;
    CHECK((reinterpret_cast<std::uintptr_t>(odd) & 1U) == 1U);
    CHECK(round_trip<std::int32_t *>({odd}));

    char text[4] = "abc";
    CHECK(round_trip<char *>({text, text + 1, text + 3, nullptr}));
    CHECK(round_trip<const void *>({text + 1, nullptr}));

    return true;
}

// Constant evaluation works for flag-backed and null-pointer niche storage alike; the bool and
// misaligned-pointer niches are runtime-only by design.
TEST_CONSTEXPR bool constant_evaluation()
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

CONSTEXPR_CHECK(constant_evaluation());

}  // namespace

int main()
{
    edge_values_round_trip();
    pointers_round_trip();
    constant_evaluation();

    return test::report();
}
