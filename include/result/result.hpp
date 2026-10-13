// SPDX-License-Identifier: MIT

#ifndef CPP_RESULT_INCLUDE_RESULT_RESULT_HPP_
#define CPP_RESULT_INCLUDE_RESULT_RESULT_HPP_

#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <new>
#include <type_traits>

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

#if CPP_RESULT_HOSTED && (defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND))
#    define CPP_RESULT_HAS_EXCEPTIONS 1
#else
#    define CPP_RESULT_HAS_EXCEPTIONS 0
#endif

#if defined(_MSVC_LANG)  // afaik MVSC might not define __cplusplus on older versions
#    define CPP_RESULT_CPLUSPLUS _MSVC_LANG
#else
#    define CPP_RESULT_CPLUSPLUS __cplusplus
#endif

#define CPP_RESULT_AT_LEAST_CPP17 (CPP_RESULT_CPLUSPLUS >= 201703L)
#define CPP_RESULT_AT_LEAST_CPP20 (CPP_RESULT_CPLUSPLUS >= 202002L)
#define CPP_RESULT_AT_LEAST_CPP23 (CPP_RESULT_CPLUSPLUS >= 202302L)

#if !CPP_RESULT_AT_LEAST_CPP17
#    error "Result<T, E> requires C++17 or later."
#endif

// =================================================================================================
// Version
// =================================================================================================

#define CPP_RESULT_VERSION_MAJOR 0
#define CPP_RESULT_VERSION_MINOR 1
#define CPP_RESULT_VERSION_PATCH 0

#define CPP_RESULT_DETAIL_STRINGIFY_IMPL(x) #x
#define CPP_RESULT_DETAIL_STRINGIFY(x)      CPP_RESULT_DETAIL_STRINGIFY_IMPL(x)

#define CPP_RESULT_VERSION_STRING                                                              \
    CPP_RESULT_DETAIL_STRINGIFY(CPP_RESULT_VERSION_MAJOR)                                      \
    "." CPP_RESULT_DETAIL_STRINGIFY(CPP_RESULT_VERSION_MINOR) "." CPP_RESULT_DETAIL_STRINGIFY( \
        CPP_RESULT_VERSION_PATCH)  // 0.1.0

#define CPP_RESULT_VERSION_ENCODE(major__, minor__, patch__) \
    (((major__) * 10000) + ((minor__) * 100) + (patch__))

#define CPP_RESULT_VERSION                                                        \
    CPP_RESULT_VERSION_ENCODE(CPP_RESULT_VERSION_MAJOR, CPP_RESULT_VERSION_MINOR, \
                              CPP_RESULT_VERSION_PATCH)

// =================================================================================================
// Additional macros
// =================================================================================================

#ifndef ENUM_SENTINEL_PROBE_CANDIDATE_COUNT
#    define ENUM_SENTINEL_PROBE_CANDIDATE_COUNT \
        32  // reduces TU compilation time for each TU that includes this header
#endif

#ifndef CPP_RESULT_ERROR
#    define CPP_RESULT_DETAIL_DEFINED_RESULT_ERROR

#    if CPP_RESULT_HOSTED
#        define CPP_RESULT_DETAIL_ERROR_1(_message) \
            CPP_RESULT_DETAIL_ERROR_3(__FILE__, __LINE__, _message)

#        define CPP_RESULT_DETAIL_ERROR_3(_file, _line, _message)                         \
            do {                                                                          \
                std::cerr << (_file) << " " << (_line) << " " << (_message) << std::endl; \
                std::terminate();                                                         \
            } while (0)
#    else
#        define CPP_RESULT_DETAIL_ERROR_1(_message) \
            do {                                    \
                (void)(_message);                   \
                __builtin_trap();                   \
            } while (0)

#        define CPP_RESULT_DETAIL_ERROR_3(_file, _line, _message) \
            do {                                                  \
                (void)(_file);                                    \
                (void)(_line);                                    \
                (void)(_message);                                 \
                __builtin_trap();                                 \
            } while (0)
#    endif

#    define CPP_RESULT_DETAIL_EXPAND(_x)                   _x
#    define CPP_RESULT_DETAIL_PICK(_1, _2, _3, _name, ...) _name

#    define CPP_RESULT_ERROR(...)                                                            \
        CPP_RESULT_DETAIL_EXPAND(CPP_RESULT_DETAIL_PICK(                                     \
            __VA_ARGS__, CPP_RESULT_DETAIL_ERROR_3, CPP_RESULT_DETAIL_ERROR_BAD_ARG_COUNT_2, \
            CPP_RESULT_DETAIL_ERROR_1, unused)(__VA_ARGS__))
#endif

#ifndef CPP_RESULT_ASSERT
#    define CPP_RESULT_DETAIL_DEFINED_RESULT_ASSERT
#    if CPP_RESULT_HOSTED
#        define CPP_RESULT_ASSERT(_condition) assert(_condition)
#    elif defined(NDEBUG)
#        define CPP_RESULT_ASSERT(_condition) ((void)0)
#    else
#        define CPP_RESULT_ASSERT(_condition)             \
            do {                                          \
                if (!(_condition))                        \
                    CPP_RESULT_ERROR("assertion failed"); \
            } while (0)
#    endif
#endif

#if CPP_RESULT_AT_LEAST_CPP20
#    define CPP_RESULT_CONSTEXPR_LEAST_CPP20
#else
#    define CPP_RESULT_CONSTEXPR_LEAST_CPP20
#endif

// =================================================================================================
// Freestanding support
// =================================================================================================

// Facilities from outside the freestanding headers above are reached through cpp::result::compat.
// Hosted, compat simply is namespace std. Freestanding, it provides minimal equivalents of the few
// facilities this header uses. Anything from the freestanding headers (type traits, std::launder,
// std::terminate, ...) is used through std:: directly.

#if CPP_RESULT_HOSTED

namespace cpp::result {

namespace compat = ::std;

}  // namespace cpp::result

#else

namespace cpp::result::compat {

template <typename T>
[[nodiscard]] constexpr std::remove_reference_t<T> &&move(T &&value) noexcept
{
    return static_cast<std::remove_reference_t<T> &&>(value);
}

template <typename T>
[[nodiscard]] constexpr T &&forward(std::remove_reference_t<T> &value) noexcept
{
    return static_cast<T &&>(value);
}

template <typename T>
[[nodiscard]] constexpr T &&forward(std::remove_reference_t<T> &&value) noexcept
{
    static_assert(!std::is_lvalue_reference_v<T>,
                  "forward cannot convert an rvalue into an lvalue");

    return static_cast<T &&>(value);
}

template <typename T>
std::add_rvalue_reference_t<T> declval() noexcept;

template <typename T>
[[nodiscard]] constexpr T *addressof(T &value) noexcept
{
    return __builtin_addressof(value);
}

template <typename T>
const T *addressof(const T &&) = delete;

template <typename T>
constexpr void destroy_at(T *location) noexcept
{
    location->~T();
}

template <typename T>
constexpr void swap(T &lhs, T &rhs) noexcept(std::is_nothrow_move_constructible_v<T> &&
                                             std::is_nothrow_move_assignable_v<T>)
{
    T temporary(compat::move(lhs));
    lhs = compat::move(rhs);
    rhs = compat::move(temporary);
}

struct nullopt_t {
    explicit constexpr nullopt_t(int) noexcept
    {
    }
};

inline constexpr nullopt_t nullopt{0};

struct in_place_t {
    explicit constexpr in_place_t() noexcept = default;
};

inline constexpr in_place_t in_place{};

// =================================================================================================
// impl
// =================================================================================================

namespace impl {

template <typename>
struct member_pointer_class;

template <typename Class, typename Member>
struct member_pointer_class<Member Class::*> {
    using type = Class;
};

template <typename MemberPtr, typename Obj, typename... Args>
decltype(auto) invoke_member_function(MemberPtr pointer, Obj &&object, Args &&...args)
{
    using class_type = typename member_pointer_class<MemberPtr>::type;

    if constexpr (std::is_base_of_v<class_type, std::remove_reference_t<Obj>>) {
        return (compat::forward<Obj>(object).*pointer)(compat::forward<Args>(args)...);
    } else {
        return ((*compat::forward<Obj>(object)).*pointer)(compat::forward<Args>(args)...);
    }
}

template <typename MemberPtr, typename Obj>
decltype(auto) invoke_member_object(MemberPtr pointer, Obj &&object)
{
    using class_type = typename member_pointer_class<MemberPtr>::type;

    if constexpr (std::is_base_of_v<class_type, std::remove_reference_t<Obj>>) {
        return compat::forward<Obj>(object).*pointer;
    } else {
        return (*compat::forward<Obj>(object)).*pointer;
    }
}

}  // namespace impl

template <typename Fn, typename... Args>
decltype(auto) invoke(Fn &&fn, Args &&...args)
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

// The part of std::string_view the enum reflection uses.
class string_view {
public:
    static constexpr std::size_t npos = static_cast<std::size_t>(-1);

    constexpr string_view() noexcept = default;

    constexpr string_view(const char *text, std::size_t size) noexcept
        : m_data(text),
          m_size(size)
    {
    }

    template <std::size_t N>
    constexpr string_view(const char (&text)[N]) noexcept
        : m_data(text),
          m_size(N - 1U)
    {
    }

    [[nodiscard]] constexpr const char *data() const noexcept
    {
        return m_data;
    }

    [[nodiscard]] constexpr std::size_t size() const noexcept
    {
        return m_size;
    }

    [[nodiscard]] constexpr bool empty() const noexcept
    {
        return m_size == 0U;
    }

    [[nodiscard]] constexpr const char *begin() const noexcept
    {
        return m_data;
    }

    [[nodiscard]] constexpr const char *end() const noexcept
    {
        return m_data + m_size;
    }

    [[nodiscard]] constexpr char operator[](std::size_t index) const noexcept
    {
        return m_data[index];
    }

    [[nodiscard]] constexpr string_view substr(std::size_t position,
                                               std::size_t count = npos) const noexcept
    {
        if (position > m_size)
            return {};

        const std::size_t available = m_size - position;
        const std::size_t length = count < available ? count : available;
        return {m_data + position, length};
    }

    [[nodiscard]] constexpr std::size_t find(char needle, std::size_t position = 0U) const noexcept
    {
        for (std::size_t index = position; index < m_size; ++index) {
            if (m_data[index] == needle)
                return index;
        }

        return npos;
    }

    [[nodiscard]] constexpr std::size_t find(string_view needle,
                                             std::size_t position = 0U) const noexcept
    {
        if (needle.m_size == 0U)
            return position <= m_size ? position : npos;

        if (needle.m_size > m_size || position > m_size - needle.m_size)
            return npos;

        for (std::size_t index = position; index <= m_size - needle.m_size; ++index) {
            if (matches_at(index, needle))
                return index;
        }

        return npos;
    }

    [[nodiscard]] constexpr std::size_t rfind(char needle) const noexcept
    {
        for (std::size_t index = m_size; index > 0U; --index) {
            if (m_data[index - 1U] == needle)
                return index - 1U;
        }

        return npos;
    }

    [[nodiscard]] constexpr std::size_t rfind(string_view needle) const noexcept
    {
        if (needle.m_size == 0U)
            return m_size;

        if (needle.m_size > m_size)
            return npos;

        for (std::size_t index = m_size - needle.m_size + 1U; index > 0U; --index) {
            if (matches_at(index - 1U, needle))
                return index - 1U;
        }

        return npos;
    }

    [[nodiscard]] constexpr std::size_t find_first_of(string_view characters,
                                                      std::size_t position = 0U) const noexcept
    {
        for (std::size_t index = position; index < m_size; ++index) {
            if (characters.find(m_data[index]) != npos)
                return index;
        }

        return npos;
    }

private:
    [[nodiscard]] constexpr bool matches_at(std::size_t index, string_view needle) const noexcept
    {
        for (std::size_t offset = 0; offset < needle.m_size; ++offset) {
            if (m_data[index + offset] != needle.m_data[offset])
                return false;
        }

        return true;
    }

    const char *m_data = nullptr;
    std::size_t m_size = 0;
};

}  // namespace cpp::result::compat

#endif

// =================================================================================================
// cpp::result
// =================================================================================================

namespace cpp::result {

template <typename T, typename E>
class Result;

// =================================================================================================
// detail
// =================================================================================================

namespace detail {

template <typename T, typename... Args,
          std::enable_if_t<std::is_constructible_v<T, Args...>, int> = 0>
constexpr T *construct_in_place(T *location, Args &&...args) noexcept(
    std::is_nothrow_constructible_v<T, Args...>)
{
#if CPP_RESULT_HOSTED && CPP_RESULT_AT_LEAST_CPP20
    return std::construct_at(location, compat::forward<Args>(args)...);
#else
    return ::new (static_cast<void *>(location)) T(compat::forward<Args>(args)...);
#endif
}

#if defined(_WIN32)
inline constexpr bool native_little_endian = true;
#elif defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__)
inline constexpr bool native_little_endian = (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);
#elif defined(__LITTLE_ENDIAN__) && !defined(__BIG_ENDIAN__)
inline constexpr bool native_little_endian = true;
#else
inline constexpr bool native_little_endian = false;
#endif

[[noreturn]] inline void optional_empty_access()
{
    constexpr auto err_str = "optional has no value";

#if CPP_RESULT_HAS_EXCEPTIONS
    throw std::logic_error(err_str);
#else
    CPP_RESULT_ERROR(err_str);
#endif
}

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

namespace wrapper {

template <typename T>
struct Ok {
    using value_type = T;

    constexpr explicit Ok(const T &value)
        : value(value)
    {
    }

    constexpr explicit Ok(T &&value)
        : value(compat::move(value))
    {
    }

    template <typename... Args>
    constexpr explicit Ok(compat::in_place_t, Args &&...args)
        : value(compat::forward<Args>(args)...)
    {
    }

    Ok(const Ok &) = default;
    Ok(Ok &&) = default;
    Ok &operator=(const Ok &) = default;
    Ok &operator=(Ok &&) = default;

    ~Ok() = default;

    T value;
};

template <typename T>
struct Ok<T &> {
    using value_type = T &;

    constexpr explicit Ok(T &value) noexcept
        : value(compat::addressof(value))
    {
    }

    Ok(const Ok &) = default;
    Ok(Ok &&) = default;
    Ok &operator=(const Ok &) = default;
    Ok &operator=(Ok &&) = default;

    ~Ok() = default;

    T *value;
};

template <>
struct Ok<void> {
    using value_type = void;
};

template <typename E>
struct Err {
    using value_type = E;

    constexpr explicit Err(const E &value)
        : value(value)
    {
    }

    constexpr explicit Err(E &&value)
        : value(compat::move(value))
    {
    }

    template <typename... Args>
    constexpr explicit Err(compat::in_place_t, Args &&...args)
        : value(compat::forward<Args>(args)...)
    {
    }

    Err(const Err &) = default;
    Err(Err &&) = default;
    Err &operator=(const Err &) = default;
    Err &operator=(Err &&) = default;

    ~Err() = default;

    E value;
};

template <typename E>
struct Err<E &> {
    using value_type = E &;

    constexpr explicit Err(E &value) noexcept
        : value(compat::addressof(value))
    {
    }

    Err(const Err &) = default;
    Err(Err &&) = default;
    Err &operator=(const Err &) = default;
    Err &operator=(Err &&) = default;

    ~Err() = default;

    E *value;
};

template <>
struct Err<void> {
    using value_type = void;
};

}  // namespace wrapper

template <typename T>
[[nodiscard]] constexpr auto Ok(T &&value)
{
    using U = std::conditional_t<std::is_lvalue_reference_v<T>, T, std::decay_t<T>>;
    return wrapper::Ok<U>(compat::forward<T>(value));
}

template <typename E>
[[nodiscard]] constexpr auto Err(E &&value)
{
    using U = std::conditional_t<std::is_lvalue_reference_v<E>, E, std::decay_t<E>>;
    return wrapper::Err<U>(compat::forward<E>(value));
}

[[nodiscard]] constexpr auto Ok() noexcept
{
    return wrapper::Ok<void>{};
}

[[nodiscard]] constexpr auto Err() noexcept
{
    return wrapper::Err<void>{};
}

// =================================================================================================
// detail
// =================================================================================================

namespace detail {

template <typename T>
using remove_cvref_t = std::remove_cv_t<std::remove_reference_t<T>>;

template <typename Expr>
using captured_type_t =
    std::conditional_t<std::is_lvalue_reference_v<Expr>, Expr, std::decay_t<Expr>>;

struct invalid_type {};
struct void_value {};

// =============================================================================================----
// Result traits
// =============================================================================================----

template <typename X>
struct result_traits {
    using ok_type = invalid_type;
    using err_type = invalid_type;

    static constexpr bool is_result = false;
};

template <typename T, typename E>
struct result_traits<Result<T, E>> {
    using ok_type = T;
    using err_type = E;

    static constexpr bool is_result = true;
};

template <typename X>
inline constexpr bool is_result_v = result_traits<remove_cvref_t<X>>::is_result;

template <typename X>
using result_ok_t = typename result_traits<remove_cvref_t<X>>::ok_type;

template <typename X>
using result_err_t = typename result_traits<remove_cvref_t<X>>::err_type;

// =============================================================================================----
// Stored type resolution
// =============================================================================================----

template <typename T>
struct stored_type {
    using type = T;
};

template <typename T>
struct stored_type<T &> {
    using type = T *;
};

template <typename T>
using stored_type_t = typename stored_type<T>::type;

// =============================================================================================----
// Resolve plans
// =============================================================================================----

template <typename From>
using source_expr_t =
    std::conditional_t<std::is_lvalue_reference_v<From>, From, std::remove_reference_t<From> &&>;

template <typename Ref>
using reference_pointer_t = std::add_pointer_t<std::remove_reference_t<Ref>>;

template <typename To, typename From>
inline constexpr bool safe_reference_binding_v =
    std::is_lvalue_reference_v<To> && std::is_lvalue_reference_v<From> &&
    std::is_convertible_v<reference_pointer_t<From>, reference_pointer_t<To>>;

template <typename To, typename From, bool NonVoid = !std::is_void_v<To> && !std::is_void_v<From>>
struct resolve_plan_impl {
    static constexpr bool legal = std::is_void_v<To> && std::is_void_v<From>;
    static constexpr bool binds_reference = false;
};

template <typename To, typename From>
struct resolve_plan_impl<To, From, true> {
    using target_type = To;
    using source_type = From;
    using source_expr = source_expr_t<From>;

    static constexpr bool binds_reference = safe_reference_binding_v<To, From>;
    static constexpr bool constructs_value =
        !std::is_reference_v<To> && std::is_constructible_v<To, source_expr>;

    static constexpr bool legal =
        !std::is_rvalue_reference_v<To> && (binds_reference || constructs_value);

    static decltype(auto) apply(source_expr source)
    {
        static_assert(legal, "Attempted to apply an illegal Result resolve plan.");

        if constexpr (binds_reference) {
            return static_cast<To>(source);
        } else {
            return To(compat::forward<source_expr>(source));
        }
    }
};

template <typename To, typename From>
struct resolve_plan : resolve_plan_impl<To, From> {};

template <typename To, typename Expr>
decltype(auto) resolve_expression(Expr &&expression)
{
    using From = captured_type_t<Expr &&>;
    using Plan = resolve_plan<To, From>;

    static_assert(Plan::legal, "Expression cannot be safely resolved to the requested type.");

    return Plan::apply(compat::forward<Expr>(expression));
}

// =============================================================================================----
// Wrapper payload access and conversion
// =============================================================================================----

template <typename T>
decltype(auto) take_payload(wrapper::Ok<T> &&ok)
{
    if constexpr (std::is_lvalue_reference_v<T>) {
        return static_cast<T>(*ok.value);
    } else {
        return compat::move(ok.value);
    }
}

template <typename E>
decltype(auto) take_payload(wrapper::Err<E> &&err)
{
    if constexpr (std::is_lvalue_reference_v<E>) {
        return static_cast<E>(*err.value);
    } else {
        return compat::move(err.value);
    }
}

template <typename T>
decltype(auto) payload_ref(const wrapper::Ok<T> &ok)
{
    if constexpr (std::is_lvalue_reference_v<T>) {
        return *ok.value;
    } else {
        return (ok.value);
    }
}

template <typename E>
decltype(auto) payload_ref(const wrapper::Err<E> &err)
{
    if constexpr (std::is_lvalue_reference_v<E>) {
        return *err.value;
    } else {
        return (err.value);
    }
}

template <typename To, typename From, std::enable_if_t<resolve_plan<To, From>::legal, int> = 0>
wrapper::Ok<To> resolve_ok(wrapper::Ok<From> &&ok)
{
    if constexpr (std::is_void_v<To>) {
        return wrapper::Ok<void>{};
    } else {
        return wrapper::Ok<To>(resolve_plan<To, From>::apply(take_payload(compat::move(ok))));
    }
}

template <typename To, typename From, std::enable_if_t<resolve_plan<To, From>::legal, int> = 0>
wrapper::Err<To> resolve_err(wrapper::Err<From> &&err)
{
    if constexpr (std::is_void_v<To>) {
        return wrapper::Err<void>{};
    } else {
        return wrapper::Err<To>(resolve_plan<To, From>::apply(take_payload(compat::move(err))));
    }
}

// =============================================================================================----
// Branch invocation plans
// =============================================================================================----

template <bool Legal, typename Payload, typename Storage, typename Fn>
struct ok_invoke_plan_impl {
    static constexpr bool legal = false;
};

template <typename Payload, typename Storage, typename Fn>
struct ok_invoke_plan_impl<true, Payload, Storage, Fn> {
    static constexpr bool legal = true;

    using argument_type = decltype(compat::declval<Storage &&>().take_ok());
    using result_type = std::invoke_result_t<Fn, argument_type>;

    static decltype(auto) apply(Storage &&storage, Fn fn)
    {
        return compat::invoke(compat::forward<Fn>(fn), compat::move(storage).take_ok());
    }
};

template <typename Payload, typename Storage, typename Fn>
struct ok_invoke_plan
    : ok_invoke_plan_impl<
          std::is_invocable_v<Fn, decltype(compat::declval<Storage &&>().take_ok())>, Payload,
          Storage, Fn> {};

template <bool Legal, typename Storage, typename Fn>
struct ok_invoke_plan_impl<Legal, void, Storage, Fn> {
    static constexpr bool legal = false;
};

template <typename Storage, typename Fn>
struct ok_invoke_plan_impl<true, void, Storage, Fn> {
    static constexpr bool legal = true;

    using result_type = std::invoke_result_t<Fn>;

    static decltype(auto) apply(Storage &&, Fn fn)
    {
        return compat::invoke(compat::forward<Fn>(fn));
    }
};

template <typename Storage, typename Fn>
struct ok_invoke_plan<void, Storage, Fn>
    : ok_invoke_plan_impl<std::is_invocable_v<Fn>, void, Storage, Fn> {};

template <bool Legal, typename Payload, typename Storage, typename Fn>
struct err_invoke_plan_impl {
    static constexpr bool legal = false;
};

template <typename Payload, typename Storage, typename Fn>
struct err_invoke_plan_impl<true, Payload, Storage, Fn> {
    static constexpr bool legal = true;

    using argument_type = decltype(compat::declval<Storage &&>().take_err());
    using result_type = std::invoke_result_t<Fn, argument_type>;

    static decltype(auto) apply(Storage &&storage, Fn fn)
    {
        return compat::invoke(compat::forward<Fn>(fn), compat::move(storage).take_err());
    }
};

template <typename Payload, typename Storage, typename Fn>
struct err_invoke_plan
    : err_invoke_plan_impl<
          std::is_invocable_v<Fn, decltype(compat::declval<Storage &&>().take_err())>, Payload,
          Storage, Fn> {};

template <bool Legal, typename Storage, typename Fn>
struct err_invoke_plan_impl<Legal, void, Storage, Fn> {
    static constexpr bool legal = false;
};

template <typename Storage, typename Fn>
struct err_invoke_plan_impl<true, void, Storage, Fn> {
    static constexpr bool legal = true;

    using result_type = std::invoke_result_t<Fn>;

    static decltype(auto) apply(Storage &&, Fn fn)
    {
        return compat::invoke(compat::forward<Fn>(fn));
    }
};

template <typename Storage, typename Fn>
struct err_invoke_plan<void, Storage, Fn>
    : err_invoke_plan_impl<std::is_invocable_v<Fn>, void, Storage, Fn> {};

template <typename RawReturn, typename SourcePayload>
using map_output_t =
    std::conditional_t<std::is_void_v<RawReturn>, void,
                       std::conditional_t<std::is_lvalue_reference_v<RawReturn> &&
                                              std::is_lvalue_reference_v<SourcePayload>,
                                          RawReturn, std::decay_t<RawReturn>>>;

// =============================================================================================----
// Branch propagation plans
// =============================================================================================----

template <typename Src, typename Tgt, typename Storage, bool SourceVoid = std::is_void_v<Src>>
struct ok_propagation_plan;

template <typename Src, typename Tgt, typename Storage>
struct ok_propagation_plan<Src, Tgt, Storage, false> {
    using expression_type = decltype(compat::declval<Storage &&>().take_ok());
    using captured_type = captured_type_t<expression_type>;

    static constexpr bool legal = resolve_plan<Tgt, captured_type>::legal;

    template <typename Output>
    static Output apply(Storage &&storage)
    {
        static_assert(legal, "Ok branch cannot be propagated to the target Result.");
        return Output(Ok(compat::move(storage).take_ok()));
    }
};

template <typename Src, typename Tgt, typename Storage>
struct ok_propagation_plan<Src, Tgt, Storage, true> {
    static constexpr bool legal = resolve_plan<Tgt, void>::legal;

    template <typename Output>
    static Output apply(Storage &&)
    {
        static_assert(legal, "Void Ok branch cannot be propagated to the target Result.");
        return Output(Ok());
    }
};

template <typename Src, typename Tgt, typename Storage, bool SourceVoid = std::is_void_v<Src>>
struct err_propagation_plan;

template <typename Src, typename Tgt, typename Storage>
struct err_propagation_plan<Src, Tgt, Storage, false> {
    using expression_type = decltype(compat::declval<Storage &&>().take_err());
    using captured_type = captured_type_t<expression_type>;

    static constexpr bool legal = resolve_plan<Tgt, captured_type>::legal;

    template <typename Output>
    static Output apply(Storage &&storage)
    {
        static_assert(legal, "Err branch cannot be propagated to the target Result.");
        return Output(Err(compat::move(storage).take_err()));
    }
};

template <typename Src, typename Tgt, typename Storage>
struct err_propagation_plan<Src, Tgt, Storage, true> {
    static constexpr bool legal = resolve_plan<Tgt, void>::legal;

    template <typename Output>
    static Output apply(Storage &&)
    {
        static_assert(legal, "Void Err branch cannot be propagated to the target Result.");
        return Output(Err());
    }
};

// =============================================================================================----
// Common value output for map_or_else
// =============================================================================================----

template <typename A, typename B, typename = void>
struct common_value_plan {
    static constexpr bool legal = false;
    using type = invalid_type;
};

template <typename A, typename B>
struct common_value_plan<A, B, std::void_t<std::common_type_t<std::decay_t<A>, std::decay_t<B>>>> {
    static constexpr bool legal = !std::is_void_v<A> && !std::is_void_v<B>;
    using type = std::common_type_t<std::decay_t<A>, std::decay_t<B>>;
};

template <>
struct common_value_plan<void, void, void> {
    static constexpr bool legal = true;
    using type = void;
};

// =================================================================================================
// Exception
// =================================================================================================

#if CPP_RESULT_HAS_EXCEPTIONS
class bad_result_access : public std::exception {
public:
    [[nodiscard]] const char *what() const noexcept override
    {
        return "Bad Result<T, E> access!";
    }
};
#endif

template <typename From, typename To, typename = void>
struct convertible_to_impl : std::false_type {};

template <typename From, typename To>
struct convertible_to_impl<From, To,
                           std::void_t<decltype(static_cast<To>(compat::declval<From>()))>>
    : std::bool_constant<std::is_convertible_v<From, To>> {};

template <typename From, typename To>
inline constexpr bool convertible_to_v = convertible_to_impl<From, To>::value;

template <typename T, typename... Args>
inline constexpr bool constructible_from_v =
    std::is_destructible_v<T> && std::is_constructible_v<T, Args...>;

template <typename T>
inline constexpr bool move_constructible_v = constructible_from_v<T, T> && convertible_to_v<T, T>;

template <typename T>
inline constexpr bool copy_constructible_v =
    move_constructible_v<T> && constructible_from_v<T, T &> && convertible_to_v<T &, T> &&
    constructible_from_v<T, const T &> && convertible_to_v<const T &, T> &&
    constructible_from_v<T, const T> && convertible_to_v<const T, T>;

struct copy_construct_tag {};
struct move_construct_tag {};

template <typename Base, bool Enabled, bool Trivial>
class copy_ctor_layer;

template <typename Base>
class copy_ctor_layer<Base, true, true> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    copy_ctor_layer(const copy_ctor_layer &) = default;
    copy_ctor_layer(copy_ctor_layer &&) = default;
    copy_ctor_layer &operator=(const copy_ctor_layer &) = default;
    copy_ctor_layer &operator=(copy_ctor_layer &&) = default;

    ~copy_ctor_layer() = default;
};

template <typename Base>
class copy_ctor_layer<Base, true, false> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    constexpr copy_ctor_layer(const copy_ctor_layer &other)
        : Base(copy_construct_tag{}, other)
    {
    }

    copy_ctor_layer(copy_ctor_layer &&) = default;
    copy_ctor_layer &operator=(const copy_ctor_layer &) = default;
    copy_ctor_layer &operator=(copy_ctor_layer &&) = default;

    ~copy_ctor_layer() = default;
};

template <typename Base, bool Trivial>
class copy_ctor_layer<Base, false, Trivial> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    copy_ctor_layer(const copy_ctor_layer &) = delete;
    copy_ctor_layer(copy_ctor_layer &&) = default;
    copy_ctor_layer &operator=(const copy_ctor_layer &) = default;
    copy_ctor_layer &operator=(copy_ctor_layer &&) = default;

    ~copy_ctor_layer() = default;
};

template <typename Base, bool Enabled, bool Trivial>
class move_ctor_layer;

template <typename Base>
class move_ctor_layer<Base, true, true> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    move_ctor_layer(const move_ctor_layer &) = default;
    move_ctor_layer(move_ctor_layer &&) = default;
    move_ctor_layer &operator=(const move_ctor_layer &) = default;
    move_ctor_layer &operator=(move_ctor_layer &&) = default;

    ~move_ctor_layer() = default;
};

template <typename Base>
class move_ctor_layer<Base, true, false> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    move_ctor_layer(const move_ctor_layer &) = default;

    constexpr move_ctor_layer(move_ctor_layer &&other) noexcept(noexcept(Base(move_construct_tag{},
                                                                              compat::move(other))))
        : Base(move_construct_tag{}, compat::move(other))
    {
    }

    move_ctor_layer &operator=(const move_ctor_layer &) = default;
    move_ctor_layer &operator=(move_ctor_layer &&) = default;

    ~move_ctor_layer() = default;
};

template <typename Base, bool Trivial>
class move_ctor_layer<Base, false, Trivial> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    move_ctor_layer(const move_ctor_layer &) = default;
    move_ctor_layer(move_ctor_layer &&) = delete;
    move_ctor_layer &operator=(const move_ctor_layer &) = default;
    move_ctor_layer &operator=(move_ctor_layer &&) = default;

    ~move_ctor_layer() = default;
};

template <typename Base, bool Enabled, bool Trivial>
class copy_assign_layer;

template <typename Base>
class copy_assign_layer<Base, true, true> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    copy_assign_layer(const copy_assign_layer &) = default;
    copy_assign_layer(copy_assign_layer &&) = default;
    copy_assign_layer &operator=(const copy_assign_layer &) = default;
    copy_assign_layer &operator=(copy_assign_layer &&) = default;

    ~copy_assign_layer() = default;
};

template <typename Base>
class copy_assign_layer<Base, true, false> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    copy_assign_layer(const copy_assign_layer &) = default;
    copy_assign_layer(copy_assign_layer &&) = default;

    constexpr copy_assign_layer &operator=(const copy_assign_layer &other)
    {
        this->copy_assign_from(other);
        return *this;
    }

    copy_assign_layer &operator=(copy_assign_layer &&) = default;

    ~copy_assign_layer() = default;
};

template <typename Base, bool Trivial>
class copy_assign_layer<Base, false, Trivial> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    copy_assign_layer(const copy_assign_layer &) = default;
    copy_assign_layer(copy_assign_layer &&) = default;
    copy_assign_layer &operator=(const copy_assign_layer &) = delete;
    copy_assign_layer &operator=(copy_assign_layer &&) = default;

    ~copy_assign_layer() = default;
};

template <typename Base, bool Enabled, bool Trivial>
class move_assign_layer;

template <typename Base>
class move_assign_layer<Base, true, true> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    move_assign_layer(const move_assign_layer &) = default;
    move_assign_layer(move_assign_layer &&) = default;
    move_assign_layer &operator=(const move_assign_layer &) = default;
    move_assign_layer &operator=(move_assign_layer &&) = default;

    ~move_assign_layer() = default;
};

template <typename Base>
class move_assign_layer<Base, true, false> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    move_assign_layer(const move_assign_layer &) = default;
    move_assign_layer(move_assign_layer &&) = default;
    move_assign_layer &operator=(const move_assign_layer &) = default;

    constexpr move_assign_layer &operator=(move_assign_layer &&other) noexcept(
        noexcept(this->move_assign_from(compat::move(other))))
    {
        this->move_assign_from(compat::move(other));
        return *this;
    }

    ~move_assign_layer() = default;
};

template <typename Base, bool Trivial>
class move_assign_layer<Base, false, Trivial> : public Base {
public:
    using Base::Base;
    using Base::operator=;

    move_assign_layer(const move_assign_layer &) = default;
    move_assign_layer(move_assign_layer &&) = default;
    move_assign_layer &operator=(const move_assign_layer &) = default;
    move_assign_layer &operator=(move_assign_layer &&) = delete;

    ~move_assign_layer() = default;
};

// =================================================================================================
// Optional storage
// =================================================================================================

namespace storage {

template <typename...>
inline constexpr bool always_false_v = false;

namespace detail {

template <typename T>
using unqualified_t = std::remove_cv_t<T>;

template <typename Policy, typename = void>
struct has_sound_member : std::false_type {};

template <typename Policy>
struct has_sound_member<Policy, std::void_t<decltype(Policy::sound)>> : std::true_type {};

constexpr bool contains(compat::string_view text, compat::string_view token) noexcept
{
    return text.find(token) != compat::string_view::npos;
}

constexpr compat::string_view enum_argument_fragment_gnu(compat::string_view signature) noexcept
{
    constexpr compat::string_view marker = "Value = ";
    const std::size_t             marker_position = signature.find(marker);

    if (marker_position == compat::string_view::npos)
        return {};

    const std::size_t begin = marker_position + marker.size();
    std::size_t       end = signature.find_first_of(";,]", begin);
    end = end == compat::string_view::npos ? end  //
                                           : end - begin;

    return signature.substr(begin, end);
}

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

template <typename E, E Value>
constexpr bool is_named_enum_value()
{
    static_assert(std::is_enum_v<E>);

    constexpr auto signature = enum_value_signature<E, Value>();
    constexpr auto fragment = enum_argument_fragment(signature);

    if (fragment.empty())
        return false;

    const char lead = fragment[0];
    if (lead == '(' || lead == '-' || (lead >= '0' && lead <= '9'))
        return false;

    return !contains(fragment, "{") && !contains(fragment, "static_cast");
}

template <typename T>
constexpr auto type_signature()
{
#if defined(__clang__) || defined(__GNUC__)
    return compat::string_view(__PRETTY_FUNCTION__, sizeof(__PRETTY_FUNCTION__) - 1);
#elif defined(_MSC_VER)
    return compat::string_view(__FUNCSIG__, sizeof(__FUNCSIG__) - 1);
#else
    static_assert(always_false_v<T>, "Type signature reflection is unsupported on this compiler.");
#endif
}

constexpr std::uint64_t fnv1a_64(compat::string_view view) noexcept
{
    std::uint64_t hash = 14695981039346656037ULL;

    for (const auto c : view) {
        hash ^= static_cast<std::uint8_t>(c);
        hash *= 1099511628211ULL;
    }

    return hash;
}

constexpr std::uint64_t splitmix64(std::uint64_t value) noexcept
{
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30U)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27U)) * 0x94d049bb133111ebULL;

    return value ^ (value >> 31U);
}

template <typename T>
inline constexpr std::uint64_t enum_type_hash = fnv1a_64(type_signature<T>());

template <typename T, std::size_t I>
inline constexpr std::underlying_type_t<T> hashed_enum_candidate =
    static_cast<std::underlying_type_t<T>>(
        splitmix64(enum_type_hash<T> + static_cast<std::uint64_t>(I)));

template <typename T, std::size_t I = 0>
constexpr std::underlying_type_t<T> find_hashed_enum_sentinel()
{
    constexpr std::underlying_type_t<T> candidate = hashed_enum_candidate<T, I>;

    // lazy candidate probing
    if constexpr (I + 1 >= ENUM_SENTINEL_PROBE_CANDIDATE_COUNT ||
                  !is_named_enum_value<T, static_cast<T>(candidate)>()) {
        return candidate;
    } else {
        return find_hashed_enum_sentinel<T, I + 1>();
    }
}

template <typename T, std::size_t I = 0>
constexpr std::underlying_type_t<T> find_small_enum_sentinel()
{
    using underlying_type = std::underlying_type_t<T>;

    constexpr int  first = std::is_signed_v<underlying_type>
                               ? static_cast<int>(std::numeric_limits<underlying_type>::min())
                               : 0;
    constexpr auto candidate = static_cast<underlying_type>(first + static_cast<int>(I));

    // lazy evaluation
    if constexpr (I + 1 >= ENUM_SENTINEL_PROBE_CANDIDATE_COUNT ||
                  !is_named_enum_value<T, static_cast<T>(candidate)>()) {
        return candidate;
    } else {
        return find_small_enum_sentinel<T, I + 1>();
    }
}

template <typename E>
constexpr std::underlying_type_t<E> find_automatic_enum_sentinel()
{
    static_assert(std::is_enum_v<E>);
    static_assert(ENUM_SENTINEL_PROBE_CANDIDATE_COUNT > 0,
                  "ENUM_SENTINEL_PROBE_CANDIDATE_COUNT must probe at least one candidate");

    if constexpr (sizeof(std::underlying_type_t<E>) == 1U) {
        return find_small_enum_sentinel<E>();
    } else {
        return find_hashed_enum_sentinel<E>();
    }
}

}  // namespace detail

template <auto Repr>
struct sentinel_bits {
    using representation_type = decltype(Repr);
    static constexpr representation_type value = Repr;
};

struct separate_flag_policy {};

template <typename Ptr>
struct nonnull_pointer_policy {
    using representation_type = std::uintptr_t;

    static constexpr representation_type value = 0;
    static constexpr bool                sound = true;

    static_assert(sizeof(representation_type) == sizeof(Ptr));
};

template <typename T, typename Enable = void>
struct automatic_sentinel;

template <>
struct automatic_sentinel<bool> : sentinel_bits<std::uint8_t{0xfe}> {
    static constexpr bool sound = true;
};

template <>
struct automatic_sentinel<float> : sentinel_bits<std::uint32_t{0x7fed'cba9U}> {
    static_assert(std::numeric_limits<float>::is_iec559);
};

template <>
struct automatic_sentinel<double> : sentinel_bits<std::uint64_t{0x7ff8'fedc'ba98'7654ULL}> {
    static_assert(std::numeric_limits<double>::is_iec559);
};

template <typename T>
struct automatic_sentinel<T, std::enable_if_t<std::is_pointer_v<T>>> {
    using representation_type = std::uintptr_t;

#if defined(__x86_64__) || defined(_M_X64)
    static constexpr representation_type value = 0x7fff'ffff'ffff'ffffULL;
#elif defined(__i386__) || defined(_M_IX86)
    static constexpr representation_type value = 0xffff'fff7U;
#elif defined(__aarch64__) || defined(_M_ARM64)
    static constexpr representation_type value = 0x00ff'ffff'ffff'ffffULL;
#elif defined(__arm__) || defined(_M_ARM)
    static constexpr representation_type value = 0xffff'fff7U;
#elif defined(__riscv) && __riscv_xlen == 64
    static constexpr representation_type value = 0x7fff'ffff'ffff'ffffULL;
#elif defined(__riscv) && __riscv_xlen == 32
    static constexpr representation_type value = 0xffff'fff7U;
#else
    static_assert(always_false_v<T>,
                  "No automatic pointer sentinel is configured for this target ABI");
#endif

    static_assert(sizeof(representation_type) == sizeof(T));
};

#if defined(__clang__) || defined(__GNUC__) || defined(_MSC_VER)
inline constexpr bool has_enum_reflection = true;
#else
inline constexpr bool has_enum_reflection = false;
#endif

template <typename E>
struct automatic_sentinel<E,
                          std::enable_if_t<has_enum_reflection && std::is_enum_v<E> &&
                                           !std::is_convertible_v<E, std::underlying_type_t<E>>>> {
    using representation_type = std::underlying_type_t<E>;

    static constexpr representation_type value = detail::find_automatic_enum_sentinel<E>();

    static_assert(!detail::is_named_enum_value<E, static_cast<E>(value)>());
};

template <typename T, typename = void>
struct has_automatic_sentinel : std::false_type {};

template <typename T>
struct has_automatic_sentinel<
    T, std::void_t<typename automatic_sentinel<detail::unqualified_t<T>>::representation_type,
                   decltype(automatic_sentinel<detail::unqualified_t<T>>::value)>>
    : std::true_type {};

template <typename T>
inline constexpr bool has_automatic_sentinel_v = has_automatic_sentinel<T>::value;

template <typename Policy, typename = void>
struct sentinel_policy : std::false_type {};

template <typename Policy>
struct sentinel_policy<Policy,
                       std::void_t<typename Policy::representation_type, decltype(Policy::value)>>
    : std::true_type {};

template <typename Policy>
inline constexpr bool sentinel_policy_v = sentinel_policy<Policy>::value;

template <typename T, bool = has_automatic_sentinel_v<T>>
struct default_policy_selector {
    using type = separate_flag_policy;
};

template <typename T>
struct default_policy_selector<T, true> {
    using type = automatic_sentinel<detail::unqualified_t<T>>;
};

template <typename T>
using default_policy_t = typename default_policy_selector<T>::type;

namespace detail {

template <typename Policy, bool = sentinel_policy_v<Policy>>
struct sentinel_metadata {};

template <typename Policy>
struct sentinel_metadata<Policy, true> {
    using sentinel_representation_type = typename Policy::representation_type;
    static constexpr sentinel_representation_type sentinel_representation = Policy::value;
};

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

    union punned {
        representation_type repr;
        T                   value;

        constexpr punned() noexcept
            : repr(Policy::value)
        {
        }

        constexpr explicit punned(T v) noexcept
            : value(v)
        {
        }
    } m_storage{};

    [[nodiscard]] constexpr T *ptr() noexcept
    {
        return compat::addressof(m_storage.value);
    }

    [[nodiscard]] constexpr const T *ptr() const noexcept
    {
        return compat::addressof(m_storage.value);
    }

    constexpr void write_empty() noexcept
    {
        m_storage.repr = Policy::value;
    }

    [[nodiscard]] static constexpr bool has_reserved_representation(const T &value) noexcept
    {
        return punned(value).repr == Policy::value;
    }

    constexpr void start_lifetime_from(const T &value) noexcept
    {
        m_storage.value = value;
    }

public:
    static constexpr bool is_compressed = true;
    static constexpr bool policy_is_sound = has_sound_member<Policy>::value;

    constexpr compressed_storage() noexcept
    {
        write_empty();
    }

    constexpr compressed_storage(compat::nullopt_t) noexcept
        : compressed_storage()
    {
    }

    constexpr compressed_storage(const T &value)
        : compressed_storage()
    {
        emplace(value);
    }

    constexpr compressed_storage(T &&value)
        : compressed_storage()
    {
        emplace(compat::move(value));
    }

    template <typename... Args>
    constexpr explicit compressed_storage(compat::in_place_t, Args &&...args)
        : compressed_storage()
    {
        emplace(compat::forward<Args>(args)...);
    }

    constexpr compressed_storage(const compressed_storage &) = default;
    constexpr compressed_storage(compressed_storage &&) = default;
    constexpr compressed_storage &operator=(const compressed_storage &) = default;
    constexpr compressed_storage &operator=(compressed_storage &&) = default;

    ~compressed_storage() = default;

    compressed_storage &operator=(compat::nullopt_t) noexcept
    {
        reset();
        return *this;
    }

    compressed_storage &operator=(const T &value)
    {
        emplace(value);
        return *this;
    }

    compressed_storage &operator=(T &&value)
    {
        emplace(compat::move(value));
        return *this;
    }

    [[nodiscard]] constexpr bool has_value() const noexcept
    {
        return m_storage.repr != Policy::value;
    }

    explicit constexpr operator bool() const noexcept
    {
        return has_value();
    }

    [[nodiscard]] T &operator*() & noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return *ptr();
    }

    [[nodiscard]] const T &operator*() const & noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return *ptr();
    }

    [[nodiscard]] T &&operator*() && noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return compat::move(*ptr());
    }

    [[nodiscard]] const T &&operator*() const && noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return compat::move(*ptr());
    }

    [[nodiscard]] T *operator->() noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return ptr();
    }

    [[nodiscard]] const T *operator->() const noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return ptr();
    }

    [[nodiscard]] T &value() &
    {
        if (!has_value())
            optional_empty_access();

        return *ptr();
    }

    [[nodiscard]] const T &value() const &
    {
        if (!has_value())
            optional_empty_access();

        return *ptr();
    }

    [[nodiscard]] T &&value() &&
    {
        if (!has_value())
            optional_empty_access();

        return compat::move(*ptr());
    }

    [[nodiscard]] const T &&value() const &&
    {
        if (!has_value())
            optional_empty_access();

        return compat::move(*ptr());
    }

    template <typename U>
    [[nodiscard]] T value_or(U &&default_value) const &
    {
        return has_value() ? **this  //
                           : static_cast<T>(compat::forward<U>(default_value));
    }

    template <typename U>
    [[nodiscard]] T value_or(U &&default_value) &&
    {
        return has_value() ? compat::move(**this)  //
                           : static_cast<T>(compat::forward<U>(default_value));
    }

    template <typename... Args>
    T &emplace(Args &&...args)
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

    void reset() noexcept
    {
        if (has_value())
            compat::destroy_at(ptr());

        write_empty();
    }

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

template <typename T, bool Trivial = std::is_trivially_destructible_v<T>>
union separate_storage_union;

template <typename T>
union separate_storage_union<T, true> {
    char inactive;
    T    value;

    constexpr separate_storage_union() noexcept
        : inactive{}
    {
    }

    ~separate_storage_union() = default;
};

template <typename T>
union separate_storage_union<T, false> {
    char inactive;
    T    value;

    constexpr separate_storage_union() noexcept
        : inactive{}
    {
    }

    ~separate_storage_union()
    {
    }
};

template <typename T>
class separate_storage_core {
protected:
    separate_storage_union<T> m_storage;
    bool                      m_has_value = false;

    [[nodiscard]] constexpr T *ptr() noexcept
    {
        return std::launder(compat::addressof(m_storage.value));
    }

    [[nodiscard]] constexpr const T *ptr() const noexcept
    {
        return std::launder(compat::addressof(m_storage.value));
    }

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
    static constexpr bool is_compressed = false;

    constexpr separate_storage_core() noexcept = default;

    constexpr separate_storage_core(compat::nullopt_t) noexcept
        : separate_storage_core()
    {
    }

    template <typename U = T,
              std::enable_if_t<std::is_constructible_v<T, U &&> && std::is_convertible_v<U &&, T>,
                               int> = 0>
    constexpr separate_storage_core(U &&value)
        : separate_storage_core()
    {
        emplace(compat::forward<U>(value));
    }

    template <typename U = T,
              std::enable_if_t<std::is_constructible_v<T, U &&> && !std::is_convertible_v<U &&, T>,
                               int> = 0>
    explicit constexpr separate_storage_core(U &&value)
        : separate_storage_core()
    {
        emplace(compat::forward<U>(value));
    }

    template <typename... Args, std::enable_if_t<std::is_constructible_v<T, Args...>, int> = 0>
    explicit constexpr separate_storage_core(compat::in_place_t, Args &&...args)
        : separate_storage_core()
    {
        emplace(compat::forward<Args>(args)...);
    }

    constexpr separate_storage_core(copy_construct_tag, const separate_storage_core &other)
        : separate_storage_core()
    {
        if (other.has_value())
            emplace(*other);
    }

    constexpr separate_storage_core(move_construct_tag, separate_storage_core &&other) noexcept(
        std::is_nothrow_move_constructible_v<T>)
        : separate_storage_core()
    {
        if (other.has_value())
            emplace(compat::move(*other));
    }

    constexpr separate_storage_core(const separate_storage_core &) = default;
    constexpr separate_storage_core(separate_storage_core &&) = default;
    constexpr separate_storage_core &operator=(const separate_storage_core &) = default;
    constexpr separate_storage_core &operator=(separate_storage_core &&) = default;

    ~separate_storage_core() = default;

    constexpr separate_storage_core &operator=(compat::nullopt_t) noexcept
    {
        reset();
        return *this;
    }

    template <typename U = T, std::enable_if_t<std::is_constructible_v<T, U &&>, int> = 0>
    constexpr separate_storage_core &operator=(U &&value)
    {
        emplace(compat::forward<U>(value));
        return *this;
    }

    [[nodiscard]] constexpr bool has_value() const noexcept
    {
        return m_has_value;
    }

    explicit constexpr operator bool() const noexcept
    {
        return has_value();
    }

    [[nodiscard]] constexpr T &operator*() & noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return *ptr();
    }

    [[nodiscard]] constexpr const T &operator*() const & noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return *ptr();
    }

    [[nodiscard]] constexpr T &&operator*() && noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return compat::move(*ptr());
    }

    [[nodiscard]] constexpr const T &&operator*() const && noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return compat::move(*ptr());
    }

    [[nodiscard]] constexpr T *operator->() noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return ptr();
    }

    [[nodiscard]] const T *operator->() const noexcept
    {
        CPP_RESULT_ASSERT(has_value());
        return ptr();
    }

    [[nodiscard]] constexpr T &value() &
    {
        if (!has_value())
            optional_empty_access();

        return *ptr();
    }

    [[nodiscard]] constexpr const T &value() const &
    {
        if (!has_value())
            optional_empty_access();

        return *ptr();
    }

    [[nodiscard]] constexpr T &&value() &&
    {
        if (!has_value())
            optional_empty_access();

        return compat::move(*ptr());
    }

    [[nodiscard]] constexpr const T &&value() const &&
    {
        if (!has_value())
            optional_empty_access();

        return compat::move(*ptr());
    }

    template <typename U>
    [[nodiscard]] constexpr T value_or(U &&default_value) const &
    {
        return has_value() ? **this : static_cast<T>(compat::forward<U>(default_value));
    }

    template <typename U>
    [[nodiscard]] constexpr T value_or(U &&default_value) &&
    {
        return has_value() ? compat::move(**this)
                           : static_cast<T>(compat::forward<U>(default_value));
    }

    template <typename... Args, std::enable_if_t<std::is_constructible_v<T, Args...>, int> = 0>
    constexpr T &emplace(Args &&...args)
    {
        reset();
        construct_in_place(compat::addressof(m_storage.value), compat::forward<Args>(args)...);
        m_has_value = true;

        return *ptr();
    }

    constexpr void reset() noexcept
    {
        if (has_value()) {
            compat::destroy_at(ptr());
            m_has_value = false;
        }
    }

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

template <typename T, bool TrivialDtor = std::is_trivially_destructible_v<T>>
class separate_storage_dtor_layer;

template <typename T>
class separate_storage_dtor_layer<T, true> : public separate_storage_core<T> {
    using base = separate_storage_core<T>;

public:
    using base::base;
    using base::operator=;

    separate_storage_dtor_layer(const separate_storage_dtor_layer &) = default;
    separate_storage_dtor_layer(separate_storage_dtor_layer &&) = default;
    separate_storage_dtor_layer &operator=(const separate_storage_dtor_layer &) = default;
    separate_storage_dtor_layer &operator=(separate_storage_dtor_layer &&) = default;

    ~separate_storage_dtor_layer() = default;
};

template <typename T>
class separate_storage_dtor_layer<T, false> : public separate_storage_core<T> {
    using base = separate_storage_core<T>;

public:
    using base::base;
    using base::operator=;

    separate_storage_dtor_layer(const separate_storage_dtor_layer &) = default;
    separate_storage_dtor_layer(separate_storage_dtor_layer &&) = default;
    separate_storage_dtor_layer &operator=(const separate_storage_dtor_layer &) = default;
    separate_storage_dtor_layer &operator=(separate_storage_dtor_layer &&) = default;

    ~separate_storage_dtor_layer()
    {
        this->reset();
    }
};

template <typename T>
using separate_storage_copy_ctor_layer =
    ::cpp::result::detail::copy_ctor_layer<separate_storage_dtor_layer<T>,
                                           std::is_copy_constructible_v<T>,
                                           std::is_trivially_copy_constructible_v<T>>;

template <typename T>
using separate_storage_move_ctor_layer =
    ::cpp::result::detail::move_ctor_layer<separate_storage_copy_ctor_layer<T>,
                                           std::is_move_constructible_v<T>,
                                           std::is_trivially_move_constructible_v<T>>;

template <typename T>
using separate_storage_copy_assign_layer = ::cpp::result::detail::copy_assign_layer<
    separate_storage_move_ctor_layer<T>, std::is_copy_constructible_v<T>,
    std::is_trivially_copy_constructible_v<T> && std::is_trivially_destructible_v<T> &&
        std::is_trivially_copy_assignable_v<T>>;

template <typename T>
using separate_storage_impl = ::cpp::result::detail::move_assign_layer<
    separate_storage_copy_assign_layer<T>, std::is_move_constructible_v<T>,
    std::is_trivially_move_constructible_v<T> && std::is_trivially_destructible_v<T> &&
        std::is_trivially_move_assignable_v<T>>;

template <typename T>
class separate_storage : public separate_storage_impl<T> {
    using base = separate_storage_impl<T>;

public:
    using base::base;
    using base::operator=;

    separate_storage() noexcept = default;
    separate_storage(const separate_storage &) = default;
    separate_storage(separate_storage &&) = default;
    separate_storage &operator=(const separate_storage &) = default;
    separate_storage &operator=(separate_storage &&) = default;

    ~separate_storage() = default;
};

template <typename T, typename Policy, bool = sentinel_policy_v<Policy>>
struct storage_selector;

template <typename T, typename Policy>
struct storage_selector<T, Policy, true> {
    using type = compressed_storage<T, Policy>;
};

template <typename T, typename Policy>
struct storage_selector<T, Policy, false> {
    static_assert(std::is_same_v<Policy, separate_flag_policy>,
                  "Policy must be a sentinel policy or tiny::separate_flag_policy");
    using type = separate_storage<T>;
};

template <typename Storage, typename Enable, typename... Args>
struct can_emplace : std::false_type {};

template <typename Storage, typename... Args>
struct can_emplace<
    Storage,
    std::void_t<decltype(compat::declval<Storage &>().emplace(compat::declval<Args>()...))>,
    Args...> : std::true_type {};

}  // namespace detail

template <typename T, typename Policy = default_policy_t<T>>
class optional : public detail::sentinel_metadata<Policy> {
private:
    static_assert(!std::is_const_v<T> && !std::is_volatile_v<T>,
                  "optional storage requires an unqualified payload type");
    static_assert(std::is_object_v<T> && !std::is_array_v<T>,
                  "optional storage requires a non-array object type");
    static_assert(std::is_destructible_v<T>);

    using storage_type = typename detail::storage_selector<T, Policy>::type;
    storage_type m_storage;

public:
    using value_type = T;
    using policy_type = Policy;

    static constexpr bool uses_compressed_storage = storage_type::is_compressed;

    constexpr optional() noexcept(std::is_nothrow_default_constructible_v<storage_type>) = default;

    constexpr optional(compat::nullopt_t) noexcept
        : m_storage(compat::nullopt)
    {
    }

    template <
        typename U = T,
        std::enable_if_t<
            std::is_constructible_v<storage_type, U &&> &&
                !std::is_same_v<::cpp::result::detail::remove_cvref_t<U>, optional> &&
                !std::is_same_v<::cpp::result::detail::remove_cvref_t<U>, compat::in_place_t> &&
                !std::is_same_v<::cpp::result::detail::remove_cvref_t<U>, compat::nullopt_t> &&
                std::is_convertible_v<U &&, T>,
            int> = 0>
    constexpr optional(U &&value)
        : m_storage(compat::forward<U>(value))
    {
    }

    template <
        typename U = T,
        std::enable_if_t<
            std::is_constructible_v<storage_type, U &&> &&
                !std::is_same_v<::cpp::result::detail::remove_cvref_t<U>, optional> &&
                !std::is_same_v<::cpp::result::detail::remove_cvref_t<U>, compat::in_place_t> &&
                !std::is_same_v<::cpp::result::detail::remove_cvref_t<U>, compat::nullopt_t> &&
                !std::is_convertible_v<U &&, T>,
            int> = 0>
    explicit constexpr optional(U &&value)
        : m_storage(compat::forward<U>(value))
    {
    }

    template <typename... Args,
              std::enable_if_t<std::is_constructible_v<storage_type, compat::in_place_t, Args...>,
                               int> = 0>
    explicit constexpr optional(compat::in_place_t, Args &&...args)
        : m_storage(compat::in_place, compat::forward<Args>(args)...)
    {
    }

    optional(const optional &) = default;
    optional(optional &&) = default;
    optional &operator=(const optional &) = default;
    optional &operator=(optional &&) = default;

    ~optional() = default;

    constexpr optional &operator=(compat::nullopt_t) noexcept
    {
        m_storage = compat::nullopt;
        return *this;
    }

    template <
        typename U = T,
        std::enable_if_t<std::is_assignable_v<storage_type &, U &&> &&
                             !std::is_same_v<::cpp::result::detail::remove_cvref_t<U>, optional>,
                         int> = 0>
    constexpr optional &operator=(U &&value)
    {
        m_storage = compat::forward<U>(value);
        return *this;
    }

    [[nodiscard]] constexpr bool has_value() const noexcept
    {
        return m_storage.has_value();
    }

    explicit constexpr operator bool() const noexcept
    {
        return has_value();
    }

    [[nodiscard]] constexpr T &operator*() & noexcept
    {
        return *m_storage;
    }

    [[nodiscard]] constexpr const T &operator*() const & noexcept
    {
        return *m_storage;
    }

    [[nodiscard]] constexpr T &&operator*() && noexcept
    {
        return *compat::move(m_storage);
    }

    [[nodiscard]] constexpr const T &&operator*() const && noexcept
    {
        return *compat::move(m_storage);
    }

    [[nodiscard]] constexpr T *operator->() noexcept
    {
        return m_storage.operator->();
    }

    [[nodiscard]] constexpr const T *operator->() const noexcept
    {
        return m_storage.operator->();
    }

    [[nodiscard]] constexpr T &value() &
    {
        return m_storage.value();
    }

    [[nodiscard]] constexpr const T &value() const &
    {
        return m_storage.value();
    }

    [[nodiscard]] constexpr T &&value() &&
    {
        return compat::move(m_storage).value();
    }

    [[nodiscard]] constexpr const T &&value() const &&
    {
        return compat::move(m_storage).value();
    }

    template <typename U>
    [[nodiscard]] constexpr T value_or(U &&default_value) const &
    {
        return m_storage.value_or(compat::forward<U>(default_value));
    }

    template <typename U>
    [[nodiscard]] constexpr T value_or(U &&default_value) &&
    {
        return compat::move(m_storage).value_or(compat::forward<U>(default_value));
    }

    template <typename... Args,
              std::enable_if_t<detail::can_emplace<storage_type, void, Args &&...>::value, int> = 0>
    constexpr T &emplace(Args &&...args)
    {
        return m_storage.emplace(compat::forward<Args>(args)...);
    }

    constexpr void reset() noexcept
    {
        m_storage.reset();
    }

    constexpr void swap(optional &other) noexcept(noexcept(m_storage.swap(other.m_storage)))
    {
        m_storage.swap(other.m_storage);
    }
};

template <typename T, typename LeftPolicy, typename RightPolicy>
[[nodiscard]] constexpr bool operator==(const optional<T, LeftPolicy>  &lhs,
                                        const optional<T, RightPolicy> &rhs)
{
    if (lhs.has_value() != rhs.has_value())
        return false;

    return !lhs.has_value() || *lhs == *rhs;
}

template <typename T, typename Policy>
[[nodiscard]] constexpr bool operator==(const optional<T, Policy> &value,
                                        compat::nullopt_t) noexcept
{
    return !value.has_value();
}

template <typename T, typename Policy>
[[nodiscard]] constexpr bool operator==(compat::nullopt_t,
                                        const optional<T, Policy> &value) noexcept
{
    return !value.has_value();
}

template <typename T, typename Policy>
[[nodiscard]] constexpr bool operator==(const optional<T, Policy> &lhs, const T &rhs)
{
    return lhs.has_value() && *lhs == rhs;
}

template <typename T, typename Policy>
[[nodiscard]] constexpr bool operator==(const T &lhs, const optional<T, Policy> &rhs)
{
    return rhs == lhs;
}

template <typename T, typename Policy>
constexpr void swap(optional<T, Policy> &lhs,
                    optional<T, Policy> &rhs) noexcept(noexcept(lhs.swap(rhs)))
{
    lhs.swap(rhs);
}

}  // namespace storage

// =================================================================================================
// Specialized storage, uniform interface
// =================================================================================================

template <typename T>
using niche_policy_t = std::conditional_t<std::is_lvalue_reference_v<T>,
                                          storage::nonnull_pointer_policy<stored_type_t<T>>,
                                          storage::default_policy_t<stored_type_t<T>>>;

template <typename T, typename E,
          bool Trivial = std::is_trivially_destructible_v<wrapper::Ok<T>> &&
                         std::is_trivially_destructible_v<wrapper::Err<E>>>
union general_result_data_union;

template <typename T, typename E>
union general_result_data_union<T, E, true> {
    wrapper::Ok<T>  ok;
    wrapper::Err<E> err;

    constexpr general_result_data_union() noexcept
    {
    }

    ~general_result_data_union() = default;
};

template <typename T, typename E>
union general_result_data_union<T, E, false> {
    wrapper::Ok<T>  ok;
    wrapper::Err<E> err;

    constexpr general_result_data_union() noexcept
    {
    }

    ~general_result_data_union()
    {
    }
};

template <typename T, typename E>
class general_result_storage_core {
    static_assert(!std::is_void_v<T> && !std::is_void_v<E>,
                  "Primary general_result_storage requires non-void T and E.");

protected:
    general_result_data_union<T, E> m_data;
    bool                            m_ok;

    constexpr wrapper::Ok<T> &ok_state()
    {
        return m_data.ok;
    }

    // afaik C++14 constexpr does not imply const
    constexpr const wrapper::Ok<T> &ok_state() const
    {
        return m_data.ok;
    }

    constexpr wrapper::Err<E> &err_state()
    {
        return m_data.err;
    }

    constexpr const wrapper::Err<E> &err_state() const
    {
        return m_data.err;
    }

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
            static_assert(std::is_nothrow_move_constructible_v<current>,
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

    template <bool Ok_>
    constexpr decltype(auto) current_state() noexcept
    {
        if constexpr (Ok_) {
            return ok_state();
        } else {
            return err_state();
        }
    }

    template <bool Ok_>
    constexpr auto current_slot() noexcept
    {
        if constexpr (Ok_) {
            return compat::addressof(m_data.ok);
        } else {
            return compat::addressof(m_data.err);
        }
    }

    constexpr void destroy_active() noexcept
    {
        if (m_ok) {
            compat::destroy_at(compat::addressof(m_data.ok));
        } else {
            compat::destroy_at(compat::addressof(m_data.err));
        }
    }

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
    template <typename U, std::enable_if_t<resolve_plan<T, U>::legal, int> = 0>
    constexpr explicit general_result_storage_core(wrapper::Ok<U> &&ok)
        : m_ok(true)
    {
        if constexpr (resolve_plan<T, U>::binds_reference) {
            construct_in_place(compat::addressof(m_data.ok), resolve_ok<T>(compat::move(ok)));
        } else {
            construct_in_place(compat::addressof(m_data.ok), compat::in_place,
                               take_payload(compat::move(ok)));
        }
    }

    template <typename G, std::enable_if_t<resolve_plan<E, G>::legal, int> = 0>
    constexpr explicit general_result_storage_core(wrapper::Err<G> &&err)
        : m_ok(false)
    {
        if constexpr (resolve_plan<E, G>::binds_reference) {
            construct_in_place(compat::addressof(m_data.err), resolve_err<E>(compat::move(err)));
        } else {
            construct_in_place(compat::addressof(m_data.err), compat::in_place,
                               take_payload(compat::move(err)));
        }
    }

    constexpr general_result_storage_core(copy_construct_tag,
                                          const general_result_storage_core &other)
        : m_ok(other.m_ok)
    {
        if (m_ok) {
            construct_in_place(compat::addressof(m_data.ok), other.ok_state());
        } else {
            construct_in_place(compat::addressof(m_data.err), other.err_state());
        }
    }

    constexpr general_result_storage_core(
        move_construct_tag,
        general_result_storage_core
            &&other) noexcept(std::is_nothrow_move_constructible_v<wrapper::Ok<T>> &&
                              std::is_nothrow_move_constructible_v<wrapper::Err<E>>)
        : m_ok(other.m_ok)
    {
        if (m_ok) {
            construct_in_place(compat::addressof(m_data.ok), compat::move(other.ok_state()));
        } else {
            construct_in_place(compat::addressof(m_data.err), compat::move(other.err_state()));
        }
    }

    general_result_storage_core(const general_result_storage_core &) = default;
    general_result_storage_core(general_result_storage_core &&) = default;
    general_result_storage_core &operator=(const general_result_storage_core &) = default;
    general_result_storage_core &operator=(general_result_storage_core &&) = default;

    ~general_result_storage_core() = default;

    [[nodiscard]] constexpr bool has_ok() const noexcept
    {
        return m_ok;
    }

    [[nodiscard]] constexpr bool has_err() const noexcept
    {
        return !m_ok;
    }

    constexpr decltype(auto) ok_ref() &
    {
        if constexpr (std::is_lvalue_reference_v<T>) {
            return *ok_state().value;
        } else {
            return (ok_state().value);
        }
    }

    constexpr decltype(auto) ok_ref() const &
    {
        if constexpr (std::is_lvalue_reference_v<T>) {
            return *ok_state().value;
        } else {
            return static_cast<const T &>(ok_state().value);
        }
    }

    constexpr decltype(auto) err_ref() &
    {
        if constexpr (std::is_lvalue_reference_v<E>) {
            return *err_state().value;
        } else {
            return (err_state().value);
        }
    }

    constexpr decltype(auto) err_ref() const &
    {
        if constexpr (std::is_lvalue_reference_v<E>) {
            return *err_state().value;
        } else {
            return static_cast<const E &>(err_state().value);
        }
    }

    constexpr T take_ok() &&
    {
        if constexpr (std::is_lvalue_reference_v<T>) {
            return *ok_state().value;
        } else {
            return compat::move(ok_state().value);
        }
    }

    constexpr E take_err() &&
    {
        if constexpr (std::is_lvalue_reference_v<E>) {
            return *err_state().value;
        } else {
            return compat::move(err_state().value);
        }
    }
};

template <typename T, typename E,
          bool TrivialDtor = std::is_trivially_destructible_v<wrapper::Ok<T>> &&
                             std::is_trivially_destructible_v<wrapper::Err<E>>>
class general_result_storage_dtor_layer;

template <typename T, typename E>
class general_result_storage_dtor_layer<T, E, true> : public general_result_storage_core<T, E> {
    using base = general_result_storage_core<T, E>;

public:
    using base::base;
    using base::operator=;

    general_result_storage_dtor_layer(const general_result_storage_dtor_layer &) = default;
    general_result_storage_dtor_layer(general_result_storage_dtor_layer &&) = default;
    general_result_storage_dtor_layer &operator=(const general_result_storage_dtor_layer &) =
        default;
    general_result_storage_dtor_layer &operator=(general_result_storage_dtor_layer &&) = default;

    ~general_result_storage_dtor_layer() = default;
};

template <typename T, typename E>
class general_result_storage_dtor_layer<T, E, false> : public general_result_storage_core<T, E> {
    using base = general_result_storage_core<T, E>;

public:
    using base::base;
    using base::operator=;

    general_result_storage_dtor_layer(const general_result_storage_dtor_layer &) = default;
    general_result_storage_dtor_layer(general_result_storage_dtor_layer &&) = default;
    general_result_storage_dtor_layer &operator=(const general_result_storage_dtor_layer &) =
        default;
    general_result_storage_dtor_layer &operator=(general_result_storage_dtor_layer &&) = default;

    ~general_result_storage_dtor_layer()
    {
        this->destroy_active();
    }
};

template <typename T, typename E>
inline constexpr bool general_copy_constructible =
    copy_constructible_v<wrapper::Ok<T>> && copy_constructible_v<wrapper::Err<E>>;

template <typename T, typename E>
inline constexpr bool general_move_constructible =
    move_constructible_v<wrapper::Ok<T>> && move_constructible_v<wrapper::Err<E>>;

template <typename T, typename E>
inline constexpr bool general_triv_copy = std::is_trivially_copy_constructible_v<wrapper::Ok<T>> &&
                                          std::is_trivially_copy_constructible_v<wrapper::Err<E>>;

template <typename T, typename E>
inline constexpr bool general_triv_move = std::is_trivially_move_constructible_v<wrapper::Ok<T>> &&
                                          std::is_trivially_move_constructible_v<wrapper::Err<E>>;

template <typename T, typename E>
inline constexpr bool general_triv_dtor = std::is_trivially_destructible_v<wrapper::Ok<T>> &&
                                          std::is_trivially_destructible_v<wrapper::Err<E>>;

template <typename T, typename E>
using general_result_copy_ctor_layer =
    copy_ctor_layer<general_result_storage_dtor_layer<T, E>, general_copy_constructible<T, E>,
                    general_triv_copy<T, E>>;

template <typename T, typename E>
using general_result_move_ctor_layer =
    move_ctor_layer<general_result_copy_ctor_layer<T, E>, general_move_constructible<T, E>,
                    general_triv_move<T, E>>;

template <typename T, typename E>
using general_result_copy_assign_layer =
    copy_assign_layer<general_result_move_ctor_layer<T, E>, general_copy_constructible<T, E>,
                      general_triv_copy<T, E> && general_triv_dtor<T, E> &&
                          std::is_trivially_copy_assignable_v<wrapper::Ok<T>> &&
                          std::is_trivially_copy_assignable_v<wrapper::Err<E>>>;

template <typename T, typename E>
using general_result_storage_impl =
    move_assign_layer<general_result_copy_assign_layer<T, E>, general_move_constructible<T, E>,
                      general_triv_move<T, E> && general_triv_dtor<T, E> &&
                          std::is_trivially_move_assignable_v<wrapper::Ok<T>> &&
                          std::is_trivially_move_assignable_v<wrapper::Err<E>>>;

template <typename T, typename E>
class general_result_storage : public general_result_storage_impl<T, E> {
    using base = general_result_storage_impl<T, E>;

public:
    using base::base;
    using base::operator=;

    general_result_storage(const general_result_storage &) = default;
    general_result_storage(general_result_storage &&) = default;
    general_result_storage &operator=(const general_result_storage &) = default;
    general_result_storage &operator=(general_result_storage &&) = default;

    ~general_result_storage() = default;
};

template <typename T, typename E>
class result_storage : public general_result_storage<T, E> {
    using base = general_result_storage<T, E>;

public:
    using base::base;
};

template <typename T, typename E>
inline constexpr bool ref_partition_inline =
    alignof(T) >= 2 && !std::is_reference_v<E> && std::is_trivially_copyable_v<E> &&
    std::is_trivially_destructible_v<E> && sizeof(E) <= sizeof(std::uintptr_t) / 2 &&
    alignof(E) <= sizeof(std::uintptr_t) / 2;

template <typename T, typename E>
inline constexpr bool ref_partition_paired =
    alignof(T) >= 2 && std::is_lvalue_reference_v<E> && alignof(std::remove_reference_t<E>) >= 2;

template <typename T, typename E>
inline constexpr bool ref_partition_viable =
    ref_partition_inline<T, E> || ref_partition_paired<T, E>;

struct ok_arm_t {};
struct err_arm_t {};

template <typename T, typename E>
class tagged_ref_storage {
    static_assert(native_little_endian, "The tagged ref partition assumes a little-endian layout");

    using word = std::uintptr_t;
    using err_object = std::remove_reference_t<E>;

    static constexpr bool paired = ref_partition_paired<T, E>;

    struct inline_slot {
        std::uint32_t                                         tag;
        std::conditional_t<paired, std::uint32_t, err_object> value;
    };

    union {
        word        m_rep;
        T          *m_ptr;
        inline_slot m_err;
    };

public:
    template <typename U, std::enable_if_t<resolve_plan<T &, U>::legal, int> = 0>
    constexpr explicit tagged_ref_storage(wrapper::Ok<U> &&ok) noexcept
        : tagged_ref_storage(ok_arm_t{}, resolve_ok<T &>(compat::move(ok)).value)
    {
    }

    template <typename G, std::enable_if_t<resolve_plan<E, G>::legal, int> = 0>
    constexpr explicit tagged_ref_storage(wrapper::Err<G> &&err) noexcept
        : tagged_ref_storage(err_arm_t{}, resolve_err<E>(compat::move(err)).value)
    {
    }

    constexpr tagged_ref_storage(ok_arm_t, T *p) noexcept
        : m_ptr(p)
    {
        CPP_RESULT_ASSERT((reinterpret_cast<word>(p) & word{1}) == 0 &&
                          "Ok pointer is not aligned; the low tag bit is occupied.");
    }

    template <bool P = paired, std::enable_if_t<!P, int> = 0>
    constexpr tagged_ref_storage(err_arm_t, const err_object &e) noexcept
        : m_err{1U, e}
    {
    }

    template <bool P = paired, std::enable_if_t<P, int> = 0>
    constexpr tagged_ref_storage(err_arm_t, err_object *e) noexcept
        : m_rep(reinterpret_cast<word>(e) | word{1})
    {
        CPP_RESULT_ASSERT((reinterpret_cast<word>(e) & word{1}) == 0 &&
                          "Err pointer is not aligned; the low tag bit is occupied.");
    }

    tagged_ref_storage(const tagged_ref_storage &) = default;
    tagged_ref_storage(tagged_ref_storage &&) noexcept = default;
    tagged_ref_storage &operator=(const tagged_ref_storage &) = default;
    tagged_ref_storage &operator=(tagged_ref_storage &&) noexcept = default;

    ~tagged_ref_storage() = default;

    [[nodiscard]] constexpr bool has_ok() const noexcept
    {
        return (m_rep & word{1}) == 0;
    }

    [[nodiscard]] constexpr bool has_err() const noexcept
    {
        return !has_ok();
    }

    constexpr T &ok_ref() const noexcept
    {
        return *m_ptr;
    }

    constexpr err_object &err_ref() & noexcept
    {
        if constexpr (paired) {
            return *reinterpret_cast<err_object *>(m_rep & ~word{1});
        } else {
            return m_err.value;
        }
    }

    constexpr std::conditional_t<paired, err_object &, const err_object &> err_ref()
        const & noexcept
    {
        if constexpr (paired) {
            return *reinterpret_cast<err_object *>(m_rep & ~word{1});
        } else {
            return m_err.value;
        }
    }

    constexpr T &take_ok() && noexcept
    {
        return ok_ref();
    }

    constexpr decltype(auto) take_err() && noexcept
    {
        if constexpr (paired) {
            return err_ref();
        } else {
            return compat::move(m_err.value);
        }
    }
};

template <typename T, typename E>
class result_storage<T &, E>
    : public std::conditional_t<ref_partition_viable<T, E>, tagged_ref_storage<T, E>,
                                general_result_storage<T &, E>> {
    using base = std::conditional_t<ref_partition_viable<T, E>, tagged_ref_storage<T, E>,
                                    general_result_storage<T &, E>>;

public:
    using base::base;
};

template <typename T>
class result_storage<T &, void> {
    using policy = storage::nonnull_pointer_policy<T *>;
    storage::optional<T *, policy> m_ok;

public:
    template <typename U, std::enable_if_t<resolve_plan<T &, U>::legal, int> = 0>
    constexpr explicit result_storage(wrapper::Ok<U> &&ok)
    {
        m_ok = resolve_ok<T &>(compat::move(ok)).value;
    }

    constexpr explicit result_storage(wrapper::Err<void>) noexcept
    {
    }

    result_storage(const result_storage &) = default;
    result_storage(result_storage &&) noexcept = default;
    result_storage &operator=(const result_storage &) = default;
    result_storage &operator=(result_storage &&) noexcept = default;

    [[nodiscard]] constexpr bool has_ok() const noexcept
    {
        return m_ok.has_value();
    }

    [[nodiscard]] constexpr bool has_err() const noexcept
    {
        return !m_ok.has_value();
    }

    constexpr T &ok_ref() const noexcept
    {
        return **m_ok;
    }

    constexpr void_value err_ref() const noexcept
    {
        return {};
    }

    constexpr T &take_ok() && noexcept
    {
        return **m_ok;
    }

    constexpr void_value take_err() && noexcept
    {
        return {};
    }
};

template <typename T>
class result_storage<T, void> {
    static_assert(!std::is_void_v<T>, "Use result_storage<void, void>.");

    using stored = stored_type_t<T>;
    storage::optional<stored, niche_policy_t<T>> m_ok;

public:
    template <typename U, std::enable_if_t<resolve_plan<T, U>::legal, int> = 0>
    constexpr explicit result_storage(wrapper::Ok<U> &&ok)
    {
        auto resolved = resolve_ok<T>(compat::move(ok));

        if constexpr (std::is_lvalue_reference_v<T>) {
            m_ok = resolved.value;
        } else {
            m_ok = compat::move(resolved.value);
        }

        CPP_RESULT_ASSERT(m_ok.has_value() && "Ok value equals the reserved empty representation.");
    }

    constexpr explicit result_storage(wrapper::Err<void>) noexcept
    {
    }

    result_storage(const result_storage &) = default;
    result_storage(result_storage &&) noexcept = default;
    result_storage &operator=(const result_storage &) = default;
    result_storage &operator=(result_storage &&) noexcept = default;

    [[nodiscard]] constexpr bool has_ok() const noexcept
    {
        return m_ok.has_value();
    }

    [[nodiscard]] constexpr bool has_err() const noexcept
    {
        return !m_ok.has_value();
    }

    constexpr decltype(auto) ok_ref() &
    {
        if constexpr (std::is_lvalue_reference_v<T>) {
            return **m_ok;
        } else {
            return (*m_ok);
        }
    }

    constexpr decltype(auto) ok_ref() const &
    {
        if constexpr (std::is_lvalue_reference_v<T>) {
            return **m_ok;
        } else {
            return static_cast<const T &>(*m_ok);
        }
    }

    constexpr void_value err_ref() const noexcept
    {
        return {};
    }

    constexpr decltype(auto) take_ok() &&
    {
        if constexpr (std::is_lvalue_reference_v<T>) {
            return **m_ok;
        } else {
            return compat::move(*m_ok);
        }
    }

    constexpr void_value take_err() && noexcept
    {
        return {};
    }
};

template <typename E>
class result_storage<void, E> {
    static_assert(!std::is_void_v<E>, "Use result_storage<void, void>.");

    using stored = stored_type_t<E>;
    storage::optional<stored, niche_policy_t<E>> m_err;

public:
    constexpr explicit result_storage(wrapper::Ok<void>) noexcept
    {
    }

    template <typename G, std::enable_if_t<resolve_plan<E, G>::legal, int> = 0>
    constexpr explicit result_storage(wrapper::Err<G> &&err)
    {
        auto resolved = resolve_err<E>(compat::move(err));

        if constexpr (std::is_lvalue_reference_v<E>) {
            m_err = resolved.value;
        } else {
            m_err = compat::move(resolved.value);
        }

        CPP_RESULT_ASSERT(m_err.has_value() &&
                          "Err value equals the reserved empty representation.");
    }

    result_storage(const result_storage &) = default;
    result_storage(result_storage &&) noexcept = default;
    result_storage &operator=(const result_storage &) = default;
    result_storage &operator=(result_storage &&) noexcept = default;

    [[nodiscard]] constexpr bool has_ok() const noexcept
    {
        return !m_err.has_value();
    }

    [[nodiscard]] constexpr bool has_err() const noexcept
    {
        return m_err.has_value();
    }

    constexpr void_value ok_ref() const noexcept
    {
        return {};
    }

    constexpr decltype(auto) err_ref() &
    {
        if constexpr (std::is_lvalue_reference_v<E>) {
            return **m_err;
        } else {
            return (*m_err);
        }
    }

    constexpr decltype(auto) err_ref() const &
    {
        if constexpr (std::is_lvalue_reference_v<E>) {
            return **m_err;
        } else {
            return static_cast<const E &>(*m_err);
        }
    }

    constexpr void_value take_ok() && noexcept
    {
        return {};
    }

    constexpr decltype(auto) take_err() &&
    {
        if constexpr (std::is_lvalue_reference_v<E>) {
            return **m_err;
        } else {
            return compat::move(*m_err);
        }
    }
};

template <>
class result_storage<void, void> {
    bool m_ok;

public:
    constexpr explicit result_storage(wrapper::Ok<void>) noexcept
        : m_ok(true)
    {
    }

    constexpr explicit result_storage(wrapper::Err<void>) noexcept
        : m_ok(false)
    {
    }

    result_storage(const result_storage &) = default;
    result_storage(result_storage &&) noexcept = default;
    result_storage &operator=(const result_storage &) = default;
    result_storage &operator=(result_storage &&) noexcept = default;

    [[nodiscard]] constexpr bool has_ok() const noexcept
    {
        return m_ok;
    }

    [[nodiscard]] constexpr bool has_err() const noexcept
    {
        return !m_ok;
    }

    constexpr void_value ok_ref() const noexcept
    {
        return {};
    }

    constexpr void_value err_ref() const noexcept
    {
        return {};
    }

    constexpr void_value take_ok() && noexcept
    {
        return {};
    }

    constexpr void_value take_err() && noexcept
    {
        return {};
    }
};

// =================================================================================================
// Caller error location
// =================================================================================================

struct caller {
    const char *file;
    const char *function;

    constexpr caller(const char *file = __builtin_FILE(),
                     const char *function = __builtin_FUNCTION()) noexcept
        : file(file),
          function(function)
    {
    }
};

}  // namespace detail

// =================================================================================================
// One public Result implementation
// =================================================================================================

template <typename T, typename E>
class [[nodiscard]] Result : private detail::result_storage<T, E> {
    static_assert(!std::is_rvalue_reference_v<T>, "Result<T&&, E> is not supported.");
    static_assert(!std::is_rvalue_reference_v<E>, "Result<T, E&&> is not supported.");

    using storage = detail::result_storage<T, E>;

    constexpr storage &storage_ref() & noexcept
    {
        return static_cast<storage &>(*this);
    }

    // afaik C++14 constexpr does not imply const
    constexpr const storage &storage_ref() const & noexcept
    {
        return static_cast<const storage &>(*this);
    }

    constexpr storage &&storage_ref() && noexcept
    {
        return static_cast<storage &&>(*this);
    }

public:
    using ok_type = T;
    using err_type = E;

    template <typename U, std::enable_if_t<detail::resolve_plan<T, U>::legal, int> = 0>
    constexpr Result(wrapper::Ok<U> &&ok)
        : storage(compat::move(ok))
    {
    }

    template <typename G, std::enable_if_t<detail::resolve_plan<E, G>::legal, int> = 0>
    constexpr Result(wrapper::Err<G> &&err)
        : storage(compat::move(err))
    {
    }

    Result(const Result &) = default;
    Result(Result &&) noexcept(std::is_nothrow_move_constructible_v<storage>) = default;
    Result &operator=(const Result &) = default;
    Result &operator=(Result &&) noexcept(std::is_nothrow_move_assignable_v<storage>) = default;

    ~Result() = default;

    // =============================================================================================
    // State
    // =============================================================================================

    [[nodiscard]] constexpr bool is_ok() const noexcept
    {
        return storage_ref().has_ok();
    }

    [[nodiscard]] constexpr bool is_err() const noexcept
    {
        return storage_ref().has_err();
    }

    // =============================================================================================
    // Borrowing access
    // =============================================================================================

    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) unwrap_ref(detail::caller _loc = {}) &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function,
                             "Tried to unwrap_ref a Result containing an error");

        return storage_ref().ok_ref();
    }

    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) unwrap_ref(detail::caller _loc = {}) const &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function,
                             "Tried to unwrap_ref a Result containing an error");

        return storage_ref().ok_ref();
    }

    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    constexpr decltype(auto) unwrap_err_ref(detail::caller _loc = {}) &
    {
        if (!is_err())
            CPP_RESULT_ERROR(_loc.file, _loc.function, "Tried to unwrap_err_ref an Ok Result");

        return storage_ref().err_ref();
    }

    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    constexpr decltype(auto) unwrap_err_ref(detail::caller _loc = {}) const &
    {
        if (!is_err())
            CPP_RESULT_ERROR(_loc.file, _loc.function, "Tried to unwrap_err_ref an Ok Result");

        return storage_ref().err_ref();
    }

    // =============================================================================================
    // Consuming & Lvalue access
    // =============================================================================================

    template <typename U = T, std::enable_if_t<std::is_void_v<U>, int> = 0>
    constexpr void unwrap(detail::caller _loc = {}) const &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function,
                             "Tried to unwrap a Result containing an error");
    }

    template <typename U = T, std::enable_if_t<std::is_void_v<U>, int> = 0>
    constexpr void unwrap_unchecked([[maybe_unused]] detail::caller _loc = {}) const & noexcept
    {
    }

    template <typename G = E, std::enable_if_t<std::is_void_v<G>, int> = 0>
    constexpr void unwrap_err(detail::caller _loc = {}) const &
    {
        if (!is_err())
            CPP_RESULT_ERROR(_loc.file, _loc.function, "Tried to unwrap_err an Ok Result");
    }

    template <typename G = E, std::enable_if_t<std::is_void_v<G>, int> = 0>
    constexpr void unwrap_err_unchecked([[maybe_unused]] detail::caller _loc = {}) const & noexcept
    {
    }

    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) unwrap(detail::caller _loc = {}) &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function,
                             "Tried to unwrap a Result containing an error");

        return storage_ref().ok_ref();
    }

    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) unwrap(detail::caller _loc = {}) const &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function,
                             "Tried to unwrap a Result containing an error");

        return storage_ref().ok_ref();
    }

    constexpr decltype(auto) unwrap(detail::caller _loc = {}) &&
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function,
                             "Tried to unwrap a Result containing an error");

        if constexpr (!std::is_void_v<T>)
            return compat::move(*this).storage_ref().take_ok();
    }

    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) unwrap_unchecked([[maybe_unused]] detail::caller _loc = {}) & noexcept
    {
        return storage_ref().ok_ref();
    }

    template <typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) unwrap_unchecked(
        [[maybe_unused]] detail::caller _loc = {}) const & noexcept
    {
        return storage_ref().ok_ref();
    }

    constexpr decltype(auto) unwrap_unchecked([[maybe_unused]] detail::caller _loc = {}) &&
    {
        if constexpr (!std::is_void_v<T>)
            return compat::move(*this).storage_ref().take_ok();
    }

    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    decltype(auto) unwrap_err(detail::caller _loc = {}) &
    {
        if (!is_err())
            CPP_RESULT_ERROR(_loc.file, _loc.function, "Tried to unwrap_err an Ok Result");

        return storage_ref().err_ref();
    }

    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    constexpr decltype(auto) unwrap_err(detail::caller _loc = {}) const &
    {
        if (!is_err())
            CPP_RESULT_ERROR(_loc.file, _loc.function, "Tried to unwrap_err an Ok Result");

        return storage_ref().err_ref();
    }

    constexpr decltype(auto) unwrap_err(detail::caller _loc = {}) &&
    {
        if (!is_err())
            CPP_RESULT_ERROR(_loc.file, _loc.function, "Tried to unwrap_err an Ok Result");

        if constexpr (!std::is_void_v<E>)
            return compat::move(*this).storage_ref().take_err();
    }

    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    constexpr decltype(auto) unwrap_err_unchecked(
        [[maybe_unused]] detail::caller _loc = {}) & noexcept
    {
        return storage_ref().err_ref();
    }

    template <typename G = E, std::enable_if_t<!std::is_void_v<G>, int> = 0>
    constexpr decltype(auto) unwrap_err_unchecked(
        [[maybe_unused]] detail::caller _loc = {}) const & noexcept
    {
        return storage_ref().err_ref();
    }

    constexpr decltype(auto) unwrap_err_unchecked([[maybe_unused]] detail::caller _loc = {}) &&
    {
        if constexpr (!std::is_void_v<E>)
            return compat::move(*this).storage_ref().take_err();
    }

    template <typename U,
              std::enable_if_t<!std::is_void_v<T> && std::is_constructible_v<T, U &&>, int> = 0>
    constexpr T unwrap_or(U &&fallback) const &
    {
        return is_err() ? static_cast<T>(compat::forward<U>(fallback))
                        : detail::resolve_expression<T>(storage_ref().ok_ref());
    }

    template <typename U,
              std::enable_if_t<!std::is_void_v<T> && std::is_constructible_v<T, U &&>, int> = 0>
    constexpr T unwrap_or(U &&fallback) &&
    {
        return is_err()
                   ? static_cast<T>(compat::forward<U>(fallback))
                   : detail::resolve_expression<T>(compat::move(*this).storage_ref().take_ok());
    }

    template <typename U = T, std::enable_if_t<!std::is_void_v<U> && !std::is_reference_v<U> &&
                                                   std::is_default_constructible_v<U>,
                                               int> = 0>
    constexpr U unwrap_or_default() const &
    {
        return is_err() ? U{}  //
                        : detail::resolve_expression<U>(storage_ref().ok_ref());
    }

    template <typename U = T, std::enable_if_t<!std::is_void_v<U> && !std::is_reference_v<U> &&
                                                   std::is_default_constructible_v<U>,
                                               int> = 0>
    constexpr U unwrap_or_default() &&
    {
        return is_err()
                   ? U{}  //
                   : detail::resolve_expression<U>(compat::move(*this).storage_ref().take_ok());
    }

#if CPP_RESULT_HAS_EXCEPTIONS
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
            throw detail::bad_result_access{};
        } else {
            static_assert(!std::is_lvalue_reference_v<E>,
                          "unwrap_or_throw() is disabled for Result<T, E&>.");
            static_assert(std::is_base_of_v<std::exception, std::remove_reference_t<E>>,
                          "unwrap_or_throw() requires E to derive from std::exception.");

            throw storage_ref().err_ref();
        }
    }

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
            throw detail::bad_result_access{};
        } else {
            static_assert(!std::is_lvalue_reference_v<E>,
                          "unwrap_or_throw() is disabled for Result<T, E&>.");
            static_assert(std::is_base_of_v<std::exception, std::remove_reference_t<E>>,
                          "unwrap_or_throw() requires E to derive from std::exception.");

            throw storage_ref().err_ref();
        }
    }

    constexpr decltype(auto) unwrap_or_throw() &&
    {
        if (is_ok()) {
            if constexpr (std::is_void_v<T>) {
                return;
            } else {
                return compat::move(*this).storage_ref().take_ok();
            }
        }

        if constexpr (std::is_void_v<E>) {
            throw detail::bad_result_access{};
        } else {
            static_assert(!std::is_lvalue_reference_v<E>,
                          "unwrap_or_throw() is disabled for Result<T, E&>.");
            static_assert(std::is_base_of_v<std::exception, std::remove_reference_t<E>>,
                          "unwrap_or_throw() requires E to derive from std::exception.");

            throw compat::move(*this).storage_ref().take_err();
        }
    }
#endif

    template <typename Message, typename U = T, std::enable_if_t<std::is_void_v<U>, int> = 0>
    constexpr void expect(const Message &message, detail::caller _loc = {}) const &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function, message);
    }

    template <typename Message, typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) expect(const Message &message, detail::caller _loc = {}) &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function, message);

        return storage_ref().ok_ref();
    }

    template <typename Message, typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
    constexpr decltype(auto) expect(const Message &message, detail::caller _loc = {}) const &
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function, message);

        return storage_ref().ok_ref();
    }

    template <typename Message>
    constexpr decltype(auto) expect(const Message &message, detail::caller _loc = {}) &&
    {
        if (!is_ok())
            CPP_RESULT_ERROR(_loc.file, _loc.function, message);

        if constexpr (!std::is_void_v<T>)
            return compat::move(*this).storage_ref().take_ok();
    }

    // =============================================================================================
    // map
    // =============================================================================================

    template <typename Fn, typename Call = detail::ok_invoke_plan<T, storage, Fn &&>,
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
        } else {
            decltype(auto) transformed =
                Call::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn));

            return Output(Ok(compat::forward<decltype(transformed)>(transformed)));
        }
    }

    // =============================================================================================
    // map_err
    // =============================================================================================

    template <typename Fn, typename Call = detail::err_invoke_plan<E, storage, Fn &&>,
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
        } else {
            decltype(auto) transformed =
                Call::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn));

            return Output(Err(compat::forward<decltype(transformed)>(transformed)));
        }
    }

    // =============================================================================================
    // map_or
    // =============================================================================================

    template <typename Fn, typename Fallback,
              typename Call = detail::ok_invoke_plan<T, storage, Fn &&>,
              std::enable_if_t<Call::legal, int> = 0>
    [[nodiscard]] constexpr decltype(auto) map_or(Fn &&fn, Fallback &&fallback) &&
    {
        using RawReturn = typename Call::result_type;

        static_assert(!std::is_void_v<RawReturn>,
                      "map_or requires a value-returning callback. Use map_or_else for void.");

        if constexpr (!std::is_void_v<RawReturn>) {
            using Output = detail::map_output_t<RawReturn, T>;
            using FallbackSource = detail::captured_type_t<Fallback &&>;

            static_assert(detail::resolve_plan<Output, FallbackSource>::legal,
                          "map_or fallback cannot be safely resolved to the callback output type.");

            if (is_ok()) {
                decltype(auto) transformed =
                    Call::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn));
                return detail::resolve_expression<Output>(
                    compat::forward<decltype(transformed)>(transformed));
            }

            return detail::resolve_expression<Output>(compat::forward<Fallback>(fallback));
        }
    }

    // =============================================================================================
    // map_or_else
    // =============================================================================================

    template <typename Fn, typename FnOther,
              typename OkCall = detail::ok_invoke_plan<T, storage, Fn &&>,
              typename ErrCall = detail::err_invoke_plan<E, storage, FnOther &&>,
              std::enable_if_t<OkCall::legal && ErrCall::legal, int> = 0>
    [[nodiscard]] constexpr auto map_or_else(Fn &&fn, FnOther &&other) &&
    {
        using OkRet = typename OkCall::result_type;
        using ErrRet = typename ErrCall::result_type;
        using Common = detail::common_value_plan<OkRet, ErrRet>;

        static_assert(Common::legal,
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

    // =============================================================================================
    // and_then
    // =============================================================================================

    template <typename Fn, typename Call = detail::ok_invoke_plan<T, storage, Fn &&>,
              std::enable_if_t<Call::legal, int> = 0>
    [[nodiscard]] constexpr auto and_then(Fn &&fn) &&
    {
        using RawOutput = typename Call::result_type;
        using Output = detail::remove_cvref_t<RawOutput>;

        if constexpr (!detail::is_result_v<Output>) {
            static_assert(detail::is_result_v<Output>, "and_then callback must return a Result.");
        } else {
            static_assert(!std::is_reference_v<RawOutput>,
                          "and_then callback must return its Result by value.");

            using OutputError = detail::result_err_t<Output>;
            using PropagateErr = detail::err_propagation_plan<E, OutputError, storage>;

            static_assert(PropagateErr::legal,
                          "The source Err branch cannot be propagated into the and_then output.");

            if constexpr (PropagateErr::legal) {
                if (is_err())
                    return PropagateErr::template apply<Output>(compat::move(*this).storage_ref());
            }

            return Output(Call::apply(compat::move(*this).storage_ref(), compat::forward<Fn>(fn)));
        }
    }

    // =============================================================================================
    // or_else
    // =============================================================================================

    template <typename Fn, typename Call = detail::err_invoke_plan<E, storage, Fn &&>,
              std::enable_if_t<Call::legal, int> = 0>
    [[nodiscard]] constexpr auto or_else(Fn &&fn) &&
    {
        using RawOutput = typename Call::result_type;
        using Output = detail::remove_cvref_t<RawOutput>;

        if constexpr (!detail::is_result_v<Output>) {
            static_assert(detail::is_result_v<Output>, "or_else callback must return a Result.");
        } else {
            static_assert(!std::is_reference_v<RawOutput>,
                          "or_else callback must return its Result by value.");

            using OutputOk = detail::result_ok_t<Output>;
            using PropagateOk = detail::ok_propagation_plan<T, OutputOk, storage>;

            static_assert(PropagateOk::legal,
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

    template <typename U>
    constexpr friend bool operator==(const wrapper::Ok<U> &lhs, const Result &rhs)
    {
        return rhs == lhs;
    }

    template <typename U>
    constexpr friend bool operator!=(const Result &lhs, const wrapper::Ok<U> &rhs)
    {
        return !(lhs == rhs);
    }

    template <typename U>
    constexpr friend bool operator!=(const wrapper::Ok<U> &lhs, const Result &rhs)
    {
        return !(rhs == lhs);
    }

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

    template <typename G>
    constexpr friend bool operator==(const wrapper::Err<G> &lhs, const Result &rhs)
    {
        return rhs == lhs;
    }

    template <typename G>
    constexpr friend bool operator!=(const Result &lhs, const wrapper::Err<G> &rhs)
    {
        return !(lhs == rhs);
    }

    template <typename G>
    constexpr friend bool operator!=(const wrapper::Err<G> &lhs, const Result &rhs)
    {
        return !(rhs == lhs);
    }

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

    template <typename U, typename G>
    constexpr friend bool operator!=(const Result &lhs, const Result<U, G> &rhs)
    {
        return !(lhs == rhs);
    }
};

}  // namespace cpp::result

#ifdef CPP_RESULT_DETAIL_DEFINED_RESULT_ASSERT
#    undef CPP_RESULT_ASSERT
#    undef CPP_RESULT_DETAIL_DEFINED_RESULT_ASSERT
#endif

#ifdef CPP_RESULT_DETAIL_DEFINED_RESULT_ERROR
#    undef CPP_RESULT_ERROR
#    undef CPP_RESULT_DETAIL_DEFINED_RESULT_ERROR
#endif

#endif  // CPP_RESULT_INCLUDE_RESULT_RESULT_HPP_
