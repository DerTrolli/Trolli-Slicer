#ifndef slic3r_MoonrakerHttp_hpp_
#define slic3r_MoonrakerHttp_hpp_

#include <functional>
#include <string>
#include <utility>
#include <vector>
#include <wx/string.h>

#include "PrintHost.hpp"

namespace Slic3r {

class DynamicPrintConfig;

// One filament slot as the printer reports it (Snapmaker U1: object "print_task_config").
struct MoonrakerFilamentSlot
{
    int         index{0};
    bool        exists{false};   // a spool is loaded in this slot
    std::string vendor;          // e.g. "Snapmaker"
    std::string type;            // e.g. "PLA"
    std::string sub_type;        // e.g. "Matte", "Translucent" ("NONE" or empty = none)
    std::string color;           // "#RRGGBB"
};

// Plain Moonraker (Klipper) print host.
//
// It talks only to the printer's own Moonraker HTTP API (server/info, server/files/upload).
// No Snapmaker account, no MQTT, no Snapmaker web dialogs: the file goes straight to the printer.
class MoonrakerHttp : public PrintHost
{
public:
    explicit MoonrakerHttp(DynamicPrintConfig *config);
    ~MoonrakerHttp() override = default;

    const char* get_name() const override;

    bool     test(wxString &msg) const override;
    wxString get_test_ok_msg() const override;
    wxString get_test_failed_msg(wxString &msg) const override;

    bool upload(PrintHostUpload upload_data, ProgressFn progress_fn, ErrorFn error_fn, InfoFn info_fn) const override;

    // Ask the printer which filaments are loaded (read only). Returns false and sets `error` when the printer does not answer
    // or does not report loaded filaments.
    bool query_loaded_filaments(std::vector<MoonrakerFilamentSlot> &slots, wxString &error) const;

    bool has_auto_discovery() const override { return false; }
    bool can_test() const override { return true; }
    // Upload only: this build never starts a print on the printer, it only sends the file.
    PrintHostPostUploadActions get_post_upload_actions() const override { return {}; }
    std::string get_host() const override { return m_host; }

private:
    // Addresses to try for an API path: the address as entered and, when it has no explicit port,
    // the same host on port 8080 (some Snapmaker firmwares serve Moonraker there).
    std::vector<std::string> candidate_urls(const std::string &path) const;
    // The address for uploads: Moonraker's own port when it answers there (no web server in between that takes the
    // whole file first), else the first of candidate_urls() that answers. Empty when none does; `refused` then holds
    // the printer's answer if it is there but wants a (different) API key. `cancelled` is asked again and again.
    std::string find_upload_url(const std::function<bool()> &cancelled, wxString &refused) const;
    // Size and time of change of a G-code file on the printer; the size is -1 if there is none. `path` as it was uploaded.
    std::pair<double, double> file_on_printer(const std::string &upload_url, const std::string &path) const;
    void set_auth(Http &http) const;

    std::string m_host;
    std::string m_apikey;
    std::string m_cafile;
    bool        m_ssl_revoke_best_effort;
};

} // namespace Slic3r

#endif
