// SPDX-License-Identifier: MIT
//
// A payload that counts copies, constructions and destructions.

#ifndef CPP_RESULT_TESTS_SUPPORT_TRACKED_HPP_
#define CPP_RESULT_TESTS_SUPPORT_TRACKED_HPP_

namespace test {

struct counters {
    int constructions = 0;
    int copies = 0;
    int moves = 0;
    int destructions = 0;

    [[nodiscard]] int alive() const noexcept
    {
        return constructions - destructions;
    }
};

inline counters &tracking() noexcept
{
    static counters instance;
    return instance;
}

inline void reset_tracking() noexcept
{
    tracking() = counters{};
}

struct tracked {
    int value;

    explicit tracked(int v) noexcept
        : value(v)
    {
        ++tracking().constructions;
    }

    tracked(const tracked &other) noexcept
        : value(other.value)
    {
        ++tracking().constructions;
        ++tracking().copies;
    }

    tracked(tracked &&other) noexcept
        : value(other.value)
    {
        ++tracking().constructions;
        ++tracking().moves;
    }

    tracked &operator=(const tracked &other) noexcept
    {
        value = other.value;
        ++tracking().copies;
        return *this;
    }

    tracked &operator=(tracked &&other) noexcept = default;

    ~tracked()
    {
        ++tracking().destructions;
    }
};

}  // namespace test

#endif  // CPP_RESULT_TESTS_SUPPORT_TRACKED_HPP_
