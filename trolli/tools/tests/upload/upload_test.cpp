// Trolli Slicer: sends a file with MoonrakerHttp to the mock printer (trolli/tools/vtest/mock_moonraker.py), without the window.
// upload_test <host> <file> <seconds after which it is cancelled, 0 = never> <1 = start print>
#include <chrono>
#include <cstdio>
#include <cstdlib>

#include "libslic3r/PrintConfig.hpp"
#include "slic3r/Utils/Http.hpp"
#include "slic3r/Utils/MoonrakerHttp.hpp"

using namespace Slic3r;

int main(int argc, char **argv)
{
    if (argc < 5)
        return 9;
    DynamicPrintConfig config;
    config.set_key_value("print_host", new ConfigOptionString(argv[1]));
    config.set_key_value("printhost_apikey", new ConfigOptionString(""));
    config.set_key_value("printhost_cafile", new ConfigOptionString(""));
    config.set_key_value("printhost_ssl_ignore_revoke", new ConfigOptionBool(false));
    MoonrakerHttp   printer(&config);
    PrintHostUpload job;
    job.source_path = argv[2];
    job.upload_path = job.source_path.filename();
    job.post_action = std::atoi(argv[4]) ? PrintHostPostUploadAction::StartPrint : PrintHostPostUploadAction::None;
    const double after = std::atof(argv[3]);
    const auto   start = std::chrono::steady_clock::now();
    const auto   since = [&start] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); };
    int          last = 0, back = 0, told = 0, errors = 0;
    const bool   ok = printer.upload(std::move(job), [&](Http::Progress progress, bool &cancel) {
        if (cancel) {
            ++told;
            return;
        }
        if (std::getenv("SHOW_PROGRESS") != nullptr)
            std::printf("%.2f s: %zu of %zu, down %zu of %zu\n", since(), progress.ulnow, progress.ultotal, progress.dlnow, progress.dltotal);
        const int percent = progress.ultotal > 0 ? int(100 * progress.ulnow / progress.ultotal) : 0;
        back += percent < last;
        last = percent;
        cancel = after > 0. && since() > after;
    }, [&](wxString error) {
        ++errors;
        std::printf("error: %s\n", (const char *) error.ToUTF8());
    }, [](wxString, wxString) {});
    std::printf("%s after %.0f s at %d %%, went back %d times, cancel told %d times, %d errors\n", ok ? "sent" : "not sent", since(), last, back, told, errors);
    return 0;
}
