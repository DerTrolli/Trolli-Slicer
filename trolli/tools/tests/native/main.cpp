// Trolli Slicer: runs the registered test cases; exit code 1 when any check failed.
#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <exception>

int main()
{
    for (const trolli_catch::Case &test : trolli_catch::cases()) {
        const int before = trolli_catch::failures();
        std::fflush(stdout);
        try {
            test.fn();
        } catch (const trolli_catch::Abort &) {
        } catch (const std::exception &error) {
            ++trolli_catch::failures();
            std::printf("exception: %s\n", error.what());
        }
        std::printf("%s %s\n", before == trolli_catch::failures() ? "ok    " : "FAILED", test.name);
    }
    std::printf("%zu test cases, %d failed checks\n", trolli_catch::cases().size(), trolli_catch::failures());
    return trolli_catch::cases().empty() || trolli_catch::failures() != 0 ? 1 : 0;
}
