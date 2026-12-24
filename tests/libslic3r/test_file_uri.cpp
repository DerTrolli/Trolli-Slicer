#include <catch2/catch_test_macros.hpp>

#include "libslic3r/FileUri.hpp"

using Slic3r::path_from_file_uri;

TEST_CASE("Addresses of double-clicked files become paths", "[FileUri]")
{
    CHECK(path_from_file_uri("file:///home/me/New%20Folder/Cube%2020%20mm.3mf") == "/home/me/New Folder/Cube 20 mm.3mf");
    CHECK(path_from_file_uri("FILE:///tmp/a.stl") == "/tmp/a.stl");
    CHECK(path_from_file_uri("file://localhost/tmp/a.stl") == "/tmp/a.stl");
    CHECK(path_from_file_uri("file:///tmp/W%C3%BCrfel.3mf") == "/tmp/W\xC3\xBCrfel.3mf");
    CHECK(path_from_file_uri("file:///tmp/100%25.3mf") == "/tmp/100%.3mf");
}

TEST_CASE("Everything else stays as it is", "[FileUri]")
{
    for (const char* text : {"", "file://", "/home/me/100%25.3mf", "cube.3mf", "file://nas/share/a.3mf", "file:///tmp/a%00.3mf",
                             "snapmaker-orca://open?file=https%3A%2F%2Fexample.com%2Fa.3mf"})
        CHECK(path_from_file_uri(text) == text);
    CHECK(path_from_file_uri("file:///tmp/50%.3mf") == "/tmp/50%.3mf");
    CHECK(path_from_file_uri("file:///tmp/50%2") == "/tmp/50%2");
}
