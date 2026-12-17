// SPDX-License-Identifier: MIT

#ifndef CPP_RESULT_INCLUDE_CPP_RESULT_RESULT_HPP_
#define CPP_RESULT_INCLUDE_CPP_RESULT_RESULT_HPP_

// =================================================================================================
// Standard library
// =================================================================================================

#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <new>
#include <type_traits>

/**
 * @brief 1 in a hosted build, 0 in a freestanding one.
 *
 * Selected from __STDC_HOSTED__ through -ffreestanding.
 */
#if defined(__STDC_HOSTED__) && __STDC_HOSTED__
#    define CPP_RESULT_HOSTED 1
#else
#    define CPP_RESULT_HOSTED 0
#endif

#if CPP_RESULT_HOSTED
#    include <cassert>
#    include <functional>
#    include <iostream>
#    include <memory>
#    include <optional>
#    include <stdexcept>
#    include <string_view>
#    include <utility>
#endif

/**
 * @brief 1 when exceptions are available: a hosted build with exceptions enabled.
 *
 * unwrap_or_throw() and bad_result_access exist only then.
 */
#if CPP_RESULT_HOSTED && (defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND))
#    define CPP_RESULT_HAS_EXCEPTIONS 1
#else
#    define CPP_RESULT_HAS_EXCEPTIONS 0
#endif

/**
 * @brief The language standard in effect, as __cplusplus would report.
 *
 * MSVC keeps __cplusplus at 199711L unless /Zc:__cplusplus is given, so _MSVC_LANG is used there.
 */
#if defined(_MSVC_LANG)
#    define CPP_RESULT_CPLUSPLUS _MSVC_LANG
#else
#    define CPP_RESULT_CPLUSPLUS __cplusplus
#endif

/**
 * @brief Whether the build uses at least C++17, C++20 or C++23.
 */
#define CPP_RESULT_AT_LEAST_CPP17 (CPP_RESULT_CPLUSPLUS >= 201703L)
#define CPP_RESULT_AT_LEAST_CPP20 (CPP_RESULT_CPLUSPLUS >= 202002L)
#define CPP_RESULT_AT_LEAST_CPP23 (CPP_RESULT_CPLUSPLUS >= 202302L)

#if !CPP_RESULT_AT_LEAST_CPP17
#    error "Result<T, E> requires C++17 or later."
#endif

/**
 * @brief Defined when std::construct_at can begin an object's lifetime in a constant expression.
 *
 * Hosted builds advertise it through __cpp_lib_constexpr_dynamic_alloc.
 * Freestanding libstdc++ provides it in <memory> but withholds that macro,
 * so a freestanding build trusts the compiler's own __cpp_constexpr_dynamic_alloc
 * once a known standard library's <memory> is found.
 */
#if CPP_RESULT_HOSTED
#    if defined(__cpp_lib_constexpr_dynamic_alloc)
#        define CPP_RESULT_DETAIL_HAS_CONSTRUCT_AT 1
#    endif
#elif CPP_RESULT_AT_LEAST_CPP20 && defined(__has_include)
#    if __has_include(<memory>)
#        include <memory>
#        if defined(__cpp_constexpr_dynamic_alloc) && \
            (defined(__GLIBCXX__) || defined(_LIBCPP_VERSION) || defined(_MSVC_STL_VERSION))
#            define CPP_RESULT_DETAIL_HAS_CONSTRUCT_AT 1
#        endif
#    endif
#endif

/**
 * @brief 1 when Result is usable in constant expressions: C++20 or later, with std::construct_at.
 *
 * Niche storage for bool and pointers and the tagged reference storage stay runtime-only
 * regardless.
 */
#if CPP_RESULT_AT_LEAST_CPP20 && defined(CPP_RESULT_DETAIL_HAS_CONSTRUCT_AT)
#    define CPP_RESULT_HAS_CONSTEXPR 1
#else
#    define CPP_RESULT_HAS_CONSTEXPR 0
#endif

// =================================================================================================
// Version
// =================================================================================================

/**
 * @brief Library version, the single source of truth.
 *
 * CMake parses these three lines into PROJECT_VERSION, and scripts/sync-version.py keeps the README
 * in step. Bump them in a release PR only.
 */
#define CPP_RESULT_VERSION_MAJOR 0
#define CPP_RESULT_VERSION_MINOR 1
#define CPP_RESULT_VERSION_PATCH 0

/**
 * @brief Turn a macro argument into a string literal; the outer macro expands the argument first.
 */
#define CPP_RESULT_DETAIL_STRINGIFY_IMPL(x) #x
#define CPP_RESULT_DETAIL_STRINGIFY(x)      CPP_RESULT_DETAIL_STRINGIFY_IMPL(x)

/**
 * @brief The version as a string literal, such as "0.1.0".
 */
#define CPP_RESULT_VERSION_STRING                                                              \
    CPP_RESULT_DETAIL_STRINGIFY(CPP_RESULT_VERSION_MAJOR)                                      \
    "." CPP_RESULT_DETAIL_STRINGIFY(CPP_RESULT_VERSION_MINOR) "." CPP_RESULT_DETAIL_STRINGIFY( \
        CPP_RESULT_VERSION_PATCH)

/**
 * @brief Encodes a version as one comparable integer: major * 10000 + minor * 100 + patch.
 *
 * @param major__ Major version.
 * @param minor__ Minor version, below 100.
 * @param patch__ Patch version, below 100.
 */
#define CPP_RESULT_VERSION_ENCODE(major__, minor__, patch__) \
    (((major__) * 10000) + ((minor__) * 100) + (patch__))

/**
 * @brief The library version encoded with CPP_RESULT_VERSION_ENCODE(), for #if comparisons.
 */
#define CPP_RESULT_VERSION        \
    CPP_RESULT_VERSION_ENCODE(    \
        CPP_RESULT_VERSION_MAJOR, \
        CPP_RESULT_VERSION_MINOR, \
        CPP_RESULT_VERSION_PATCH)

// =================================================================================================
// Additional macros
// =================================================================================================

/**
 * @brief How many candidate values the enum niche search probes. Default 32.
 *
 * Each candidate costs one template instantiation in every translation unit that stores a scoped
 * enum in a one-sided Result, so lower values compile faster. An enum whose candidates are all
 * named enumerators is rejected at compile time.
 */
#ifndef ENUM_SENTINEL_PROBE_CANDIDATE_COUNT
#    define ENUM_SENTINEL_PROBE_CANDIDATE_COUNT \
        32  // reduces TU compilation time for each TU that includes this header
#endif

/**
 * @brief Reports an unrecoverable error, such as unwrapping the wrong branch. Does not return.
 *
 * Called as CPP_RESULT_ERROR(message) or CPP_RESULT_ERROR(file, function, message). Define it
 * before including the header to route errors into your own handler. By default a hosted build
 * prints the arguments to std::cerr and calls std::terminate(), and a freestanding build calls
 * __builtin_trap().
 */
#ifndef CPP_RESULT_ERROR
/**
 * @brief Marks CPP_RESULT_ERROR as defined by this header, so the header undefines it again at its
 *        end.
 */
#    define CPP_RESULT_DETAIL_DEFINED_RESULT_ERROR

#    if CPP_RESULT_HOSTED
/**
 * @brief Default handler for CPP_RESULT_ERROR(message).
 *
 * @param _message What went wrong.
 */
#        define CPP_RESULT_DETAIL_ERROR_1(_message) \
            CPP_RESULT_DETAIL_ERROR_3(__FILE__, __LINE__, _message)

/**
 * @brief Default handler for CPP_RESULT_ERROR(file, function, message).
 *
 * @param _file Source file of the failing call.
 * @param _line Function or line of the failing call.
 * @param _message What went wrong.
 */
#        define CPP_RESULT_DETAIL_ERROR_3(_file, _line, _msg)                         \
            do {                                                                      \
                std::cerr << (_file) << " " << (_line) << " " << (_msg) << std::endl; \
                std::terminate();                                                     \
            } while (0)
#    else
/**
 * @brief Default handler for CPP_RESULT_ERROR(message).
 *
 * @param _message What went wrong.
 */
#        define CPP_RESULT_DETAIL_ERROR_1(_message) \
            do {                                    \
                (void) (_message);                  \
                __builtin_trap();                   \
            } while (0)

/**
 * @brief Default handler for CPP_RESULT_ERROR(file, function, message).
 *
 * @param _file Source file of the failing call.
 * @param _line Function or line of the failing call.
 * @param _message What went wrong.
 */
#        define CPP_RESULT_DETAIL_ERROR_3(_file, _line, _message) \
            do {                                                  \
                (void) (_file);                                   \
                (void) (_line);                                   \
                (void) (_message);                                \
                __builtin_trap();                                 \
            } while (0)
#    endif

/**
 * @brief Select the handler by argument count. CPP_RESULT_DETAIL_EXPAND makes MSVC's traditional
 *        preprocessor expand __VA_ARGS__ before CPP_RESULT_DETAIL_PICK sees it.
 */
#    define CPP_RESULT_DETAIL_EXPAND(_x)                   _x
#    define CPP_RESULT_DETAIL_PICK(_1, _2, _3, _name, ...) _name

#    define CPP_RESULT_ERROR(...)                        \
        CPP_RESULT_DETAIL_EXPAND(CPP_RESULT_DETAIL_PICK( \
            __VA_ARGS__,                                 \
            CPP_RESULT_DETAIL_ERROR_3,                   \
            CPP_RESULT_DETAIL_ERROR_BAD_ARG_COUNT_2,     \
            CPP_RESULT_DETAIL_ERROR_1,                   \
            unused)(__VA_ARGS__))
#endif

/**
 * @brief Checks an internal invariant.
 *
 * Define it before including the header to use your own assert. By default a hosted build uses
 * assert(), and a freestanding build reports a failure through CPP_RESULT_ERROR unless NDEBUG is
 * defined.
 */
#ifndef CPP_RESULT_ASSERT
/**
 * @brief Marks CPP_RESULT_ASSERT as defined by this header, so the header undefines it again at its
 *        end.
 */
#    define CPP_RESULT_DETAIL_DEFINED_RESULT_ASSERT
#    if CPP_RESULT_HOSTED
#        define CPP_RESULT_ASSERT(_condition) assert(_condition)
#    elif defined(NDEBUG)
#        define CPP_RESULT_ASSERT(_condition) ((void) 0)
#    else
#        define CPP_RESULT_ASSERT(_condition)             \
            do {                                          \
                if (!(_condition))                        \
                    CPP_RESULT_ERROR("assertion failed"); \
            } while (0)
#    endif
#endif

/**
 * @brief Expands to constexpr from C++20 on, and to nothing before.
 *
 * For functions the language allows to be constexpr only from C++20 on, such as destructors and
 * union constructors that leave every member uninitialized.
 */
#if CPP_RESULT_AT_LEAST_CPP20
#    define CPP_RESULT_CONSTEXPR_LEAST_CPP20 constexpr
#else
#    define CPP_RESULT_CONSTEXPR_LEAST_CPP20
#endif

// =================================================================================================
// Namespace
// =================================================================================================

/**
 * @brief Namespace the library is declared in. Default cpp::result.
 *
 * Because cpp is a deliberately generic top-level prefix, a consumer that already owns that name,
 * or needs two incompatible copies of this header in one program, can relocate the library by
 * defining CPP_RESULT_NAMESPACE before including it:
 *
 *     #define CPP_RESULT_NAMESPACE foo::result
 *     #include <cpp/result/result.hpp>
 *
 * Translation units that disagree on CPP_RESULT_NAMESPACE produce distinct, unrelated types, so a
 * mismatch is a compile error at the boundary rather than an ODR violation.
 */
#ifndef CPP_RESULT_NAMESPACE
#    define CPP_RESULT_NAMESPACE cpp::result
#endif

/**
 * @brief Open and close CPP_RESULT_NAMESPACE.
 */
#define CPP_RESULT_NAMESPACE_BEGIN namespace CPP_RESULT_NAMESPACE {
#define CPP_RESULT_NAMESPACE_END   }

/**
 * @brief Fully qualified root namespace.
 *
 * Needed because the nested storage::detail namespace would otherwise shadow the root detail
 * namespace in an unqualified lookup.
 */
#define CPP_RESULT_ROOT ::CPP_RESULT_NAMESPACE

// =================================================================================================
// Freestanding support
// =================================================================================================

#if CPP_RESULT_HOSTED

CPP_RESULT_NAMESPACE_BEGIN

/**
 * @brief Standard library facilities this header uses beyond the freestanding headers.
 *
 * Hosted, compat simply is namespace std. Freestanding, it provides minimal equivalents of move,
 * forward, declval, addressof, destroy_at, swap, invoke, nullopt, in_place and string_view.
 * Facilities from the freestanding headers (type traits, std::launder, std::terminate, ...) are
 * used through std:: directly.
 */
namespace compat = ::std;

CPP_RESULT_NAMESPACE_END

#else

/**
 * @brief Freestanding replacements for the standard facilities compat stands for in hosted builds.
 */
namespace CPP_RESULT_NAMESPACE::compat {

/**
 * @brief Casts to an rvalue, as std::move.
 *
 * @param value Object to move from.
 * @return value as an rvalue.
 */
template <typename T>
[[nodiscard]] constexpr std::remove_reference_t<T> &&move(T &&value) noexcept
{
    return static_cast<std::remove_reference_t<T> &&>(value);
}

/**
 * @brief Forwards an argument with its original value category, as std::forward.
 *
 * @param value Argument to forward.
 * @return value as T&&.
 */
template <typename T>
[[nodiscard]] constexpr T &&forward(std::remove_reference_t<T> &value) noexcept
{
    return static_cast<T &&>(value);
}

/**
 * @brief Rvalue overload of forward(). Turning an rvalue into an lvalue is rejected at compile
 *        time.
 *
 * @param value Argument to forward.
 * @return value as T&&.
 */
template <typename T>
[[nodiscard]] constexpr T &&forward(std::remove_reference_t<T> &&value) noexcept
{
    static_assert(
        !std::is_lvalue_reference_v<T>,
        "forward cannot convert an rvalue into an lvalue");

    return static_cast<T &&>(value);
}

/**
 * @brief Reference to a T for unevaluated operands, as std::declval. Declared only.
 *
 * @return Never returns.
 */
template <typename T>
std::add_rvalue_reference_t<T> declval() noexcept;

/**
 * @brief Address of an object, even one that overloads operator&, as std::addressof.
 *
 * @param value Object.
 * @return Its address.
 */
template <typename T>
[[nodiscard]] constexpr T *addressof(T &value) noexcept
{
    return __builtin_addressof(value);
}

/**
 * @brief Not callable on rvalues, which have no lasting address.
 */
template <typename T>
const T *addressof(const T &&) = delete;

/**
 * @brief Ends the lifetime of an object, as std::destroy_at.
 *
 * @param location Object to destroy.
 */
template <typename T>
constexpr void destroy_at(T *location) noexcept
{
    location->~T();
}

/**
 * @brief Exchanges two objects through a temporary, as std::swap.
 *
 * @param lhs First object.
 * @param rhs Second object.
 */
template <typename T>
constexpr void swap(T &lhs, T &rhs) noexcept(
    std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>)
{
    T tmp(compat::move(lhs));

    lhs = compat::move(rhs);
    rhs = compat::move(tmp);
}

/**
 * @brief Tag type of nullopt.
 */
struct nullopt_t {
    /**
     * @brief Not default constructible, so {} cannot be mistaken for nullopt.
     */
    explicit constexpr nullopt_t(int) noexcept
    {
    }
};

/**
 * @brief Marks an optional as empty, as std::nullopt.
 */
inline constexpr nullopt_t nullopt{0};

/**
 * @brief Tag type selecting in-place construction, as std::in_place_t.
 */
struct in_place_t {
    /**
     * @brief Explicit, so {} cannot be mistaken for in_place.
     */
    explicit constexpr in_place_t() noexcept = default;
};

/**
 * @brief Selects in-place construction, as std::in_place.
 */
inline constexpr in_place_t in_place{};

// =================================================================================================
// impl
// =================================================================================================

/**
 * @brief Helpers for invoke().
 */
namespace impl {

/**
 * @brief Class a pointer to member belongs to.
 */
template <typename>
struct member_pointer_class;

/**
 * @brief Extracts Class from Member Class::*.
 */
template <typename Cls, typename Mbr>
struct member_pointer_class<Mbr Cls::*> {
    using type = Cls;
};

/**
 * @brief Calls a member function through a pointer to member.
 *
 * @param ptr Member function to call.
 * @param obj Object, or pointer to one, to call it on.
 * @param args Arguments.
 * @return What the member function returns.
 */
template <typename MbrPtr, typename Obj, typename... Args>
constexpr decltype(auto) invoke_member_function(MbrPtr ptr, Obj &&obj, Args &&...args)
{
    using class_type = typename member_pointer_class<MbrPtr>::type;

    if constexpr (std::is_base_of_v<class_type, std::remove_reference_t<Obj>>) {
        return (compat::forward<Obj>(obj).*ptr)(compat::forward<Args>(args)...);
    } else {
        return ((*compat::forward<Obj>(obj)).*ptr)(compat::forward<Args>(args)...);
    }
}

/**
 * @brief Reads a data member through a pointer to member.
 *
 * @param ptr Data member to read.
 * @param obj Object, or pointer to one, to read it from.
 * @return The member, with the object's value category.
 */
template <typename MbrPtr, typename Obj>
constexpr decltype(auto) invoke_member_object(MbrPtr ptr, Obj &&obj)
{
    using class_type = typename member_pointer_class<MbrPtr>::type;

    if constexpr (std::is_base_of_v<class_type, std::remove_reference_t<Obj>>) {
        return compat::forward<Obj>(obj).*ptr;
    } else {
        return (*compat::forward<Obj>(obj)).*ptr;
    }
}

}  // namespace impl

/**
 * @brief Calls fn with args, as std::invoke, including pointers to members.
 *
 * @param fn Callable or pointer to member.
 * @param args Arguments.
 * @return What the call returns.
 */
template <typename Fn, typename... Args>
constexpr decltype(auto) invoke(Fn &&fn, Args &&...args)
{
    using callable = std::remove_cv_t<std::remove_reference_t<Fn>>;

    if constexpr (std::is_member_function_pointer_v<callable>) {
        return impl::invoke_member_function(fn, compat::forward<Args>(args)...);
    } else if constexpr (std::is_member_object_pointer_v<callable>) {
        return impl::invoke_member_object(fn, compat::forward<Args>(args)...);
    } else {
        return compat::forward<Fn>(fn)(compat::forward<Args>(args)...);
    }
}

/**
 * @brief The part of std::string_view the enum reflection uses.
 */
class string_view {
    const char *m_data = nullptr;  // first character
    std::size_t m_size = 0;        // number of characters

    /**
     * @brief Whether needle occurs at index.
     *
     * @param i Position to compare at; needle must fit from there.
     * @param needle Substring to compare.
     * @return true on a match.
     */
    [[nodiscard]] constexpr bool matches_at(std::size_t i, string_view needle) const noexcept
    {
        for (std::size_t j = 0; j < needle.m_size; ++j) {
            if (m_data[i + j] != needle.m_data[j])
                return false;
        }

        return true;
    }

public:
    static constexpr std::size_t npos = static_cast<std::size_t>(-1);  // not found

    /**
     * @brief Empty view.
     */
    constexpr string_view() noexcept = default;

    /**
     * @brief View of size characters starting at text.
     *
     * @param text First character.
     * @param size Number of characters.
     */
    constexpr string_view(const char *text, std::size_t size) noexcept
        : m_data(text),
          m_size(size)
    {
    }

    /**
     * @brief View of a string literal, without its terminating null.
     *
     * @tparam N Array size, including the null.
     * @param text The literal.
     */
    template <std::size_t N>
    constexpr string_view(const char (&text)[N]) noexcept
        : m_data(text),
          m_size(N - 1U)
    {
    }

    /**
     * @brief First character.
     *
     * @return Pointer to it, not null-terminated.
     */
    [[nodiscard]] constexpr const char *data() const noexcept
    {
        return m_data;
    }

    /**
     * @brief Number of characters.
     *
     * @return The length.
     */
    [[nodiscard]] constexpr std::size_t size() const noexcept
    {
        return m_size;
    }

    /**
     * @brief Whether the view has no characters.
     *
     * @return true if size() is 0.
     */
    [[nodiscard]] constexpr bool empty() const noexcept
    {
        return m_size == 0U;
    }

    /**
     * @brief Iterator to the first character.
     *
     * @return data().
     */
    [[nodiscard]] constexpr const char *begin() const noexcept
    {
        return m_data;
    }

    /**
     * @brief Iterator past the last character.
     *
     * @return data() + size().
     */
    [[nodiscard]] constexpr const char *end() const noexcept
    {
        return m_data + m_size;
    }

    /**
     * @brief Character at index.
     *
     * @param i Position, below size().
     * @return The character.
     */
    [[nodiscard]] constexpr char operator[](std::size_t i) const noexcept
    {
        return m_data[i];
    }

    /**
     * @brief Part of the view.
     *
     * @param pos First character, at most size().
     * @param cnt Most characters to take.
     * @return The part, empty if position is past the end.
     */
    [[nodiscard]] constexpr string_view substr(
        std::size_t pos, std::size_t cnt = npos) const noexcept
    {
        if (pos > m_size)
            return {};

        const std::size_t available = m_size - pos;
        const std::size_t len = cnt < available ? cnt : available;
        return {m_data + pos, len};
    }

    /**
     * @brief First occurrence of a character.
     *
     * @param needle Character to find.
     * @param pos Where to start searching.
     * @return Its index, or npos.
     */
    [[nodiscard]] constexpr std::size_t find(char needle, std::size_t pos = 0U) const noexcept
    {
        for (std::size_t i = pos; i < m_size; ++i) {
            if (m_data[i] == needle)
                return i;
        }

        return npos;
    }

    /**
     * @brief First occurrence of a substring.
     *
     * @param needle Substring to find.
     * @param pos Where to start searching.
     * @return Its index, or npos.
     */
    [[nodiscard]] constexpr std::size_t find(
        string_view needle, std::size_t pos = 0U) const noexcept
    {
        if (needle.m_size == 0U)
            return pos <= m_size ? pos : npos;

        if (needle.m_size > m_size || pos > m_size - needle.m_size)
            return npos;

        for (std::size_t i = pos; i <= m_size - needle.m_size; ++i) {
            if (matches_at(i, needle))
                return i;
        }

        return npos;
    }

    /**
     * @brief Last occurrence of a character.
     *
     * @param needle Character to find.
     * @return Its index, or npos.
     */
    [[nodiscard]] constexpr std::size_t rfind(char needle) const noexcept
    {
        for (std::size_t i = m_size; i > 0U; --i) {
            if (m_data[i - 1U] == needle)
                return i - 1U;
        }

        return npos;
    }

    /**
     * @brief Last occurrence of a substring.
     *
     * @param needle Substring to find.
     * @return Its index, or npos.
     */
    [[nodiscard]] constexpr std::size_t rfind(string_view needle) const noexcept
    {
        if (needle.m_size == 0U)
            return m_size;

        if (needle.m_size > m_size)
            return npos;

        for (std::size_t i = m_size - needle.m_size + 1U; i > 0U; --i) {
            if (matches_at(i - 1U, needle))
                return i - 1U;
        }

        return npos;
    }

    /**
     * @brief First character that is one of characters.
     *
     * @param characters Characters to look for.
     * @param pos Where to start searching.
     * @return Its index, or npos.
     */
    [[nodiscard]] constexpr std::size_t find_first_of(
        string_view characters, std::size_t pos = 0U) const noexcept
    {
        for (std::size_t i = pos; i < m_size; ++i) {
            if (characters.find(m_data[i]) != npos)
                return i;
        }

        return npos;
    }
};

}  // namespace CPP_RESULT_NAMESPACE::compat

#endif

// =================================================================================================
// CPP_RESULT_NAMESPACE
// =================================================================================================

CPP_RESULT_NAMESPACE_BEGIN

template <typename T, typename E>
class Result;  // fwd decl

// =================================================================================================
// detail
// =================================================================================================

/**
 * @brief Implementation details, not part of the public API.
 */
namespace detail {

/**
 * @brief Starts the lifetime of a T at location.
 *
 * Uses std::construct_at where available, so it works in constant expressions; placement new
 * otherwise.
 *
 * @param loc Uninitialized storage location for a T.
 * @param args Arguments for T's constructor.
 * @return Pointer to the new object.
 */
template <
    typename T, typename... Args, std::enable_if_t<std::is_constructible_v<T, Args...>, int> = 0>
constexpr T *construct_in_place(T *loc, Args &&...args) noexcept(
    std::is_nothrow_constructible_v<T, Args...>)
{
#if defined(CPP_RESULT_DETAIL_HAS_CONSTRUCT_AT)
    return std::construct_at(loc, compat::forward<Args>(args)...);
#else
    return ::new (static_cast<void *>(loc)) T(compat::forward<Args>(args)...);
#endif
}

/**
 * @brief Defined when the compiler provides __builtin_bit_cast.
 */
#if defined(__has_builtin)
#    if __has_builtin(__builtin_bit_cast)
#        define CPP_RESULT_DETAIL_HAS_BUILTIN_BIT_CAST 1
#    endif
#endif
#if !defined(CPP_RESULT_DETAIL_HAS_BUILTIN_BIT_CAST) && defined(_MSC_VER) && _MSC_VER >= 1926
#    define CPP_RESULT_DETAIL_HAS_BUILTIN_BIT_CAST 1
#endif

/**
 * @brief Reinterprets the bytes of from as a To, as std::bit_cast, without needing <bit>.
 *
 * Constant-evaluable wherever the compiler provides __builtin_bit_cast (GCC 11+, Clang 9+, MSVC
 * 19.26+); a byte copy otherwise.
 *
 * @tparam To Target type, the same size as From.
 * @tparam From Source type.
 * @param from Object to reinterpret.
 * @return A To with from's object representation.
 */
template <typename To, typename From>
[[nodiscard]] constexpr To bit_cast(const From &from) noexcept
{
    static_assert(sizeof(To) == sizeof(From));
    static_assert(std::is_trivially_copyable_v<To> && std::is_trivially_copyable_v<From>);

#if defined(CPP_RESULT_DETAIL_HAS_BUILTIN_BIT_CAST)
    return __builtin_bit_cast(To, from);
#else
    To    to{};
    auto *dst = reinterpret_cast<unsigned char *>(compat::addressof(to));
    auto *src = reinterpret_cast<const unsigned char *>(compat::addressof(from));
    __builtin_memcpy(dst, src, sizeof(To));  // should be guaranteed to exist
    return to;
#endif
}

/**
 * @brief Whether the target is little-endian. The tagged reference storage depends on it.
 */
#if defined(_WIN32)
inline constexpr bool native_little_endian = true;
#elif defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__)
inline constexpr bool native_little_endian = (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);
#elif defined(__LITTLE_ENDIAN__) && !defined(__BIG_ENDIAN__)
inline constexpr bool native_little_endian = true;
#else
inline constexpr bool native_little_endian = false;
#endif

/**
 * @brief Reports access to an empty optional: throws std::logic_error in a hosted build with
 *        exceptions, raises CPP_RESULT_ERROR otherwise.
 */
[[noreturn]] inline void optional_empty_access()
{
    constexpr auto err_str = "optional has no value";

#if CPP_RESULT_HAS_EXCEPTIONS
    throw std::logic_error(err_str);
#else
    CPP_RESULT_ERROR(err_str);
#endif
}

/**
 * @brief Reports an attempt to store a niche type's reserved representation as a value: throws
 *        std::logic_error in a hosted build with exceptions, raises CPP_RESULT_ERROR otherwise.
 */
[[noreturn]] inline void bad_sentinel_value_access()
{
    constexpr auto err_str = "optional cannot store the reserved empty representation";

#if CPP_RESULT_HAS_EXCEPTIONS
    throw std::logic_error(err_str);
#else
    CPP_RESULT_ERROR(err_str);
#endif
}

}  // namespace detail

// =================================================================================================
// Wrapper types
// =================================================================================================

/**
 * @brief Ok and Err wrapper types, created by the Ok() and Err() factories.
 */
namespace wrapper {

/**
 * @brief Carries an Ok payload into a Result.
 *
 * Created by Ok(). A Result is built from it by moving it in, which consumes it.
 *
 * @tparam T Payload type.
 */
template <typename T>
struct Ok {
    using value_type = T;

    /**
     * @brief Copies the payload in.
     *
     * @param x Value to carry.
     */
    constexpr explicit Ok(const T &x)
        : value(x)
    {
    }

    /**
     * @brief Moves the payload in.
     *
     * @param x Value to carry.
     */
    constexpr explicit Ok(T &&x)
        : value(compat::move(x))
    {
    }

    /**
     * @brief Constructs the payload in place.
     *
     * @param args Arguments for T's constructor.
     */
    template <typename... Args>
    constexpr explicit Ok(compat::in_place_t, Args &&...args)
        : value(compat::forward<Args>(args)...)
    {
    }

    /**
     * @brief Copyable and movable whenever the payload is.
     */
    Ok(const Ok &) = default;
    Ok(Ok &&) = default;
    Ok &operator=(const Ok &) = default;
    Ok &operator=(Ok &&) = default;

    ~Ok() = default;

    T value;  // the payload
};

/**
 * @brief Carries an lvalue reference payload, as a pointer to the referent.
 *
 * @tparam T Referred-to type.
 */
template <typename T>
struct Ok<T &> {
    using value_type = T &;

    /**
     * @brief Refers to payload.
     *
     * @param x Object to refer to. Must outlive every Result built from this wrapper.
     */
    constexpr explicit Ok(T &x) noexcept
        : value(compat::addressof(x))
    {
    }

    /**
     * @brief Copyable and movable whenever the payload is.
     */
    Ok(const Ok &) = default;
    Ok(Ok &&) = default;
    Ok &operator=(const Ok &) = default;
    Ok &operator=(Ok &&) = default;

    ~Ok() = default;

    T *value;  // the referent
};

/**
 * @brief Ok branch of a Result<void, E>. Carries nothing.
 */
template <>
struct Ok<void> {
    using value_type = void;
};

/**
 * @brief Carries an Err payload into a Result.
 *
 * Created by Err(). A Result is built from it by moving it in, which consumes it.
 *
 * @tparam E Payload type.
 */
template <typename E>
struct Err {
    using value_type = E;

    /**
     * @brief Copies the payload in.
     *
     * @param x Error to carry.
     */
    constexpr explicit Err(const E &x)
        : value(x)
    {
    }

    /**
     * @brief Moves the payload in.
     *
     * @param x Error to carry.
     */
    constexpr explicit Err(E &&x)
        : value(compat::move(x))
    {
    }

    /**
     * @brief Constructs the payload in place.
     *
     * @param args Arguments for E's constructor.
     */
    template <typename... Args>
    constexpr explicit Err(compat::in_place_t, Args &&...args)
        : value(compat::forward<Args>(args)...)
    {
    }

    /**
     * @brief Copyable and movable whenever the payload is.
     */
    Err(const Err &) = default;
    Err(Err &&) = default;
    Err &operator=(const Err &) = default;
    Err &operator=(Err &&) = default;

    ~Err() = default;

    E value;  // the payload
};

/**
 * @brief Carries an lvalue reference payload, as a pointer to the referent.
 *
 * @tparam E Referred-to type.
 */
template <typename E>
struct Err<E &> {
    using value_type = E &;

    /**
     * @brief Refers to payload.
     *
     * @param x Object to refer to. Must outlive every Result built from this wrapper.
     */
    constexpr explicit Err(E &x) noexcept
        : value(compat::addressof(x))
    {
    }

    /**
     * @brief Copyable and movable whenever the payload is.
     */
    Err(const Err &) = default;
    Err(Err &&) = default;
    Err &operator=(const Err &) = default;
    Err &operator=(Err &&) = default;

    ~Err() = default;

    E *value;  // the referent
};

/**
 * @brief Err branch of a Result<T, void>. Carries nothing.
 */
template <>
struct Err<void> {
    using value_type = void;
};

}  // namespace wrapper

/**
 * @brief Wraps a value for the Ok branch of a Result.
 *
 * Rvalues are carried by value. Lvalues are carried by reference, so a Result<T&, E> binds to them
 * and a Result<T, E> copies them.
 *
 * @param x Payload.
 * @return A wrapper::Ok holding the decayed value, or referring to an lvalue.
 */
template <typename T>
[[nodiscard]] constexpr auto Ok(T &&x)
{
    using U = std::conditional_t<std::is_lvalue_reference_v<T>, T, std::decay_t<T>>;
    return wrapper::Ok<U>(compat::forward<T>(x));
}

/**
 * @brief Wraps an error for the Err branch of a Result.
 *
 * Rvalues are carried by value. Lvalues are carried by reference, so a Result<T, E&> binds to them
 * and a Result<T, E> copies them.
 *
 * @param x Payload.
 * @return A wrapper::Err holding the decayed value, or referring to an lvalue.
 */
template <typename E>
[[nodiscard]] constexpr auto Err(E &&x)
{
    using U = std::conditional_t<std::is_lvalue_reference_v<E>, E, std::decay_t<E>>;
    return wrapper::Err<U>(compat::forward<E>(x));
}

/**
 * @brief Ok branch without a payload, for a Result<void, E>.
 *
 * @return wrapper::Ok<void>.
 */
[[nodiscard]] constexpr auto Ok() noexcept
{
    return wrapper::Ok<void>{};
}

/**
 * @brief Err branch without a payload, for a Result<T, void>.
 *
 * @return wrapper::Err<void>.
 */
[[nodiscard]] constexpr auto Err() noexcept
{
    return wrapper::Err<void>{};
}

#if CPP_RESULT_HAS_EXCEPTIONS
/**
 * @brief Thrown by unwrap_or_throw() when a Result whose Err carries no payload (E = void) holds an
 *        Err.
 *
 * An Err with a payload is thrown as that payload instead.
 */
class bad_result_access : public std::exception {
public:
    /**
     * @brief Describes the failure.
     *
     * @return A static, null-terminated message.
     */
    [[nodiscard]] const char *what() const noexcept override
    {
        return "bad Result access: unwrap_or_throw() on an Err with no error value";
    }
};
#endif

// =================================================================================================
// detail
// =================================================================================================

namespace detail {

/**
 * @brief T without references and cv-qualifiers, as std::remove_cvref_t.
 */
template <typename T>
using remove_cvref_t = std::remove_cv_t<std::remove_reference_t<T>>;

/**
 * @brief How an expression of type Expr is held: an lvalue reference as is, anything else by
 *        decayed value.
 */
template <typename Expr>
using captured_type_t =
    std::conditional_t<std::is_lvalue_reference_v<Expr>, Expr, std::decay_t<Expr>>;

/**
 * @brief Placeholder for traits that do not apply.
 */
struct invalid_type {};
/**
 * @brief Stand-in value the storage accessors return for a void branch.
 */
struct void_value {};

// =============================================================================================----
// Result traits
// =============================================================================================----

/**
 * @brief Ok and Err types of a Result, or invalid_type for any other type.
 *
 * @tparam T Type to inspect.
 */
template <typename T>
struct result_traits {
    using ok_type = invalid_type;
    using err_type = invalid_type;

    static constexpr bool is_result = false;  // T is not a Result
};

/**
 * @brief result_traits for a Result.
 */
template <typename T, typename E>
struct result_traits<Result<T, E>> {
    using ok_type = T;
    using err_type = E;

    static constexpr bool is_result = true;  // X is a Result
};

/**
 * @brief Whether T, ignoring references and cv-qualifiers, is a Result.
 */
template <typename T>
inline constexpr bool is_result_v = result_traits<remove_cvref_t<T>>::is_result;

/**
 * @brief Ok type of a Result type.
 */
template <typename X>
using result_ok_t = typename result_traits<remove_cvref_t<X>>::ok_type;

/**
 * @brief Err type of a Result type.
 */
template <typename X>
using result_err_t = typename result_traits<remove_cvref_t<X>>::err_type;

// =============================================================================================----
// Stored type resolution
// =============================================================================================----

/**
 * @brief Type a payload is stored as: T itself, or a pointer for a reference.
 */
template <typename T>
struct stored_type {
    using type = T;
};

/**
 * @brief References are stored as pointers to the referent.
 */
template <typename T>
struct stored_type<T &> {
    using type = T *;
};

/**
 * @brief Type a payload of type T is stored as.
 */
template <typename T>
using stored_type_t = typename stored_type<T>::type;

// =============================================================================================----
// Resolve plans
// =============================================================================================----

/**
 * @brief Expression type a From payload is read as: an lvalue reference as is, anything else as an
 *        rvalue.
 */
template <typename From>
using source_expr_t =
    std::conditional_t<std::is_lvalue_reference_v<From>, From, std::remove_reference_t<From> &&>;

/**
 * @brief Pointer to the referent of Ref.
 */
template <typename Ref>
using reference_pointer_t = std::add_pointer_t<std::remove_reference_t<Ref>>;

/**
 * @brief Whether a To reference can bind to a From lvalue without a temporary.
 *
 * Both must be lvalue references, and a pointer to From's referent must convert to one to To's,
 * which allows adding const and derived-to-base but nothing else.
 */
template <typename To, typename From>
inline constexpr bool safe_reference_binding_v =
    std::is_lvalue_reference_v<To> && std::is_lvalue_reference_v<From> &&
    std::is_convertible_v<reference_pointer_t<From>, reference_pointer_t<To>>;

/**
 * @brief How a From payload becomes a To payload. This primary covers void: legal only when both
 *        are void.
 */
template <typename To, typename From, bool NonVoid = !std::is_void_v<To> && !std::is_void_v<From>>
struct resolve_plan_impl {
    static constexpr bool legal = std::is_void_v<To> && std::is_void_v<From>;
    static constexpr bool binds_reference = false;
};

/**
 * @brief Non-void payloads: binds a reference or constructs a value.
 */
template <typename To, typename From>
struct resolve_plan_impl<To, From, true> {
    using target_type = To;
    using source_type = From;
    using source_expr = source_expr_t<From>;

    static constexpr bool binds_reference =
        safe_reference_binding_v<To, From>;  // To binds to a From lvalue
    static constexpr bool constructs_value =
        !std::is_reference_v<To> &&
        std::is_constructible_v<To, source_expr>;  // To is constructed from the payload

    static constexpr bool legal =
        !std::is_rvalue_reference_v<To> &&
        (binds_reference || constructs_value);  // binding or construction is allowed

    /**
     * @brief Converts a payload.
     *
     * @param source Payload expression.
     * @return The bound reference, or the constructed To.
     */
    static constexpr decltype(auto) apply(source_expr source)
    {
        static_assert(legal, "Attempted to apply an illegal Result resolve plan.");

        if constexpr (binds_reference) {
            return static_cast<To>(source);
        } else {
            return To(compat::forward<source_expr>(source));
        }
    }
};

/**
 * @brief Rules for turning a From payload into a To payload; legal tells whether it is allowed.
 */
template <typename To, typename From>
struct resolve_plan : resolve_plan_impl<To, From> {};

/**
 * @brief Converts an expression to To following resolve_plan. Illegal conversions are rejected at
 *        compile time.
 *
 * @tparam To Target type.
 * @param expression Expression to convert.
 * @return The converted value, or the bound reference.
 */
template <typename To, typename Expr>
constexpr decltype(auto) resolve_expression(Expr &&expression)
{
    using From = captured_type_t<Expr &&>;
    using Plan = resolve_plan<To, From>;

    static_assert(Plan::legal, "Expression cannot be safely resolved to the requested type.");

    return Plan::apply(compat::forward<Expr>(expression));
}

// =============================================================================================----
// Wrapper payload access and conversion
// =============================================================================================----

/**
 * @brief Takes the payload out of a consumed Ok wrapper.
 *
 * @param ok Wrapper to take from.
 * @return The payload as an rvalue, or the referent for a reference wrapper.
 */
template <typename T>
constexpr decltype(auto) take_payload(wrapper::Ok<T> &&ok)
{
    if constexpr (std::is_lvalue_reference_v<T>) {
        return static_cast<T>(*ok.value);
    } else {
        return compat::move(ok.value);
    }
}

/**
 * @brief Takes the payload out of a consumed Err wrapper.
 *
 * @param err Wrapper to take from.
 * @return The payload as an rvalue, or the referent for a reference wrapper.
 */
template <typename E>
constexpr decltype(auto) take_payload(wrapper::Err<E> &&err)
{
    if constexpr (std::is_lvalue_reference_v<E>) {
        return static_cast<E>(*err.value);
    } else {
        return compat::move(err.value);
    }
}

/**
 * @brief Borrows an Ok wrapper's payload.
 *
 * @param ok Wrapper to read.
 * @return Reference to the payload, or the referent for a reference wrapper.
 */
template <typename T>
constexpr decltype(auto) payload_ref(const wrapper::Ok<T> &ok)
{
    if constexpr (std::is_lvalue_reference_v<T>) {
        return *ok.value;
    } else {
        return (ok.value);
    }
}

/**
 * @brief Borrows an Err wrapper's payload.
 *
 * @param err Wrapper to read.
 * @return Reference to the payload, or the referent for a reference wrapper.
 */
template <typename E>
constexpr decltype(auto) payload_ref(const wrapper::Err<E> &err)
{
    if constexpr (std::is_lvalue_reference_v<E>) {
        return *err.value;
    } else {
        return (err.value);
    }
}

/**
 * @brief Converts an Ok wrapper's payload to To following resolve_plan.
 *
 * @tparam To Target payload type.
 * @param ok Wrapper to consume.
 * @return A wrapper::Ok<To>.
 */
template <typename To, typename From, std::enable_if_t<resolve_plan<To, From>::legal, int> = 0>
constexpr wrapper::Ok<To> resolve_ok(wrapper::Ok<From> &&ok)
{
    if constexpr (std::is_void_v<To>) {
        return wrapper::Ok<void>{};
    } else {
        return wrapper::Ok<To>(resolve_plan<To, From>::apply(take_payload(compat::move(ok))));
    }
}

/**
 * @brief Converts an Err wrapper's payload to To following resolve_plan.
 *
 * @tparam To Target payload type.
 * @param err Wrapper to consume.
 * @return A wrapper::Err<To>.
 */
template <typename To, typename From, std::enable_if_t<resolve_plan<To, From>::legal, int> = 0>
constexpr wrapper::Err<To> resolve_err(wrapper::Err<From> &&err)
{
    if constexpr (std::is_void_v<To>) {
        return wrapper::Err<void>{};
    } else {
        return wrapper::Err<To>(resolve_plan<To, From>::apply(take_payload(compat::move(err))));
    }
}

/**
 * @brief Wraps an expression to construct a Result from, without an intermediate copy.
 *
 * An rvalue becomes a wrapper::Ok<X&&>, from which the target storage moves once. An lvalue becomes
 * a wrapper::Ok<X&>, which is copied or bound as Ok(lvalue) would be.
 *
 * @param expr Expression to wrap.
 * @return A wrapper referring to payload. Must not outlive the full expression.
 */
template <typename Expr>
[[nodiscard]] constexpr wrapper::Ok<Expr &&> forward_ok(Expr &&expr) noexcept
{
    return wrapper::Ok<Expr &&>(compat::forward<Expr>(expr));
}

/**
 * @brief Wraps an expression to construct a Result's Err branch from, without an intermediate copy.
 *
 * @param expr Expression to wrap.
 * @return A wrapper referring to payload. Must not outlive the full expression.
 */
template <typename Expr>
[[nodiscard]] constexpr wrapper::Err<Expr &&> forward_err(Expr &&expr) noexcept
{
    return wrapper::Err<Expr &&>(compat::forward<Expr>(expr));
}

/**
 * @brief What a one-sided storage constructs its member from.
 *
 * @tparam T Payload type of the storage.
 * @param expr Payload expression.
 * @return payload itself for a value payload, moved or copied exactly once; its address for a
 *         reference payload.
 */
template <typename T, typename Expr>
[[nodiscard]] constexpr decltype(auto) storable(Expr &&expr) noexcept
{
    if constexpr (std::is_lvalue_reference_v<T>) {
        return compat::addressof(static_cast<T>(expr));
    } else {
        return compat::forward<Expr>(expr);
    }
}

// =============================================================================================----
// Branch invocation plans
// =============================================================================================----

/**
 * @brief How a callback is invoked on an Ok payload. This primary is the not-invocable case.
 */
template <bool Legal, typename Expr, typename Storage, typename Fn>
struct ok_invoke_plan_impl {
    static constexpr bool legal = false;
};

/**
 * @brief Invocable on a value or reference payload, passed as an rvalue reference into the storage.
 */
template <typename Expr, typename Storage, typename Fn>
struct ok_invoke_plan_impl<true, Expr, Storage, Fn> {
    static constexpr bool legal = true;

    using argument_type = decltype(compat::declval<Storage &&>().take_ok());
    using invoke_type = std::invoke_result_t<Fn, argument_type>;

    // A value payload is passed as a temporary that dies when apply returns. A reference the
    // callback returns may point into it, so that case is copied out while the temporary lives.
    static constexpr bool copies_out =
        std::is_reference_v<invoke_type> &&
        !std::is_reference_v<argument_type>;  // fn returns a reference into a payload temporary

    using result_type = std::conditional_t<copies_out, std::decay_t<invoke_type>, invoke_type>;

    /**
     * @brief Invokes the callback on the payload.
     *
     * @param storage Storage of the Result being consumed.
     * @param fn Callback.
     * @return What fn returns, copied out first if it refers into a payload temporary.
     */
    static constexpr decltype(auto) apply(Storage &&storage, Fn fn)
    {
        if constexpr (copies_out) {
            return result_type(
                compat::invoke(compat::forward<Fn>(fn), compat::move(storage).take_ok()));
        } else {
            return compat::invoke(compat::forward<Fn>(fn), compat::move(storage).take_ok());
        }
    }
};

/**
 * @brief Invocation rules for a callback on the Ok payload of Storage: legal, result_type and
 *        apply().
 */
template <typename Expr, typename Storage, typename Fn>
struct ok_invoke_plan
    : ok_invoke_plan_impl<
          std::is_invocable_v<Fn, decltype(compat::declval<Storage &&>().take_ok())>, Expr, Storage,
          Fn> {};

/**
 * @brief Void Ok branch, callback not invocable without arguments.
 */
template <bool Legal, typename Storage, typename Fn>
struct ok_invoke_plan_impl<Legal, void, Storage, Fn> {
    static constexpr bool legal = false;
};

/**
 * @brief Void Ok branch: the callback takes no arguments.
 */
template <typename Storage, typename Fn>
struct ok_invoke_plan_impl<true, void, Storage, Fn> {
    static constexpr bool legal = true;

    using invoke_type = std::invoke_result_t<Fn>;
    using result_type = invoke_type;

    /**
     * @brief Invokes the callback without arguments.
     *
     * @param fn Callback.
     * @return What fn returns.
     */
    static constexpr decltype(auto) apply(Storage &&, Fn fn)
    {
        return compat::invoke(compat::forward<Fn>(fn));
    }
};

/**
 * @brief Invocation rules for a void Ok branch.
 */
template <typename Storage, typename Fn>
struct ok_invoke_plan<void, Storage, Fn>
    : ok_invoke_plan_impl<std::is_invocable_v<Fn>, void, Storage, Fn> {};

/**
 * @brief How a callback is invoked on an Err payload. This primary is the not-invocable case.
 */
template <bool Legal, typename Expr, typename Storage, typename Fn>
struct err_invoke_plan_impl {
    static constexpr bool legal = false;
};

/**
 * @brief Invocable on a value or reference payload, passed as an rvalue reference into the storage.
 */
template <typename Expr, typename Storage, typename Fn>
struct err_invoke_plan_impl<true, Expr, Storage, Fn> {
    static constexpr bool legal = true;

    using argument_type = decltype(compat::declval<Storage &&>().take_err());
    using invoke_type = std::invoke_result_t<Fn, argument_type>;

    // A value payload is passed as a temporary that dies when apply returns. A reference the
    // callback returns may point into it, so that case is copied out while the temporary lives.
    static constexpr bool copies_out =
        std::is_reference_v<invoke_type> &&
        !std::is_reference_v<argument_type>;  // fn returns a reference into a payload temporary

    using result_type = std::conditional_t<copies_out, std::decay_t<invoke_type>, invoke_type>;

    /**
     * @brief Invokes the callback on the payload.
     *
     * @param storage Storage of the Result being consumed.
     * @param fn Callback.
     * @return What fn returns, copied out first if it refers into a payload temporary.
     */
    static constexpr decltype(auto) apply(Storage &&storage, Fn fn)
    {
        if constexpr (copies_out) {
            return result_type(
                compat::invoke(compat::forward<Fn>(fn), compat::move(storage).take_err()));
        } else {
            return compat::invoke(compat::forward<Fn>(fn), compat::move(storage).take_err());
        }
    }
};

/**
 * @brief Invocation rules for a callback on the Err payload of Storage: legal, result_type and
 *        apply().
 */
template <typename Expr, typename Storage, typename Fn>
struct err_invoke_plan
    : err_invoke_plan_impl<
          std::is_invocable_v<Fn, decltype(compat::declval<Storage &&>().take_err())>, Expr,
          Storage, Fn> {};

/**
 * @brief Void Err branch, callback not invocable without arguments.
 */
template <bool Legal, typename Storage, typename Fn>
struct err_invoke_plan_impl<Legal, void, Storage, Fn> {
    static constexpr bool legal = false;
};

/**
 * @brief Void Err branch: the callback takes no arguments.
 */
template <typename Storage, typename Fn>
struct err_invoke_plan_impl<true, void, Storage, Fn> {
    static constexpr bool legal = true;

    using invoke_type = std::invoke_result_t<Fn>;
    using result_type = invoke_type;

    /**
     * @brief Invokes the callback without arguments.
     *
     * @param fn Callback.
     * @return What fn returns.
     */
    static constexpr decltype(auto) apply(Storage &&, Fn fn)
    {
        return compat::invoke(compat::forward<Fn>(fn));
    }
};

/**
 * @brief Invocation rules for a void Err branch.
 */
template <typename Storage, typename Fn>
struct err_invoke_plan<void, Storage, Fn>
    : err_invoke_plan_impl<std::is_invocable_v<Fn>, void, Storage, Fn> {};

/**
 * @brief Payload type map produces from a callback returning RawReturn.
 *
 * void stays void, a reference is kept only if the source payload is a reference too, and anything
 * else decays.
 */
template <typename RawReturn, typename Expr>
using map_output_t = std::conditional_t<
    std::is_void_v<RawReturn>, void,
    std::conditional_t<
        std::is_lvalue_reference_v<RawReturn> && std::is_lvalue_reference_v<Expr>, RawReturn,
        std::decay_t<RawReturn>>>;

/**
 * @brief Converts to the callback's result by making the call.
 *
 * A storage that constructs its payload from this object (T(deferred), construct_at, placement new)
 * is initialized directly from the call's prvalue: the result never exists as a separate temporary
 * and is never moved.
 *
 * @tparam Call Invocation plan.
 * @tparam Storage Storage of the Result being consumed.
 * @tparam FnRef Callback reference type.
 */
template <typename Call, typename Storage, typename FnRef>
struct deferred_call {
    Storage &&storage;  // storage of the Result being consumed
    FnRef     fn;       // the callback

    /**
     * @brief Makes the call.
     *
     * @return What the callback returns.
     */
    constexpr operator typename Call::result_type() &&
    {
        return Call::apply(compat::forward<Storage>(storage), compat::forward<FnRef>(fn));
    }
};

/**
 * @brief Whether a callback returning RawReturn can be constructed in place through deferred_call:
 *        it returns exactly the stored payload type, by value.
 */
template <typename RawReturn, typename Stored>
inline constexpr bool constructs_in_place_v =
    !std::is_reference_v<RawReturn> && std::is_same_v<RawReturn, Stored>;

// =============================================================================================----
// Branch propagation plans
// =============================================================================================----

/**
 * @brief How the untouched Ok branch moves into another Result type: legal and apply().
 */
template <typename Src, typename Tgt, typename Storage, bool SourceVoid = std::is_void_v<Src>>
struct ok_propagation_plan;

/**
 * @brief Value or reference Ok payload.
 */
template <typename Src, typename Tgt, typename Storage>
struct ok_propagation_plan<Src, Tgt, Storage, false> {
    using expression_type = decltype(compat::declval<Storage &&>().take_ok());
    using captured_type = captured_type_t<expression_type>;

    static constexpr bool legal =
        resolve_plan<Tgt, captured_type>::legal;  // the payload can move into Tgt

    /**
     * @brief Moves the untouched payload into a new Result.
     *
     * @tparam Output Target Result type.
     * @param storage Storage of the Result being consumed.
     * @return Output holding the payload, moved once.
     */
    template <typename Output>
    static constexpr Output apply(Storage &&storage)
    {
        static_assert(legal, "Ok branch cannot be propagated to the target Result.");
        return Output(forward_ok(compat::move(storage).take_ok()));
    }
};

/**
 * @brief Void Ok payload.
 */
template <typename Src, typename Tgt, typename Storage>
struct ok_propagation_plan<Src, Tgt, Storage, true> {
    static constexpr bool legal = resolve_plan<Tgt, void>::legal;

    /**
     * @brief Creates the void branch in a new Result.
     *
     * @tparam Output Target Result type.
     * @return Output holding the void branch.
     */
    template <typename Output>
    static constexpr Output apply(Storage &&)
    {
        static_assert(legal, "Void Ok branch cannot be propagated to the target Result.");
        return Output(Ok());
    }
};

/**
 * @brief How the untouched Err branch moves into another Result type: legal and apply().
 */
template <typename Src, typename Tgt, typename Storage, bool SourceVoid = std::is_void_v<Src>>
struct err_propagation_plan;

/**
 * @brief Value or reference Err payload.
 */
template <typename Src, typename Tgt, typename Storage>
struct err_propagation_plan<Src, Tgt, Storage, false> {
    using expression_type = decltype(compat::declval<Storage &&>().take_err());
    using captured_type = captured_type_t<expression_type>;

    static constexpr bool legal =
        resolve_plan<Tgt, captured_type>::legal;  // the payload can move into Tgt

    /**
     * @brief Moves the untouched payload into a new Result.
     *
     * @tparam Output Target Result type.
     * @param storage Storage of the Result being consumed.
     * @return Output holding the payload, moved once.
     */
    template <typename Output>
    static constexpr Output apply(Storage &&storage)
    {
        static_assert(legal, "Err branch cannot be propagated to the target Result.");
        return Output(forward_err(compat::move(storage).take_err()));
    }
};

/**
 * @brief Void Err payload.
 */
template <typename Src, typename Tgt, typename Storage>
struct err_propagation_plan<Src, Tgt, Storage, true> {
    static constexpr bool legal = resolve_plan<Tgt, void>::legal;

    /**
     * @brief Creates the void branch in a new Result.
     *
     * @tparam Output Target Result type.
     * @return Output holding the void branch.
     */
    template <typename Output>
    static constexpr Output apply(Storage &&)
    {
        static_assert(legal, "Void Err branch cannot be propagated to the target Result.");
        return Output(Err());
    }
};

// =============================================================================================----
// Common value output for map_or_else
// =============================================================================================----

/**
 * @brief Common result type of map_or_else's two callbacks. This primary is the no-common-type
 *        case.
 */
template <typename A, typename B, typename = void>
struct common_value_plan {
    static constexpr bool legal = false;
    using type = invalid_type;
};

/**
 * @brief Both callbacks return values with a std::common_type.
 */
template <typename A, typename B>
struct common_value_plan<A, B, std::void_t<std::common_type_t<std::decay_t<A>, std::decay_t<B>>>> {
    static constexpr bool legal = !std::is_void_v<A> && !std::is_void_v<B>;
    using type = std::common_type_t<std::decay_t<A>, std::decay_t<B>>;
};

/**
 * @brief Both callbacks return void.
 */
template <>
struct common_value_plan<void, void, void> {
    static constexpr bool legal = true;
    using type = void;
};

// =================================================================================================
// Special member layers
// =================================================================================================

/**
 * @brief Whether From converts to To both implicitly and by static_cast, as std::convertible_to.
 */
template <typename From, typename To, typename = void>
struct convertible_to_impl : std::false_type {};

/**
 * @brief From converts to To by static_cast; true if it does implicitly too.
 */
template <typename From, typename To>
struct convertible_to_impl<
    From, To, std::void_t<decltype(static_cast<To>(compat::declval<From>()))>>
    : std::bool_constant<std::is_convertible_v<From, To>> {};

/**
 * @brief Whether From converts to To both implicitly and by static_cast, as std::convertible_to.
 */
template <typename From, typename To>
inline constexpr bool convertible_to_v = convertible_to_impl<From, To>::value;

/**
 * @brief Whether T is destructible and constructible from Args, as std::constructible_from.
 */
template <typename T, typename... Args>
inline constexpr bool constructible_from_v =
    std::is_destructible_v<T> && std::is_constructible_v<T, Args...>;

/**
 * @brief Whether T is move constructible, as std::move_constructible.
 */
template <typename T>
inline constexpr bool move_constructible_v = constructible_from_v<T, T> && convertible_to_v<T, T>;

/**
 * @brief Whether T is copy constructible, as std::copy_constructible.
 */
template <typename T>
inline constexpr bool copy_constructible_v =
    move_constructible_v<T> && constructible_from_v<T, T &> && convertible_to_v<T &, T> &&
    constructible_from_v<T, const T &> && convertible_to_v<const T &, T> &&
    constructible_from_v<T, const T> && convertible_to_v<const T, T>;

/**
 * @brief Selects a storage's copying constructor from a special member layer.
 */
struct copy_construct_tag {};
/**
 * @brief Selects a storage's moving constructor from a special member layer.
 */
struct move_construct_tag {};

/**
 * @brief Gives Base the copy constructor its payloads allow: trivial, provided or deleted.
 *
 * @tparam Base Storage to extend.
 * @tparam Enabled Whether the payloads are copy constructible.
 * @tparam Trivial Whether that operation is trivial for them.
 */
template <typename Base, bool Enabled, bool Trivial>
class copy_ctor_layer;

/**
 * @brief Trivial copy constructor: the defaulted one.
 */
template <typename Base>
class copy_ctor_layer<Base, true, true> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    /**
     * @brief Special members defaulted to the base.
     */
    copy_ctor_layer(const copy_ctor_layer &) = default;
    copy_ctor_layer(copy_ctor_layer &&) = default;
    copy_ctor_layer &operator=(const copy_ctor_layer &) = default;
    copy_ctor_layer &operator=(copy_ctor_layer &&) = default;

    ~copy_ctor_layer() = default;
};

/**
 * @brief Provided copy constructor, which forwards to Base.
 */
template <typename Base>
class copy_ctor_layer<Base, true, false> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    /**
     * @brief Copies other's active payload.
     *
     * @param other Storage to copy.
     */
    constexpr copy_ctor_layer(const copy_ctor_layer &other)
        : Base(copy_construct_tag{}, other)
    {
    }

    /**
     * @brief Special members defaulted to the base.
     */
    copy_ctor_layer(copy_ctor_layer &&) = default;
    copy_ctor_layer &operator=(const copy_ctor_layer &) = default;
    copy_ctor_layer &operator=(copy_ctor_layer &&) = default;

    ~copy_ctor_layer() = default;
};

/**
 * @brief Deleted copy constructor: a payload does not support it.
 */
template <typename Base, bool Trivial>
class copy_ctor_layer<Base, false, Trivial> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    /**
     * @brief Special members defaulted to the base, except copy construction, which is deleted.
     */
    copy_ctor_layer(const copy_ctor_layer &) = delete;
    copy_ctor_layer(copy_ctor_layer &&) = default;
    copy_ctor_layer &operator=(const copy_ctor_layer &) = default;
    copy_ctor_layer &operator=(copy_ctor_layer &&) = default;

    ~copy_ctor_layer() = default;
};

/**
 * @brief Gives Base the move constructor its payloads allow: trivial, provided or deleted.
 *
 * @tparam Base Storage to extend.
 * @tparam Enabled Whether the payloads are move constructible.
 * @tparam Trivial Whether that operation is trivial for them.
 */
template <typename Base, bool Enabled, bool Trivial>
class move_ctor_layer;

/**
 * @brief Trivial move constructor: the defaulted one.
 */
template <typename Base>
class move_ctor_layer<Base, true, true> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    /**
     * @brief Special members defaulted to the base.
     */
    move_ctor_layer(const move_ctor_layer &) = default;
    move_ctor_layer(move_ctor_layer &&) = default;
    move_ctor_layer &operator=(const move_ctor_layer &) = default;
    move_ctor_layer &operator=(move_ctor_layer &&) = default;

    ~move_ctor_layer() = default;
};

/**
 * @brief Provided move constructor, which forwards to Base.
 */
template <typename Base>
class move_ctor_layer<Base, true, false> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    /**
     * @brief Special members defaulted to the base.
     */
    move_ctor_layer(const move_ctor_layer &) = default;

    /**
     * @brief Moves other's active payload.
     *
     * @param other Storage to move from.
     */
    constexpr move_ctor_layer(move_ctor_layer &&other) noexcept(
        noexcept(Base(move_construct_tag{}, compat::move(other))))
        : Base(move_construct_tag{}, compat::move(other))
    {
    }

    /**
     * @brief Special members defaulted to the base.
     */
    move_ctor_layer &operator=(const move_ctor_layer &) = default;
    move_ctor_layer &operator=(move_ctor_layer &&) = default;

    ~move_ctor_layer() = default;
};

/**
 * @brief Deleted move constructor: a payload does not support it.
 */
template <typename Base, bool Trivial>
class move_ctor_layer<Base, false, Trivial> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    /**
     * @brief Special members defaulted to the base, except move construction, which is deleted.
     */
    move_ctor_layer(const move_ctor_layer &) = default;
    move_ctor_layer(move_ctor_layer &&) = delete;
    move_ctor_layer &operator=(const move_ctor_layer &) = default;
    move_ctor_layer &operator=(move_ctor_layer &&) = default;

    ~move_ctor_layer() = default;
};

/**
 * @brief Gives Base the copy assignment its payloads allow: trivial, provided or deleted.
 *
 * @tparam Base Storage to extend.
 * @tparam Enabled Whether the payloads are copyable.
 * @tparam Trivial Whether that operation is trivial for them.
 */
template <typename Base, bool Enabled, bool Trivial>
class copy_assign_layer;

/**
 * @brief Trivial copy assignment: the defaulted one.
 */
template <typename Base>
class copy_assign_layer<Base, true, true> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    /**
     * @brief Special members defaulted to the base.
     */
    copy_assign_layer(const copy_assign_layer &) = default;
    copy_assign_layer(copy_assign_layer &&) = default;
    copy_assign_layer &operator=(const copy_assign_layer &) = default;
    copy_assign_layer &operator=(copy_assign_layer &&) = default;

    ~copy_assign_layer() = default;
};

/**
 * @brief Provided copy assignment, which forwards to Base.
 */
template <typename Base>
class copy_assign_layer<Base, true, false> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    /**
     * @brief Special members defaulted to the base.
     */
    copy_assign_layer(const copy_assign_layer &) = default;
    copy_assign_layer(copy_assign_layer &&) = default;

    /**
     * @brief Copy-assigns other's content.
     *
     * @param other Storage to copy.
     * @return *this.
     */
    constexpr copy_assign_layer &operator=(const copy_assign_layer &other)
    {
        this->copy_assign_from(other);
        return *this;
    }

    /**
     * @brief Special members defaulted to the base.
     */
    copy_assign_layer &operator=(copy_assign_layer &&) = default;

    ~copy_assign_layer() = default;
};

/**
 * @brief Deleted copy assignment: a payload does not support it.
 */
template <typename Base, bool Trivial>
class copy_assign_layer<Base, false, Trivial> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    /**
     * @brief Special members defaulted to the base, except copy assignment, which is deleted.
     */
    copy_assign_layer(const copy_assign_layer &) = default;
    copy_assign_layer(copy_assign_layer &&) = default;
    copy_assign_layer &operator=(const copy_assign_layer &) = delete;
    copy_assign_layer &operator=(copy_assign_layer &&) = default;

    ~copy_assign_layer() = default;
};

/**
 * @brief Gives Base the move assignment its payloads allow: trivial, provided or deleted.
 *
 * @tparam Base Storage to extend.
 * @tparam Enabled Whether the payloads are movable.
 * @tparam Trivial Whether that operation is trivial for them.
 */
template <typename Base, bool Enabled, bool Trivial>
class move_assign_layer;

/**
 * @brief Trivial move assignment: the defaulted one.
 */
template <typename Base>
class move_assign_layer<Base, true, true> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    /**
     * @brief Special members defaulted to the base.
     */
    move_assign_layer(const move_assign_layer &) = default;
    move_assign_layer(move_assign_layer &&) = default;
    move_assign_layer &operator=(const move_assign_layer &) = default;
    move_assign_layer &operator=(move_assign_layer &&) = default;

    ~move_assign_layer() = default;
};

/**
 * @brief Provided move assignment, which forwards to Base.
 */
template <typename Base>
class move_assign_layer<Base, true, false> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    /**
     * @brief Special members defaulted to the base.
     */
    move_assign_layer(const move_assign_layer &) = default;
    move_assign_layer(move_assign_layer &&) = default;
    move_assign_layer &operator=(const move_assign_layer &) = default;

    /**
     * @brief Move-assigns other's content.
     *
     * @param other Storage to move from.
     * @return *this.
     */
    constexpr move_assign_layer &operator=(move_assign_layer &&other) noexcept(
        noexcept(this->move_assign_from(compat::move(other))))
    {
        this->move_assign_from(compat::move(other));
        return *this;
    }

    ~move_assign_layer() = default;
};

/**
 * @brief Deleted move assignment: a payload does not support it.
 */
template <typename Base, bool Trivial>
class move_assign_layer<Base, false, Trivial> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    /**
     * @brief Special members defaulted to the base, except move assignment, which is deleted.
     */
    move_assign_layer(const move_assign_layer &) = default;
    move_assign_layer(move_assign_layer &&) = default;
    move_assign_layer &operator=(const move_assign_layer &) = default;
    move_assign_layer &operator=(move_assign_layer &&) = delete;

    ~move_assign_layer() = default;
};

// =================================================================================================
// Optional storage
// =================================================================================================

/**
 * @brief Optional storage with niche optimization, used by the one-sided Results.
 */
namespace storage {

/**
 * @brief Dependent false, for static_asserts that must fire only when their template is
 *        instantiated.
 */
template <typename...>
inline constexpr bool always_false_v = false;

namespace detail {

/**
 * @brief T without cv-qualifiers.
 */
template <typename T>
using unqualified_t = std::remove_cv_t<T>;

/**
 * @brief Whether a sentinel policy declares sound: its reserved representation is never a valid
 *        value, so storing a value needs no check.
 */
template <typename Policy, typename = void>
struct has_sound_member : std::false_type {};

/**
 * @brief The policy declares sound.
 */
template <typename Policy>
struct has_sound_member<Policy, std::void_t<decltype(Policy::sound)>> : std::true_type {};

/**
 * @brief Whether text contains token.
 *
 * @param text Text to search.
 * @param token Substring to find.
 * @return true if found.
 */
constexpr bool contains(compat::string_view text, compat::string_view token) noexcept
{
    return text.find(token) != compat::string_view::npos;
}

/**
 * @brief Value argument of a GCC or Clang __PRETTY_FUNCTION__ signature, such as "color::red" from
 *        "[with ... Value = color::red]".
 *
 * @param signature Function signature.
 * @return The argument's spelling, empty if not found.
 */
constexpr compat::string_view enum_argument_fragment_gnu(compat::string_view signature) noexcept
{
    constexpr compat::string_view marker = "Value = ";
    const std::size_t             marker_position = signature.find(marker);

    if (marker_position == compat::string_view::npos)
        return {};

    const std::size_t begin = marker_position + marker.size();
    std::size_t       end = signature.find_first_of(";,]", begin);
    end = end == compat::string_view::npos ? end : end - begin;

    return signature.substr(begin, end);
}

/**
 * @brief Value argument of an MSVC __FUNCSIG__ signature: its last top-level template argument.
 *
 * @param signature Function signature.
 * @return The argument's spelling, empty if not found.
 */
constexpr compat::string_view enum_argument_fragment_msvc(compat::string_view signature) noexcept
{
    constexpr compat::string_view suffix = ">(void)";

    const auto end = signature.rfind(suffix);
    if (end == compat::string_view::npos)
        return {};

    std::size_t depth = 0;
    for (std::size_t i = end; i > 0; --i) {
        const auto c = signature[i - 1];

        if (c == '>') {
            ++depth;
        } else if (c == '<') {
            if (depth != 0)
                --depth;

        } else if (c == ',' && depth == 0) {
            return signature.substr(i, end - i);
        }
    }

    return {};
}

/**
 * @brief Value argument of this compiler's function signature.
 *
 * @param signature Function signature.
 * @return The argument's spelling, empty on unsupported compilers.
 */
constexpr compat::string_view enum_argument_fragment(compat::string_view signature) noexcept
{
#if defined(__clang__) || defined(__GNUC__)
    return enum_argument_fragment_gnu(signature);
#elif defined(_MSC_VER)
    return enum_argument_fragment_msvc(signature);
#else
    return {};
#endif
}

/**
 * @brief Signature of this function, which spells out Value.
 *
 * @tparam E Enum type.
 * @tparam Value Enum value.
 * @return __PRETTY_FUNCTION__ or __FUNCSIG__.
 */
template <typename E, E Value>
constexpr auto enum_value_signature()
{
#if defined(__clang__) || defined(__GNUC__)
    return compat::string_view(__PRETTY_FUNCTION__, sizeof(__PRETTY_FUNCTION__) - 1);
#elif defined(_MSC_VER)
    return compat::string_view(__FUNCSIG__, sizeof(__FUNCSIG__) - 1);
#else
    static_assert(always_false_v<E>, "Automatic enum reflection is unsupported on this compiler.");
#endif
}

/**
 * @brief Whether Value is a named enumerator of E.
 *
 * Reads the compiler's spelling of Value, which prints an unnamed value as a cast or a number.
 * Clang's "(anonymous namespace)::" prefix is skipped first.
 *
 * @tparam E Enum type.
 * @tparam Value Value to check.
 * @return true for a named enumerator.
 */
template <typename E, E Value>
constexpr bool is_named_enum_value()
{
    static_assert(std::is_enum_v<E>);

    constexpr auto signature = enum_value_signature<E, Value>();
    constexpr auto fragment = enum_argument_fragment(signature);

    // Clang prefixes enumerators of enums in an anonymous namespace with "(anonymous namespace)::",
    // which would otherwise read as the "(E)3" spelling of an unnamed value.
    constexpr compat::string_view anonymous_prefix = "(anonymous namespace)::";
    constexpr auto                name =
        fragment.find(anonymous_prefix) == 0U ? fragment.substr(anonymous_prefix.size()) : fragment;

    if (name.empty())
        return false;

    const char lead = name[0];
    if (lead == '(' || lead == '-' || (lead >= '0' && lead <= '9'))
        return false;

    return !contains(name, "{") && !contains(name, "static_cast");
}

/**
 * @brief SplitMix64 mixing step.
 *
 * @param value Input.
 * @return Mixed output.
 */
constexpr std::uint64_t splitmix64(std::uint64_t value) noexcept
{
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30U)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27U)) * 0x94d049bb133111ebULL;

    return value ^ (value >> 31U);
}

/**
 * @brief Seed of the candidate sequence for enum sentinels.
 *
 * The sequence is the same for every enum and every compiler, so which candidate is chosen depends
 * only on which values the enum names. Seeding from the type's spelling would give the same enum
 * different sentinels under GCC, Clang and MSVC, and break code that passes a Result between
 * objects built by different compilers.
 */
inline constexpr std::uint64_t enum_sentinel_seed = 0x6370'705f'7265'7375ULL;

/**
 * @brief I-th candidate sentinel for T: splitmix64 of the seed plus I, truncated to the underlying
 *        type.
 */
template <typename T, std::size_t I>
inline constexpr std::underlying_type_t<T> hashed_enum_candidate =
    static_cast<std::underlying_type_t<T>>(
        splitmix64(enum_sentinel_seed + static_cast<std::uint64_t>(I)));

/**
 * @brief First candidate that is not a named enumerator of T.
 *
 * @tparam T Enum type.
 * @tparam I Candidate to start at.
 * @return The sentinel. The last candidate is returned even if it is named; automatic_sentinel
 *         rejects that at compile time.
 */
template <typename T, std::size_t I = 0>
constexpr std::underlying_type_t<T> find_hashed_enum_sentinel()
{
    constexpr std::underlying_type_t<T> candidate = hashed_enum_candidate<T, I>;

    // lazy candidate probing
    if constexpr (
        I + 1 >= ENUM_SENTINEL_PROBE_CANDIDATE_COUNT ||
        !is_named_enum_value<T, static_cast<T>(candidate)>()) {
        return candidate;
    } else {
        return find_hashed_enum_sentinel<T, I + 1>();
    }
}

/**
 * @brief Niche sentinel for a scoped enum.
 *
 * @tparam E Enum type.
 * @return A value of E's underlying type that is not a named enumerator.
 */
template <typename E>
constexpr std::underlying_type_t<E> find_automatic_enum_sentinel()
{
    static_assert(std::is_enum_v<E>);
    static_assert(
        ENUM_SENTINEL_PROBE_CANDIDATE_COUNT > 0,
        "ENUM_SENTINEL_PROBE_CANDIDATE_COUNT must probe at least one candidate");

    // Hashed candidates for every size: counting up from the minimum would pick the values most
    // likely to be used without a name, such as 0 for a flags enum or the value after the last
    // enumerator.
    return find_hashed_enum_sentinel<E>();
}

}  // namespace detail

/**
 * @brief Sentinel policy reserving the representation Repr.
 *
 * @tparam Repr Reserved bit pattern; its type is the representation type.
 */
template <auto Repr>
struct sentinel_bits {
    using representation_type = decltype(Repr);
    static constexpr representation_type value = Repr;
};

/**
 * @brief Policy without a niche: the optional stores a separate flag.
 */
struct separate_flag_policy {};

/**
 * @brief Sentinel policy for pointers that are never null, such as stored references: null is
 *        reserved.
 *
 * @tparam Ptr Pointer type.
 */
template <typename Ptr>
struct nonnull_pointer_policy {
    using representation_type = std::uintptr_t;

    static constexpr representation_type value = 0;     // null
    static constexpr bool                sound = true;  // no valid value is reserved

    static_assert(sizeof(representation_type) == sizeof(Ptr));
};

/**
 * @brief Niche sentinel chosen automatically for T, for the types that have one.
 *
 * @tparam T Payload type.
 * @tparam Enable SFINAE hook for families of types.
 */
template <typename T, typename Enable = void>
struct automatic_sentinel;

/**
 * @brief bool: 0xfe, which is never a valid bool.
 */
template <>
struct automatic_sentinel<bool> : sentinel_bits<std::uint8_t{0xfe}> {
    static constexpr bool sound = true;  // no valid value is reserved
};

/**
 * @brief float: a quiet NaN with an unusual payload.
 */
template <>
struct automatic_sentinel<float> : sentinel_bits<std::uint32_t{0x7fed'cba9U}> {
    static_assert(std::numeric_limits<float>::is_iec559);
};

/**
 * @brief double: a quiet NaN with an unusual payload.
 */
template <>
struct automatic_sentinel<double> : sentinel_bits<std::uint64_t{0x7ff8'fedc'ba98'7654ULL}> {
    static_assert(std::numeric_limits<double>::is_iec559);
};

/**
 * @brief Pointers: an address outside the target's user address space.
 */
template <typename T>
struct automatic_sentinel<T, std::enable_if_t<std::is_pointer_v<T>>> {
    using representation_type = std::uintptr_t;

#if defined(__x86_64__) || defined(_M_X64)
    static constexpr representation_type value = 0x7fff'ffff'ffff'ffffULL;  // outside user space
#elif defined(__i386__) || defined(_M_IX86)
    static constexpr representation_type value = 0xffff'fff7U;  // outside user space
#elif defined(__aarch64__) || defined(_M_ARM64)
    static constexpr representation_type value = 0x00ff'ffff'ffff'ffffULL;  // outside user space
#elif defined(__arm__) || defined(_M_ARM)
    static constexpr representation_type value = 0xffff'fff7U;  // outside user space
#elif defined(__riscv) && __riscv_xlen == 64
    static constexpr representation_type value = 0x7fff'ffff'ffff'ffffULL;  // outside user space
#elif defined(__riscv) && __riscv_xlen == 32
    static constexpr representation_type value = 0xffff'fff7U;  // outside user space
#else
    static_assert(
        always_false_v<T>, "No automatic pointer sentinel is configured for this target ABI");
#endif

    static_assert(sizeof(representation_type) == sizeof(T));
};

/**
 * @brief Whether the compiler spells enum values in function signatures, which the enum niche
 *        needs.
 */
#if defined(__clang__) || defined(__GNUC__) || defined(_MSC_VER)
inline constexpr bool has_enum_reflection = true;
#else
inline constexpr bool has_enum_reflection = false;
#endif

/**
 * @brief Scoped enums: a hashed unnamed value, see find_automatic_enum_sentinel(). Unscoped enums
 *        convert implicitly to their underlying type and get no niche.
 */
template <typename E>
struct automatic_sentinel<
    E, std::enable_if_t<
           has_enum_reflection && std::is_enum_v<E> &&
           !std::is_convertible_v<E, std::underlying_type_t<E>>>> {
    using representation_type = std::underlying_type_t<E>;

    static constexpr representation_type value =
        detail::find_automatic_enum_sentinel<E>();  // a hashed unnamed value

    static_assert(!detail::is_named_enum_value<E, static_cast<E>(value)>());
};

/**
 * @brief Whether T has an automatic sentinel.
 */
template <typename T, typename = void>
struct has_automatic_sentinel : std::false_type {};

/**
 * @brief T has an automatic sentinel.
 */
template <typename T>
struct has_automatic_sentinel<
    T, std::void_t<
           typename automatic_sentinel<detail::unqualified_t<T>>::representation_type,
           decltype(automatic_sentinel<detail::unqualified_t<T>>::value)>> : std::true_type {};

/**
 * @brief Whether T has an automatic sentinel.
 */
template <typename T>
inline constexpr bool has_automatic_sentinel_v = has_automatic_sentinel<T>::value;

/**
 * @brief Whether Policy is a sentinel policy: it declares representation_type and value.
 */
template <typename Policy, typename = void>
struct sentinel_policy : std::false_type {};

/**
 * @brief Policy is a sentinel policy.
 */
template <typename Policy>
struct sentinel_policy<
    Policy, std::void_t<typename Policy::representation_type, decltype(Policy::value)>>
    : std::true_type {};

/**
 * @brief Whether Policy is a sentinel policy.
 */
template <typename Policy>
inline constexpr bool sentinel_policy_v = sentinel_policy<Policy>::value;

/**
 * @brief Default policy for T: its automatic sentinel if it has one, separate_flag_policy
 *        otherwise.
 */
template <typename T, bool = has_automatic_sentinel_v<T>>
struct default_policy_selector {
    using type = separate_flag_policy;
};

/**
 * @brief T has an automatic sentinel.
 */
template <typename T>
struct default_policy_selector<T, true> {
    using type = automatic_sentinel<detail::unqualified_t<T>>;
};

/**
 * @brief Default policy for T.
 */
template <typename T>
using default_policy_t = typename default_policy_selector<T>::type;

namespace detail {

/**
 * @brief Exposes a sentinel policy's reserved representation on optional; empty for
 *        separate_flag_policy.
 */
template <typename Policy, bool = sentinel_policy_v<Policy>>
struct sentinel_metadata {};

/**
 * @brief The policy is a sentinel policy.
 */
template <typename Policy>
struct sentinel_metadata<Policy, true> {
    using sentinel_representation_type = typename Policy::representation_type;
    static constexpr sentinel_representation_type sentinel_representation = Policy::value;
};

/**
 * @brief Optional storage that marks emptiness with the policy's reserved representation, so it is
 *        exactly as large as T.
 *
 * @tparam T Scalar payload type.
 * @tparam Policy Sentinel policy.
 */
template <typename T, typename Policy>
class compressed_storage {
private:
    using representation_type = typename Policy::representation_type;

    static_assert(std::is_scalar_v<T>, "Compressed storage supports scalar payloads only");
    static_assert(std::is_trivially_copyable_v<T>);
    static_assert(std::is_trivially_destructible_v<T>);
    static_assert(std::is_trivially_copyable_v<representation_type>);
    static_assert(std::has_unique_object_representations_v<representation_type>);
    static_assert(sizeof(representation_type) == sizeof(T));

    /**
     * @brief Whether the reserved representation is itself a value of T: true for floating point,
     *        enums and null pointers.
     *
     * Then the empty state is just a T holding the sentinel: no type punning, and
     * constant-evaluable from C++20. The other sentinels (bool 0xfe, out-of-range pointers) are not
     * valid values of T and live in a union with the raw representation: writes switch the active
     * member, and has_value() inspects the bytes with bit_cast rather than reading whichever member
     * is inactive. Runtime-only.
     */
    static constexpr bool sentinel_is_a_value =
        std::is_floating_point_v<T> || std::is_enum_v<T> ||
        (std::is_pointer_v<T> && Policy::value == representation_type{0});

    /**
     * @brief Whether value is the reserved representation.
     *
     * @param value Value to check.
     * @return true if storing value would read back as empty.
     */
    [[nodiscard]] static constexpr bool has_reserved_representation(const T &value) noexcept
    {
        if constexpr (std::is_enum_v<T>) {
            return static_cast<representation_type>(value) == Policy::value;
        } else if constexpr (std::is_pointer_v<T> && sentinel_is_a_value) {
            return value == nullptr;
        } else {
            return CPP_RESULT_ROOT::detail::bit_cast<representation_type>(value) == Policy::value;
        }
    }

    /**
     * @brief The reserved representation as a value of T.
     *
     * @return The sentinel.
     */
    [[nodiscard]] static constexpr T sentinel_value() noexcept
    {
        if constexpr (std::is_enum_v<T>) {
            return static_cast<T>(Policy::value);
        } else if constexpr (std::is_pointer_v<T>) {
            return nullptr;
        } else {
            return CPP_RESULT_ROOT::detail::bit_cast<T>(Policy::value);
        }
    }

    /**
     * @brief Raw representation or value, whichever is active.
     */
    union punned {
        representation_type repr;
        T                   value;  // the payload

        /**
         * @brief Starts out empty.
         */
        constexpr punned() noexcept
            : repr(Policy::value)
        {
        }
    };

    std::conditional_t<sentinel_is_a_value, T, punned> m_storage{};  // sentinel when empty

    /**
     * @brief Address of the payload slot.
     *
     * @return Pointer to the payload. Valid to dereference only while has_value().
     */
    [[nodiscard]] constexpr T *ptr() noexcept
    {
        if constexpr (sentinel_is_a_value) {
            return compat::addressof(m_storage);
        } else {
            return compat::addressof(m_storage.value);
        }
    }

    /**
     * @brief Address of the payload slot.
     *
     * @return Pointer to the payload. Valid to dereference only while has_value().
     */
    [[nodiscard]] constexpr const T *ptr() const noexcept
    {
        if constexpr (sentinel_is_a_value) {
            return compat::addressof(m_storage);
        } else {
            return compat::addressof(m_storage.value);
        }
    }

    /**
     * @brief Marks the storage empty.
     */
    constexpr void write_empty() noexcept
    {
        if constexpr (sentinel_is_a_value) {
            m_storage = sentinel_value();
        } else {
            m_storage.repr = Policy::value;
        }
    }

    /**
     * @brief Stores a value.
     *
     * @param value Value to store.
     */
    constexpr void start_lifetime_from(const T &value) noexcept
    {
        if constexpr (sentinel_is_a_value) {
            m_storage = value;
        } else {
            m_storage.value = value;
        }
    }

public:
    static constexpr bool is_compressed = true;  // no separate flag is stored
    static constexpr bool policy_is_sound = has_sound_member<Policy>::value;

    /**
     * @brief Creates an empty storage.
     */
    constexpr compressed_storage() noexcept
    {
        write_empty();
    }

    /**
     * @brief Creates an empty storage.
     */
    constexpr compressed_storage(compat::nullopt_t) noexcept
        : compressed_storage()
    {
    }

    /**
     * @brief Creates a storage holding a copy of value.
     *
     * @param value Value to store.
     */
    constexpr compressed_storage(const T &value)
        : compressed_storage()
    {
        emplace(value);
    }

    /**
     * @brief Creates a storage holding value.
     *
     * @param value Value to store.
     */
    constexpr compressed_storage(T &&value)
        : compressed_storage()
    {
        emplace(compat::move(value));
    }

    /**
     * @brief Creates a storage holding a T constructed from args.
     *
     * @param args Arguments for T's constructor.
     */
    template <typename... Args>
    constexpr explicit compressed_storage(compat::in_place_t, Args &&...args)
        : compressed_storage()
    {
        emplace(compat::forward<Args>(args)...);
    }

    /**
     * @brief Trivially copyable and movable.
     */
    compressed_storage(const compressed_storage &) = default;
    compressed_storage(compressed_storage &&) = default;
    constexpr compressed_storage &operator=(const compressed_storage &) = default;
    constexpr compressed_storage &operator=(compressed_storage &&) = default;

    ~compressed_storage() = default;

    /**
     * @brief Empties the storage.
     *
     * @return *this.
     */
    constexpr compressed_storage &operator=(compat::nullopt_t) noexcept
    {
        reset();
        return *this;
    }

    /**
     * @brief Stores a copy of value.
     *
     * @param value Value to store.
     * @return *this.
     */
    constexpr compressed_storage &operator=(const T &value)
    {
        emplace(value);
        return *this;
    }

    /**
     * @brief Stores value.
     *
     * @param value Value to store.
     * @return *this.
     */
    constexpr compressed_storage &operator=(T &&value)
    {
        emplace(compat::move(value));
        return *this;
    }

    /**
     * @brief Whether a value is stored.
     *
     * @return true if not empty.
     */
    [[nodiscard]] constexpr bool has_value() const noexcept
    {
        if constexpr (sentinel_is_a_value) {
            return !has_reserved_representation(m_storage);
        } else {
            // Both members have the same size, so this copies exactly the active member's bytes.
            return CPP_RESULT_ROOT::detail::bit_cast<representation_type>(m_storage) !=
                   Policy::value;
        }
    }

    /**
     * @brief Whether a value is stored.
     *
     * @return has_value().
     */
    explicit constexpr operator bool() const noexcept
    {
        return has_value();
    }

    /**
     * @brief The stored value.
     *
     * @return Reference to it.
     * @pre has_value()
     */
    [[nodiscard]] constexpr T &operator*() & noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return *ptr();
    }

    /**
     * @brief The stored value of a const storage.
     *
     * @return Const reference to it.
     * @pre has_value()
     */
    [[nodiscard]] constexpr const T &operator*() const & noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return *ptr();
    }

    /**
     * @brief The stored value of an rvalue storage.
     *
     * @return The value as an rvalue.
     * @pre has_value()
     */
    [[nodiscard]] constexpr T &&operator*() && noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return compat::move(*ptr());
    }

    /**
     * @brief The stored value of a const rvalue storage.
     *
     * @return The value as a const rvalue.
     * @pre has_value()
     */
    [[nodiscard]] constexpr const T &&operator*() const && noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return compat::move(*ptr());
    }

    /**
     * @brief Pointer to the stored value.
     *
     * @return Its address.
     * @pre has_value()
     */
    [[nodiscard]] constexpr T *operator->() noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return ptr();
    }

    /**
     * @brief Pointer to the stored value of a const storage.
     *
     * @return Its address.
     * @pre has_value()
     */
    [[nodiscard]] constexpr const T *operator->() const noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return ptr();
    }

    /**
     * @brief The stored value, checked.
     *
     * @return Reference to it. An empty storage is reported through optional_empty_access().
     */
    [[nodiscard]] constexpr T &value() &
    {
        if (!has_value())
            optional_empty_access();

        return *ptr();
    }

    /**
     * @brief The stored value of a const storage, checked.
     *
     * @return Const reference to it. An empty storage is reported through optional_empty_access().
     */
    [[nodiscard]] constexpr const T &value() const &
    {
        if (!has_value())
            optional_empty_access();

        return *ptr();
    }

    /**
     * @brief The stored value of an rvalue storage, checked.
     *
     * @return The value as an rvalue. An empty storage is reported through optional_empty_access().
     */
    [[nodiscard]] constexpr T &&value() &&
    {
        if (!has_value())
            optional_empty_access();

        return compat::move(*ptr());
    }

    /**
     * @brief The stored value of a const rvalue storage, checked.
     *
     * @return The value as a const rvalue. An empty storage is reported through
     *         optional_empty_access().
     */
    [[nodiscard]] constexpr const T &&value() const &&
    {
        if (!has_value())
            optional_empty_access();

        return compat::move(*ptr());
    }

    /**
     * @brief The stored value, or a fallback.
     *
     * @param default_value Returned, converted to T, if the storage is empty.
     * @return A copy of the value, or the converted fallback.
     */
    template <typename U>
    [[nodiscard]] constexpr T value_or(U &&default_value) const &
    {
        return has_value() ? **this  //
                           : static_cast<T>(compat::forward<U>(default_value));
    }

    /**
     * @brief The stored value moved out, or a fallback.
     *
     * @param default_value Returned, converted to T, if the storage is empty.
     * @return The value moved out, or the converted fallback.
     */
    template <typename U>
    [[nodiscard]] constexpr T value_or(U &&default_value) &&
    {
        return has_value() ? compat::move(**this)  //
                           : static_cast<T>(compat::forward<U>(default_value));
    }

    /**
     * @brief Replaces the content with a T constructed from args.
     *
     * A niche storage rejects a value equal to the reserved representation through
     * bad_sentinel_value_access(), unless the policy is sound.
     *
     * @param args Arguments for T's constructor.
     * @return Reference to the new value.
     */
    template <typename... Args>
    constexpr T &emplace(Args &&...args)
    {
        T candidate(compat::forward<Args>(args)...);

        if constexpr (!policy_is_sound) {
            if (has_reserved_representation(candidate))
                bad_sentinel_value_access();
        }

        reset();
        start_lifetime_from(candidate);

        return *ptr();
    }

    /**
     * @brief Destroys the stored value, if any, and leaves the storage empty.
     */
    constexpr void reset() noexcept
    {
        if (has_value())
            compat::destroy_at(ptr());

        write_empty();
    }

    /**
     * @brief Exchanges contents with other.
     *
     * @param other Storage to swap with.
     */
    constexpr void swap(compressed_storage &other) noexcept(std::is_nothrow_swappable_v<T>)
    {
        if (has_value() && other.has_value()) {
            compat::swap(**this, *other);  // T is a scalar: no user-provided swap to find
        } else if (has_value()) {
            other.emplace(compat::move(**this));
            reset();
        } else if (other.has_value()) {
            emplace(compat::move(*other));
            other.reset();
        }
    }
};

/**
 * @brief Raw slot for a T that may or may not be alive.
 */
template <typename T, bool Trivial = std::is_trivially_destructible_v<T>>
union separate_storage_union;

/**
 * @brief Trivially destructible T.
 */
template <typename T>
union separate_storage_union<T, true> {
    char inactive;  // active while no T is alive
    T    value;     // the payload

    /**
     * @brief Starts without a live T.
     */
    constexpr separate_storage_union() noexcept
        : inactive{}
    {
    }

    ~separate_storage_union() = default;
};

/**
 * @brief Non-trivially destructible T: the destructor does nothing; the owner destroys a live
 *        value.
 */
template <typename T>
union separate_storage_union<T, false> {
    char inactive;  // active while no T is alive
    T    value;     // the payload

    /**
     * @brief Starts without a live T.
     */
    constexpr separate_storage_union() noexcept
        : inactive{}
    {
    }

    /**
     * @brief Does nothing; the owner destroys a live value.
     */
    CPP_RESULT_CONSTEXPR_LEAST_CPP20 ~separate_storage_union()
    {
    }
};

/**
 * @brief Optional storage with a separate flag, for payloads without a niche.
 *
 * @tparam T Payload type.
 */
template <typename T>
class separate_storage_core {
protected:
    separate_storage_union<T> m_storage;            // the value, if m_has_value
    bool                      m_has_value = false;  // whether a value is alive

    /**
     * @brief Address of the payload slot.
     *
     * @return Pointer to the payload. Valid to dereference only while has_value().
     */
    [[nodiscard]] constexpr T *ptr() noexcept
    {
        return std::launder(compat::addressof(m_storage.value));
    }

    /**
     * @brief Address of the payload slot.
     *
     * @return Pointer to the payload. Valid to dereference only while has_value().
     */
    [[nodiscard]] constexpr const T *ptr() const noexcept
    {
        return std::launder(compat::addressof(m_storage.value));
    }

    /**
     * @brief Copies other's content, unless other is this storage.
     *
     * @param other Storage to copy.
     */
    template <typename Other>
    constexpr void copy_assign_from(const Other &other)
    {
        if (this != compat::addressof(other)) {
            if (other.has_value()) {
                emplace(*other);
            } else {
                reset();
            }
        }
    }

    /**
     * @brief Moves other's content, unless other is this storage.
     *
     * @param other Storage to move from.
     */
    template <typename Other>
    constexpr void move_assign_from(Other &&other) noexcept(std::is_nothrow_move_constructible_v<T>)
    {
        if (static_cast<const void *>(this) !=
            static_cast<const void *>(compat::addressof(other))) {
            if (other.has_value()) {
                emplace(compat::move(*other));
            } else {
                reset();
            }
        }
    }

public:
    static constexpr bool is_compressed = false;  // a separate flag is stored

    /**
     * @brief Creates an empty storage.
     */
    constexpr separate_storage_core() noexcept = default;

    /**
     * @brief Creates an empty storage.
     */
    constexpr separate_storage_core(compat::nullopt_t) noexcept
        : separate_storage_core()
    {
    }

    /**
     * @brief Creates a storage holding a T constructed from value. Implicit when U converts to T
     *        implicitly.
     *
     * @param value Value to store.
     */
    template <
        typename U = T,
        std::enable_if_t<std::is_constructible_v<T, U &&> && std::is_convertible_v<U &&, T>, int> =
            0>
    constexpr separate_storage_core(U &&value)
        : separate_storage_core()
    {
        emplace(compat::forward<U>(value));
    }

    /**
     * @brief Creates a storage holding a T constructed from value. Explicit when U converts to T
     *        only explicitly.
     *
     * @param value Value to store.
     */
    template <
        typename U = T,
        std::enable_if_t<std::is_constructible_v<T, U &&> && !std::is_convertible_v<U &&, T>, int> =
            0>
    explicit constexpr separate_storage_core(U &&value)
        : separate_storage_core()
    {
        emplace(compat::forward<U>(value));
    }

    /**
     * @brief Creates a storage holding a T constructed from args.
     *
     * @param args Arguments for T's constructor.
     */
    template <typename... Args, std::enable_if_t<std::is_constructible_v<T, Args...>, int> = 0>
    explicit constexpr separate_storage_core(compat::in_place_t, Args &&...args)
        : separate_storage_core()
    {
        emplace(compat::forward<Args>(args)...);
    }

    /**
     * @brief Copies other's content, for the copy constructor layer.
     *
     * @param other Storage to copy.
     */
    constexpr separate_storage_core(copy_construct_tag, const separate_storage_core &other)
        : separate_storage_core()
    {
        if (other.has_value())
            emplace(*other);
    }

    /**
     * @brief Moves other's content, for the move constructor layer.
     *
     * @param other Storage to move from.
     */
    constexpr separate_storage_core(move_construct_tag, separate_storage_core &&other) noexcept(
        std::is_nothrow_move_constructible_v<T>)
        : separate_storage_core()
    {
        if (other.has_value())
            emplace(compat::move(*other));
    }

    /**
     * @brief Defaulted; the special member layers provide the real operations.
     */
    constexpr separate_storage_core(const separate_storage_core &) = default;
    constexpr separate_storage_core(separate_storage_core &&) = default;
    constexpr separate_storage_core &operator=(const separate_storage_core &) = default;
    constexpr separate_storage_core &operator=(separate_storage_core &&) = default;

    ~separate_storage_core() = default;

    /**
     * @brief Empties the storage.
     *
     * @return *this.
     */
    constexpr separate_storage_core &operator=(compat::nullopt_t) noexcept
    {
        reset();
        return *this;
    }

    /**
     * @brief Stores value, assigning to a live T or constructing a new one.
     *
     * @param value Value to store.
     * @return *this.
     */
    template <typename U = T, std::enable_if_t<std::is_constructible_v<T, U &&>, int> = 0>
    constexpr separate_storage_core &operator=(U &&value)
    {
        emplace(compat::forward<U>(value));
        return *this;
    }

    /**
     * @brief Whether a value is stored.
     *
     * @return true if not empty.
     */
    [[nodiscard]] constexpr bool has_value() const noexcept
    {
        return m_has_value;
    }

    /**
     * @brief Whether a value is stored.
     *
     * @return has_value().
     */
    explicit constexpr operator bool() const noexcept
    {
        return has_value();
    }

    /**
     * @brief The stored value.
     *
     * @return Reference to it.
     * @pre has_value()
     */
    [[nodiscard]] constexpr T &operator*() & noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return *ptr();
    }

    /**
     * @brief The stored value of a const storage.
     *
     * @return Const reference to it.
     * @pre has_value()
     */
    [[nodiscard]] constexpr const T &operator*() const & noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return *ptr();
    }

    /**
     * @brief The stored value of an rvalue storage.
     *
     * @return The value as an rvalue.
     * @pre has_value()
     */
    [[nodiscard]] constexpr T &&operator*() && noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return compat::move(*ptr());
    }

    /**
     * @brief The stored value of a const rvalue storage.
     *
     * @return The value as a const rvalue.
     * @pre has_value()
     */
    [[nodiscard]] constexpr const T &&operator*() const && noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return compat::move(*ptr());
    }

    /**
     * @brief Pointer to the stored value.
     *
     * @return Its address.
     * @pre has_value()
     */
    [[nodiscard]] constexpr T *operator->() noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return ptr();
    }

    /**
     * @brief Pointer to the stored value of a const storage.
     *
     * @return Its address.
     * @pre has_value()
     */
    [[nodiscard]] constexpr const T *operator->() const noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return ptr();
    }

    /**
     * @brief The stored value, checked.
     *
     * @return Reference to it. An empty storage is reported through optional_empty_access().
     */
    [[nodiscard]] constexpr T &value() &
    {
        if (!has_value())
            optional_empty_access();

        return *ptr();
    }

    /**
     * @brief The stored value of a const storage, checked.
     *
     * @return Const reference to it. An empty storage is reported through optional_empty_access().
     */
    [[nodiscard]] constexpr const T &value() const &
    {
        if (!has_value())
            optional_empty_access();

        return *ptr();
    }

    /**
     * @brief The stored value of an rvalue storage, checked.
     *
     * @return The value as an rvalue. An empty storage is reported through optional_empty_access().
     */
    [[nodiscard]] constexpr T &&value() &&
    {
        if (!has_value())
            optional_empty_access();

        return compat::move(*ptr());
    }

    /**
     * @brief The stored value of a const rvalue storage, checked.
     *
     * @return The value as a const rvalue. An empty storage is reported through
     *         optional_empty_access().
     */
    [[nodiscard]] constexpr const T &&value() const &&
    {
        if (!has_value())
            optional_empty_access();

        return compat::move(*ptr());
    }

    /**
     * @brief The stored value, or a fallback.
     *
     * @param default_value Returned, converted to T, if the storage is empty.
     * @return A copy of the value, or the converted fallback.
     */
    template <typename U>
    [[nodiscard]] constexpr T value_or(U &&default_value) const &
    {
        return has_value() ? **this : static_cast<T>(compat::forward<U>(default_value));
    }

    /**
     * @brief The stored value moved out, or a fallback.
     *
     * @param default_value Returned, converted to T, if the storage is empty.
     * @return The value moved out, or the converted fallback.
     */
    template <typename U>
    [[nodiscard]] constexpr T value_or(U &&default_value) &&
    {
        return has_value() ? compat::move(**this)
                           : static_cast<T>(compat::forward<U>(default_value));
    }

    /**
     * @brief Replaces the content with a T constructed from args.
     *
     * A niche storage rejects a value equal to the reserved representation through
     * bad_sentinel_value_access(), unless the policy is sound.
     *
     * @param args Arguments for T's constructor.
     * @return Reference to the new value.
     */
    template <typename... Args, std::enable_if_t<std::is_constructible_v<T, Args...>, int> = 0>
    constexpr T &emplace(Args &&...args)
    {
        reset();
        construct_in_place(compat::addressof(m_storage.value), compat::forward<Args>(args)...);
        m_has_value = true;

        return *ptr();
    }

    /**
     * @brief Destroys the stored value, if any, and leaves the storage empty.
     */
    constexpr void reset() noexcept
    {
        if (has_value()) {
            compat::destroy_at(ptr());
            m_has_value = false;
        }
    }

    /**
     * @brief Exchanges contents with other.
     *
     * @param other Storage to swap with.
     */
    constexpr void swap(separate_storage_core &other) noexcept(
        std::is_nothrow_swappable_v<T> && std::is_nothrow_move_constructible_v<T>)
    {
        if (has_value() && other.has_value()) {
            using compat::swap;  // two-step swap: lets ADL find a user-provided swap for T
            swap(**this, *other);
        } else if (has_value()) {
            other.emplace(compat::move(**this));
            reset();
        } else if (other.has_value()) {
            emplace(compat::move(*other));
            other.reset();
        }
    }
};

/**
 * @brief Destructor layer of separate_storage: destroys a live value when T needs it.
 */
template <typename T, bool TrivialDtor = std::is_trivially_destructible_v<T>>
class separate_storage_dtor_layer;

/**
 * @brief Trivially destructible T: the defaulted destructor.
 */
template <typename T>
class separate_storage_dtor_layer<T, true> : public separate_storage_core<T> {
    using base = separate_storage_core<T>;

public:
    using base::base;
    using base::operator=;

    /**
     * @brief Special members defaulted to the core's.
     */
    separate_storage_dtor_layer(const separate_storage_dtor_layer &) = default;
    separate_storage_dtor_layer(separate_storage_dtor_layer &&) = default;
    separate_storage_dtor_layer &operator=(const separate_storage_dtor_layer &) = default;
    separate_storage_dtor_layer &operator=(separate_storage_dtor_layer &&) = default;

    ~separate_storage_dtor_layer() = default;
};

/**
 * @brief Non-trivially destructible T: destroys a live value.
 */
template <typename T>
class separate_storage_dtor_layer<T, false> : public separate_storage_core<T> {
    using base = separate_storage_core<T>;

public:
    using base::base;
    using base::operator=;

    /**
     * @brief Special members defaulted to the core's.
     */
    separate_storage_dtor_layer(const separate_storage_dtor_layer &) = default;
    separate_storage_dtor_layer(separate_storage_dtor_layer &&) = default;
    separate_storage_dtor_layer &operator=(const separate_storage_dtor_layer &) = default;
    separate_storage_dtor_layer &operator=(separate_storage_dtor_layer &&) = default;

    /**
     * @brief Destroys the stored value, if any.
     */
    CPP_RESULT_CONSTEXPR_LEAST_CPP20 ~separate_storage_dtor_layer()
    {
        this->reset();
    }
};

/**
 * @brief Copy constructor layer of separate_storage.
 */
template <typename T>
using separate_storage_copy_ctor_layer = CPP_RESULT_ROOT::detail::copy_ctor_layer<
    separate_storage_dtor_layer<T>, std::is_copy_constructible_v<T>,
    std::is_trivially_copy_constructible_v<T>>;

/**
 * @brief Move constructor layer of separate_storage.
 */
template <typename T>
using separate_storage_move_ctor_layer = CPP_RESULT_ROOT::detail::move_ctor_layer<
    separate_storage_copy_ctor_layer<T>, std::is_move_constructible_v<T>,
    std::is_trivially_move_constructible_v<T>>;

/**
 * @brief Copy assignment layer of separate_storage.
 */
template <typename T>
using separate_storage_copy_assign_layer = CPP_RESULT_ROOT::detail::copy_assign_layer<
    separate_storage_move_ctor_layer<T>, std::is_copy_constructible_v<T>,
    std::is_trivially_copy_constructible_v<T> && std::is_trivially_destructible_v<T> &&
        std::is_trivially_copy_assignable_v<T>>;

/**
 * @brief separate_storage_core with every special member layer applied.
 */
template <typename T>
using separate_storage_impl = CPP_RESULT_ROOT::detail::move_assign_layer<
    separate_storage_copy_assign_layer<T>, std::is_move_constructible_v<T>,
    std::is_trivially_move_constructible_v<T> && std::is_trivially_destructible_v<T> &&
        std::is_trivially_move_assignable_v<T>>;

/**
 * @brief Optional storage with a separate flag and the special members T allows.
 *
 * @tparam T Payload type.
 */
template <typename T>
class separate_storage : public separate_storage_impl<T> {
    using base = separate_storage_impl<T>;

public:
    using base::base;
    using base::operator=;

    /**
     * @brief Empty on default construction; copyable and movable whenever T is.
     */
    separate_storage() noexcept = default;
    /**
     * @brief Special members defaulted to the base.
     */
    separate_storage(const separate_storage &) = default;
    separate_storage(separate_storage &&) = default;
    separate_storage &operator=(const separate_storage &) = default;
    separate_storage &operator=(separate_storage &&) = default;

    ~separate_storage() = default;
};

/**
 * @brief Storage optional uses for T under Policy: compressed for a sentinel policy, separate
 *        otherwise.
 */
template <typename T, typename Policy, bool = sentinel_policy_v<Policy>>
struct storage_selector;

/**
 * @brief Sentinel policy: compressed_storage.
 */
template <typename T, typename Policy>
struct storage_selector<T, Policy, true> {
    using type = compressed_storage<T, Policy>;
};

/**
 * @brief separate_flag_policy: separate_storage.
 */
template <typename T, typename Policy>
struct storage_selector<T, Policy, false> {
    static_assert(
        std::is_same_v<Policy, separate_flag_policy>,
        "Policy must be a sentinel policy or separate_flag_policy");
    using type = separate_storage<T>;
};

/**
 * @brief Whether Storage::emplace() accepts Args.
 */
template <typename Storage, typename Enable, typename... Args>
struct can_emplace : std::false_type {};

/**
 * @brief Storage::emplace() accepts Args.
 */
template <typename Storage, typename... Args>
struct can_emplace<
    Storage,
    std::void_t<decltype(compat::declval<Storage &>().emplace(compat::declval<Args>()...))>,
    Args...> : std::true_type {};

}  // namespace detail

/**
 * @brief Optional with niche optimization: exactly as large as T when Policy reserves a
 *        representation.
 *
 * @tparam T Payload type.
 * @tparam Policy Sentinel policy, or separate_flag_policy for a separate flag.
 */
template <typename T, typename Policy = default_policy_t<T>>
class optional : public detail::sentinel_metadata<Policy> {
private:
    static_assert(
        !std::is_const_v<T> && !std::is_volatile_v<T>,
        "optional storage requires an unqualified payload type");
    static_assert(
        std::is_object_v<T> && !std::is_array_v<T>,
        "optional storage requires a non-array object type");
    static_assert(std::is_destructible_v<T>);

    using storage_type = typename detail::storage_selector<T, Policy>::type;
    storage_type m_storage;  // compressed or separate storage

public:
    using value_type = T;
    using policy_type = Policy;

    static constexpr bool uses_compressed_storage = storage_type::is_compressed;  // no flag

    /**
     * @brief Creates an empty optional.
     */
    constexpr optional() noexcept(std::is_nothrow_default_constructible_v<storage_type>) = default;

    /**
     * @brief Creates an empty optional.
     */
    constexpr optional(compat::nullopt_t) noexcept
        : m_storage(compat::nullopt)
    {
    }

    template <
        typename U = T,
        std::enable_if_t<
            std::is_constructible_v<storage_type, U &&> &&
                !std::is_same_v<CPP_RESULT_ROOT::detail::remove_cvref_t<U>, optional> &&
                !std::is_same_v<CPP_RESULT_ROOT::detail::remove_cvref_t<U>, compat::in_place_t> &&
                !std::is_same_v<CPP_RESULT_ROOT::detail::remove_cvref_t<U>, compat::nullopt_t> &&
                std::is_convertible_v<U &&, T>,
            int> = 0>
    /**
     * @brief Creates an optional holding a T constructed from value. Implicit when U converts to T
     *        implicitly.
     *
     * @param value Value to store.
     */
    constexpr optional(U &&value)
        : m_storage(compat::forward<U>(value))
    {
    }

    template <
        typename U = T,
        std::enable_if_t<
            std::is_constructible_v<storage_type, U &&> &&
                !std::is_same_v<CPP_RESULT_ROOT::detail::remove_cvref_t<U>, optional> &&
                !std::is_same_v<CPP_RESULT_ROOT::detail::remove_cvref_t<U>, compat::in_place_t> &&
                !std::is_same_v<CPP_RESULT_ROOT::detail::remove_cvref_t<U>, compat::nullopt_t> &&
                !std::is_convertible_v<U &&, T>,
            int> = 0>
    /**
     * @brief Creates an optional holding a T constructed from value. Explicit when U converts to T
     *        only explicitly.
     *
     * @param value Value to store.
     */
    explicit constexpr optional(U &&value)
        : m_storage(compat::forward<U>(value))
    {
    }

    /**
     * @brief Creates an optional holding a T constructed from args.
     *
     * @param args Arguments for T's constructor.
     */
    template <
        typename... Args,
        std::enable_if_t<std::is_constructible_v<storage_type, compat::in_place_t, Args...>, int> =
            0>
    explicit constexpr optional(compat::in_place_t, Args &&...args)
        : m_storage(compat::in_place, compat::forward<Args>(args)...)
    {
    }

    /**
     * @brief Copyable and movable whenever T is.
     */
    optional(const optional &) = default;
    optional(optional &&) = default;
    optional &operator=(const optional &) = default;
    optional &operator=(optional &&) = default;

    ~optional() = default;

    /**
     * @brief Empties the optional.
     *
     * @return *this.
     */
    constexpr optional &operator=(compat::nullopt_t) noexcept
    {
        m_storage = compat::nullopt;
        return *this;
    }

    /**
     * @brief Stores value.
     *
     * @param value Value to store.
     * @return *this.
     */
    template <
        typename U = T,
        std::enable_if_t<
            std::is_assignable_v<storage_type &, U &&> &&
                !std::is_same_v<CPP_RESULT_ROOT::detail::remove_cvref_t<U>, optional>,
            int> = 0>
    constexpr optional &operator=(U &&value)
    {
        m_storage = compat::forward<U>(value);
        return *this;
    }

    /**
     * @brief Whether a value is stored.
     *
     * @return true if not empty.
     */
    [[nodiscard]] constexpr bool has_value() const noexcept
    {
        return m_storage.has_value();
    }

    /**
     * @brief Whether a value is stored.
     *
     * @return has_value().
     */
    explicit constexpr operator bool() const noexcept
    {
        return has_value();
    }

    /**
     * @brief The stored value.
     *
     * @return Reference to it.
     * @pre has_value()
     */
    [[nodiscard]] constexpr T &operator*() & noexcept
    {
        return *m_storage;
    }

    /**
     * @brief The stored value of a const storage.
     *
     * @return Const reference to it.
     * @pre has_value()
     */
    [[nodiscard]] constexpr const T &operator*() const & noexcept
    {
        return *m_storage;
    }

    /**
     * @brief The stored value of an rvalue storage.
     *
     * @return The value as an rvalue.
     * @pre has_value()
     */
    [[nodiscard]] constexpr T &&operator*() && noexcept
    {
        return *compat::move(m_storage);
    }

    /**
     * @brief The stored value of a const rvalue storage.
     *
     * @return The value as a const rvalue.
     * @pre has_value()
     */
    [[nodiscard]] constexpr const T &&operator*() const && noexcept
    {
        return *compat::move(m_storage);
    }

    /**
     * @brief Pointer to the stored value.
     *
     * @return Its address.
     * @pre has_value()
     */
    [[nodiscard]] constexpr T *operator->() noexcept
    {
        return m_storage.operator->();
    }

    /**
     * @brief Pointer to the stored value of a const storage.
     *
     * @return Its address.
     * @pre has_value()
     */
    [[nodiscard]] constexpr const T *operator->() const noexcept
    {
        return m_storage.operator->();
    }

    /**
     * @brief The stored value, checked.
     *
     * @return Reference to it. An empty storage is reported through optional_empty_access().
     */
    [[nodiscard]] constexpr T &value() &
    {
        return m_storage.value();
    }

    /**
     * @brief The stored value of a const storage, checked.
     *
     * @return Const reference to it. An empty storage is reported through optional_empty_access().
     */
    [[nodiscard]] constexpr const T &value() const &
    {
        return m_storage.value();
    }

    /**
     * @brief The stored value of an rvalue storage, checked.
     *
     * @return The value as an rvalue. An empty storage is reported through optional_empty_access().
     */
    [[nodiscard]] constexpr T &&value() &&
    {
        return compat::move(m_storage).value();
    }

    /**
     * @brief The stored value of a const rvalue storage, checked.
     *
     * @return The value as a const rvalue. An empty storage is reported through
     *         optional_empty_access().
     */
    [[nodiscard]] constexpr const T &&value() const &&
    {
        return compat::move(m_storage).value();
    }

    /**
     * @brief The stored value, or a fallback.
     *
     * @param default_value Returned, converted to T, if the storage is empty.
     * @return A copy of the value, or the converted fallback.
     */
    template <typename U>
    [[nodiscard]] constexpr T value_or(U &&default_value) const &
    {
        return m_storage.value_or(compat::forward<U>(default_value));
    }

    /**
     * @brief The stored value moved out, or a fallback.
     *
     * @param default_value Returned, converted to T, if the storage is empty.
     * @return The value moved out, or the converted fallback.
     */
    template <typename U>
    [[nodiscard]] constexpr T value_or(U &&default_value) &&
    {
        return compat::move(m_storage).value_or(compat::forward<U>(default_value));
    }

    /**
     * @brief Replaces the content with a T constructed from args.
     *
     * A niche storage rejects a value equal to the reserved representation through
     * bad_sentinel_value_access(), unless the policy is sound.
     *
     * @param args Arguments for T's constructor.
     * @return Reference to the new value.
     */
    template <
        typename... Args,
        std::enable_if_t<detail::can_emplace<storage_type, void, Args &&...>::value, int> = 0>
    constexpr T &emplace(Args &&...args)
    {
        return m_storage.emplace(compat::forward<Args>(args)...);
    }

    /**
     * @brief Destroys the stored value, if any, and leaves the storage empty.
     */
    constexpr void reset() noexcept
    {
        m_storage.reset();
    }

    /**
     * @brief Exchanges contents with other.
     *
     * @param other Optional to swap with.
     */
    constexpr void swap(optional &other) noexcept(noexcept(m_storage.swap(other.m_storage)))
    {
        m_storage.swap(other.m_storage);
    }
};

/**
 * @brief Whether two optionals are both empty or hold equal values.
 *
 * @param lhs First optional.
 * @param rhs Second optional.
 * @return true if equal.
 */
template <typename T, typename LeftPolicy, typename RightPolicy>
[[nodiscard]] constexpr bool operator==(
    const optional<T, LeftPolicy> &lhs, const optional<T, RightPolicy> &rhs)
{
    if (lhs.has_value() != rhs.has_value())
        return false;

    return !lhs.has_value() || *lhs == *rhs;
}

/**
 * @brief Whether an optional is empty.
 *
 * @param value Optional to check.
 * @return true if empty.
 */
template <typename T, typename Policy>
[[nodiscard]] constexpr bool operator==(
    const optional<T, Policy> &value, compat::nullopt_t) noexcept
{
    return !value.has_value();
}

/**
 * @brief Whether an optional is empty.
 *
 * @param value Optional to check.
 * @return true if empty.
 */
template <typename T, typename Policy>
[[nodiscard]] constexpr bool operator==(
    compat::nullopt_t, const optional<T, Policy> &value) noexcept
{
    return !value.has_value();
}

/**
 * @brief Whether an optional holds a value equal to rhs.
 *
 * @param lhs Optional.
 * @param rhs Value to compare with.
 * @return true if lhs holds a value equal to rhs.
 */
template <typename T, typename Policy>
[[nodiscard]] constexpr bool operator==(const optional<T, Policy> &lhs, const T &rhs)
{
    return lhs.has_value() && *lhs == rhs;
}

/**
 * @brief Whether an optional holds a value equal to lhs.
 *
 * @param lhs Value to compare with.
 * @param rhs Optional.
 * @return true if rhs holds a value equal to lhs.
 */
template <typename T, typename Policy>
[[nodiscard]] constexpr bool operator==(const T &lhs, const optional<T, Policy> &rhs)
{
    return rhs == lhs;
}

/**
 * @brief Exchanges the contents of two optionals.
 *
 * @param lhs First optional.
 * @param rhs Second optional.
 */
template <typename T, typename Policy>
constexpr void swap(optional<T, Policy> &lhs, optional<T, Policy> &rhs) noexcept(
    noexcept(lhs.swap(rhs)))
{
    lhs.swap(rhs);
}

}  // namespace storage

// =================================================================================================
// Specialized storage, uniform interface
// =================================================================================================

/**
 * @brief Niche policy for a one-sided payload: non-null for references, the automatic default
 *        otherwise.
 */
template <typename T>
using niche_policy_t = std::conditional_t<
    std::is_lvalue_reference_v<T>, storage::nonnull_pointer_policy<stored_type_t<T>>,
    storage::default_policy_t<stored_type_t<T>>>;

/**
 * @brief Raw union of both wrappers; the owner tracks which one is alive.
 */
template <
    typename T, typename E,
    bool Trivial = std::is_trivially_destructible_v<wrapper::Ok<T>> &&
                   std::is_trivially_destructible_v<wrapper::Err<E>>>
union general_result_data_union;

/**
 * @brief Both wrappers are trivially destructible.
 */
template <typename T, typename E>
union general_result_data_union<T, E, true> {
    wrapper::Ok<T>  ok;   // alive if the storage is Ok
    wrapper::Err<E> err;  // alive if the storage is Err

    /**
     * @brief Starts with neither member alive.
     */
    CPP_RESULT_CONSTEXPR_LEAST_CPP20 general_result_data_union() noexcept
    {
    }

    ~general_result_data_union() = default;
};

/**
 * @brief A wrapper is not trivially destructible: the destructor does nothing; the owner destroys
 *        the live member.
 */
template <typename T, typename E>
union general_result_data_union<T, E, false> {
    wrapper::Ok<T>  ok;   // alive if the storage is Ok
    wrapper::Err<E> err;  // alive if the storage is Err

    /**
     * @brief Starts with neither member alive.
     */
    CPP_RESULT_CONSTEXPR_LEAST_CPP20 general_result_data_union() noexcept
    {
    }

    /**
     * @brief Does nothing; the owner destroys the live member.
     */
    CPP_RESULT_CONSTEXPR_LEAST_CPP20 ~general_result_data_union()
    {
    }
};

/**
 * @brief Two-sided storage: a union of both wrappers plus a flag.
 *
 * @tparam T Ok payload type.
 * @tparam E Err payload type.
 */
template <typename T, typename E>
class general_result_storage_core {
    static_assert(
        !std::is_void_v<T> && !std::is_void_v<E>,
        "Primary general_result_storage requires non-void T and E.");

protected:
    general_result_data_union<T, E> m_data;  // both wrappers, one alive
    bool                            m_ok;    // which member of m_data is alive

    /**
     * @brief The Ok wrapper.
     *
     * @return Reference to it.
     * @pre m_ok
     */
    constexpr wrapper::Ok<T> &ok_state()
    {
        return m_data.ok;
    }

    /**
     * @brief The Ok wrapper of a const storage.
     *
     * @return Const reference to it.
     * @pre m_ok
     */
    constexpr const wrapper::Ok<T> &ok_state() const
    {
        return m_data.ok;
    }

    /**
     * @brief The Err wrapper.
     *
     * @return Reference to it.
     * @pre !m_ok
     */
    constexpr wrapper::Err<E> &err_state()
    {
        return m_data.err;
    }

    /**
     * @brief The Err wrapper of a const storage.
     *
     * @return Const reference to it.
     * @pre !m_ok
     */
    constexpr const wrapper::Err<E> &err_state() const
    {
        return m_data.err;
    }

    /**
     * @brief Assigns other's payload while both storages hold the same branch, falling back to
     *        reinit() when the wrapper is not assignable.
     *
     * @param other Storage to assign from.
     */
    template <typename Other>
    constexpr void assign_same_arm(Other &&other)
    {
        if (m_ok) {
            using OkArg = decltype(compat::forward<Other>(other).ok_state());
            if constexpr (std::is_assignable_v<wrapper::Ok<T> &, OkArg>) {
                ok_state() = compat::forward<Other>(other).ok_state();
            } else {
                reinit<true>(compat::forward<Other>(other).ok_state());
            }
        } else {
            using ErrArg = decltype(compat::forward<Other>(other).err_state());
            if constexpr (std::is_assignable_v<wrapper::Err<E> &, ErrArg>) {
                err_state() = compat::forward<Other>(other).err_state();
            } else {
                reinit<false>(compat::forward<Other>(other).err_state());
            }
        }
    }

    /**
     * @brief Switches to a branch, constructing it from source.
     *
     * Keeps the strong exception guarantee: if constructing the new payload can throw, it is staged
     * first, or the old payload is moved aside and restored on failure.
     *
     * @tparam ToOk true to switch to Ok, false to switch to Err.
     * @param source Wrapper to construct the new branch from.
     */
    template <bool ToOk, typename Source>
    CPP_RESULT_CONSTEXPR_LEAST_CPP20 void reinit(Source &&source)
    {
        using target = std::conditional_t<ToOk, wrapper::Ok<T>, wrapper::Err<E>>;
        auto *slot = [this] {
            if constexpr (ToOk) {
                return compat::addressof(m_data.ok);
            } else {
                return compat::addressof(m_data.err);
            }
        }();

        using current = std::conditional_t<ToOk, wrapper::Err<E>, wrapper::Ok<T>>;

        if constexpr (std::is_nothrow_constructible_v<target, Source>) {
            destroy_active();
            construct_in_place(slot, compat::forward<Source>(source));
        } else if constexpr (std::is_nothrow_move_constructible_v<target>) {
            target staged(compat::forward<Source>(source));
            destroy_active();
            construct_in_place(slot, compat::move(staged));
        } else {
            static_assert(
                std::is_nothrow_move_constructible_v<current>,
                "Cross-arm assignment needs one of the two payloads to be nothrow "
                "move constructible, otherwise a throw leaves no active member.");
#if CPP_RESULT_HAS_EXCEPTIONS
            current rollback(compat::move(current_state<!ToOk>()));

            destroy_active();

            // this cannot be in a constexpr context pre C++20
            try {
                construct_in_place(slot, compat::forward<Source>(source));
            } catch (...) {
                construct_in_place(current_slot<!ToOk>(), compat::move(rollback));
                throw;
            }
#else
            destroy_active();
            construct_in_place(slot, compat::forward<Source>(source));
#endif
        }

        m_ok = ToOk;
    }

    /**
     * @brief Wrapper of a branch.
     *
     * @tparam Ok_ true for Ok.
     * @return Reference to it.
     */
    template <bool Ok_>
    constexpr decltype(auto) current_state() noexcept
    {
        if constexpr (Ok_) {
            return ok_state();
        } else {
            return err_state();
        }
    }

    /**
     * @brief Address of a branch's slot.
     *
     * @tparam Ok_ true for Ok.
     * @return Pointer to the slot.
     */
    template <bool Ok_>
    constexpr auto current_slot() noexcept
    {
        if constexpr (Ok_) {
            return compat::addressof(m_data.ok);
        } else {
            return compat::addressof(m_data.err);
        }
    }

    /**
     * @brief Destroys whichever wrapper is alive.
     */
    constexpr void destroy_active() noexcept
    {
        if (m_ok) {
            compat::destroy_at(compat::addressof(m_data.ok));
        } else {
            compat::destroy_at(compat::addressof(m_data.err));
        }
    }

    /**
     * @brief Copy-assigns from other, within a branch or across branches.
     *
     * @param other Storage to copy.
     */
    template <typename Other>
    constexpr void copy_assign_from(const Other &other)
    {
        const general_result_storage_core &rhs = other;

        if (static_cast<const void *>(this) != static_cast<const void *>(compat::addressof(rhs))) {
            if (m_ok == rhs.m_ok) {
                assign_same_arm(rhs);
            } else if (rhs.m_ok) {
                reinit<true>(rhs.ok_state());
            } else {
                reinit<false>(rhs.err_state());
            }
        }
    }

    /**
     * @brief Move-assigns from other, within a branch or across branches.
     *
     * @param other Storage to move from.
     */
    template <typename Other>
    constexpr void move_assign_from(Other &&other) noexcept(
        std::is_nothrow_move_constructible_v<wrapper::Ok<T>> &&
        std::is_nothrow_move_constructible_v<wrapper::Err<E>>)
    {
        general_result_storage_core &rhs = other;

        if (static_cast<const void *>(this) != static_cast<const void *>(compat::addressof(rhs))) {
            if (m_ok == rhs.m_ok) {
                assign_same_arm(compat::move(rhs));
            } else if (rhs.m_ok) {
                reinit<true>(compat::move(rhs.ok_state()));
            } else {
                reinit<false>(compat::move(rhs.err_state()));
            }
        }
    }

public:
    /**
     * @brief Creates an Ok storage.
     *
     * @param ok Wrapper to take the payload from.
     */
    template <typename U, std::enable_if_t<resolve_plan<T, U>::legal, int> = 0>
    constexpr explicit general_result_storage_core(wrapper::Ok<U> &&ok)
        : m_ok(true)
    {
        if constexpr (resolve_plan<T, U>::binds_reference) {
            construct_in_place(compat::addressof(m_data.ok), resolve_ok<T>(compat::move(ok)));
        } else {
            construct_in_place(
                compat::addressof(m_data.ok),
                compat::in_place,
                take_payload(compat::move(ok)));
        }
    }

    /**
     * @brief Creates an Err storage.
     *
     * @param err Wrapper to take the payload from.
     */
    template <typename G, std::enable_if_t<resolve_plan<E, G>::legal, int> = 0>
    constexpr explicit general_result_storage_core(wrapper::Err<G> &&err)
        : m_ok(false)
    {
        if constexpr (resolve_plan<E, G>::binds_reference) {
            construct_in_place(compat::addressof(m_data.err), resolve_err<E>(compat::move(err)));
        } else {
            construct_in_place(
                compat::addressof(m_data.err),
                compat::in_place,
                take_payload(compat::move(err)));
        }
    }

    /**
     * @brief Copies other's active branch, for the copy constructor layer.
     *
     * @param other Storage to copy.
     */
    constexpr general_result_storage_core(
        copy_construct_tag, const general_result_storage_core &other)
        : m_ok(other.m_ok)
    {
        if (m_ok) {
            construct_in_place(compat::addressof(m_data.ok), other.ok_state());
        } else {
            construct_in_place(compat::addressof(m_data.err), other.err_state());
        }
    }

    /**
     * @brief Moves other's active branch, for the move constructor layer.
     *
     * @param other Storage to move from.
     */
    constexpr general_result_storage_core(move_construct_tag, general_result_storage_core &&other) noexcept(
        std::is_nothrow_move_constructible_v<wrapper::Ok<T>> &&
        std::is_nothrow_move_constructible_v<wrapper::Err<E>>)
        : m_ok(other.m_ok)
    {
        if (m_ok) {
            construct_in_place(compat::addressof(m_data.ok), compat::move(other.ok_state()));
        } else {
            construct_in_place(compat::addressof(m_data.err), compat::move(other.err_state()));
        }
    }

    /**
     * @brief Defaulted; the special member layers provide the real operations.
     */
    general_result_storage_core(const general_result_storage_core &) = default;
    general_result_storage_core(general_result_storage_core &&) = default;
    general_result_storage_core &operator=(const general_result_storage_core &) = default;
    general_result_storage_core &operator=(general_result_storage_core &&) = default;

    ~general_result_storage_core() = default;

    /**
     * @brief Whether the Ok branch is active.
     *
     * @return true for Ok.
     */
    [[nodiscard]] constexpr bool has_ok() const noexcept
    {
        return m_ok;
    }

    /**
     * @brief Whether the Err branch is active.
     *
     * @return true for Err.
     */
    [[nodiscard]] constexpr bool has_err() const noexcept
    {
        return !m_ok;
    }

    /**
     * @brief The Ok payload.
     *
     * @return Reference to it, or the referent for a reference payload.
     * @pre has_ok()
     */
    constexpr decltype(auto) ok_ref() &
    {
        if constexpr (std::is_lvalue_reference_v<T>) {
            return *ok_state().value;
        } else {
            return (ok_state().value);
        }
    }

    /**
     * @brief The Ok payload of a const storage.
     *
     * @return Const reference to it, or the referent for a reference payload.
     * @pre has_ok()
     */
    constexpr decltype(auto) ok_ref() const &
    {
        if constexpr (std::is_lvalue_reference_v<T>) {
            return *ok_state().value;
        } else {
            return static_cast<const T &>(ok_state().value);
        }
    }

    /**
     * @brief The Err payload.
     *
     * @return Reference to it, or the referent for a reference payload.
     * @pre has_err()
     */
    constexpr decltype(auto) err_ref() &
    {
        if constexpr (std::is_lvalue_reference_v<E>) {
            return *err_state().value;
        } else {
            return (err_state().value);
        }
    }

    /**
     * @brief The Err payload of a const storage.
     *
     * @return Const reference to it, or the referent for a reference payload.
     * @pre has_err()
     */
    constexpr decltype(auto) err_ref() const &
    {
        if constexpr (std::is_lvalue_reference_v<E>) {
            return *err_state().value;
        } else {
            return static_cast<const E &>(err_state().value);
        }
    }

    /**
     * @brief The Ok payload, for consumption.
     *
     * @return Rvalue reference into the storage, or the referent for a reference payload. Valid
     *         while the storage lives.
     * @pre has_ok()
     */
    constexpr decltype(auto) take_ok() &&
    {
        if constexpr (std::is_lvalue_reference_v<T>) {
            return *ok_state().value;
        } else {
            return compat::move(ok_state().value);
        }
    }

    /**
     * @brief The Err payload, for consumption.
     *
     * @return Rvalue reference into the storage, or the referent for a reference payload. Valid
     *         while the storage lives.
     * @pre has_err()
     */
    constexpr decltype(auto) take_err() &&
    {
        if constexpr (std::is_lvalue_reference_v<E>) {
            return *err_state().value;
        } else {
            return compat::move(err_state().value);
        }
    }
};

/**
 * @brief Destructor layer of the two-sided storage: destroys the live payload when a wrapper needs
 *        it.
 */
template <
    typename T, typename E,
    bool TrivialDtor = std::is_trivially_destructible_v<wrapper::Ok<T>> &&
                       std::is_trivially_destructible_v<wrapper::Err<E>>>
class general_result_storage_dtor_layer;

/**
 * @brief Both wrappers are trivially destructible: the defaulted destructor.
 */
template <typename T, typename E>
class general_result_storage_dtor_layer<T, E, true> : public general_result_storage_core<T, E> {
    using base = general_result_storage_core<T, E>;

public:
    using base::base;
    using base::operator=;

    /**
     * @brief Special members defaulted to the core's.
     */
    general_result_storage_dtor_layer(const general_result_storage_dtor_layer &) = default;
    general_result_storage_dtor_layer(general_result_storage_dtor_layer &&) = default;
    general_result_storage_dtor_layer &operator=(const general_result_storage_dtor_layer &) =
        default;
    /**
     * @brief Special members defaulted to the base.
     */
    general_result_storage_dtor_layer &operator=(general_result_storage_dtor_layer &&) = default;

    ~general_result_storage_dtor_layer() = default;
};

/**
 * @brief A wrapper is not trivially destructible: destroys the live payload.
 */
template <typename T, typename E>
class general_result_storage_dtor_layer<T, E, false> : public general_result_storage_core<T, E> {
    using base = general_result_storage_core<T, E>;

public:
    using base::base;
    using base::operator=;

    /**
     * @brief Special members defaulted to the core's.
     */
    general_result_storage_dtor_layer(const general_result_storage_dtor_layer &) = default;
    general_result_storage_dtor_layer(general_result_storage_dtor_layer &&) = default;
    general_result_storage_dtor_layer &operator=(const general_result_storage_dtor_layer &) =
        default;
    /**
     * @brief Special members defaulted to the base.
     */
    general_result_storage_dtor_layer &operator=(general_result_storage_dtor_layer &&) = default;

    /**
     * @brief Destroys the live payload.
     */
    CPP_RESULT_CONSTEXPR_LEAST_CPP20 ~general_result_storage_dtor_layer()
    {
        this->destroy_active();
    }
};

/**
 * @brief Whether both wrappers are copy constructible.
 */
template <typename T, typename E>
inline constexpr bool general_copy_constructible =
    copy_constructible_v<wrapper::Ok<T>> && copy_constructible_v<wrapper::Err<E>>;

/**
 * @brief Whether both wrappers are move constructible.
 */
template <typename T, typename E>
inline constexpr bool general_move_constructible =
    move_constructible_v<wrapper::Ok<T>> && move_constructible_v<wrapper::Err<E>>;

/**
 * @brief Whether both wrappers are trivially copy constructible.
 */
template <typename T, typename E>
inline constexpr bool general_triv_copy = std::is_trivially_copy_constructible_v<wrapper::Ok<T>> &&
                                          std::is_trivially_copy_constructible_v<wrapper::Err<E>>;

/**
 * @brief Whether both wrappers are trivially move constructible.
 */
template <typename T, typename E>
inline constexpr bool general_triv_move = std::is_trivially_move_constructible_v<wrapper::Ok<T>> &&
                                          std::is_trivially_move_constructible_v<wrapper::Err<E>>;

/**
 * @brief Whether both wrappers are trivially destructible.
 */
template <typename T, typename E>
inline constexpr bool general_triv_dtor = std::is_trivially_destructible_v<wrapper::Ok<T>> &&
                                          std::is_trivially_destructible_v<wrapper::Err<E>>;

/**
 * @brief Copy constructor layer of the two-sided storage.
 */
template <typename T, typename E>
using general_result_copy_ctor_layer = copy_ctor_layer<
    general_result_storage_dtor_layer<T, E>, general_copy_constructible<T, E>,
    general_triv_copy<T, E>>;

/**
 * @brief Move constructor layer of the two-sided storage.
 */
template <typename T, typename E>
using general_result_move_ctor_layer = move_ctor_layer<
    general_result_copy_ctor_layer<T, E>, general_move_constructible<T, E>,
    general_triv_move<T, E>>;

/**
 * @brief Copy assignment layer of the two-sided storage.
 */
template <typename T, typename E>
using general_result_copy_assign_layer = copy_assign_layer<
    general_result_move_ctor_layer<T, E>, general_copy_constructible<T, E>,
    general_triv_copy<T, E> && general_triv_dtor<T, E> &&
        std::is_trivially_copy_assignable_v<wrapper::Ok<T>> &&
        std::is_trivially_copy_assignable_v<wrapper::Err<E>>>;

/**
 * @brief general_result_storage_core with every special member layer applied.
 */
template <typename T, typename E>
using general_result_storage_impl = move_assign_layer<
    general_result_copy_assign_layer<T, E>, general_move_constructible<T, E>,
    general_triv_move<T, E> && general_triv_dtor<T, E> &&
        std::is_trivially_move_assignable_v<wrapper::Ok<T>> &&
        std::is_trivially_move_assignable_v<wrapper::Err<E>>>;

/**
 * @brief Two-sided storage with the special members both payloads allow.
 *
 * @tparam T Ok payload type.
 * @tparam E Err payload type.
 */
template <typename T, typename E>
class general_result_storage : public general_result_storage_impl<T, E> {
    using base = general_result_storage_impl<T, E>;

public:
    using base::base;
    using base::operator=;

    /**
     * @brief Copyable and movable whenever both payloads are.
     */
    general_result_storage(const general_result_storage &) = default;
    general_result_storage(general_result_storage &&) = default;
    general_result_storage &operator=(const general_result_storage &) = default;
    general_result_storage &operator=(general_result_storage &&) = default;

    ~general_result_storage() = default;
};

/**
 * @brief Storage of a Result<T, E>: the two-sided storage, specialized below for references and
 *        void branches.
 */
template <typename T, typename E>
class result_storage : public general_result_storage<T, E> {
    using base = general_result_storage<T, E>;

public:
    using base::base;
};

/**
 * @brief Whether a reference Ok and a small trivially copyable E fit into one tagged word.
 */
template <typename T, typename E>
inline constexpr bool ref_partition_inline =
    alignof(T) >= 2 && !std::is_reference_v<E> && std::is_trivially_copyable_v<E> &&
    std::is_trivially_destructible_v<E> && sizeof(E) <= sizeof(std::uintptr_t) / 2 &&
    alignof(E) <= sizeof(std::uintptr_t) / 2;

/**
 * @brief Whether a reference Ok and a reference Err fit into one tagged pointer.
 */
template <typename T, typename E>
inline constexpr bool ref_partition_paired =
    alignof(T) >= 2 && std::is_lvalue_reference_v<E> && alignof(std::remove_reference_t<E>) >= 2;

/**
 * @brief Whether a Result<T&, E> uses tagged_ref_storage.
 */
template <typename T, typename E>
inline constexpr bool ref_partition_viable =
    ref_partition_inline<T, E> || ref_partition_paired<T, E>;

/**
 * @brief Selects tagged_ref_storage's Ok constructor.
 */
struct ok_arm_t {};
/**
 * @brief Selects tagged_ref_storage's Err constructors.
 */
struct err_arm_t {};

/**
 * @brief Storage of a Result<T&, E> in one word, with the branch in the low bit.
 *
 * An Ok stores the referent's address, whose low bit is 0 because T is at least 2-aligned. A
 * reference Err stores its referent's address with the low bit set; an inline Err stores tag 1 in
 * the low half and the value in the high half.
 *
 * @tparam T Referred-to Ok type, at least 2-aligned.
 * @tparam E Err type: a reference to an at least 2-aligned type, or a small trivially copyable
 *           value.
 */
template <typename T, typename E>
class tagged_ref_storage {
    static_assert(native_little_endian, "The tagged ref partition assumes a little-endian layout");

    using word = std::uintptr_t;
    using err_object = std::remove_reference_t<E>;

    static constexpr bool paired = ref_partition_paired<T, E>;  // E is a reference

    /**
     * @brief Inline Err: tag in the low half, value in the high half.
     */
    struct inline_slot {
        std::uint32_t                                         tag;    // 1 for an inline Err
        std::conditional_t<paired, std::uint32_t, err_object> value;  // the inline error
    };

    /**
     * @brief The word: an Ok pointer, a reference Err word or an inline Err. has_ok() tells which.
     */
    union {
        word        m_rep;  // the whole word, for a reference Err
        T          *m_ptr;  // the Ok referent
        inline_slot m_err;  // an inline Err
    };

public:
    /**
     * @brief Creates an Ok storage.
     *
     * @param ok Wrapper to take the referent from.
     */
    template <typename U, std::enable_if_t<resolve_plan<T &, U>::legal, int> = 0>
    constexpr explicit tagged_ref_storage(wrapper::Ok<U> &&ok) noexcept
        : tagged_ref_storage(ok_arm_t{}, resolve_ok<T &>(compat::move(ok)).value)
    {
    }

    /**
     * @brief Creates an Err storage.
     *
     * @param err Wrapper to take the error from.
     */
    template <typename G, std::enable_if_t<resolve_plan<E, G>::legal, int> = 0>
    constexpr explicit tagged_ref_storage(wrapper::Err<G> &&err) noexcept
        : tagged_ref_storage(err_arm_t{}, resolve_err<E>(compat::move(err)).value)
    {
    }

    /**
     * @brief Stores an Ok referent.
     *
     * @param p Address of the referent, at least 2-aligned.
     */
    constexpr tagged_ref_storage(ok_arm_t, T *p) noexcept
        : m_ptr(p)
    {
        CPP_RESULT_ASSERT(
            (reinterpret_cast<word>(p) & word{1}) == 0 &&
            "Ok pointer is not aligned; the low tag bit is occupied.");
    }

    /**
     * @brief Stores an inline Err.
     *
     * @param e Error value.
     */
    template <bool P = paired, std::enable_if_t<!P, int> = 0>
    constexpr tagged_ref_storage(err_arm_t, const err_object &e) noexcept
        : m_err{1U, e}
    {
    }

    /**
     * @brief Stores a reference Err.
     *
     * @param e Address of the referent, at least 2-aligned.
     */
    template <bool P = paired, std::enable_if_t<P, int> = 0>
    constexpr tagged_ref_storage(err_arm_t, err_object *e) noexcept
        : m_rep(reinterpret_cast<word>(e) | word{1})
    {
        CPP_RESULT_ASSERT(
            (reinterpret_cast<word>(e) & word{1}) == 0 &&
            "Err pointer is not aligned; the low tag bit is occupied.");
    }

    /**
     * @brief Trivially copyable and movable.
     */
    tagged_ref_storage(const tagged_ref_storage &) = default;
    tagged_ref_storage(tagged_ref_storage &&) noexcept = default;
    tagged_ref_storage &operator=(const tagged_ref_storage &) = default;
    tagged_ref_storage &operator=(tagged_ref_storage &&) noexcept = default;

    ~tagged_ref_storage() = default;

    /**
     * @brief Whether every byte of the storage is a value byte, whichever member is active.
     *
     * False only when the inline Err slot carries padding: an error smaller than the 4-byte tag,
     * such as char or short.
     */
    static constexpr bool padding_free =
        sizeof(inline_slot) == sizeof(std::uint32_t) + sizeof(inline_slot::value) &&
        sizeof(inline_slot) == sizeof(word);

    /**
     * @brief Whether the Ok branch is active.
     *
     * The branch bit is bit 0 of the pointer (Ok, reference Err) or of the tag (inline Err); on the
     * little-endian layout asserted above that is bit 0 of the first byte. Reading m_rep directly
     * would read an inactive member, so the bytes are inspected instead: the whole word with
     * bit_cast when none of them is padding (one load, which the optimizer shares with the pointer
     * load that usually follows), otherwise just the first byte through unsigned char.
     *
     * @return true for Ok.
     */
    [[nodiscard]] constexpr bool has_ok() const noexcept
    {
        if constexpr (padding_free) {
            return (CPP_RESULT_ROOT::detail::bit_cast<word>(*this) & word{1}) == 0;
        } else {
            const auto *first_byte =
                reinterpret_cast<const unsigned char *>(compat::addressof(m_rep));
            return (*first_byte & 1U) == 0U;
        }
    }

    /**
     * @brief Whether the Err branch is active.
     *
     * @return true for Err.
     */
    [[nodiscard]] constexpr bool has_err() const noexcept
    {
        return !has_ok();
    }

    /**
     * @brief The Ok referent.
     *
     * @return Reference to it.
     * @pre has_ok()
     */
    constexpr T &ok_ref() const noexcept
    {
        return *m_ptr;
    }

    /**
     * @brief The Err payload.
     *
     * @return Reference to it, or the referent for a reference payload.
     * @pre has_err()
     */
    constexpr err_object &err_ref() & noexcept
    {
        if constexpr (paired) {
            return *reinterpret_cast<err_object *>(m_rep & ~word{1});
        } else {
            return m_err.value;
        }
    }

    /**
     * @brief The Err payload of a const storage.
     *
     * @return Const reference to an inline payload, or the referent for a reference payload.
     * @pre has_err()
     */
    constexpr std::conditional_t<paired, err_object &, const err_object &> err_ref()
        const & noexcept
    {
        if constexpr (paired) {
            return *reinterpret_cast<err_object *>(m_rep & ~word{1});
        } else {
            return m_err.value;
        }
    }

    /**
     * @brief The Ok referent, for consumption.
     *
     * @return Reference to it.
     * @pre has_ok()
     */
    constexpr T &take_ok() && noexcept
    {
        return ok_ref();
    }

    /**
     * @brief The Err payload, for consumption.
     *
     * @return Rvalue reference into the storage, or the referent for a reference payload. Valid
     *         while the storage lives.
     * @pre has_err()
     */
    constexpr decltype(auto) take_err() && noexcept
    {
        if constexpr (paired) {
            return err_ref();
        } else {
            return compat::move(m_err.value);
        }
    }
};

/**
 * @brief Reference Ok: tagged_ref_storage when it fits, the two-sided storage otherwise.
 */
template <typename T, typename E>
class result_storage<T &, E>
    : public std::conditional_t<
          ref_partition_viable<T, E>, tagged_ref_storage<T, E>, general_result_storage<T &, E>> {
    using base = std::conditional_t<
        ref_partition_viable<T, E>, tagged_ref_storage<T, E>, general_result_storage<T &, E>>;

public:
    using base::base;
};

/**
 * @brief Storage of a Result<T&, void>: an optional pointer, null for Err.
 */
template <typename T>
class result_storage<T &, void> {
    using policy = storage::nonnull_pointer_policy<T *>;
    storage::optional<T *, policy> m_ok;  // the referent's address, null for Err

public:
    /**
     * @brief Creates an Ok storage.
     *
     * @param ok Wrapper to take the payload from.
     */
    template <typename U, std::enable_if_t<resolve_plan<T &, U>::legal, int> = 0>
    constexpr explicit result_storage(wrapper::Ok<U> &&ok)
    {
        m_ok = resolve_ok<T &>(compat::move(ok)).value;
    }

    /**
     * @brief Creates an Err storage.
     */
    constexpr explicit result_storage(wrapper::Err<void>) noexcept
    {
    }

    /**
     * @brief Copyable and movable whenever the payloads are.
     */
    result_storage(const result_storage &) = default;
    result_storage(result_storage &&) noexcept = default;
    result_storage &operator=(const result_storage &) = default;
    result_storage &operator=(result_storage &&) noexcept = default;

    /**
     * @brief Whether the Ok branch is active.
     *
     * @return true for Ok.
     */
    [[nodiscard]] constexpr bool has_ok() const noexcept
    {
        return m_ok.has_value();
    }

    /**
     * @brief Whether the Err branch is active.
     *
     * @return true for Err.
     */
    [[nodiscard]] constexpr bool has_err() const noexcept
    {
        return !m_ok.has_value();
    }

    /**
     * @brief The Ok referent.
     *
     * @return Reference to it.
     * @pre has_ok()
     */
    constexpr T &ok_ref() const noexcept
    {
        return **m_ok;
    }

    /**
     * @brief The Err payload of a void branch.
     *
     * @return An empty void_value.
     */
    constexpr void_value err_ref() const noexcept
    {
        return {};
    }

    /**
     * @brief The Ok referent, for consumption.
     *
     * @return Reference to it.
     * @pre has_ok()
     */
    constexpr T &take_ok() && noexcept
    {
        return **m_ok;
    }

    /**
     * @brief The Err payload of a void branch, for consumption.
     *
     * @return An empty void_value.
     */
    constexpr void_value take_err() && noexcept
    {
        return {};
    }
};

/**
 * @brief Storage of a Result<T, void>: an optional T, empty for Err, using T's niche if it has one.
 */
template <typename T>
class result_storage<T, void> {
    static_assert(!std::is_void_v<T>, "Use result_storage<void, void>.");

    using stored = stored_type_t<T>;
    storage::optional<stored, niche_policy_t<T>> m_ok;  // the payload, empty for Err

public:
    /**
     * @brief Creates an Ok storage.
     *
     * @param ok Wrapper to take the payload from.
     */
    template <typename U, std::enable_if_t<resolve_plan<T, U>::legal, int> = 0>
    constexpr explicit result_storage(wrapper::Ok<U> &&ok)
        : m_ok(compat::in_place, storable<T>(take_payload(compat::move(ok))))
    {
        CPP_RESULT_ASSERT(m_ok.has_value() && "Ok value equals the reserved empty representation.");
    }

    /**
     * @brief Creates an Err storage.
     */
    constexpr explicit result_storage(wrapper::Err<void>) noexcept
    {
    }

    /**
     * @brief Copyable and movable whenever the payloads are.
     */
    result_storage(const result_storage &) = default;
    result_storage(result_storage &&) noexcept = default;
    result_storage &operator=(const result_storage &) = default;
    result_storage &operator=(result_storage &&) noexcept = default;

    /**
     * @brief Whether the Ok branch is active.
     *
     * @return true for Ok.
     */
    [[nodiscard]] constexpr bool has_ok() const noexcept
    {
        return m_ok.has_value();
    }

    /**
     * @brief Whether the Err branch is active.
     *
     * @return true for Err.
     */
    [[nodiscard]] constexpr bool has_err() const noexcept
    {
        return !m_ok.has_value();
    }

    /**
     * @brief The Ok payload.
     *
     * @return Reference to it, or the referent for a reference payload.
     * @pre has_ok()
     */
    constexpr decltype(auto) ok_ref() &
    {
        if constexpr (std::is_lvalue_reference_v<T>) {
            return **m_ok;
        } else {
            return (*m_ok);
        }
    }

    /**
     * @brief The Ok payload of a const storage.
     *
     * @return Const reference to it, or the referent for a reference payload.
     * @pre has_ok()
     */
    constexpr decltype(auto) ok_ref() const &
    {
        if constexpr (std::is_lvalue_reference_v<T>) {
            return **m_ok;
        } else {
            return static_cast<const T &>(*m_ok);
        }
    }

    /**
     * @brief The Err payload of a void branch.
     *
     * @return An empty void_value.
     */
    constexpr void_value err_ref() const noexcept
    {
        return {};
    }

    /**
     * @brief The Ok payload, for consumption.
     *
     * @return Rvalue reference into the storage, or the referent for a reference payload. Valid
     *         while the storage lives.
     * @pre has_ok()
     */
    constexpr decltype(auto) take_ok() &&
    {
        if constexpr (std::is_lvalue_reference_v<T>) {
            return **m_ok;
        } else {
            return compat::move(*m_ok);
        }
    }

    /**
     * @brief The Err payload of a void branch, for consumption.
     *
     * @return An empty void_value.
     */
    constexpr void_value take_err() && noexcept
    {
        return {};
    }
};

/**
 * @brief Storage of a Result<void, E>: an optional E, empty for Ok, using E's niche if it has one.
 */
template <typename E>
class result_storage<void, E> {
    static_assert(!std::is_void_v<E>, "Use result_storage<void, void>.");

    using stored = stored_type_t<E>;
    storage::optional<stored, niche_policy_t<E>> m_err;  // the error, empty for Ok

public:
    /**
     * @brief Creates an Ok storage.
     */
    constexpr explicit result_storage(wrapper::Ok<void>) noexcept
    {
    }

    /**
     * @brief Creates an Err storage.
     *
     * @param err Wrapper to take the payload from.
     */
    template <typename G, std::enable_if_t<resolve_plan<E, G>::legal, int> = 0>
    constexpr explicit result_storage(wrapper::Err<G> &&err)
        : m_err(compat::in_place, storable<E>(take_payload(compat::move(err))))
    {
        CPP_RESULT_ASSERT(
            m_err.has_value() && "Err value equals the reserved empty representation.");
    }

    /**
     * @brief Copyable and movable whenever the payloads are.
     */
    result_storage(const result_storage &) = default;
    result_storage(result_storage &&) noexcept = default;
    result_storage &operator=(const result_storage &) = default;
    result_storage &operator=(result_storage &&) noexcept = default;

    /**
     * @brief Whether the Ok branch is active.
     *
     * @return true for Ok.
     */
    [[nodiscard]] constexpr bool has_ok() const noexcept
    {
        return !m_err.has_value();
    }

    /**
     * @brief Whether the Err branch is active.
     *
     * @return true for Err.
     */
    [[nodiscard]] constexpr bool has_err() const noexcept
    {
        return m_err.has_value();
    }

    /**
     * @brief The Ok payload of a void branch.
     *
     * @return An empty void_value.
     */
    constexpr void_value ok_ref() const noexcept
    {
        return {};
    }

    /**
     * @brief The Err payload.
     *
     * @return Reference to it, or the referent for a reference payload.
     * @pre has_err()
     */
    constexpr decltype(auto) err_ref() &
    {
        if constexpr (std::is_lvalue_reference_v<E>) {
            return **m_err;
        } else {
            return (*m_err);
        }
    }

    /**
     * @brief The Err payload of a const storage.
     *
     * @return Const reference to it, or the referent for a reference payload.
     * @pre has_err()
     */
    constexpr decltype(auto) err_ref() const &
    {
        if constexpr (std::is_lvalue_reference_v<E>) {
            return **m_err;
        } else {
            return static_cast<const E &>(*m_err);
        }
    }

    /**
     * @brief The Ok payload of a void branch, for consumption.
     *
     * @return An empty void_value.
     */
    constexpr void_value take_ok() && noexcept
    {
        return {};
    }

    /**
     * @brief The Err payload, for consumption.
     *
     * @return Rvalue reference into the storage, or the referent for a reference payload. Valid
     *         while the storage lives.
     * @pre has_err()
     */
    constexpr decltype(auto) take_err() &&
    {
        if constexpr (std::is_lvalue_reference_v<E>) {
            return **m_err;
        } else {
            return compat::move(*m_err);
        }
    }
};

/**
 * @brief Storage of a Result<void, void>: just the branch flag.
 */
template <>
class result_storage<void, void> {
    bool m_ok;  // which member of m_data is alive

public:
    /**
     * @brief Creates an Ok storage.
     */
    constexpr explicit result_storage(wrapper::Ok<void>) noexcept
        : m_ok(true)
    {
    }

    /**
     * @brief Creates an Err storage.
     */
    constexpr explicit result_storage(wrapper::Err<void>) noexcept
        : m_ok(false)
    {
    }

    /**
     * @brief Copyable and movable whenever the payloads are.
     */
    result_storage(const result_storage &) = default;
    result_storage(result_storage &&) noexcept = default;
    result_storage &operator=(const result_storage &) = default;
    result_storage &operator=(result_storage &&) noexcept = default;

    /**
     * @brief Whether the Ok branch is active.
     *
     * @return true for Ok.
     */
    [[nodiscard]] constexpr bool has_ok() const noexcept
    {
        return m_ok;
    }

    /**
     * @brief Whether the Err branch is active.
     *
     * @return true for Err.
     */
    [[nodiscard]] constexpr bool has_err() const noexcept
    {
        return !m_ok;
    }

    /**
     * @brief The Ok payload of a void branch.
     *
     * @return An empty void_value.
     */
    constexpr void_value ok_ref() const noexcept
    {
        return {};
    }

    /**
     * @brief The Err payload of a void branch.
     *
     * @return An empty void_value.
     */
    constexpr void_value err_ref() const noexcept
    {
        return {};
    }

    /**
     * @brief The Ok payload of a void branch, for consumption.
     *
     * @return An empty void_value.
     */
    constexpr void_value take_ok() && noexcept
    {
        return {};
    }

    /**
     * @brief The Err payload of a void branch, for consumption.
     *
     * @return An empty void_value.
     */
    constexpr void_value take_err() && noexcept
    {
        return {};
    }
};

// =================================================================================================
// Caller error location
// =================================================================================================

/**
 * @brief Call site of a checked accessor, reported when the access fails.
 *
 * The defaults capture the caller's file and function through __builtin_FILE() and
 * __builtin_FUNCTION().
 */
struct caller {
    const char *file;      // source file of the call
    const char *function;  // function the call is in

    /**
     * @brief Captures the call site.
     *
     * @param file_name Source file, the caller's by default.
     * @param function_name Function, the caller's by default.
     */
    constexpr caller(
        const char *file_name = __builtin_FILE(),
        const char *function_name = __builtin_FUNCTION()) noexcept
        : file(file_name),
          function(function_name)
    {
    }
};

}  // namespace detail

// =================================================================================================
// One public Result implementation
// =================================================================================================

/**
 * @brief Holds either a value of type T (Ok) or an error of type E (Err).
 *
 * Built implicitly from Ok(value) or Err(error). T and E may each be an object type, an lvalue
 * reference or void; rvalue references are rejected. The layout is chosen per pair of types: a
 * payload with a spare representation (bool, floating point, pointers, references, scoped enums)
 * carries the branch in it when the other side is void, two lvalue references share one pointer
 * word, and everything else is a union plus a flag.
 *
 * Borrowing accessors (unwrap_ref(), unwrap_err_ref()) work on lvalues only. Consuming accessors
 * and the combinators are rvalue qualified: call them on a temporary or after std::move().
 *
 * @tparam T Ok payload: an object type, an lvalue reference or void.
 * @tparam E Err payload: an object type, an lvalue reference or void.
 */
template <typename T, typename E>
class [[nodiscard]] Result : private detail::result_storage<T, E> {
    static_assert(!std::is_rvalue_reference_v<T>, "Result<T&&, E> is not supported.");
    static_assert(!std::is_rvalue_reference_v<E>, "Result<T, E&&> is not supported.");

    using storage = detail::result_storage<T, E>;

    /**
     * @brief The storage base.
     *
     * @return *this as the storage base.
     */
    constexpr storage &storage_ref() & noexcept
    {
        return static_cast<storage &>(*this);
    }

    /**
     * @brief The storage base of a const Result.
     *
     * @return *this as the const storage base.
     */
    constexpr const storage &storage_ref() const & noexcept
    {
        return static_cast<const storage &>(*this);
    }

    /**
     * @brief The storage base of a Result being consumed.
     *
     * @return *this as an rvalue storage base.
     */
    constexpr storage &&storage_ref() && noexcept
    {
        return static_cast<storage &&>(*this);
    }

public:
    /**
     * @brief The Ok and Err payload types.
     */
    using ok_type = T;
    using err_type = E;

    /**
     * @brief Creates an Ok Result. Implicit, so Ok(value) converts wherever a Result is expected.
     *
     * The payload converts to T when T is constructible from it, or binds when T is an lvalue
     * reference that can refer to it without a temporary, without dropping const and without a
     * downcast. A conversion that would dangle is rejected at compile time.
     *
     * @tparam U Payload type of the wrapper.
     * @param ok Wrapper to take the payload from. Consumed: an lvalue wrapper must be moved in.
     */
    template <typename U, std::enable_if_t<detail::resolve_plan<T, U>::legal, int> = 0>
    constexpr Result(wrapper::Ok<U> &&ok)
        : storage(compat::move(ok))
    {
    }

    /**
     * @brief Creates an Err Result. Implicit, so Err(error) converts wherever a Result is expected.
     *
     * The payload converts to E when E is constructible from it, or binds when E is an lvalue
     * reference that can refer to it without a temporary, without dropping const and without a
     * downcast. A conversion that would dangle is rejected at compile time.
     *
     * @tparam G Payload type of the wrapper.
     * @param err Wrapper to take the payload from. Consumed: an lvalue wrapper must be moved in.
     */
    template <typename G, std::enable_if_t<detail::resolve_plan<E, G>::legal, int> = 0>
    constexpr Result(wrapper::Err<G> &&err)
        : storage(compat::move(err))
    {
    }

    /**
     * @brief Copyable and movable whenever both payloads are. Moving moves the payload; the source
     *        keeps its branch.
     */
    Result(const Result &) = default;
    Result(Result &&) noexcept(std::is_nothrow_move_constructible_v<storage>) = default;
    Result &operator=(const Result &) = default;
    Result &operator=(Result &&) noexcept(std::is_nothrow_move_assignable_v<storage>) = default;

    ~Result() = default;

    // =============================================================================================
    // State
    // =============================================================================================

    /**
     * @brief Whether the Result holds a value.
     *
     * @return true for Ok.
     */
    [[nodiscard]] constexpr bool is_ok() const noexcept
    {
        return storage_ref().has_ok();
    }

    /**
     * @brief Whether the Result holds an error.
     *
     * @return true for Err.
     */
    [[nodiscard]] constexpr bool is_err() const noexcept
    {
        return storage_ref().has_err();
    }

    // =============================================================================================
    // Borrowing access
    // =============================================================================================

    /**
     * @brief Borrows the Ok payload.
     *
     * @param _loc Call site, captured by default and reported if the access fails.
     * @return Reference to the payload, or the referent if T is a reference.
     * @pre is_ok(), otherwise CPP_RESULT_ERROR is raised.
     */
    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) unwrap_ref(detail::caller _loc = {}) &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(
                _loc.file,
                _loc.function,
                "Tried to unwrap_ref a Result containing an error");

        return storage_ref().ok_ref();
    }

    /**
     * @brief Borrows the Ok payload of a const Result.
     *
     * @param _loc Call site, captured by default and reported if the access fails.
     * @return Const reference to the payload, or the referent itself if T is a reference (constness
     *         is shallow).
     * @pre is_ok(), otherwise CPP_RESULT_ERROR is raised.
     */
    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) unwrap_ref(detail::caller _loc = {}) const &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(
                _loc.file,
                _loc.function,
                "Tried to unwrap_ref a Result containing an error");

        return storage_ref().ok_ref();
    }

    /**
     * @brief Not callable on a temporary: the reference would dangle as soon as it is bound.
     *        Consume the temporary with unwrap() instead, which returns by value.
     */
    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    void unwrap_ref(detail::caller = {}) && = delete;

    /**
     * @brief Not callable on a const temporary, for the same reason.
     */
    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    void unwrap_ref(detail::caller = {}) const && = delete;

    /**
     * @brief Not callable on a temporary: the reference would dangle as soon as it is bound.
     *        Consume the temporary with unwrap_err() instead, which returns by value.
     */
    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    void unwrap_err_ref(detail::caller = {}) && = delete;

    /**
     * @brief Not callable on a const temporary, for the same reason.
     */
    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    void unwrap_err_ref(detail::caller = {}) const && = delete;

    /**
     * @brief Borrows the Err payload.
     *
     * @param _loc Call site, captured by default and reported if the access fails.
     * @return Reference to the error, or the referent if E is a reference.
     * @pre is_err(), otherwise CPP_RESULT_ERROR is raised.
     */
    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    constexpr decltype(auto) unwrap_err_ref(detail::caller _loc = {}) &
    {
        if (!is_err())
            CPP_RESULT_ERROR(_loc.file, _loc.function, "Tried to unwrap_err_ref an Ok Result");

        return storage_ref().err_ref();
    }

    /**
     * @brief Borrows the Err payload of a const Result.
     *
     * @param _loc Call site, captured by default and reported if the access fails.
     * @return Const reference to the error, or the referent itself if E is a reference.
     * @pre is_err(), otherwise CPP_RESULT_ERROR is raised.
     */
    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    constexpr decltype(auto) unwrap_err_ref(detail::caller _loc = {}) const &
    {
        if (!is_err())
            CPP_RESULT_ERROR(_loc.file, _loc.function, "Tried to unwrap_err_ref an Ok Result");

        return storage_ref().err_ref();
    }

    // =============================================================================================
    // Consuming access
    // =============================================================================================

    /**
     * @brief Checks that a Result<void, E> holds a value.
     *
     * @param _loc Call site, captured by default and reported if the access fails.
     * @pre is_ok(), otherwise CPP_RESULT_ERROR is raised.
     */
    template <typename U = T, std::enable_if_t<std::is_void_v<U>, int> = 0>
    constexpr void unwrap(detail::caller _loc = {}) const &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(
                _loc.file,
                _loc.function,
                "Tried to unwrap a Result containing an error");
    }

    /**
     * @brief Does nothing: the unchecked counterpart of unwrap() for a Result<void, E>.
     *
     * @param _loc Unused; keeps the signature in step with the checked accessor.
     * @pre is_ok(). Not checked.
     */
    template <typename U = T, std::enable_if_t<std::is_void_v<U>, int> = 0>
    constexpr void unwrap_unchecked([[maybe_unused]] detail::caller _loc = {}) const & noexcept
    {
    }

    /**
     * @brief Checks that a Result<T, void> holds an error.
     *
     * @param _loc Call site, captured by default and reported if the access fails.
     * @pre is_err(), otherwise CPP_RESULT_ERROR is raised.
     */
    template <typename G = E, std::enable_if_t<std::is_void_v<G>, int> = 0>
    constexpr void unwrap_err(detail::caller _loc = {}) const &
    {
        if (!is_err())
            CPP_RESULT_ERROR(_loc.file, _loc.function, "Tried to unwrap_err an Ok Result");
    }

    /**
     * @brief Does nothing: the unchecked counterpart of unwrap_err() for a Result<T, void>.
     *
     * @param _loc Unused; keeps the signature in step with the checked accessor.
     * @pre is_err(). Not checked.
     */
    template <typename G = E, std::enable_if_t<std::is_void_v<G>, int> = 0>
    constexpr void unwrap_err_unchecked([[maybe_unused]] detail::caller _loc = {}) const & noexcept
    {
    }

    /**
     * @brief Borrows the Ok payload of an lvalue Result, like unwrap_ref().
     *
     * @param _loc Call site, captured by default and reported if the access fails.
     * @return Reference to the payload, or the referent if T is a reference.
     * @pre is_ok(), otherwise CPP_RESULT_ERROR is raised.
     */
    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) unwrap(detail::caller _loc = {}) &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(
                _loc.file,
                _loc.function,
                "Tried to unwrap a Result containing an error");

        return storage_ref().ok_ref();
    }

    /**
     * @brief Borrows the Ok payload of a const lvalue Result, like unwrap_ref().
     *
     * @param _loc Call site, captured by default and reported if the access fails.
     * @return Const reference to the payload, or the referent if T is a reference.
     * @pre is_ok(), otherwise CPP_RESULT_ERROR is raised.
     */
    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) unwrap(detail::caller _loc = {}) const &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(
                _loc.file,
                _loc.function,
                "Tried to unwrap a Result containing an error");

        return storage_ref().ok_ref();
    }

    /**
     * @brief Takes the Ok payload out of a Result being consumed.
     *
     * @param _loc Call site, captured by default and reported if the access fails.
     * @return The payload by value, moved out once; the referent if T is a reference; nothing for a
     *         void T.
     * @pre is_ok(), otherwise CPP_RESULT_ERROR is raised.
     */
    constexpr T unwrap(detail::caller _loc = {}) &&
    {
        if (!is_ok())
            CPP_RESULT_ERROR(
                _loc.file,
                _loc.function,
                "Tried to unwrap a Result containing an error");

        if constexpr (!std::is_void_v<T>)
            return compat::move(*this).storage_ref().take_ok();
    }

    /**
     * @brief Borrows the Ok payload without checking the branch.
     *
     * @param _loc Unused; keeps the signature in step with the checked accessor.
     * @return Reference to the payload, or the referent if T is a reference.
     * @pre is_ok(). Not checked: reading an Err this way is undefined behaviour.
     */
    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) unwrap_unchecked([[maybe_unused]] detail::caller _loc = {}) & noexcept
    {
        return storage_ref().ok_ref();
    }

    /**
     * @brief Borrows the Ok payload of a const Result without checking the branch.
     *
     * @param _loc Unused; keeps the signature in step with the checked accessor.
     * @return Const reference to the payload, or the referent if T is a reference.
     * @pre is_ok(). Not checked: reading an Err this way is undefined behaviour.
     */
    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) unwrap_unchecked(
        [[maybe_unused]] detail::caller _loc = {}) const & noexcept
    {
        return storage_ref().ok_ref();
    }

    /**
     * @brief Takes the Ok payload out of a Result being consumed, without checking the branch.
     *
     * @param _loc Unused; keeps the signature in step with the checked accessor.
     * @return The payload by value, moved out once; the referent if T is a reference.
     * @pre is_ok(). Not checked: reading an Err this way is undefined behaviour.
     */
    constexpr T unwrap_unchecked([[maybe_unused]] detail::caller _loc = {}) &&
    {
        if constexpr (!std::is_void_v<T>)
            return compat::move(*this).storage_ref().take_ok();
    }

    /**
     * @brief Borrows the Err payload of an lvalue Result, like unwrap_err_ref().
     *
     * @param _loc Call site, captured by default and reported if the access fails.
     * @return Reference to the error, or the referent if E is a reference.
     * @pre is_err(), otherwise CPP_RESULT_ERROR is raised.
     */
    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    constexpr decltype(auto) unwrap_err(detail::caller _loc = {}) &
    {
        if (!is_err())
            CPP_RESULT_ERROR(_loc.file, _loc.function, "Tried to unwrap_err an Ok Result");

        return storage_ref().err_ref();
    }

    /**
     * @brief Borrows the Err payload of a const lvalue Result, like unwrap_err_ref().
     *
     * @param _loc Call site, captured by default and reported if the access fails.
     * @return Const reference to the error, or the referent if E is a reference.
     * @pre is_err(), otherwise CPP_RESULT_ERROR is raised.
     */
    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    constexpr decltype(auto) unwrap_err(detail::caller _loc = {}) const &
    {
        if (!is_err())
            CPP_RESULT_ERROR(_loc.file, _loc.function, "Tried to unwrap_err an Ok Result");

        return storage_ref().err_ref();
    }

    /**
     * @brief Takes the Err payload out of a Result being consumed.
     *
     * @param _loc Call site, captured by default and reported if the access fails.
     * @return The error by value, moved out once; the referent if E is a reference; nothing for a
     *         void E.
     * @pre is_err(), otherwise CPP_RESULT_ERROR is raised.
     */
    constexpr E unwrap_err(detail::caller _loc = {}) &&
    {
        if (!is_err())
            CPP_RESULT_ERROR(_loc.file, _loc.function, "Tried to unwrap_err an Ok Result");

        if constexpr (!std::is_void_v<E>)
            return compat::move(*this).storage_ref().take_err();
    }

    /**
     * @brief Borrows the Err payload without checking the branch.
     *
     * @param _loc Unused; keeps the signature in step with the checked accessor.
     * @return Reference to the error, or the referent if E is a reference.
     * @pre is_err(). Not checked: reading an Ok this way is undefined behaviour.
     */
    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    constexpr decltype(auto) unwrap_err_unchecked(
        [[maybe_unused]] detail::caller _loc = {}) & noexcept
    {
        return storage_ref().err_ref();
    }

    /**
     * @brief Borrows the Err payload of a const Result without checking the branch.
     *
     * @param _loc Unused; keeps the signature in step with the checked accessor.
     * @return Const reference to the error, or the referent if E is a reference.
     * @pre is_err(). Not checked: reading an Ok this way is undefined behaviour.
     */
    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    constexpr decltype(auto) unwrap_err_unchecked(
        [[maybe_unused]] detail::caller _loc = {}) const & noexcept
    {
        return storage_ref().err_ref();
    }

    /**
     * @brief Takes the Err payload out of a Result being consumed, without checking the branch.
     *
     * @param _loc Unused; keeps the signature in step with the checked accessor.
     * @return The error by value, moved out once; the referent if E is a reference.
     * @pre is_err(). Not checked: reading an Ok this way is undefined behaviour.
     */
    constexpr E unwrap_err_unchecked([[maybe_unused]] detail::caller _loc = {}) &&
    {
        if constexpr (!std::is_void_v<E>)
            return compat::move(*this).storage_ref().take_err();
    }

    /**
     * @brief The Ok payload, or a fallback for an Err.
     *
     * @tparam U Fallback type, convertible to T.
     * @param fallback Returned, converted to T, for an Err.
     * @return A copy of the payload, or the converted fallback.
     */
    template <
        typename U,
        std::enable_if_t<!std::is_void_v<T> && std::is_constructible_v<T, U &&>, int> = 0>
    constexpr T unwrap_or(U &&fallback) const &
    {
        return is_err() ? static_cast<T>(compat::forward<U>(fallback))
                        : detail::resolve_expression<T>(storage_ref().ok_ref());
    }

    /**
     * @brief The Ok payload moved out of a Result being consumed, or a fallback for an Err.
     *
     * @tparam U Fallback type, convertible to T.
     * @param fallback Returned, converted to T, for an Err.
     * @return The payload, moved out once, or the converted fallback.
     */
    template <
        typename U,
        std::enable_if_t<!std::is_void_v<T> && std::is_constructible_v<T, U &&>, int> = 0>
    constexpr T unwrap_or(U &&fallback) &&
    {
        return is_err()
                   ? static_cast<T>(compat::forward<U>(fallback))
                   : detail::resolve_expression<T>(compat::move(*this).storage_ref().take_ok());
    }

    /**
     * @brief The Ok payload, or a value-initialized T for an Err.
     *
     * @tparam U T itself. Disables the function for references, void and types that are not default
     *           constructible.
     * @return A copy of the payload, or T{}.
     */
    template <
        typename U = T,
        std::enable_if_t<
            !std::is_void_v<U> && !std::is_reference_v<U> && std::is_default_constructible_v<U>,
            int> = 0>
    constexpr U unwrap_or_default() const &
    {
        return is_err() ? U{}  //
                        : detail::resolve_expression<U>(storage_ref().ok_ref());
    }

    /**
     * @brief The Ok payload moved out of a Result being consumed, or a value-initialized T for an
     *        Err.
     *
     * @tparam U T itself. Disables the function for references, void and types that are not default
     *           constructible.
     * @return The payload, moved out once, or T{}.
     */
    template <
        typename U = T,
        std::enable_if_t<
            !std::is_void_v<U> && !std::is_reference_v<U> && std::is_default_constructible_v<U>,
            int> = 0>
    constexpr U unwrap_or_default() &&
    {
        return is_err()
                   ? U{}  //
                   : detail::resolve_expression<U>(compat::move(*this).storage_ref().take_ok());
    }

#if CPP_RESULT_HAS_EXCEPTIONS
    /**
     * @brief The Ok payload, or throws the error. Hosted builds with exceptions only.
     *
     * E must derive from std::exception and is thrown as its own type; a reference E is rejected. A
     * Result<T, void> throws bad_result_access.
     *
     * @return Reference to the payload; nothing for a void T.
     */
    constexpr decltype(auto) unwrap_or_throw() &
    {
        if (is_ok()) {
            if constexpr (std::is_void_v<T>) {
                return;
            } else {
                return storage_ref().ok_ref();
            }
        }

        if constexpr (std::is_void_v<E>) {
            throw bad_result_access{};
        } else {
            static_assert(
                !std::is_lvalue_reference_v<E>,
                "unwrap_or_throw() is disabled for Result<T, E&>.");
            static_assert(
                std::is_base_of_v<std::exception, std::remove_reference_t<E>>,
                "unwrap_or_throw() requires E to derive from std::exception.");

            throw storage_ref().err_ref();
        }
    }

    /**
     * @brief The Ok payload of a const Result, or throws the error. Hosted builds with exceptions
     *        only.
     *
     * E must derive from std::exception and is thrown as its own type; a reference E is rejected. A
     * Result<T, void> throws bad_result_access.
     *
     * @return Const reference to the payload; nothing for a void T.
     */
    constexpr decltype(auto) unwrap_or_throw() const &
    {
        if (is_ok()) {
            if constexpr (std::is_void_v<T>) {
                return;
            } else {
                return storage_ref().ok_ref();
            }
        }

        if constexpr (std::is_void_v<E>) {
            throw bad_result_access{};
        } else {
            static_assert(
                !std::is_lvalue_reference_v<E>,
                "unwrap_or_throw() is disabled for Result<T, E&>.");
            static_assert(
                std::is_base_of_v<std::exception, std::remove_reference_t<E>>,
                "unwrap_or_throw() requires E to derive from std::exception.");

            throw storage_ref().err_ref();
        }
    }

    /**
     * @brief The Ok payload moved out of a Result being consumed, or throws the error. Hosted
     *        builds with exceptions only.
     *
     * E must derive from std::exception and is thrown as its own type, moved out; a reference E is
     * rejected. A Result<T, void> throws bad_result_access.
     *
     * @return The payload by value, moved out once; nothing for a void T.
     */
    constexpr T unwrap_or_throw() &&
    {
        if (is_ok()) {
            if constexpr (std::is_void_v<T>) {
                return;
            } else {
                return compat::move(*this).storage_ref().take_ok();
            }
        }

        if constexpr (std::is_void_v<E>) {
            throw bad_result_access{};
        } else {
            static_assert(
                !std::is_lvalue_reference_v<E>,
                "unwrap_or_throw() is disabled for Result<T, E&>.");
            static_assert(
                std::is_base_of_v<std::exception, std::remove_reference_t<E>>,
                "unwrap_or_throw() requires E to derive from std::exception.");

            throw compat::move(*this).storage_ref().take_err();
        }
    }
#endif

    /**
     * @brief Checks that a Result<void, E> holds a value, reporting message otherwise.
     *
     * @tparam Message Message type, passed to CPP_RESULT_ERROR as is.
     * @param message Reported if the Result is an Err.
     * @param _loc Call site, captured by default and reported with message.
     * @pre is_ok(), otherwise CPP_RESULT_ERROR is raised with message.
     */
    template <typename Message, typename U = T, std::enable_if_t<std::is_void_v<U>, int> = 0>
    constexpr void expect(const Message &message, detail::caller _loc = {}) const &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function, message);
    }

    /**
     * @brief Borrows the Ok payload, reporting message if the Result is an Err.
     *
     * @tparam Message Message type, passed to CPP_RESULT_ERROR as is.
     * @param message Reported if the Result is an Err.
     * @param _loc Call site, captured by default and reported with message.
     * @return Reference to the payload, or the referent if T is a reference.
     * @pre is_ok(), otherwise CPP_RESULT_ERROR is raised with message.
     */
    template <typename Message, typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) expect(const Message &message, detail::caller _loc = {}) &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function, message);

        return storage_ref().ok_ref();
    }

    /**
     * @brief Borrows the Ok payload of a const Result, reporting message if the Result is an Err.
     *
     * @tparam Message Message type, passed to CPP_RESULT_ERROR as is.
     * @param message Reported if the Result is an Err.
     * @param _loc Call site, captured by default and reported with message.
     * @return Const reference to the payload, or the referent if T is a reference.
     * @pre is_ok(), otherwise CPP_RESULT_ERROR is raised with message.
     */
    template <typename Message, typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) expect(const Message &message, detail::caller _loc = {}) const &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function, message);

        return storage_ref().ok_ref();
    }

    /**
     * @brief Takes the Ok payload out of a Result being consumed, reporting message if it is an
     *        Err.
     *
     * @tparam Message Message type, passed to CPP_RESULT_ERROR as is.
     * @param message Reported if the Result is an Err.
     * @param _loc Call site, captured by default and reported with message.
     * @return The payload by value, moved out once; the referent if T is a reference; nothing for a
     *         void T.
     * @pre is_ok(), otherwise CPP_RESULT_ERROR is raised with message.
     */
    template <typename Message>
    constexpr T expect(const Message &message, detail::caller _loc = {}) &&
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function, message);

        if constexpr (!std::is_void_v<T>)
            return compat::move(*this).storage_ref().take_ok();
    }

    // =============================================================================================
    // Combinators
    // =============================================================================================

    /**
     * @brief Transforms the Ok payload, keeping an Err as it is.
     *
     * fn receives the payload as an rvalue reference into this Result (the referent for a reference
     * payload, nothing for a void one). A by-value result is constructed directly in the new
     * Result, without a temporary or a move, so map can produce types that cannot be moved. A
     * reference result is kept only when the payload is itself a reference; a reference into a
     * value payload would dangle once this Result is gone, so it is copied into a value.
     *
     * @tparam Fn Callable taking the Ok payload.
     * @param fn Called once if the Result is Ok, never otherwise.
     * @return A Result<U, E>, where U is what fn returns (void if it returns nothing). An Err is
     *         moved over once.
     */
    template <
        typename Fn, typename Call = detail::ok_invoke_plan<T, storage, Fn &&>,
        std::enable_if_t<Call::legal, int> = 0>
    [[nodiscard]] constexpr auto map(Fn &&fn) &&
    {
        using RawReturn = typename Call::result_type;
        using NewOk = detail::map_output_t<RawReturn, T>;
        using Output = Result<NewOk, E>;
        using PropagateErr = detail::err_propagation_plan<E, E, storage>;

        static_assert(PropagateErr::legal, "map cannot propagate this Result's Err branch.");

        if constexpr (PropagateErr::legal) {
            if (is_err())
                return PropagateErr::template apply<Output>(compat::move(*this).storage_ref());
        }

        if constexpr (std::is_void_v<RawReturn>) {
            Call::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn));
            return Output(Ok());
        } else if constexpr (detail::constructs_in_place_v<RawReturn, NewOk>) {
            return Output(
                detail::forward_ok(
                    detail::deferred_call<Call, storage, Fn &&>{
                        compat::move(*this).storage_ref(),
                        compat::forward<Fn>(fn)}));
        } else {
            decltype(auto) transformed =
                Call::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn));

            return Output(detail::forward_ok(compat::forward<decltype(transformed)>(transformed)));
        }
    }

    /**
     * @brief Transforms the Err payload, keeping an Ok as it is.
     *
     * fn receives the error as an rvalue reference into this Result (the referent for a reference
     * payload, nothing for a void one). A by-value result is constructed directly in the new
     * Result, without a temporary or a move. A reference result is kept only when the error is
     * itself a reference.
     *
     * @tparam Fn Callable taking the Err payload.
     * @param fn Called once if the Result is an Err, never otherwise.
     * @return A Result<T, G>, where G is what fn returns (void if it returns nothing). An Ok is
     *         moved over once.
     */
    template <
        typename Fn, typename Call = detail::err_invoke_plan<E, storage, Fn &&>,
        std::enable_if_t<Call::legal, int> = 0>
    [[nodiscard]] constexpr auto map_err(Fn &&fn) &&
    {
        using RawReturn = typename Call::result_type;
        using NewErr = detail::map_output_t<RawReturn, E>;
        using Output = Result<T, NewErr>;
        using PropagateOk = detail::ok_propagation_plan<T, T, storage>;

        static_assert(PropagateOk::legal, "map_err cannot propagate this Result's Ok branch.");

        if constexpr (PropagateOk::legal) {
            if (is_ok())
                return PropagateOk::template apply<Output>(compat::move(*this).storage_ref());
        }

        if constexpr (std::is_void_v<RawReturn>) {
            Call::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn));
            return Output(Err());
        } else if constexpr (detail::constructs_in_place_v<RawReturn, NewErr>) {
            return Output(
                detail::forward_err(
                    detail::deferred_call<Call, storage, Fn &&>{
                        compat::move(*this).storage_ref(),
                        compat::forward<Fn>(fn)}));
        } else {
            decltype(auto) transformed =
                Call::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn));

            return Output(detail::forward_err(compat::forward<decltype(transformed)>(transformed)));
        }
    }

    /**
     * @brief Transforms the Ok payload, or returns a fallback for an Err.
     *
     * @tparam Fn Callable taking the Ok payload and returning a value.
     * @tparam Fallback Fallback type, convertible to what fn returns.
     * @param fn Called once if the Result is Ok, never otherwise.
     * @param fallback Returned, converted, for an Err.
     * @return What fn returns, or the converted fallback. A by-value result of fn is returned
     *         without a temporary.
     */
    template <
        typename Fn, typename Fallback, typename Call = detail::ok_invoke_plan<T, storage, Fn &&>,
        std::enable_if_t<Call::legal, int> = 0>
    [[nodiscard]] constexpr decltype(auto) map_or(Fn &&fn, Fallback &&fallback) &&
    {
        using RawReturn = typename Call::result_type;

        static_assert(
            !std::is_void_v<RawReturn>,
            "map_or requires a value-returning callback. Use map_or_else for void.");

        if constexpr (!std::is_void_v<RawReturn>) {
            using Output = detail::map_output_t<RawReturn, T>;
            using FallbackSource = detail::captured_type_t<Fallback &&>;

            static_assert(
                detail::resolve_plan<Output, FallbackSource>::legal,
                "map_or fallback cannot be safely resolved to the callback output type.");

            if (is_ok()) {
                if constexpr (detail::constructs_in_place_v<RawReturn, Output>) {
                    // The call's prvalue is the return value: no local, no move.
                    return Call::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn));
                } else {
                    decltype(auto) transformed =
                        Call::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn));
                    return detail::resolve_expression<Output>(
                        compat::forward<decltype(transformed)>(transformed));
                }
            }

            return detail::resolve_expression<Output>(compat::forward<Fallback>(fallback));
        }
    }

    /**
     * @brief Transforms whichever payload is active into one result.
     *
     * @tparam Fn Callable taking the Ok payload.
     * @tparam FnOther Callable taking the Err payload.
     * @param fn Called once if the Result is Ok.
     * @param other Called once if the Result is an Err.
     * @return The common type of both callbacks' results, or nothing if both return void.
     */
    template <
        typename Fn, typename FnOther, typename OkCall = detail::ok_invoke_plan<T, storage, Fn &&>,
        typename ErrCall = detail::err_invoke_plan<E, storage, FnOther &&>,
        std::enable_if_t<OkCall::legal && ErrCall::legal, int> = 0>
    [[nodiscard]] constexpr auto map_or_else(Fn &&fn, FnOther &&other) &&
    {
        using OkRet = typename OkCall::result_type;
        using ErrRet = typename ErrCall::result_type;
        using Common = detail::common_value_plan<OkRet, ErrRet>;

        static_assert(
            Common::legal,
            "map_or_else callbacks must both return void or have a common value type.");

        if constexpr (std::is_void_v<OkRet> && std::is_void_v<ErrRet>) {
            if (is_ok()) {
                OkCall::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn));
            } else {
                ErrCall::apply(compat::move(*this).storage_ref(), compat::forward<FnOther>(other));
            }
        } else {
            using Output = typename Common::type;

            if (is_ok())
                return Output(
                    OkCall::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn)));

            return Output(
                ErrCall::apply(compat::move(*this).storage_ref(), compat::forward<FnOther>(other)));
        }
    }

    /**
     * @brief Continues with another fallible step on the Ok payload, keeping an Err as it is.
     *
     * @tparam Fn Callable taking the Ok payload and returning a Result by value.
     * @param fn Called once if the Result is Ok, never otherwise.
     * @return What fn returns. An Err is moved into that Result type once; its error type must be
     *         able to hold this Result's error.
     */
    template <
        typename Fn, typename Call = detail::ok_invoke_plan<T, storage, Fn &&>,
        std::enable_if_t<Call::legal, int> = 0>
    [[nodiscard]] constexpr auto and_then(Fn &&fn) &&
    {
        using RawOutput = typename Call::invoke_type;
        using Output = detail::remove_cvref_t<RawOutput>;

        if constexpr (!detail::is_result_v<Output>) {
            static_assert(detail::is_result_v<Output>, "and_then callback must return a Result.");
        } else {
            static_assert(
                !std::is_reference_v<RawOutput>,
                "and_then callback must return its Result by value.");

            using OutputError = detail::result_err_t<Output>;
            using PropagateErr = detail::err_propagation_plan<E, OutputError, storage>;

            static_assert(
                PropagateErr::legal,
                "The source Err branch cannot be propagated into the and_then output.");

            if constexpr (PropagateErr::legal) {
                if (is_err())
                    return PropagateErr::template apply<Output>(compat::move(*this).storage_ref());
            }

            return Output(Call::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn)));
        }
    }

    /**
     * @brief Recovers from an Err with another fallible step, keeping an Ok as it is.
     *
     * @tparam Fn Callable taking the Err payload and returning a Result by value.
     * @param fn Called once if the Result is an Err, never otherwise.
     * @return What fn returns. An Ok is moved into that Result type once; its value type must be
     *         able to hold this Result's value.
     */
    template <
        typename Fn, typename Call = detail::err_invoke_plan<E, storage, Fn &&>,
        std::enable_if_t<Call::legal, int> = 0>
    [[nodiscard]] constexpr auto or_else(Fn &&fn) &&
    {
        using RawOutput = typename Call::invoke_type;
        using Output = detail::remove_cvref_t<RawOutput>;

        if constexpr (!detail::is_result_v<Output>) {
            static_assert(detail::is_result_v<Output>, "or_else callback must return a Result.");
        } else {
            static_assert(
                !std::is_reference_v<RawOutput>,
                "or_else callback must return its Result by value.");

            using OutputOk = detail::result_ok_t<Output>;
            using PropagateOk = detail::ok_propagation_plan<T, OutputOk, storage>;

            static_assert(
                PropagateOk::legal,
                "The source Ok branch cannot be propagated into the or_else output.");

            if constexpr (PropagateOk::legal) {
                if (is_ok())
                    return PropagateOk::template apply<Output>(compat::move(*this).storage_ref());
            }

            return Output(Call::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn)));
        }
    }

    // =============================================================================================
    // Comparisons
    // =============================================================================================

    /**
     * @brief Whether the Result is Ok with a payload equal to the wrapper's.
     *
     * @tparam U Wrapper payload type, comparable with T.
     * @param lhs Result to compare.
     * @param rhs Ok wrapper to compare with.
     * @return true if lhs is Ok and the payloads compare equal; two void payloads are equal.
     */
    template <typename U>
    constexpr friend bool operator==(const Result &lhs, const wrapper::Ok<U> &rhs)
    {
        if (!lhs.is_ok())
            return false;

        if constexpr (std::is_void_v<T> || std::is_void_v<U>) {
            return std::is_void_v<T> && std::is_void_v<U>;
        } else {
            return lhs.storage_ref().ok_ref() == detail::payload_ref(rhs);
        }
    }

    /**
     * @brief Whether the Result is Ok with a payload equal to the wrapper's.
     *
     * @tparam U Wrapper payload type, comparable with T.
     * @param lhs Ok wrapper to compare with.
     * @param rhs Result to compare.
     * @return rhs == lhs.
     */
    template <typename U>
    constexpr friend bool operator==(const wrapper::Ok<U> &lhs, const Result &rhs)
    {
        return rhs == lhs;
    }

    /**
     * @brief Whether the Result is an Err or Ok with a different payload.
     *
     * @tparam U Wrapper payload type, comparable with T.
     * @param lhs Result to compare.
     * @param rhs Ok wrapper to compare with.
     * @return !(lhs == rhs).
     */
    template <typename U>
    constexpr friend bool operator!=(const Result &lhs, const wrapper::Ok<U> &rhs)
    {
        return !(lhs == rhs);
    }

    /**
     * @brief Whether the Result is an Err or Ok with a different payload.
     *
     * @tparam U Wrapper payload type, comparable with T.
     * @param lhs Ok wrapper to compare with.
     * @param rhs Result to compare.
     * @return !(rhs == lhs).
     */
    template <typename U>
    constexpr friend bool operator!=(const wrapper::Ok<U> &lhs, const Result &rhs)
    {
        return !(rhs == lhs);
    }

    /**
     * @brief Whether the Result is an Err with an error equal to the wrapper's.
     *
     * @tparam G Wrapper payload type, comparable with E.
     * @param lhs Result to compare.
     * @param rhs Err wrapper to compare with.
     * @return true if lhs is an Err and the errors compare equal; two void errors are equal.
     */
    template <typename G>
    constexpr friend bool operator==(const Result &lhs, const wrapper::Err<G> &rhs)
    {
        if (!lhs.is_err())
            return false;

        if constexpr (std::is_void_v<E> || std::is_void_v<G>) {
            return std::is_void_v<E> && std::is_void_v<G>;
        } else {
            return lhs.storage_ref().err_ref() == detail::payload_ref(rhs);
        }
    }

    /**
     * @brief Whether the Result is an Err with an error equal to the wrapper's.
     *
     * @tparam G Wrapper payload type, comparable with E.
     * @param lhs Err wrapper to compare with.
     * @param rhs Result to compare.
     * @return rhs == lhs.
     */
    template <typename G>
    constexpr friend bool operator==(const wrapper::Err<G> &lhs, const Result &rhs)
    {
        return rhs == lhs;
    }

    /**
     * @brief Whether the Result is Ok or an Err with a different error.
     *
     * @tparam G Wrapper payload type, comparable with E.
     * @param lhs Result to compare.
     * @param rhs Err wrapper to compare with.
     * @return !(lhs == rhs).
     */
    template <typename G>
    constexpr friend bool operator!=(const Result &lhs, const wrapper::Err<G> &rhs)
    {
        return !(lhs == rhs);
    }

    /**
     * @brief Whether the Result is Ok or an Err with a different error.
     *
     * @tparam G Wrapper payload type, comparable with E.
     * @param lhs Err wrapper to compare with.
     * @param rhs Result to compare.
     * @return !(rhs == lhs).
     */
    template <typename G>
    constexpr friend bool operator!=(const wrapper::Err<G> &lhs, const Result &rhs)
    {
        return !(rhs == lhs);
    }

    /**
     * @brief Whether two Results hold the same branch with equal payloads.
     *
     * @tparam U Other Ok type.
     * @tparam G Other Err type.
     * @param lhs First Result.
     * @param rhs Second Result.
     * @return true if both are Ok with equal payloads, or both are Err with equal errors; void
     *         payloads are equal.
     */
    template <typename U, typename G>
    constexpr friend bool operator==(const Result &lhs, const Result<U, G> &rhs)
    {
        if (lhs.is_ok() != rhs.is_ok())
            return false;

        if (lhs.is_ok()) {
            if constexpr (std::is_void_v<T> || std::is_void_v<U>) {
                return std::is_void_v<T> && std::is_void_v<U>;
            } else {
                return lhs.unwrap_ref() == rhs.unwrap_ref();
            }
        }

        if constexpr (std::is_void_v<E> || std::is_void_v<G>) {
            return std::is_void_v<E> && std::is_void_v<G>;
        } else {
            return lhs.unwrap_err_ref() == rhs.unwrap_err_ref();
        }
    }

    /**
     * @brief Whether two Results differ in branch or payload.
     *
     * @tparam U Other Ok type.
     * @tparam G Other Err type.
     * @param lhs First Result.
     * @param rhs Second Result.
     * @return !(lhs == rhs).
     */
    template <typename U, typename G>
    constexpr friend bool operator!=(const Result &lhs, const Result<U, G> &rhs)
    {
        return !(lhs == rhs);
    }
};

// =================================================================================================
// Error propagation (CPP_RESULT_TRY)
// =================================================================================================

/**
 * @brief What CPP_RESULT_TRY yields for a Result<T&, E>: the referent, as a reference-like holder.
 *
 * A statement expression returns its value by value, so the macro cannot yield a T& itself. The
 * holder carries the referent's address instead and converts to T&, so T &x = CPP_RESULT_TRY(...)
 * and passing it to a T& parameter refer to the original object. auto deduces the holder itself;
 * use get(), operator* or operator-> to reach the referent. There is no assignment operator, so
 * writing through the holder is always explicit.
 *
 * @tparam T Referred-to type, possibly const.
 */
template <typename T>
class try_reference {
    T *m_referent;  // never null

public:
    /**
     * @brief Refers to referent.
     *
     * @param referent Object to refer to.
     */
    constexpr explicit try_reference(T &referent) noexcept
        : m_referent(compat::addressof(referent))
    {
    }

    /**
     * @brief The referent.
     *
     * @return Reference to it.
     */
    [[nodiscard]] constexpr T &get() const noexcept
    {
        return *m_referent;
    }

    /**
     * @brief The referent, so T &x = CPP_RESULT_TRY(...) binds to it.
     *
     * @return Reference to it.
     */
    constexpr operator T &() const noexcept
    {
        return *m_referent;
    }

    /**
     * @brief The referent.
     *
     * @return Reference to it.
     */
    [[nodiscard]] constexpr T &operator*() const noexcept
    {
        return *m_referent;
    }

    /**
     * @brief Member access on the referent.
     *
     * @return Its address.
     */
    [[nodiscard]] constexpr T *operator->() const noexcept
    {
        return m_referent;
    }
};

namespace detail {

/**
 * @brief The error CPP_RESULT_TRY returns from the enclosing function.
 *
 * Refers into the Result being unwrapped, which outlives the return statement, so the enclosing
 * function's Result is initialized from the error directly: moved once for a temporary, copied for
 * a named Result so the caller's object stays intact, bound for a reference error.
 *
 * @tparam R Declared type of the unwrapped Result: an rvalue reference for a temporary, an lvalue
 *           reference for a named Result.
 * @param result The unwrapped Result.
 * @return A wrapper the enclosing function's Result converts from.
 * @pre result.is_err()
 */
template <typename R>
[[nodiscard]] constexpr auto try_error(std::remove_reference_t<R> &result) noexcept
{
    using err_type = typename remove_cvref_t<R>::err_type;

    if constexpr (std::is_void_v<err_type>) {
        return wrapper::Err<void>{};
    } else if constexpr (std::is_lvalue_reference_v<err_type> || std::is_lvalue_reference_v<R>) {
        return forward_err(result.unwrap_err_unchecked());
    } else {
        return forward_err(compat::move(result.unwrap_err_unchecked()));
    }
}

/**
 * @brief The value CPP_RESULT_TRY yields.
 *
 * @tparam R Declared type of the unwrapped Result: an rvalue reference for a temporary, an lvalue
 *           reference for a named Result.
 * @param result The unwrapped Result.
 * @return For a value payload, the payload as an rvalue for a temporary (moved once into the
 *         result of the macro) or as an lvalue for a named Result (copied). For a reference
 *         payload, a try_reference to the referent. Nothing for a void payload.
 * @pre result.is_ok()
 */
template <typename R>
constexpr decltype(auto) try_value(std::remove_reference_t<R> &result) noexcept
{
    using ok_type = typename remove_cvref_t<R>::ok_type;

    if constexpr (std::is_void_v<ok_type>) {
        result.unwrap_unchecked();
    } else if constexpr (std::is_lvalue_reference_v<ok_type>) {
        return try_reference<std::remove_reference_t<ok_type>>(result.unwrap_unchecked());
    } else if constexpr (std::is_lvalue_reference_v<R>) {
        return result.unwrap_unchecked();
    } else {
        return compat::move(result.unwrap_unchecked());
    }
}

}  // namespace detail

CPP_RESULT_NAMESPACE_END

#if defined(__GNUC__) || defined(__clang__)

/**
 * @brief Paste two tokens after expanding them, for unique names from __COUNTER__.
 */
#    define CPP_RESULT_DETAIL_CONCAT_IMPL(a, b) a##b
#    define CPP_RESULT_DETAIL_CONCAT(a, b)      CPP_RESULT_DETAIL_CONCAT_IMPL(a, b)

/**
 * @brief Body of CPP_RESULT_TRY.
 *
 * Evaluates the expression once into a uniquely named variable, so nested uses do not shadow each
 * other, returns its error from the enclosing function, and otherwise yields try_value().
 *
 * @param tmp_ Name of the hidden variable.
 */
#    define CPP_RESULT_DETAIL_TRY(tmp_, ...)                                     \
        __extension__({                                                          \
            auto &&tmp_ = (__VA_ARGS__);                                         \
            static_assert(                                                       \
                CPP_RESULT_ROOT::detail::is_result_v<decltype(tmp_)>,            \
                "CPP_RESULT_TRY needs an expression of Result type.");           \
            if (tmp_.is_err())                                                   \
                return CPP_RESULT_ROOT::detail::try_error<decltype(tmp_)>(tmp_); \
            CPP_RESULT_ROOT::detail::try_value<decltype(tmp_)>(tmp_);            \
        })

/**
 * @brief Unwraps a Result or returns its error from the enclosing function, like Rust's ? operator.
 *
 * An expression: auto config = CPP_RESULT_TRY(parse(text)); binds the Ok payload, and
 * CPP_RESULT_TRY(validate(config)); propagates the error of a Result<void, E>. For a Result<T&, E>
 * it yields a try_reference, which converts to T&: T &item = CPP_RESULT_TRY(find(key)); refers to
 * the original object. The enclosing function must return a Result whose error type can be built
 * from the unwrapped Result's error. The expression is evaluated exactly once. A temporary's
 * payload and error are moved once; a named Result is copied from and left intact.
 *
 * Uses a GNU statement expression, so it is available with GCC and Clang only; test
 * #ifdef CPP_RESULT_TRY for portable code. A lambda using it needs an explicit return type. In a
 * constant expression (C++20) only the Ok path works: GCC and Clang cannot evaluate a return from
 * inside a statement expression, so an Err there makes the evaluation non-constant.
 */
#    define CPP_RESULT_TRY(...) \
        CPP_RESULT_DETAIL_TRY(CPP_RESULT_DETAIL_CONCAT(cpp_result_try_, __COUNTER__), __VA_ARGS__)

#endif

#ifdef CPP_RESULT_DETAIL_DEFINED_RESULT_ASSERT
#    undef CPP_RESULT_ASSERT
#    undef CPP_RESULT_DETAIL_DEFINED_RESULT_ASSERT
#endif

#ifdef CPP_RESULT_DETAIL_DEFINED_RESULT_ERROR
#    undef CPP_RESULT_ERROR
#    undef CPP_RESULT_DETAIL_DEFINED_RESULT_ERROR
#endif

#endif  // CPP_RESULT_INCLUDE_CPP_RESULT_RESULT_HPP_
