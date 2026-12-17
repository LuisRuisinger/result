# Changelog

All notable changes to this project are documented here. Versions follow
[Semantic Versioning](https://semver.org/); before 1.0, a minor bump marks a breaking change and a
patch bump marks new features or fixes.

Every PR adds its user-facing changes under `Unreleased`. A release PR renames that section to the
new version and bumps the `CPP_RESULT_VERSION_*` macros in `include/cpp/result/result.hpp`; merging
it to `master` tags and publishes the release.

## [Unreleased]

- `CPP_RESULT_TRY(expr)`: unwraps a Result or returns its error from the enclosing function, like
  Rust's `?`. Reference payloads come back as `try_reference<T>`, which converts to `T&`. A GNU
  statement expression, GCC and Clang only.
- Niche storage: `Result<T, void>` and `Result<void, E>` are pointer-sized for types with a
  discoverable niche, and `Result<T&, E&>` packs the branch flag into the stored pointer.
- Freestanding support, detected automatically.
- Corrected value categories and lifetimes when forwarding through accessors and combinators.
- CMake package: installable `cpp::result` target with a `find_package` config.
- Fixed: `map`, `map_err`, `map_or` and `map_or_else` returned a dangling reference when the
  callback returned a reference into a value payload.
- Fixed: on Clang, scoped enums declared in an anonymous namespace chose a named enumerator as
  their niche sentinel, so storing that enumerator failed at runtime.
- Fixed: `Result` is usable in constant expressions on C++20 and later, as its `constexpr`
  markings promised; helper functions in the conversion path were missing `constexpr`.
- Fixed: warnings under `-Wshadow` (GCC) and `-Wpedantic` at C++17 (Clang) in the header.
- constexpr from C++20 extended to non-trivial payloads, float/double/enum niches, one-sided
  references and freestanding builds; `CPP_RESULT_HAS_CONSTEXPR` reports availability.
- No storage reads through an inactive union member any more: float, double, enum and reference
  niches store a plain value, and the bool/pointer niches and tagged references inspect bytes
  through `unsigned char` to find the active branch.
- Fewer moves: callbacks borrow the payload in place, propagated branches and callback results move
  straight into the new Result, and one-sided Results construct in place. `map` went from 6 moves to
  4, propagation from 5 to 3, `Result<T, void>` construction from 4 to 2.
- `map`, `map_err` and `map_or` construct a by-value callback result directly in the new Result
  (no temporary, no move), so a chain of maps adds no moves beyond the callbacks' own, and `map` /
  `map_err` can produce payloads that cannot be moved at all (`std::atomic`, pinned types).
- Fixed: `unwrap()` and friends on an rvalue one-sided Result (`Result<T, void>`) returned `T&&` into
  the dying temporary; consuming accessors now always return by value.
- `bad_result_access` (thrown by `unwrap_or_throw()` on an Err without a payload) moved from
  `cpp::result::detail` to `cpp::result`, so it can be caught by name.
- `unwrap_ref()` and `unwrap_err_ref()` are deleted on rvalues: borrowing from a temporary dangles
  once bound. Use `unwrap()` / `unwrap_err()` on temporaries.
- Enum sentinels use a hashed candidate sequence for every underlying size (1-byte enums used to
  pick the first unnamed value, such as `flags{}`), with a fixed seed, so every compiler chooses
  the same sentinel for the same enum.

## [0.1.0] - 2026-05-23

- Initial release.
