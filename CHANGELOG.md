# Changelog

All notable changes to this project are documented here. Versions follow
[Semantic Versioning](https://semver.org/); before 1.0, a minor bump marks a breaking change and a
patch bump marks new features or fixes.

Every PR adds its user-facing changes under `Unreleased`. A release PR renames that section to the
new version and bumps the `CPP_RESULT_VERSION_*` macros in `include/cpp/result/result.hpp`; merging
it to `master` tags and publishes the release.

## [Unreleased]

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

## [0.1.0] - 2026-05-23

- Initial release.
