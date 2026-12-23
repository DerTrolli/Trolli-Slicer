#ifndef slic3r_ForkUpdate_hpp_
#define slic3r_ForkUpdate_hpp_

// Update check against the public repository's GitHub "latest release" API
// (GET https://api.github.com/repos/<owner>/<repo>/releases/latest).
// Header-only and free of any GUI dependency so the parsing and the version comparison can be tested on their own.

#include <string>
#include <boost/optional.hpp>
#include "nlohmann/json.hpp"
#include "libslic3r/Semver.hpp"

namespace Slic3r {
namespace ForkUpdate {

struct ReleaseInfo
{
    std::string tag;      // as published, e.g. "v2.4.4"
    std::string version;  // tag without the leading "v", e.g. "2.4.4"
    std::string url;      // release page (html_url)
    std::string notes;    // release notes (markdown, as written on GitHub)
};

// "v2.4.4" / "V2.4.4" / " 2.4.4 " -> "2.4.4"
inline std::string normalize_tag(std::string tag)
{
    const auto first = tag.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return std::string();
    const auto last = tag.find_last_not_of(" \t\r\n");
    tag = tag.substr(first, last - first + 1);
    if (!tag.empty() && (tag[0] == 'v' || tag[0] == 'V'))
        tag.erase(0, 1);
    return tag;
}

// GitHub sends null for empty fields (a release without notes has "body": null), and nlohmann's value() throws on a null.
inline std::string json_string(const nlohmann::json& j, const char* key)
{
    const auto it = j.find(key);
    return (it != j.end() && it->is_string()) ? it->get<std::string>() : std::string();
}

// Parses the body of a GitHub "latest release" response. Drafts and prereleases are rejected
// (the API already leaves them out of "latest", this is a second safety net for other sources).
inline bool parse_github_release(const std::string& body, ReleaseInfo& out, std::string& error)
{
    try {
        const nlohmann::json j = nlohmann::json::parse(body);
        if (!j.is_object()) {
            error = "unexpected response (not an object)";
            return false;
        }
        const auto flag = [&j](const char* key) { const auto it = j.find(key); return it != j.end() && it->is_boolean() && it->get<bool>(); };
        if (flag("draft") || flag("prerelease")) {
            error = "latest release is a draft or prerelease";
            return false;
        }
        ReleaseInfo info;
        info.tag = json_string(j, "tag_name");
        info.version = normalize_tag(info.tag);
        info.url     = json_string(j, "html_url");
        info.notes   = json_string(j, "body");
        if (info.version.empty()) {
            error = "response has no tag_name";
            return false;
        }
        // Only ever open web pages from the release data.
        if (info.url.compare(0, 8, "https://") != 0 && info.url.compare(0, 7, "http://") != 0)
            info.url.clear();
        out = std::move(info);
        return true;
    } catch (const std::exception& ex) {
        error = std::string("could not parse the response: ") + ex.what();
        return false;
    }
}

// True when `remote` (a release tag or version string) is strictly newer than `current`.
// Anything that is not a valid version counts as "not newer" so a malformed tag never raises a false alarm.
inline bool is_newer(const std::string& remote, const std::string& current)
{
    const boost::optional<Semver> r = Semver::parse(normalize_tag(remote));
    const boost::optional<Semver> c = Semver::parse(normalize_tag(current));
    if (!r || !c)
        return false;
    return *r > *c;
}

// Compares two version strings for the "skip this version" setting. True when `version` is not newer than `skipped`.
inline bool is_skipped(const std::string& version, const std::string& skipped)
{
    if (skipped.empty())
        return false;
    return !is_newer(version, skipped);
}

} // namespace ForkUpdate
} // namespace Slic3r

#endif // slic3r_ForkUpdate_hpp_
