#include "MoonrakerHttp.hpp"

#include <chrono>
#include <string>
#include <thread>
#include <vector>
#include <exception>
#include <cctype>
#include <boost/algorithm/string/predicate.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/format.hpp>
#include <boost/log/trivial.hpp>

#include "slic3r/GUI/GUI.hpp"
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/format.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "Http.hpp"

namespace Slic3r {

namespace {

struct HostParts
{
    std::string scheme{"http"};
    std::string authority;   // host[:port]
    std::string path_prefix; // optional, e.g. "/printer1" when Moonraker sits behind a reverse proxy
};

HostParts parse_host(const std::string &host_in)
{
    HostParts p;
    std::string rest = host_in;
    boost::trim(rest);
    if (boost::istarts_with(rest, "https://")) {
        p.scheme = "https";
        rest.erase(0, 8);
    } else if (boost::istarts_with(rest, "http://")) {
        rest.erase(0, 7);
    }
    const auto slash = rest.find('/');
    if (slash == std::string::npos) {
        p.authority = rest;
    } else {
        p.authority   = rest.substr(0, slash);
        p.path_prefix = rest.substr(slash);
        while (!p.path_prefix.empty() && p.path_prefix.back() == '/')
            p.path_prefix.pop_back();
    }
    return p;
}

bool authority_has_port(std::string authority)
{
    const auto at = authority.rfind('@');
    if (at != std::string::npos)
        authority.erase(0, at + 1);
    if (!authority.empty() && authority.front() == '[') { // [IPv6]:port
        const auto close = authority.find(']');
        return close != std::string::npos && close + 1 < authority.size() && authority[close + 1] == ':';
    }
    return authority.find(':') != std::string::npos;
}

std::string build_url(const HostParts &p, const std::string &authority, const std::string &path)
{
    return p.scheme + "://" + authority + p.path_prefix + "/" + path;
}

// The answers of Moonraker that are read here have a few KB. Whatever is longer does not come from a printer.
constexpr size_t MAX_ANSWER_BYTES = 1024 * 1024;
// So much of an answer goes into the log.
constexpr size_t MAX_LOGGED_BYTES = 500;

} // namespace

MoonrakerHttp::MoonrakerHttp(DynamicPrintConfig *config)
    : m_host(config->opt_string("print_host"))
    , m_apikey(config->opt_string("printhost_apikey"))
    , m_cafile(config->opt_string("printhost_cafile"))
    , m_ssl_revoke_best_effort(config->opt_bool("printhost_ssl_ignore_revoke"))
{}

const char* MoonrakerHttp::get_name() const { return "Moonraker"; }

std::vector<std::string> MoonrakerHttp::candidate_urls(const std::string &path) const
{
    const HostParts p = parse_host(m_host);
    std::vector<std::string> urls{build_url(p, p.authority, path)};
    if (p.scheme == "http" && !p.authority.empty() && !authority_has_port(p.authority))
        urls.push_back(build_url(p, p.authority + ":8080", path));
    return urls;
}

void MoonrakerHttp::set_auth(Http &http) const
{
    if (!m_apikey.empty())
        http.header("X-Api-Key", m_apikey);
    if (!m_cafile.empty())
        http.ca_file(m_cafile);
}

bool MoonrakerHttp::test(wxString &msg) const
{
    const char *name = get_name();
    wxString    reported_error;
    bool        reported_has_status = false;

    for (const std::string &url : candidate_urls("server/info")) {
        bool     ok = false;
        wxString error_text;
        bool     error_has_status = false;

        BOOST_LOG_TRIVIAL(info) << boost::format("%1%: checking %2%") % name % url;
        auto http = Http::get(std::string(url));
        set_auth(http);
        // The connect dialog waits for this, so it must come to an end.
        http.timeout_connect(5)
            .timeout_max(15)
            .size_limit(MAX_ANSWER_BYTES)
            .on_error([&](std::string body, std::string error, unsigned status) {
                BOOST_LOG_TRIVIAL(error) << boost::format("%1%: %2% failed: %3%, HTTP %4%, body: `%5%`") % name % url % error % status %
                                                body.substr(0, MAX_LOGGED_BYTES);
                error_text       = format_error(body, error, status);
                if (status >= 300 && status < 400) // requests with an API key do not follow a redirect
                    error_text = _L("The address forwards to another one. Please enter that one.");
                error_has_status = status != 0;
            })
            .on_complete([&](std::string body, unsigned) {
                try {
                    const auto json = nlohmann::json::parse(body);
                    if (json.contains("result")) {
                        ok = true;
                    } else {
                        error_text = _L("The address answered, but it does not look like a Moonraker server.");
                    }
                } catch (const std::exception &) {
                    error_text = _L("The address answered, but it does not look like a Moonraker server.");
                }
            })
#ifdef WIN32
            .ssl_revoke_best_effort(m_ssl_revoke_best_effort)
#endif
            .perform_sync();

        if (ok) {
            msg.Clear();
            return true;
        }
        // Keep the most informative error: one from a server that actually answered beats "could not connect".
        if (reported_error.IsEmpty() || (error_has_status && !reported_has_status)) {
            reported_error      = error_text;
            reported_has_status = error_has_status;
        }
    }

    msg = reported_error;
    return false;
}

wxString MoonrakerHttp::get_test_ok_msg() const { return _L("Connection to Moonraker works correctly."); }

wxString MoonrakerHttp::get_test_failed_msg(wxString &msg) const
{
    return GUI::format_wxstr("%s: %s\n\n%s", _L("Could not connect to Moonraker"), msg,
                             _L("Enter the printer's address as shown in your browser, for example 192.168.1.50 or http://printer.local:7125"));
}

bool MoonrakerHttp::query_loaded_filaments(std::vector<MoonrakerFilamentSlot> &slots, wxString &error) const
{
    slots.clear();
    wxString reported_error;
    bool     reported_has_status = false;

    for (const std::string &url : candidate_urls("printer/objects/query?print_task_config")) {
        bool     ok = false;
        wxString error_text;
        bool     error_has_status = false;

        BOOST_LOG_TRIVIAL(info) << boost::format("%1%: reading loaded filaments from %2%") % get_name() % url;
        auto http = Http::get(std::string(url));
        set_auth(http);
        http.timeout_connect(5)
            .timeout_max(15)
            .size_limit(MAX_ANSWER_BYTES)
            .on_error([&](std::string body, std::string err, unsigned status) {
                BOOST_LOG_TRIVIAL(error) << boost::format("%1%: %2% failed: %3%, HTTP %4%") % get_name() % url % err % status;
                error_text       = format_error(body, err, status);
                error_has_status = status != 0;
            })
            .on_complete([&](std::string body, unsigned) {
                try {
                    const auto json = nlohmann::json::parse(body);
                    const auto &config = json.at("result").at("status").at("print_task_config");
                    auto str_at = [&config](const char *key, size_t i) -> std::string {
                        const auto it = config.find(key);
                        if (it == config.end() || !it->is_array() || i >= it->size() || !(*it)[i].is_string())
                            return {};
                        return (*it)[i].get<std::string>();
                    };
                    const auto types = config.find("filament_type");
                    if (types == config.end() || !types->is_array()) {
                        error_text = _L("The printer does not report which filaments are loaded.");
                        return;
                    }
                    const auto exist = config.find("filament_exist");
                    for (size_t i = 0; i < types->size(); ++i) {
                        MoonrakerFilamentSlot slot;
                        slot.index  = int(i);
                        slot.type   = str_at("filament_type", i);
                        slot.vendor = str_at("filament_vendor", i);
                        slot.sub_type = str_at("filament_sub_type", i);
                        slot.exists = exist != config.end() && exist->is_array() && i < exist->size() && (*exist)[i].is_boolean() &&
                                      (*exist)[i].get<bool>() && !slot.type.empty() && slot.type != "NONE";
                        // "RRGGBBAA" -> "#RRGGBB"
                        std::string rgba = str_at("filament_color_rgba", i);
                        if (rgba.size() >= 6 && rgba.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos)
                            slot.color = "#" + rgba.substr(0, 6);
                        else
                            slot.color = "#FFFFFF";
                        for (char &c : slot.color)
                            c = char(std::toupper(static_cast<unsigned char>(c)));
                        slots.push_back(std::move(slot));
                    }
                    ok = true;
                } catch (const std::exception &) {
                    error_text = _L("The printer does not report which filaments are loaded.");
                }
            })
#ifdef WIN32
            .ssl_revoke_best_effort(m_ssl_revoke_best_effort)
#endif
            .perform_sync();

        if (ok)
            return true;
        if (reported_error.IsEmpty() || (error_has_status && !reported_has_status)) {
            reported_error      = error_text;
            reported_has_status = error_has_status;
        }
        slots.clear();
    }
    error = reported_error;
    return false;
}

std::string MoonrakerHttp::find_upload_url(const std::function<bool()> &cancelled, wxString &refused) const
{
    const std::string info = "server/info", target = "server/files/upload";
    std::vector<std::string> bases = candidate_urls("");
    const HostParts p = parse_host(m_host);
    if (p.scheme == "http" && p.path_prefix.empty() && !p.authority.empty() && !authority_has_port(p.authority))
        bases.insert(bases.begin(), build_url(p, p.authority + ":7125", ""));
    refused.Clear();
    for (const std::string &base : bases) {
        bool ok = false, stop = false;
        auto http = Http::get(base + info);
        set_auth(http);
        http.timeout_connect(4)
            .timeout_max(8)
            .size_limit(MAX_ANSWER_BYTES)
            .on_complete([&](std::string body, unsigned) {
                const auto json = nlohmann::json::parse(body, nullptr, false);
                ok = json.is_object() && json.contains("result");
            })
            .on_error([&](std::string body, std::string error, unsigned status) {
                BOOST_LOG_TRIVIAL(warning) << get_name() << ": no Moonraker at " << base << ": " << error << ", HTTP " << status;
                if (status == 401 || status == 403) // it is there, but does not let us in
                    refused = format_error(body, error, status);
                else if (status >= 300 && status < 400) // requests with an API key do not follow a redirect
                    refused = _L("The address forwards to another one. Please enter that one.");
            })
            .on_progress([&](Http::Progress, bool &cancel) {
                stop   = stop || cancelled();
                cancel = stop;
            })
#ifdef WIN32
            .ssl_revoke_best_effort(m_ssl_revoke_best_effort)
#endif
            .perform_sync();
        if (stop)
            return {};
        if (ok) {
            refused.Clear();
            return base + target;
        }
    }
    return {};
}

std::pair<double, double> MoonrakerHttp::file_on_printer(const std::string &upload_url, const std::string &path) const
{
    std::pair<double, double> found{-1., 0.};
    std::string               base = upload_url;
    base.resize(base.size() - std::string("server/files/upload").size());
    auto http = Http::get(base + "server/files/metadata?filename=" + Http::url_encode(path));
    set_auth(http);
    http.timeout_connect(4)
        .timeout_max(8)
        .size_limit(MAX_ANSWER_BYTES)
        .on_complete([&](std::string body, unsigned) {
            const auto json   = nlohmann::json::parse(body, nullptr, false);
            const auto result = json.is_object() ? json.find("result") : json.end();
            if (!json.is_object() || result == json.end() || !result->is_object())
                return;
            const auto number = [&](const char *key, double otherwise) {
                const auto it = result->find(key);
                return it != result->end() && it->is_number() ? it->get<double>() : otherwise;
            };
            found = {number("size", -1.), number("modified", 0.)};
        })
#ifdef WIN32
        .ssl_revoke_best_effort(m_ssl_revoke_best_effort)
#endif
        .perform_sync();
    return found;
}

bool MoonrakerHttp::upload(PrintHostUpload upload_data, ProgressFn progress_fn, ErrorFn error_fn, InfoFn /*info_fn*/) const
{
    using clock = std::chrono::steady_clock;
    const char *name                = get_name();
    const auto  upload_filename     = upload_data.upload_path.filename();
    const auto  upload_parent_path  = upload_data.upload_path.parent_path();
    const bool  start_print         = upload_data.post_action == PrintHostPostUploadAction::StartPrint;

    boost::system::error_code ec;
    const auto file_size = boost::filesystem::file_size(upload_data.source_path, ec);
    if (ec) {
        error_fn(_L("The G-code file to send is missing or cannot be read. Please slice again.") + "\n" + wxString::FromUTF8(ec.message().c_str()));
        return false;
    }

    // A printer on a weak Wi-Fi can be gone for a minute. Notice a transfer that stands still, wait for the printer
    // and send the file again, instead of waiting forever.
    constexpr int attempts       = 4;
    constexpr int stall_seconds  = 45;  // nothing moves while the file is being sent
    constexpr int answer_seconds = 180; // all of it is sent: the printer reads through the file before it answers
    constexpr int pause_seconds  = 5;

    // Asks the queue whether the user has cancelled; tells it when that is the case.
    // Repeats the last progress, so that the percentage does not jump.
    bool       cancel_told = false;
    size_t     shown_now = 0, shown_total = 0;
    const auto user_cancelled = [&]() {
        if (cancel_told)
            return true;
        bool cancel = false;
        progress_fn(Http::Progress(0, 0, shown_total, shown_now, std::string()), cancel);
        if (cancel) {
            cancel_told = true;
            progress_fn(Http::Progress(0, 0, shown_total, shown_now, std::string()), cancel);
        }
        return cancel;
    };
    // Returns false if the user has cancelled in the meantime.
    const auto pause = [&user_cancelled](int seconds) {
        for (int i = 0; i < seconds * 5; ++i) {
            if (user_cancelled())
                return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        return true;
    };

    wxString error_text;
    for (int attempt = 1; attempt <= attempts; ++attempt) {
        if (attempt > 1) {
            BOOST_LOG_TRIVIAL(warning) << name << ": upload attempt " << attempt << " of " << attempts << " in " << pause_seconds << " s";
            if (!pause(pause_seconds))
                return false;
        }
        wxString          refused;
        const std::string url = find_upload_url(user_cancelled, refused);
        if (user_cancelled())
            return false;
        if (!refused.IsEmpty()) {
            error_text = refused;
            break;
        }
        if (url.empty()) {
            error_text = _L("The printer does not answer. Please check that it is switched on and connected to your network.");
            continue;
        }

        const std::string               path_on_printer = upload_data.upload_path.generic_string();
        const std::pair<double, double> before          = file_on_printer(url, path_on_printer);

        bool              ok = false, cancelled = false, stalled = false, answered = false, all_sent = false, strange = false;
        double            sent       = -1.;
        clock::time_point last_moved = clock::now();
        BOOST_LOG_TRIVIAL(info) << boost::format("%1%: uploading %2% to %3%, filename: %4%, path: %5%, print: %6%") % name %
                                       upload_data.source_path % url % upload_filename.string() % upload_parent_path.string() %
                                       (start_print ? "true" : "false");

        auto http = Http::post(std::string(url));
        set_auth(http);
        // Moonraker's multipart parser expects the file part last.
        http.form_add("print", start_print ? "true" : "false")
            .form_add("path", upload_parent_path.generic_string())
            .form_add_file("file", upload_data.source_path.string(), upload_filename.string())
            .on_complete([&](std::string body, unsigned status) {
                // A proxy or a login page may answer "OK" as well. Only Moonraker names the stored file.
                const auto json = nlohmann::json::parse(body, nullptr, false);
                ok = json.is_object() && (json.contains("item") || json.contains("result"));
                if (!ok)
                    strange = all_sent = true; // look on the printer whether the file has arrived all the same
                BOOST_LOG_TRIVIAL(debug) << boost::format("%1%: file uploaded: HTTP %2%: %3%") % name % status % body.substr(0, MAX_LOGGED_BYTES);
            })
            .on_error([&](std::string body, std::string error, unsigned status) {
                BOOST_LOG_TRIVIAL(error) << boost::format("%1%: upload to %2% failed: %3%, HTTP %4%, body: `%5%`") % name % url % error % status %
                                                body.substr(0, MAX_LOGGED_BYTES);
                answered   = status != 0;
                error_text = answered ? format_error(body, error, status) :
                                        _L("The connection to the printer broke off during the upload. If the printer is on Wi-Fi, its signal may be too weak.") +
                                            "\n" + wxString::FromUTF8(error.c_str());
                if (status >= 300 && status < 400) // an upload cannot follow a redirect
                    error_text = _L("The address forwards to another one. Please enter that one.");
            })
            .on_progress([&](Http::Progress progress, bool &cancel) {
                if (stalled || cancelled) {
                    // The request reports its own end. The queue only hears about it if the user wanted it.
                    if (cancelled && !cancel_told) {
                        cancel_told = true;
                        progress_fn(std::move(progress), cancel);
                    }
                    cancel = true;
                    return;
                }
                shown_now = progress.ulnow;
                shown_total = progress.ultotal;
                const double now_sent = double(progress.ulnow);
                all_sent = progress.ultotal > 0 && progress.ulnow >= progress.ultotal;
                if (now_sent != sent) {
                    sent       = now_sent;
                    last_moved = clock::now();
                }
                progress_fn(std::move(progress), cancel);
                if (cancel) {
                    cancelled = true;
                    BOOST_LOG_TRIVIAL(info) << name << ": upload canceled";
                } else if (clock::now() - last_moved > std::chrono::seconds(all_sent ? answer_seconds : stall_seconds)) {
                    stalled = cancel = true;
                    BOOST_LOG_TRIVIAL(warning) << name << ": upload stands still at " << sent << " bytes";
                }
            })
#ifdef WIN32
            .ssl_revoke_best_effort(m_ssl_revoke_best_effort)
#endif
            .perform_sync();

        if (ok)
            return true;
        if (cancelled)
            return false;
        if (answered) // an answer from the printer is final
            break;
        if (stalled)
            error_text = _L("The connection to the printer broke off during the upload. If the printer is on Wi-Fi, its signal may be too weak.");
        if (all_sent) {
            // Only the answer is missing. Has the file arrived all the same? Give the printer a minute to say so.
            bool arrived = false;
            for (int i = 0; i < 12 && !arrived; ++i) {
                if (!pause(pause_seconds))
                    return false;
                const std::pair<double, double> now = file_on_printer(url, path_on_printer);
                arrived = now.first == double(file_size) && now != before;
            }
            BOOST_LOG_TRIVIAL(warning) << name << ": all sent but no answer; the file is " << (arrived ? "there" : "not there");
            if (arrived && !start_print)
                return true;
            if (start_print) { // never send twice what may already have started a print
                error_text = _L("The file was sent, but the printer did not confirm that the print has started. Please check the printer.");
                break;
            }
        }
        if (strange) { // sending it again would only bring the same answer
            error_text = _L("The address answered, but it did not accept the file.");
            break;
        }
    }

    error_fn(error_text);
    return false;
}

} // namespace Slic3r
