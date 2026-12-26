// Trolli Slicer: the part of Catch2 that tests/fff_print uses, for builds without network. Unlike mini_catch a test case runs once for
// every way through its sections and generators, as with Catch2: each run starts with a fresh setup and enters one section per level.
#pragma once

#include <cmath>
#include <cstdio>
#include <exception>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace trolli_catch {

struct Case { std::string name; void (*fn)(); };
struct Abort {};

struct State
{
    std::vector<Case>                      cases;
    int                                    failures { 0 };
    long                                   checks { 0 };
    std::string                            messages;
    // The way through the current test case: the choice made at each fork and how many there are.
    std::vector<std::pair<size_t, size_t>> way;
    size_t                                 fork { 0 };
    struct Level { bool seen { false }, entered { false }; };
    std::vector<Level>                     levels { Level() };
    // A run that passed all sections of a level without entering one: Catch2 does not make such a run, it does not count.
    bool                                   empty_run { false };

    void leave_level()
    {
        empty_run |= levels.back().seen && !levels.back().entered;
        levels.pop_back();
    }

    size_t choose(size_t count)
    {
        if (fork == way.size())
            way.emplace_back(0, count);
        return way[fork++].first;
    }
    bool next_way()
    {
        while (!way.empty() && ++way.back().first >= way.back().second)
            way.pop_back();
        fork      = 0;
        levels    = {Level()};
        empty_run = false;
        return !way.empty();
    }
};
inline State& state() { static State s; return s; }

struct Register { Register(const std::string& name, void (*fn)()) { state().cases.push_back({name, fn}); } };

class Section
{
public:
    explicit Section(const std::string&)
    {
        State& s = state();
        m_active = !s.levels.back().entered && s.choose(2) == 0;
        s.levels.back().seen = true;
        if (m_active) {
            s.levels.back().entered = true;
            s.levels.emplace_back();
        }
    }
    ~Section() { if (m_active) state().leave_level(); }
    Section(const Section&) = delete;
    explicit operator bool() const { return m_active; }
private:
    bool m_active;
};

template<typename T, typename... Ts> auto generate(T first, Ts... rest)
{
    const T all[] = {first, T(rest)...};
    return all[state().choose(1 + sizeof...(rest))];
}

inline bool check(bool ok, const char* expression, const char* file, int line)
{
    ++state().checks;
    if (!ok) {
        ++state().failures;
        state().messages += std::string(file) + ":" + std::to_string(line) + ": failed: " + expression + "\n";
    }
    return ok;
}

} // namespace trolli_catch

#define TROLLI_CAT2(a, b) a##b
#define TROLLI_CAT(a, b) TROLLI_CAT2(a, b)
#define TROLLI_CASE(fn, reg, name) static void fn(); static const trolli_catch::Register reg(name, &fn); static void fn()
#define TROLLI_TEXT(...) ([&]() { std::ostringstream trolli_text; trolli_text << __VA_ARGS__; return trolli_text.str(); }())
#define TEST_CASE(name, ...) TROLLI_CASE(TROLLI_CAT(trolli_test_, __LINE__), TROLLI_CAT(trolli_register_, __LINE__), name)
#define SCENARIO(name, ...) TEST_CASE(std::string("Scenario: ") + name)
#define TROLLI_SECTION(text) if (const trolli_catch::Section TROLLI_CAT(trolli_section_, __LINE__){text})
#define SECTION(name, ...) TROLLI_SECTION(name)
#define DYNAMIC_SECTION(...) TROLLI_SECTION(TROLLI_TEXT(__VA_ARGS__))
#define GIVEN(name) TROLLI_SECTION(name)
#define AND_GIVEN(name) TROLLI_SECTION(name)
#define WHEN(name) TROLLI_SECTION(name)
#define AND_WHEN(name) TROLLI_SECTION(name)
#define THEN(name) TROLLI_SECTION(name)
#define AND_THEN(name) TROLLI_SECTION(name)
#define GENERATE(...) trolli_catch::generate(__VA_ARGS__)
#define INFO(...) ((void) 0)
#define UNSCOPED_INFO(...) ((void) 0)
#define CAPTURE(...) ((void) 0)
#define TROLLI_REQUIRE(...) do { if (!(__VA_ARGS__)) throw trolli_catch::Abort(); } while (false)
#define CHECK(...) trolli_catch::check(static_cast<bool>(__VA_ARGS__), #__VA_ARGS__, __FILE__, __LINE__)
#define CHECK_FALSE(...) trolli_catch::check(!static_cast<bool>(__VA_ARGS__), "false: " #__VA_ARGS__, __FILE__, __LINE__)
#define REQUIRE(...) TROLLI_REQUIRE(CHECK(__VA_ARGS__))
#define REQUIRE_FALSE(...) TROLLI_REQUIRE(CHECK_FALSE(__VA_ARGS__))
#define CHECK_THAT(value, ...) trolli_catch::check((__VA_ARGS__).match(value), #value " ~ " #__VA_ARGS__, __FILE__, __LINE__)
#define REQUIRE_THAT(value, ...) TROLLI_REQUIRE(CHECK_THAT(value, __VA_ARGS__))
#define SUCCEED(...) CHECK(true)
#define FAIL(...) REQUIRE(false)
#define TROLLI_THROWS(expression, declaration, on_catch) ([&]() -> bool { try { (void) (expression); } catch (declaration) { on_catch } catch (...) {} return false; }())
#define REQUIRE_THROWS_AS(expression, ...) TROLLI_REQUIRE(trolli_catch::check(TROLLI_THROWS(expression, const __VA_ARGS__&, return true;), #expression " throws " #__VA_ARGS__, __FILE__, __LINE__))
#define REQUIRE_THROWS_WITH(expression, text) TROLLI_REQUIRE(trolli_catch::check(TROLLI_THROWS(expression, const std::exception& error, return std::string(error.what()) == (text);), #expression " throws " #text, __FILE__, __LINE__))
#define REQUIRE_NOTHROW(...) TROLLI_REQUIRE(trolli_catch::check([&]() -> bool { try { (void) (__VA_ARGS__); return true; } catch (...) { return false; } }(), #__VA_ARGS__ " does not throw", __FILE__, __LINE__))
