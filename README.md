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
to derive from `std::exception`.

## Notes

Consuming methods such as `unwrap`, `unwrap_err`, `map`, and `and_then` are `&&`-qualified:

```cpp
auto value = std::move(result).unwrap();
```

Inspection methods such as `is_ok`, `is_err`, `unwrap_ref`, and `unwrap_err_ref` do not consume the
result.

Everything under `cpp::result::detail` is an implementation detail and is not part of the public
API. The public surface is `Result`, the `Ok` / `Err` factories, and the `cpp::result::wrapper`
types they return.

## Configuration

| Macro | Default | Effect |
| --- | --- | --- |
| `CPP_RESULT_NAMESPACE` | `cpp::result` | Relocates the library's namespace |
| `CPP_RESULT_ERROR(...)` | `std::cerr` + `std::terminate` (hosted), `__builtin_trap()` (freestanding) | Unrecoverable error path |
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
