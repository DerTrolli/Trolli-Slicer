// Trolli Slicer: the few Catch2 macros the gradient tests use, for the Flatpak build, which has no network to fetch
// Catch2. Sections of a test case simply run one after another, so they must not rely on a fresh setup each.
#pragma once

#include <cstdio>
#include <vector>

namespace trolli_catch {

struct Case
{
    const char *name;
    void (*fn)();
};

inline std::vector<Case> &cases()
{
    static std::vector<Case> all;
    return all;
}

inline int &failures()
{
    static int count = 0;
    return count;
}

struct Abort
{};

struct Register
{
    Register(const char *name, void (*fn)()) { cases().push_back({name, fn}); }
};

inline bool check(bool ok, const char *expression, const char *file, int line)
{
    if (!ok) {
        ++failures();
        std::printf("%s:%d: failed: %s\n", file, line, expression);
    }
    return ok;
}

} // namespace trolli_catch

#define TROLLI_CAT2(a, b) a##b
#define TROLLI_CAT(a, b) TROLLI_CAT2(a, b)
#define TROLLI_CASE(fn, reg, name)                            \
    static void                         fn();                 \
    static const trolli_catch::Register reg(name, &fn);       \
    static void                         fn()
#define TEST_CASE(name, ...) TROLLI_CASE(TROLLI_CAT(trolli_test_, __LINE__), TROLLI_CAT(trolli_register_, __LINE__), name)
#define SECTION(...) if (true)
#define CHECK(...) trolli_catch::check(static_cast<bool>(__VA_ARGS__), #__VA_ARGS__, __FILE__, __LINE__)
#define CHECK_FALSE(...) trolli_catch::check(!static_cast<bool>(__VA_ARGS__), "false: " #__VA_ARGS__, __FILE__, __LINE__)
#define REQUIRE(...)                 \
    do {                             \
        if (!CHECK(__VA_ARGS__))     \
            throw trolli_catch::Abort(); \
    } while (false)
#define REQUIRE_FALSE(...)             \
    do {                               \
        if (!CHECK_FALSE(__VA_ARGS__)) \
            throw trolli_catch::Abort(); \
    } while (false)
#define INFO(...) ((void) 0)
#define CHECK_THAT(value, matcher) trolli_catch::check((matcher).match(value), #value " ~ " #matcher, __FILE__, __LINE__)
