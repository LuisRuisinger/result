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

}  // namespace

int main()
{
    values_are_moved_and_destroyed_once();
    references_keep_their_referent();
    no_dangling_from_value_payloads();

    return test::report();
}
