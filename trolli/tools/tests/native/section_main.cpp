// Trolli Slicer: runs the original tests of tests/fff_print. trolli_print_tests [part of a name]; exit code 1 when a check failed.
#include <catch2/catch_test_macros.hpp>
#include "libslic3r/Utils.hpp"

int main(int argc, char** argv)
{
    Slic3r::set_logging_level(2);
    Slic3r::set_resources_dir(TEST_RESOURCES_DIR);
    const std::string    filter = argc > 1 ? argv[1] : "";
    trolli_catch::State& s      = trolli_catch::state();
    int                  count = 0, failed = 0;
    for (const trolli_catch::Case& test : s.cases) {
        if (test.name.find(filter) == std::string::npos)
            continue;
        const int before = s.failures;
        int       ways   = 0;
        s.way.clear();
        do {
            const int  failures = s.failures;
            const long checks   = s.checks;
            s.messages.clear();
            ++ways;
            try {
                test.fn();
            } catch (const trolli_catch::Abort&) {
            } catch (const std::exception& error) {
                ++s.failures;
                s.messages += std::string("exception: ") + error.what() + "\n";
            }
            s.leave_level();
            if (s.empty_run) {
                --ways;
                s.failures = failures;
                s.checks   = checks;
            } else
                std::printf("%s", s.messages.c_str());
        } while (s.next_way());
        ++count;
        failed += before != s.failures;
        std::printf("%s %s (%d runs)\n", before == s.failures ? "ok    " : "FAILED", test.name.c_str(), ways);
        std::fflush(stdout);
    }
    std::printf("%d test cases, %d failed, %ld checks\n", count, failed, s.checks);
    return count == 0 || failed != 0 ? 1 : 0;
}
