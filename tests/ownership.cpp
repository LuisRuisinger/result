// SPDX-License-Identifier: MIT
//
// Ownership: payloads are moved rather than copied and destroyed exactly once; references keep
// pointing at the original object; nothing dangles.

#include <string>
#include <utility>

#include "support/check.hpp"
#include "support/tracked.hpp"

namespace {

using cpp::result::Err;
using cpp::result::Ok;
using cpp::result::Result;
using test::tracked;
using test::tracking;

using both = Result<tracked, tracked>;

bool values_are_moved_and_destroyed_once()
{
    test::reset_tracking();
    {
        both    moved = both(Ok(tracked(1)));
        tracked value = both(Ok(tracked(2))).unwrap();
        auto    mapped = both(Ok(tracked(3))).map([](tracked &&t) { return std::move(t); });
        auto    propagated = both(Err(tracked(4))).map([](tracked &&t) { return std::move(t); });
        CHECK(tracking().copies == 0);

        both copy = moved;
        CHECK(tracking().copies == 1);

        // Switching branches destroys the old payload.
        copy = Err(tracked(5));
        CHECK(value.value == 2 && mapped.unwrap_ref().value == 3);
        CHECK(propagated.unwrap_err_ref().value == 4 && copy.unwrap_err_ref().value == 5);
    }
    CHECK(tracking().alive() == 0);

    return true;
}

// Constructing goes temporary -> wrapper -> storage, so 2 moves is the floor; every further step
// should cost exactly the moves it needs. Regression for the extra temporaries and re-wrapping.
template <typename Fn>
int moves_for(Fn &&fn)
{
    test::reset_tracking();
    fn();
    return tracking().moves;
}

bool no_extra_moves()
{
    CHECK(moves_for([] { both r = Ok(tracked(1)); }) == 2);
    CHECK(moves_for([] { Result<tracked, void> r = Ok(tracked(1)); }) == 2);
    CHECK(moves_for([] { tracked t = both(Ok(tracked(1))).unwrap(); }) == 3);
    CHECK(moves_for([] { tracked t = both(Ok(tracked(1))).unwrap_or(tracked(2)); }) == 3);

    // The callback borrows the payload in place, and its result is constructed directly in the new
    // storage: the only move left per step is the one inside the callback (return std::move(t)).
    CHECK(moves_for([] {
              auto r = both(Ok(tracked(1))).map([](const tracked &t) { return t.value; });
          }) == 2);
    CHECK(moves_for([] {
              auto r = both(Ok(tracked(1))).map([](tracked &&t) { return std::move(t); });
          }) == 3);

    CHECK(moves_for([] {
              auto r = both(Ok(tracked(1)))
                           .map([](tracked &&t) { return std::move(t); })
                           .map([](tracked &&t) { return std::move(t); })
                           .map([](tracked &&t) { return std::move(t); });
          }) == 5);
    CHECK(moves_for([] {
              tracked t =
                  both(Ok(tracked(1))).map_or(tracked(2), [](tracked &&x) { return std::move(x); });
          }) == 3);

    // The untouched branch moves straight into the new Result.
    CHECK(moves_for([] {
              auto r = both(Err(tracked(1))).map([](tracked &&t) { return std::move(t); });
          }) == 3);
    CHECK(moves_for([] {
              auto r = both(Err(tracked(1))).and_then([](tracked &&t) {
                  return both(Ok(std::move(t)));
              });
          }) == 3);

    return true;
}

// A map result that is never moved can be a type that cannot move at all.
struct pinned {
    int value;
    explicit pinned(int v) noexcept
        : value(v)
    {
    }
    pinned(pinned &&) = delete;
    pinned(const pinned &) = delete;
    pinned &operator=(pinned &&) = delete;
    pinned &operator=(const pinned &) = delete;
    ~pinned() = default;
};

bool non_movable_map_results()
{
    auto two_sided = Result<int, long>(Ok(2)).map([](int v) { return pinned(v); });
    auto one_sided = Result<int, void>(Ok(3)).map([](int v) { return pinned(v); });
    auto err_side =
        Result<int, long>(Err(4L)).map_err([](long e) { return pinned(static_cast<int>(e)); });
    CHECK(two_sided.unwrap_ref().value == 2);
    CHECK(one_sided.unwrap_ref().value == 3);
    CHECK(err_side.unwrap_err_ref().value == 4);

    return true;
}

bool references_keep_their_referent()
{
    int  target = 1;
    long error = 2;

    Result<int &, long> original = Ok(target);
    Result<int &, long> copy = original;
    CHECK(&copy.unwrap_ref() == &target && &std::move(copy).unwrap() == &target);

    auto mapped = Result<int &, long>(Ok(target)).map([](int &v) -> int & { return v; });
    CHECK(&mapped.unwrap_ref() == &target);

    auto propagated = Result<int, long &>(Err(error)).map([](int v) { return v; });
    CHECK(&propagated.unwrap_err_ref() == &error);

    // Alignment 1: odd addresses must survive, so no tag bit may be borrowed.
    char                   buffer[2] = {'a', 'b'};
    Result<char &, char &> odd = Err(buffer[1]);
    CHECK(odd.is_err() && &odd.unwrap_err_ref() == &buffer[1]);

    return true;
}

bool no_dangling_from_value_payloads()
{
    // Regression: the callback returns a reference into the temporary payload; map must copy it out
    // before that temporary dies (ASan: stack-use-after-return).
    auto r =
        Result<std::string, long>(Ok(std::string(64, 'x')))
            .map([](std::string &&s) -> std::string & { return static_cast<std::string &>(s); });
    CHECK(r.unwrap_ref() == std::string(64, 'x'));

    return true;
}

// Assigning within a branch uses the payload's own assignment: no destroy and rebuild, and a move
// never falls back to a copy. One-sided Results included.
bool assignment_within_a_branch()
{
    both a = Ok(tracked(1));
    both b = Ok(tracked(2));
    test::reset_tracking();
    a = std::move(b);
    CHECK(a.unwrap_ref().value == 2);
    CHECK(tracking().copies == 0 && tracking().constructions == 0);

    Result<tracked, void> c = Ok(tracked(3));
    Result<tracked, void> d = Ok(tracked(4));
    test::reset_tracking();
    c = d;  // tracked's copy assignment, counted as one copy without a construction
    CHECK(c.unwrap_ref().value == 4);
    CHECK(tracking().copies == 1 && tracking().constructions == 0 && tracking().destructions == 0);
    c = std::move(d);
    CHECK(tracking().copies == 1 && tracking().constructions == 0);

    return true;
}

// A payload without operator= is rebuilt in place within its branch.
struct frozen {
    int value;
    explicit frozen(int v) noexcept
        : value(v)
    {
    }
    frozen(const frozen &) = default;
    frozen &operator=(const frozen &) = delete;
};

bool rebuilt_in_place()
{
    Result<frozen, int>  a = Ok(frozen(1));
    Result<frozen, int>  b = Ok(frozen(2));
    Result<frozen, void> c = Ok(frozen(3));
    Result<frozen, void> d = Ok(frozen(4));
    a = b;
    c = d;
    CHECK(a.unwrap_ref().value == 2 && c.unwrap_ref().value == 4);

    return true;
}

// A copy assignment that throws within the Ok branch leaves the Result Ok. It used to destroy the
// payload first and report Err afterwards.
struct fragile {
    int value;
    explicit fragile(int v) noexcept
        : value(v)
    {
    }
    fragile(const fragile &) = default;
    fragile &operator=(const fragile &other)
    {
        if (other.value < 0)
            throw other.value;
        value = other.value;
        return *this;
    }
};

bool throwing_assignment_keeps_the_branch()
{
    Result<fragile, void> a = Ok(fragile(1));
    Result<fragile, void> bad = Ok(fragile(-1));
    bool                  caught = false;
    try {
        a = bad;
    } catch (int) {
        caught = true;
    }
    CHECK(caught && a.is_ok() && a.unwrap_ref().value == 1);

    return true;
}

// A const payload is stored unqualified: the Result stays assignable, and consuming it moves.
bool const_payloads()
{
    Result<const tracked, int> a = Ok(tracked(1));
    Result<const tracked, int> b = Ok(tracked(2));
    test::reset_tracking();
    a = std::move(b);
    CHECK(a.unwrap_ref().value == 2 && tracking().copies == 0);

    tracked out = std::move(a).unwrap();
    CHECK(out.value == 2 && tracking().copies == 0);

    a = Err(5);
    CHECK(a.is_err());

    return true;
}

}  // namespace

int main()
{
    values_are_moved_and_destroyed_once();
    no_extra_moves();
    non_movable_map_results();
    references_keep_their_referent();
    no_dangling_from_value_payloads();
    assignment_within_a_branch();
    rebuilt_in_place();
    throwing_assignment_keeps_the_branch();
    const_payloads();

    return test::report();
}
