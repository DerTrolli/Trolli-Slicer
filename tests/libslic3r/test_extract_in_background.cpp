// Trolli Slicer: unpacking on another thread gives the same bytes, and ends cleanly after an error on either side.
#include <catch2/catch_test_macros.hpp>

#include <random>
#include <stdexcept>
#include <string>

#include "libslic3r/Format/ExtractInBackground.hpp"

using namespace Slic3r;

namespace {
struct Archive
{
    std::string    bytes;
    mz_zip_archive reader;

    explicit Archive(const std::string &content, bool damaged = false, mz_uint level = MZ_DEFAULT_COMPRESSION)
    {
        mz_zip_archive writer;
        mz_zip_zero_struct(&writer);
        mz_zip_writer_init_heap(&writer, 0, 0);
        mz_zip_writer_add_mem(&writer, "a.model", content.data(), content.size(), level);
        void  *data = nullptr;
        size_t size = 0;
        mz_zip_writer_finalize_heap_archive(&writer, &data, &size);
        bytes.assign(static_cast<const char*>(data), size);
        mz_free(data);
        mz_zip_writer_end(&writer);
        if (damaged)
            bytes[bytes.size() / 2] ^= 0x55;
        mz_zip_zero_struct(&reader);
        mz_zip_reader_init_mem(&reader, bytes.data(), bytes.size(), 0);
    }
    ~Archive() { mz_zip_reader_end(&reader); }
    mz_zip_archive_file_stat stat() { mz_zip_archive_file_stat s; mz_zip_reader_file_stat(&reader, 0, &s); return s; }
};

std::string random_text(size_t size)
{
    std::mt19937 rnd(unsigned(size) + 1);
    std::string  s(size, ' ');
    for (char &c : s)
        c = char('0' + rnd() % 20);
    return s;
}
} // namespace

TEST_CASE("Unpacking in the background gives every byte in order", "[ExtractInBackground]")
{
    for (size_t size : { 1, 1000, 1048575, 1048576, 1048577, 3000000, 9000001 })
        for (mz_uint level : { 0, 6 }) {
            const std::string content = random_text(size);
            Archive           archive(content, false, level);
            std::string       out;
            int               ends = 0;
            const mz_bool     ok   = extract_in_background(archive.reader, archive.stat(), [&out, &ends](const char *data, size_t n, bool last) {
                REQUIRE(ends == 0);
                out.append(data, n);
                ends += last;
            });
            REQUIRE(ok);
            REQUIRE(ends == 1);
            REQUIRE(out == content);
        }
}

TEST_CASE("Errors while unpacking or reading end both threads", "[ExtractInBackground]")
{
    const std::string content = random_text(9000001);
    Archive           damaged(content, true);
    REQUIRE(! extract_in_background(damaged.reader, damaged.stat(), [](const char *, size_t, bool) {}));
    for (int stop_at : { 0, 1, 7, 34 }) {
        Archive     archive(content);
        int         part = 0;
        std::string error;
        try {
            extract_in_background(archive.reader, archive.stat(), [&part, stop_at](const char *, size_t, bool) {
                if (part ++ == stop_at)
                    throw std::runtime_error("stop");
            });
        } catch (const std::exception &e) {
            error = e.what();
        }
        REQUIRE(error == "stop");
        REQUIRE(part == stop_at + 1);
    }
}
