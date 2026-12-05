// SPDX-License-Identifier: MIT

// The checks that the unit tests of seqlib and programs that use seqlib share. A failed check is reported and counted.
// The test goes on after it. One run can then report several failures. A failed SEQLIB_REQUIRE or SEQLIB_REQUIRE_EQ
// returns from the function that contains it instead. The main function of a test can end with Summary.

#pragma once

#include <exception>
#include <iostream>
#include <ostream>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace seqlib::testing
{

// The checks made so far, and those that failed. They're plain ints. The main function of a test may print them.
inline int checks = 0;
inline int failures = 0;

// The text that failures report, such as the case that a loop checks. SetContext sets it. The text stays until the next
// call. Empty for none.
inline std::string context;

// The test that runs. A runner of named tests sets it. Failures report it. Empty for none.
inline std::string test_name;

// Where the checks write: failures and the count of them from Summary to `failure_stream`, and the success from Summary
// to `success_stream`. They're std::cerr and std::cout by default. A test of the checks themselves points the two
// streams at strings.
inline std::ostream* failure_stream = &std::cerr;
inline std::ostream* success_stream = &std::cout;

inline void SetContext(std::string text)
{
    context = std::move(text);
}

// Reports and counts a failure: `what` at `file`:`line`, after the name of the test and before the context.
inline void FailWith(const char* file, int line, const std::string& what)
{
    failures++;

    std::ostream& out = *failure_stream;
    out << file << ':' << line << ": ";
    if (!test_name.empty())
    {
        out << test_name << ": ";
    }
    out << what;
    if (!context.empty())
    {
        out << " (" << context << ')';
    }
    out << '\n' << std::flush;
}

// Reports and counts the failed check of `expression` at `file`:`line`.
inline void Fail(const char* expression, const char* file, int line)
{
    FailWith(file, line, std::string("CHECK failed: ") + expression);
}

// Counts a check. If `ok` is false, it also reports and counts a failure that `what` describes, at `where`, as FailWith
// does. `where` is the place of the call by default. This is for a check whose message has to say more than its
// condition, such as which case failed. Returns `ok`. A test can then skip what depends on it.
inline bool Check(bool ok, const std::string& what, std::source_location where = std::source_location::current())
{
    checks++;

    if (!ok)
    {
        FailWith(where.file_name(), static_cast<int>(where.line()), "CHECK failed: " + what);
    }

    return ok;
}

// Returns the message of the exception of type E that `f` throws, or "" if it throws none. E is std::exception unless
// the call names another type, such as ErrorOf<std::invalid_argument>(f). An exception of a type derived from E counts.
// ErrorOf doesn't catch an exception of any other type. A test can then check the type of the exception too.
template <typename E = std::exception, typename F>
std::string ErrorOf(F f)
{
    std::string message;
    try
    {
        f();
    }
    catch (const E& e)
    {
        message = e.what();
    }

    return message;
}

// Returns true if `f` throws an exception of type E, or of a type derived from E. E is std::exception unless the call
// names another type, such as Throws<std::invalid_argument>(f). An exception of any other type goes on to the caller,
// as with ErrorOf. An exception whose message is empty counts too, where ErrorOf would give "".
template <typename E = std::exception, typename F>
bool Throws(F f)
{
    try
    {
        f();
    }
    catch (const E&)
    {
        return true;
    }

    return false;
}

namespace detail
{

// A whole number of any kind as an integer that std::cmp_equal accepts: an enumeration as its underlying type, and bool
// and the character types as long long or unsigned long long.
template <typename T>
auto AsInteger(T value)
{
    if constexpr (std::is_enum_v<T>)
    {
        return AsInteger(static_cast<std::underlying_type_t<T>>(value));
    }
    else if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, char> || std::is_same_v<T, wchar_t> ||
                       std::is_same_v<T, char8_t> || std::is_same_v<T, char16_t> || std::is_same_v<T, char32_t>)
    {
        if constexpr (std::is_signed_v<T>)
        {
            return static_cast<long long>(value);
        }
        else
        {
            return static_cast<unsigned long long>(value);
        }
    }
    else
    {
        return value;
    }
}

// Whether a value of type T reads as text: a std::string, a std::string_view or a C string.
template <typename T>
inline constexpr bool kIsText = std::is_convertible_v<const T&, std::string_view>;

// A whole number as text: a signed one as signed, and an unsigned one as unsigned.
template <typename T>
std::string IntegerText(T value)
{
    const auto integer = AsInteger(value);
    if constexpr (std::is_signed_v<decltype(integer)>)
    {
        return std::to_string(static_cast<long long>(integer));
    }
    else
    {
        return std::to_string(static_cast<unsigned long long>(integer));
    }
}

} // namespace detail

// Counts a check that two whole numbers are equal, by their values whatever their types, or that two texts are equal.
// On a failure, reports both, each text in quotes on a line of its own. Returns whether they're equal.
template <typename A, typename B>
bool CheckEqual(const A& a, const B& b, const char* a_text, const char* b_text, const char* file, int line)
{
    static_assert(!std::is_floating_point_v<A> && !std::is_floating_point_v<B>,
                  "SEQLIB_CHECK_EQ compares whole numbers or texts; use SEQLIB_CHECK for floating-point values");

    checks++;

    if constexpr (detail::kIsText<A> && detail::kIsText<B>)
    {
        const std::string_view a_value = a;
        const std::string_view b_value = b;
        if (a_value == b_value)
        {
            return true;
        }

        FailWith(file, line,
                 std::string("CHECK_EQ failed: ") + a_text + " == " + b_text + "\n  \"" + std::string(a_value) +
                     "\"\n  \"" + std::string(b_value) + "\"");

        return false;
    }
    else
    {
        if (std::cmp_equal(detail::AsInteger(a), detail::AsInteger(b)))
        {
            return true;
        }

        FailWith(file, line,
                 std::string("CHECK_EQ failed: ") + a_text + " == " + b_text + " (" + detail::IntegerText(a) + " vs " +
                     detail::IntegerText(b) + ")");

        return false;
    }
}

// Prints the result of the run and returns its exit status. After a failure, Summary prints "N check(s) failed" and
// returns 1. Otherwise it prints "`name` tests passed" and returns 0.
inline int Summary(const char* name)
{
    if (failures)
    {
        *failure_stream << failures << " check(s) failed\n" << std::flush;
        return 1;
    }

    *success_stream << name << " tests passed\n" << std::flush;

    return 0;
}

// What the checks wrote while a function ran, and the checks and failures that it added (see Capture).
struct Captured
{
    std::string text;
    int checks = 0;
    int failures = 0;
};

namespace detail
{

// Sets the state of the checks aside while it exists: the counts, the context, the name of the test and the two
// streams. The counts start at 0, the context and the name of the test are empty, and both streams point at `out`. The
// destructor restores the state. It does so when an exception ends the scope of the guard too.
class StateGuard
{
public:
    explicit StateGuard(std::ostream& out)
        : checks_(std::exchange(checks, 0)),
          failures_(std::exchange(failures, 0)),
          context_(std::exchange(context, {})),
          test_name_(std::exchange(test_name, {})),
          failure_stream_(std::exchange(failure_stream, &out)),
          success_stream_(std::exchange(success_stream, &out))
    {
    }

    StateGuard(const StateGuard&) = delete;
    StateGuard& operator=(const StateGuard&) = delete;

    ~StateGuard()
    {
        checks = checks_;
        failures = failures_;
        context = std::move(context_);
        test_name = std::move(test_name_);
        failure_stream = failure_stream_;
        success_stream = success_stream_;
    }

private:
    int checks_;
    int failures_;
    std::string context_;
    std::string test_name_;
    std::ostream* failure_stream_;
    std::ostream* success_stream_;
};

} // namespace detail

// Runs `f` with the state of the checks set aside. Returns what the checks wrote while `f` ran, and the checks and
// failures that `f` added. While `f` runs, the counts start at 0, the context and the name of the test are empty, and
// both streams write to a string. Afterwards Capture restores the counts, the context, the name of the test and the
// streams. It does so when `f` throws too. The exception then goes on to the caller.
//
// A test of the checks, or of a runner built on them, can call Capture. The failures inside `f` then don't count among
// the failures of the test. A lambda can store a result in a local variable, such as the exit status of a runner:
//
//     int status = 0;
//     const Captured run = Capture([&] { status = Summary("demo"); });
template <typename F>
Captured Capture(F f)
{
    std::ostringstream out;
    const detail::StateGuard guard(out);

    f();

    Captured captured;
    captured.text = out.str();
    captured.checks = checks;
    captured.failures = failures;

    return captured;
}

} // namespace seqlib::testing

// Checks `expression`. SEQLIB_CHECK is an expression itself, and can stand where one can.
#define SEQLIB_CHECK(expression)  \
    (::seqlib::testing::checks++, \
     (expression) ? static_cast<void>(0) : ::seqlib::testing::Fail(#expression, __FILE__, __LINE__))

// Checks that two whole numbers, or two texts, are equal. A failure reports both values. SEQLIB_CHECK_EQ is an
// expression too.
#define SEQLIB_CHECK_EQ(a, b) static_cast<void>(::seqlib::testing::CheckEqual((a), (b), #a, #b, __FILE__, __LINE__))

// Like SEQLIB_CHECK and SEQLIB_CHECK_EQ, but a failed check also returns from the function that contains it.
// SEQLIB_REQUIRE and SEQLIB_REQUIRE_EQ work only in a function that returns void. A test checks a count with them
// before it reads the counted items by their index.
#define SEQLIB_REQUIRE(expression)                                    \
    do                                                                \
    {                                                                 \
        ::seqlib::testing::checks++;                                  \
        if (!(expression))                                            \
        {                                                             \
            ::seqlib::testing::Fail(#expression, __FILE__, __LINE__); \
            return;                                                   \
        }                                                             \
    } while (0)

#define SEQLIB_REQUIRE_EQ(a, b)                                                   \
    do                                                                            \
    {                                                                             \
        if (!::seqlib::testing::CheckEqual((a), (b), #a, #b, __FILE__, __LINE__)) \
        {                                                                         \
            return;                                                               \
        }                                                                         \
    } while (0)
