#pragma once

// The one place that detects the compiler, platform, standard library and
// sanitizers, and spells compiler-specific attributes. Everything else asks
// through these macros and never tests __GNUC__, __linux__, NDEBUG,
// __cpp_lib_* or __has_feature itself.
//
// Detection macros are always defined, to 0 or 1:
//   #if MY_PROJECT_LINUX && MY_PROJECT_X86_64
// A misspelt one would silently count as 0 in #if, so the build uses -Wundef
// to turn that into a warning (cmake/Warnings.cmake).
//
// MY_PROJECT_PP_FOR_EACH and MY_PROJECT_ATTRIBUTE need MSVC's conforming
// preprocessor
// (/Zc:preprocessor, set in cmake/Warnings.cmake). A project that uses the
// installed library may not pass it, so keep those two out of public headers.

// NOLINTBEGIN(cppcoreguidelines-macro-usage)
// NOLINTBEGIN(cppcoreguidelines-macro-to-enum,modernize-macro-to-enum)
// The 0/1 detection macros are read by #if, which cannot see an enum, so they
// stay macros.

// Used only by the macros below, so each is kept for the files that expand
// them.
#include <cstdlib> // IWYU pragma: keep (MY_PROJECT_TERMINATE)
#include <utility> // IWYU pragma: keep
#include <version> // IWYU pragma: keep (__cpp_lib_* feature-test macros)

// ---- Probes, safe on compilers that lack them ------------------------------

#ifdef __has_include
#define MY_PROJECT_HAS_INCLUDE(...) __has_include(__VA_ARGS__)
#else
#define MY_PROJECT_HAS_INCLUDE(...) 0
#endif

#ifdef __has_feature
#define MY_PROJECT_HAS_FEATURE(x) __has_feature(x)
#else
#define MY_PROJECT_HAS_FEATURE(x) 0
#endif

#ifdef __has_attribute
#define MY_PROJECT_HAS_ATTRIBUTE(x) __has_attribute(x)
#else
#define MY_PROJECT_HAS_ATTRIBUTE(x) 0
#endif

#ifdef __has_cpp_attribute
#define MY_PROJECT_HAS_CPP_ATTRIBUTE(x) __has_cpp_attribute(x)
#else
#define MY_PROJECT_HAS_CPP_ATTRIBUTE(x) 0
#endif

#ifdef __has_builtin
#define MY_PROJECT_HAS_BUILTIN(x) __has_builtin(x)
#else
#define MY_PROJECT_HAS_BUILTIN(x) 0
#endif

#define MY_PROJECT_PP_STRINGIZE_(...) #__VA_ARGS__

/// A pragma usable in a macro: MY_PROJECT_PRAGMA(clang diagnostic push)
#if defined(_MSC_VER) && !defined(__clang__)
#define MY_PROJECT_PRAGMA(...) __pragma(__VA_ARGS__)
#else
#define MY_PROJECT_PRAGMA(...) _Pragma(MY_PROJECT_PP_STRINGIZE_(__VA_ARGS__))
#endif

// ---- Preprocessor helpers (C++20 __VA_OPT__) --------------------------------

#define MY_PROJECT_PP_PARENS ()
#define MY_PROJECT_PP_EXPAND(...)                                              \
	MY_PROJECT_PP_EXPAND4_(MY_PROJECT_PP_EXPAND4_(__VA_ARGS__))
#define MY_PROJECT_PP_EXPAND4_(...)                                            \
	MY_PROJECT_PP_EXPAND3_(MY_PROJECT_PP_EXPAND3_(__VA_ARGS__))
#define MY_PROJECT_PP_EXPAND3_(...)                                            \
	MY_PROJECT_PP_EXPAND2_(MY_PROJECT_PP_EXPAND2_(__VA_ARGS__))
// cppcheck's preprocessor cannot follow the deferred __VA_OPT__ recursion of
// MY_PROJECT_PP_FOR_EACH_ (it reports the expansion as failing here); compilers
// do.
// cppcheck-suppress preprocessorErrorDirective
#define MY_PROJECT_PP_EXPAND2_(...)                                            \
	MY_PROJECT_PP_EXPAND1_(MY_PROJECT_PP_EXPAND1_(__VA_ARGS__))
#define MY_PROJECT_PP_EXPAND1_(...) __VA_ARGS__

/// MY_PROJECT_PP_FOR_EACH(m, a, b, c) -> m(a) m(b) m(c); up to a few hundred
/// items.
#define MY_PROJECT_PP_FOR_EACH(macro, ...)                                     \
	__VA_OPT__(                                                                \
		MY_PROJECT_PP_EXPAND(MY_PROJECT_PP_FOR_EACH_(macro, __VA_ARGS__)))
#define MY_PROJECT_PP_FOR_EACH_(macro, first, ...)                             \
	macro(first)                                                               \
		__VA_OPT__(MY_PROJECT_PP_FOR_EACH_AGAIN_ MY_PROJECT_PP_PARENS(         \
			macro, __VA_ARGS__))
#define MY_PROJECT_PP_FOR_EACH_AGAIN_() MY_PROJECT_PP_FOR_EACH_

// ---- Compiler --------------------------------------------------------------
// clang-cl is clang and also defines _MSC_VER; MY_PROJECT_MSVC is cl.exe only.
// *_VERSION is major*100+minor (MSVC: _MSC_VER), 0 for another compiler.

#ifdef __clang__
#define MY_PROJECT_CLANG 1
#define MY_PROJECT_CLANG_VERSION (__clang_major__ * 100 + __clang_minor__)
#else
#define MY_PROJECT_CLANG 0
#define MY_PROJECT_CLANG_VERSION 0
#endif

#if defined(__clang__) && defined(_MSC_VER)
#define MY_PROJECT_CLANG_CL 1
#else
#define MY_PROJECT_CLANG_CL 0
#endif

#if defined(__clang__) && defined(__apple_build_version__)
#define MY_PROJECT_APPLE_CLANG 1
#else
#define MY_PROJECT_APPLE_CLANG 0
#endif

#if defined(__GNUC__) && !defined(__clang__)
#define MY_PROJECT_GCC 1
#define MY_PROJECT_GCC_VERSION (__GNUC__ * 100 + __GNUC_MINOR__)
#else
#define MY_PROJECT_GCC 0
#define MY_PROJECT_GCC_VERSION 0
#endif

#if defined(_MSC_VER) && !defined(__clang__)
#define MY_PROJECT_MSVC 1
#define MY_PROJECT_MSVC_VERSION _MSC_VER
#else
#define MY_PROJECT_MSVC 0
#define MY_PROJECT_MSVC_VERSION 0
#endif

/// GCC or clang: understands GNU attributes and __attribute__.
#define MY_PROJECT_GNU_LIKE (MY_PROJECT_GCC || MY_PROJECT_CLANG)

/// The function's name for diagnostics, as the compiler spells it.
#if MY_PROJECT_GNU_LIKE
#define MY_PROJECT_PRETTY_FUNCTION __PRETTY_FUNCTION__
#elif MY_PROJECT_MSVC
#define MY_PROJECT_PRETTY_FUNCTION __FUNCSIG__
#else
#define MY_PROJECT_PRETTY_FUNCTION __func__
#endif

// ---- Operating system and architecture -------------------------------------

#ifdef _WIN32
#define MY_PROJECT_WINDOWS 1
#else
#define MY_PROJECT_WINDOWS 0
#endif

#ifdef __linux__
#define MY_PROJECT_LINUX 1
#else
#define MY_PROJECT_LINUX 0
#endif

#ifdef __APPLE__
#define MY_PROJECT_APPLE 1
#else
#define MY_PROJECT_APPLE 0
#endif

#define MY_PROJECT_POSIX (!MY_PROJECT_WINDOWS)

#if defined(__x86_64__) || defined(_M_X64)
#define MY_PROJECT_X86_64 1
#else
#define MY_PROJECT_X86_64 0
#endif

#if defined(__aarch64__) || defined(_M_ARM64)
#define MY_PROJECT_AARCH64 1
#else
#define MY_PROJECT_AARCH64 0
#endif

// ---- Build mode ------------------------------------------------------------

#ifdef NDEBUG
#define MY_PROJECT_DEBUG 0
#else
#define MY_PROJECT_DEBUG 1
#endif

// ---- Sanitizers ------------------------------------------------------------

#if defined(__SANITIZE_ADDRESS__) || MY_PROJECT_HAS_FEATURE(address_sanitizer)
#define MY_PROJECT_ASAN 1
#else
#define MY_PROJECT_ASAN 0
#endif

#if defined(__SANITIZE_THREAD__) || MY_PROJECT_HAS_FEATURE(thread_sanitizer)
#define MY_PROJECT_TSAN 1
#else
#define MY_PROJECT_TSAN 0
#endif

#if MY_PROJECT_HAS_FEATURE(memory_sanitizer)
#define MY_PROJECT_MSAN 1
#else
#define MY_PROJECT_MSAN 0
#endif

#if MY_PROJECT_HAS_FEATURE(realtime_sanitizer)
#define MY_PROJECT_RTSAN 1
#else
#define MY_PROJECT_RTSAN 0
#endif

/// A sanitizer whose runtime makes system calls of its own (shadow memory,
/// symbolizers). UBSan is not one: its runtime is silent until it reports.
#define MY_PROJECT_SANITIZER_RUNTIME                                           \
	(MY_PROJECT_ASAN || MY_PROJECT_TSAN || MY_PROJECT_MSAN || MY_PROJECT_RTSAN)

// ---- Language support ------------------------------------------------------

/// 1 when C++ exceptions are compiled out (-fno-exceptions, /EHs-c-): throw
/// and try/catch do not compile, and the standard library aborts instead of
/// throwing. GCC and clang define __cpp_exceptions (and __EXCEPTIONS) when
/// they are on; MSVC defines _CPPUNWIND.
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
#define MY_PROJECT_NO_STDCPP_EXCEPTION 0
#else
#define MY_PROJECT_NO_STDCPP_EXCEPTION 1
#endif

/// try / catch / throw that still compile with exceptions off, where the try
/// body always runs, no handler does, and a throw terminates:
///   MY_PROJECT_EH_TRY { may_throw(); }
///   MY_PROJECT_EH_CATCH(const std::exception &e) { handle(e); }
///   MY_PROJECT_EH_CATCH_ALL { handle_other(); }
/// A handler written with them must also be valid when it is never entered.
#if MY_PROJECT_NO_STDCPP_EXCEPTION
#define MY_PROJECT_EH_TRY if constexpr (true)
#define MY_PROJECT_EH_CATCH(...)                                               \
	else if constexpr (__VA_ARGS__ = ::my_project::detail::catch_any_lvalue;   \
					   false)
#define MY_PROJECT_EH_CATCH_ALL else if constexpr (false)
#define MY_PROJECT_EH_THROW(...) MY_PROJECT_TERMINATE()
#else
#define MY_PROJECT_EH_TRY try
#define MY_PROJECT_EH_CATCH(...) catch (__VA_ARGS__)
#define MY_PROJECT_EH_CATCH_ALL catch (...)
#define MY_PROJECT_EH_THROW(...) throw __VA_ARGS__
#endif

namespace my_project::detail {
/// Stand-in exception object for a handler that is never entered.
inline constexpr struct CatchAnyLvalue {
	template <typename T>
	constexpr
	operator T &() const noexcept; // NOLINT(google-explicit-constructor)
} catch_any_lvalue{};
} // namespace my_project::detail

// ---- Control flow ----------------------------------------------------------

/// Tells the compiler this point cannot be reached (undefined behaviour if it
/// is): std::unreachable where the library has it, else the builtin.
#if defined(__cpp_lib_unreachable) && __cpp_lib_unreachable >= 202'202L
#define MY_PROJECT_UNREACHABLE() ::std::unreachable()
#elif MY_PROJECT_HAS_BUILTIN(__builtin_unreachable)
#define MY_PROJECT_UNREACHABLE() __builtin_unreachable()
#elif MY_PROJECT_MSVC
#define MY_PROJECT_UNREACHABLE() __assume(false)
#else
#define MY_PROJECT_UNREACHABLE() MY_PROJECT_TERMINATE()
#endif

/// Ends the process now with SIGABRT, without unwinding or running a terminate
/// handler.
#define MY_PROJECT_TERMINATE() ::std::abort()

// ---- Library features ------------------------------------------------------

/// backtrace() and friends.
#define MY_PROJECT_HAS_EXECINFO MY_PROJECT_HAS_INCLUDE(<execinfo.h>)

/// std::add_sat and friends (C++26).
#ifdef __cpp_lib_saturation_arithmetic
#define MY_PROJECT_HAS_SATURATION_ARITHMETIC 1
#else
#define MY_PROJECT_HAS_SATURATION_ARITHMETIC 0
#endif

/// Heterogeneous erase on the associative containers (C++23).
#if defined(__cpp_lib_associative_heterogeneous_erasure) &&                    \
	__cpp_lib_associative_heterogeneous_erasure >= 202'110L
#define MY_PROJECT_HAS_HETEROGENEOUS_ERASE 1
#else
#define MY_PROJECT_HAS_HETEROGENEOUS_ERASE 0
#endif

// ---- Attributes ------------------------------------------------------------

/// [[no_unique_address]], spelled the way the compiler honours it: MSVC and
/// clang-cl accept the standard spelling but ignore it, and only lay out an
/// empty member (a stateless allocator, say) in zero bytes under
/// [[msvc::no_unique_address]].
#if MY_PROJECT_HAS_CPP_ATTRIBUTE(msvc::no_unique_address)
#define MY_PROJECT_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
#elif MY_PROJECT_HAS_CPP_ATTRIBUTE(no_unique_address)
#define MY_PROJECT_NO_UNIQUE_ADDRESS [[no_unique_address]]
#else
#define MY_PROJECT_NO_UNIQUE_ADDRESS
#endif

/// [[lifetimebound]]: the result refers to this parameter (or, after a member
/// function's parameter list, to the object), so the compiler warns when it
/// outlives an argument that is plainly a temporary or a local. It cannot see
/// lifetimes decided at run time, such as an operation state still running
/// after its owner is gone. clang (clang-cl too) and MSVC spell it in their
/// own namespace; GCC has no such attribute, and it is a no-op there.
#if MY_PROJECT_HAS_CPP_ATTRIBUTE(clang::lifetimebound)
#define MY_PROJECT_LIFETIMEBOUND [[clang::lifetimebound]]
#elif MY_PROJECT_HAS_CPP_ATTRIBUTE(msvc::lifetimebound)
#define MY_PROJECT_LIFETIMEBOUND [[msvc::lifetimebound]]
#else
#define MY_PROJECT_LIFETIMEBOUND
#endif

/// [[clang::lifetime_capture_by(x)]]: the parameter is kept by x (`this`, or
/// another parameter), so clang warns when x outlives it. A no-op elsewhere.
#if MY_PROJECT_HAS_CPP_ATTRIBUTE(clang::lifetime_capture_by)
#define MY_PROJECT_CAPTURED_BY(...) [[clang::lifetime_capture_by(__VA_ARGS__)]]
#else
#define MY_PROJECT_CAPTURED_BY(...)
#endif

/// [[gsl::Owner]]: the type owns what it refers to, so clang's lifetime
/// analysis can warn when a pointer into one outlives it. A no-op elsewhere.
#if MY_PROJECT_HAS_CPP_ATTRIBUTE(gsl::Owner)
#define MY_PROJECT_OWNER [[gsl::Owner]]
#else
#define MY_PROJECT_OWNER
#endif

/// [[gsl::Pointer]]: the type refers to something another object owns, so
/// clang's lifetime analysis can warn when one outlives a temporary it was
/// built from. A no-op elsewhere.
#if MY_PROJECT_HAS_CPP_ATTRIBUTE(gsl::Pointer)
#define MY_PROJECT_POINTER [[gsl::Pointer]]
#else
#define MY_PROJECT_POINTER
#endif

/// `= delete("why")` (C++26) carries the explanation into the diagnostic,
/// worth having where what a caller should do instead is not obvious. Guarded
/// on the language version as well as the feature macro because Clang defines
/// __cpp_deleted_function under -std=c++23, where the syntax is still an
/// extension that -Wc++26-extensions with warnings as errors would fail. Plain
/// `= delete` before C++26.
#if defined(__cpp_deleted_function) && __cplusplus > 202'302L
#define MY_PROJECT_DELETE(reason) = delete (reason)
#else
#define MY_PROJECT_DELETE(reason) = delete
#endif

/// [[gnu::const]]: return depends only on arguments; no memory reads.
/// [[gnu::pure]]:  return depends on arguments and readable memory, no writes.
/// [[gnu::hot]]:   function is on a hot path; optimise more aggressively.
/// [[gnu::cold]]:  function is rarely called (a failure path); optimise for
///                 size and move it out of the hot code.
/// All are no-ops on compilers that do not understand GNU attributes.
#if MY_PROJECT_GNU_LIKE
#define MY_PROJECT_CONST_FN [[gnu::const]]
#define MY_PROJECT_PURE_FN [[gnu::pure]]
#define MY_PROJECT_HOT_FN [[gnu::hot]]
#define MY_PROJECT_COLD_FN [[gnu::cold]]
#else
#define MY_PROJECT_CONST_FN
#define MY_PROJECT_PURE_FN
#define MY_PROJECT_HOT_FN
#define MY_PROJECT_COLD_FN
#endif

/// Inline every call the function makes, where the compiler can.
#if MY_PROJECT_GNU_LIKE
#define MY_PROJECT_FLATTEN_FN [[gnu::flatten]]
#elif MY_PROJECT_HAS_CPP_ATTRIBUTE(msvc::forceinline_calls)
#define MY_PROJECT_FLATTEN_FN [[msvc::forceinline_calls]]
#else
#define MY_PROJECT_FLATTEN_FN
#endif

/// Declaration-leading attributes in one list. The ones that should say why
/// are written as calls, the rest as bare names:
///   MY_PROJECT_ATTRIBUTE(
///       nodiscard("the error is the only sign it failed"), pure)
///   bool f(int);
/// Names: nodiscard("reason"), deprecated("reason"), noreturn, pure, const,
/// hot, cold, flatten. A reason is the point of the call form, so a bare
/// nodiscard or deprecated is left unexpanded and fails to compile; write
/// [[nodiscard]] when no reason is due. Attributes that go after the declarator
/// (lifetimebound, nonblocking) are spelled on their own. cppcheck sees none of
/// them: some versions cannot expand the recursion, and attributes do not
/// change what it checks.
#ifdef __CPPCHECK__
#define MY_PROJECT_ATTRIBUTE(...)
#else
#define MY_PROJECT_ATTRIBUTE(...)                                              \
	MY_PROJECT_PP_FOR_EACH(MY_PROJECT_ATTR_ITEM_, __VA_ARGS__)
#endif
#define MY_PROJECT_ATTR_ITEM_(item) MY_PROJECT_ATTR_CASE_##item
#define MY_PROJECT_ATTR_CASE_nodiscard(...)                                    \
	[[nodiscard __VA_OPT__((__VA_ARGS__))]]
#define MY_PROJECT_ATTR_CASE_deprecated(...)                                   \
	[[deprecated __VA_OPT__((__VA_ARGS__))]]
#define MY_PROJECT_ATTR_CASE_pure MY_PROJECT_PURE_FN
#define MY_PROJECT_ATTR_CASE_const MY_PROJECT_CONST_FN
#define MY_PROJECT_ATTR_CASE_hot MY_PROJECT_HOT_FN
#define MY_PROJECT_ATTR_CASE_cold MY_PROJECT_COLD_FN
#define MY_PROJECT_ATTR_CASE_flatten MY_PROJECT_FLATTEN_FN
#define MY_PROJECT_ATTR_CASE_noreturn [[noreturn]]

/// Function effects (clang 20+): a statically checked promise about what a
/// function may do, enforced under -Wfunction-effects and, at run time, by
/// RealtimeSanitizer (-fsanitize=realtime).
/// - MY_PROJECT_NONBLOCKING: calls nothing that may block (no lock, I/O, sleep)
/// and,
///   because clang implies it, nothing that allocates or throws.
/// - MY_PROJECT_NONALLOCATING: allocates nothing, but may still block.
/// Placed after the declarator, as clang requires for a type attribute:
///   int f() const noexcept MY_PROJECT_NONBLOCKING;
/// Callees must carry the attribute or have a visible definition clang can
/// infer it from. A call into code that is nonblocking in practice but cannot
/// say so (a vDSO clock read) is vouched for with
/// MY_PROJECT_TRUSTED_NONBLOCKING_*. No-ops elsewhere.
#if MY_PROJECT_CLANG && MY_PROJECT_HAS_CPP_ATTRIBUTE(clang::nonblocking)
#define MY_PROJECT_NONBLOCKING [[clang::nonblocking]]
#define MY_PROJECT_NONALLOCATING [[clang::nonallocating]]
#define MY_PROJECT_TRUSTED_NONBLOCKING_BEGIN                                   \
	_Pragma("clang diagnostic push")                                           \
		_Pragma("clang diagnostic ignored \"-Wfunction-effects\"")
#define MY_PROJECT_TRUSTED_NONBLOCKING_END _Pragma("clang diagnostic pop")
#else
#define MY_PROJECT_NONBLOCKING
#define MY_PROJECT_NONALLOCATING
#define MY_PROJECT_TRUSTED_NONBLOCKING_BEGIN
#define MY_PROJECT_TRUSTED_NONBLOCKING_END
#endif

/// Leave a function out of AddressSanitizer's instrumentation, for code that
/// must run when the stack or heap may be broken, such as a crash handler.
#if MY_PROJECT_GNU_LIKE
#define MY_PROJECT_NO_SANITIZE_ADDRESS __attribute__((no_sanitize_address))
#else
#define MY_PROJECT_NO_SANITIZE_ADDRESS
#endif

// NOLINTEND(cppcoreguidelines-macro-to-enum,modernize-macro-to-enum)
// NOLINTEND(cppcoreguidelines-macro-usage)
