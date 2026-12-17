# cpp_result

A Rust-inspired `Result<T, E>` type for C++17 and later.

## Features

- `Ok<T>` / `Err<E>` result values
- `void` specializations
- lvalue reference support
- functional chaining via `map`, `map_err`, `map_or`, `map_or_else`, `and_then`, and `or_else`
- niche storage: `Result<T, void>` and `Result<void, E>` are pointer-sized for types with a
  discoverable niche (`bool`, `float`, `double`, pointers, and enums), and `Result<T&, E&>` packs
  the branch flag into the low bit of the stored pointer
- freestanding support, detected automatically

## Requirements

C++17 or later. Tested with GCC, at C++17, C++20 and C++23, hosted and freestanding.

## Installation

### FetchContent

```cmake
include(FetchContent)

FetchContent_Declare(
        cpp_result
        GIT_REPOSITORY https://github.com/LuisRuisinger/cpp_result.git
        GIT_TAG v0.1.0
)

FetchContent_MakeAvailable(cpp_result)

target_link_libraries(your_target PRIVATE cpp::result)
```

### Installed package

```cmake
find_package(cpp_result 0.1.0 REQUIRED)

target_link_libraries(your_target PRIVATE cpp::result)
```

Both spell the dependency `cpp::result`, so switching between a vendored and an installed copy
needs no source changes.

Include:

```cpp
#include <cpp/result/result.hpp>
```

## Basic Usage

```cpp
#include <iostream>
#include <string>

#include <cpp/result/result.hpp>

using namespace cpp::result;

Result<float, std::string> divide(int a, int b) {
    if (b == 0)
        return Err(std::string("division by zero"));

    return Ok(static_cast<float>(a) / b);
}

int main() {
    auto result = divide(10, 2);

    if (result.is_ok())
        std::cout << result.unwrap_ref() << '\n';

    return 0;
}
```

## Propagating errors

`CPP_RESULT_TRY` unwraps a Result or returns its error from the enclosing function, like Rust's `?`:

```cpp
Result<Config, Error> load(std::string_view path)
{
    std::string text = CPP_RESULT_TRY(read_file(path));  // returns the Err, or yields the value
    Config config = CPP_RESULT_TRY(parse(text));
    CPP_RESULT_TRY(validate(config));                     // Result<void, Error>: just propagates
    return Ok(std::move(config));
}
```

The error converts into the enclosing function's error type. The expression is evaluated once; a
temporary's value and error are moved once, a named Result is copied from and left intact.

A statement expression cannot yield a reference, so for a `Result<T&, E>` the macro yields a
`cpp::result::try_reference<T>`, which converts to `T&`:

```cpp
Item &item = CPP_RESULT_TRY(find(key));  // refers to the original object
auto held = CPP_RESULT_TRY(find(key));   // try_reference<Item>: use held.get(), *held or held->name
```

It is a GNU statement expression, available with GCC and Clang only; test `#ifdef CPP_RESULT_TRY`
in portable code. A lambda using it needs an explicit return type. In a constant expression
(C++20) only the Ok path works: the compilers cannot evaluate a return from inside a statement
expression.

## Namespace

The library lives in `cpp::result`, mirrored by the include path `<cpp/result/result.hpp>`.

Because `cpp` is a generic top-level prefix, the whole library can be relocated by defining
`CPP_RESULT_NAMESPACE` before including the header:

```cpp
#define CPP_RESULT_NAMESPACE acme::outcome
#include <cpp/result/result.hpp>

acme::outcome::Result<int, int> f();
```

Translation units that disagree on `CPP_RESULT_NAMESPACE` produce distinct, unrelated types, so a
mismatch is a compile error at the boundary rather than an ODR violation.

## Freestanding

Freestanding mode is selected automatically from `__STDC_HOSTED__`; there is no opt-in macro. In
this mode the header avoids hosted-only dependencies such as `<iostream>`, `<stdexcept>`, and
exception-based APIs, reaching the few facilities it needs through `CPP_RESULT_NAMESPACE::compat`
instead of `std`.

Error paths use `CPP_RESULT_ERROR(message)` and assertions use `CPP_RESULT_ASSERT(condition)`.
Define either before including the header to route them into your own panic or assert
implementation:

```cpp
#define CPP_RESULT_ERROR(...)  my_panic(__VA_ARGS__)
#define CPP_RESULT_ASSERT(c)   my_assert(c)
#include <cpp/result/result.hpp>
```

The default freestanding implementation traps via `__builtin_trap()`.

`unwrap_or_throw()` is only available for hosted builds with exceptions enabled, and requires `E`
to derive from `std::exception`; the error is thrown as its own type. A `Result<T, void>` holding an
Err throws `cpp::result::bad_result_access`.

## constexpr

From C++20, `Result` works in constant expressions, hosted and freestanding (with a standard library
whose `<memory>` provides `std::construct_at`). `CPP_RESULT_HAS_CONSTEXPR` is `1` when that is the case.

```cpp
constexpr int half(int v)
{
    return cpp::result::Result<int, int>(cpp::result::Ok(v)).map([](int x) { return x / 2; }).unwrap();
}

static_assert(half(4) == 2);
```

A few storage strategies stay runtime-only, because constant evaluation forbids what they rely on:

- niche storage for `bool` and pointers (`Result<bool, void>`, `Result<T *, void>`), which reserve a
  bit pattern that is not a valid value of the type;
- references paired with a small or reference error (`Result<T &, E &>`, `Result<T &, int>`), which tag
  the pointer's low bit.

C++17 builds are runtime-only: beginning an object's lifetime at compile time needs `std::construct_at`.

## Notes

Consuming methods such as `unwrap`, `unwrap_err`, `map`, and `and_then` are `&&`-qualified:

```cpp
auto value = std::move(result).unwrap();
```

Inspection methods such as `is_ok`, `is_err`, `unwrap_ref`, and `unwrap_err_ref` do not consume the
result. `unwrap_ref` and `unwrap_err_ref` borrow, so they are only available on lvalues: on a
temporary the reference would dangle once bound. Consume a temporary with `unwrap()` instead, which
returns by value:

```cpp
make().unwrap_ref();  // error: use of deleted function
make().unwrap();      // ok
```

Everything under `cpp::result::detail` is an implementation detail and is not part of the public
API. The public surface is `Result`, the `Ok` / `Err` factories, and the `cpp::result::wrapper`
types they return.

## Configuration

| Macro | Default | Effect |
| --- | --- | --- |
| `CPP_RESULT_NAMESPACE` | `cpp::result` | Relocates the library's namespace |
| `CPP_RESULT_ERROR(...)` | `std::cerr` + `std::terminate` (hosted), `__builtin_trap()` (freestanding) | Unrecoverable error path |
| `CPP_RESULT_TRY(expr)` | defined with GCC and Clang | Error propagation, see above |
| `CPP_RESULT_ASSERT(c)` | `assert` (hosted), trap on failure (freestanding) | Internal assertions |
| `ENUM_SENTINEL_PROBE_CANDIDATE_COUNT` | `32` | Enum niche probe depth; lower reduces compile time |

CMake options (top-level builds only, except `CPP_RESULT_INSTALL`):

| Option | Default | Effect |
| --- | --- | --- |
| `CPP_RESULT_INSTALL` | on when top-level | Generate install rules |
| `CPP_RESULT_ENABLE_CLANG_TIDY` | `OFF` | Run clang-tidy over the test targets |
| `CPP_RESULT_ENABLE_SANITIZERS` | `OFF` | Build tests with ASan + UBSan |
| `CPP_RESULT_TEST_STANDARDS` | `17;23` | C++ standards each test is built for |
| `CPP_RESULT_WARNINGS_AS_ERRORS` | `ON` | Treat warnings as errors in the test suite |

## License

MIT. See [LICENSE](LICENSE).
