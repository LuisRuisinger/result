// SPDX-License-Identifier: MIT
//
// Failure paths. CPP_RESULT_ERROR is routed into an exception (the documented customisation point)
// so every wrong-branch access is observable in process.

#include <cstring>
#include <stdexcept>
#include <string>

namespace test {

struct panic {
    const char *file = "";
    std::string message;

    explicit panic(const char *msg)
        : message(msg)
    {
    }

    panic(const char *file_name, const char * /*function*/, const char *msg)
        : file(file_name),
          message(msg)
    {
    }
};

}  // namespace test

#define CPP_RESULT_ERROR(...) throw ::test::panic(__VA_ARGS__)

#include "support/check.hpp"

namespace {

using cpp::result::Err;
using cpp::result::Ok;
using cpp::result::Result;

template <typename Exception = test::panic, typename Fn>
bool throws(Fn &&fn)
{
    try {
        fn();
    } catch (const Exception &) {
        return true;
    }
    return false;
}

bool wrong_branch_access_fails()
{
    Result<int, long> ok = Ok(1);
    Result<int, long> err = Err(2L);

    CHECK(throws([&] { static_cast<void>(err.unwrap_ref()); }));
    CHECK(throws([&] { static_cast<void>(err.unwrap()); }));
    CHECK(throws([] { static_cast<void>(Result<int, long>(Err(2L)).unwrap()); }));
    CHECK(throws([&] { static_cast<void>(ok.unwrap_err_ref()); }));
    CHECK(throws([] { static_cast<void>(Result<int, long>(Ok(1)).unwrap_err()); }));
    CHECK(throws([] { Result<void, long>(Err(2L)).unwrap(); }));
    CHECK(throws([] { Result<int, void>(Ok(1)).unwrap_err(); }));

    CHECK(!throws([&] { static_cast<void>(ok.unwrap_ref()); }));
    CHECK(!throws([&] { static_cast<void>(err.unwrap_err_ref()); }));

    return true;
}

bool reports_message_and_call_site()
{
    Result<int, long> err = Err(1L);

    try {
        static_cast<void>(err.expect("custom message"));
        CHECK(false);
    } catch (const test::panic &p) {
        CHECK(p.message == "custom message");
        CHECK(std::strstr(p.file, "failure.cpp") != nullptr);  // the caller, not the header
    }

    return true;
}

bool unwrap_or_throw()
{
    Result<int, std::runtime_error> ok = Ok(1);
    CHECK(ok.unwrap_or_throw() == 1);

    // The error is thrown as its own type.
    CHECK(throws<std::runtime_error>([] {
        static_cast<void>(
            Result<int, std::runtime_error>(Err(std::runtime_error("boom"))).unwrap_or_throw());
    }));
    // An Err without a payload throws the library's own, public exception type.
    CHECK(throws<cpp::result::bad_result_access>([] {
        Result<void, void>(Err()).unwrap_or_throw();
    }));

    return true;
}

}  // namespace

int main()
{
    wrong_branch_access_fails();
    reports_message_and_call_site();
    unwrap_or_throw();

    return test::report();
}
