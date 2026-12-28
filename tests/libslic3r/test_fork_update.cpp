// Trolli Slicer: which release and which file the update check accepts.
#include <catch2/catch_test_macros.hpp>

#include "slic3r/Utils/ForkUpdate.hpp"

using namespace Slic3r;

static const std::string HASH(64, 'a');

static std::string release(const std::string &version, const std::string &name, const std::string &url, const std::string &digest, const std::string &size = "100")
{
    return "{\"tag_name\":\"v" + version + "\",\"html_url\":\"https://github.com/DerTrolli/Trolli-Slicer/releases/tag/v" + version +
           "\",\"body\":null,\"draft\":false,\"prerelease\":false,\"assets\":[{\"name\":\"other.zip\",\"browser_download_url\":\"x\",\"size\":1},{\"name\":\"" +
           name + "\",\"browser_download_url\":\"" + url + "\",\"size\":" + size + ",\"digest\":" + digest + "}]}";
}

static bool offered(const std::string &body)
{
    ForkUpdate::ReleaseInfo info;
    std::string             error;
    return ForkUpdate::parse_github_release(body, info, error) && ForkUpdate::windows_installer(info) != nullptr;
}

TEST_CASE("Only the installer of the project itself is offered", "[ForkUpdate]")
{
    const std::string name = "Trolli-Slicer-0.6.0-Windows-Setup.exe", base = "https://github.com/DerTrolli/Trolli-Slicer/releases/download/v0.6.0/";
    const std::string digest = "\"sha256:" + HASH + "\"";
    ForkUpdate::ReleaseInfo info;
    std::string             error;
    REQUIRE(ForkUpdate::parse_github_release(release("0.6.0", name, base + name, digest), info, error));
    CHECK(info.version == "0.6.0");
    CHECK(info.assets.size() == 2);
    const ForkUpdate::Asset *installer = ForkUpdate::windows_installer(info);
    REQUIRE(installer != nullptr);
    CHECK(installer->sha256 == HASH);
    CHECK(installer->size == 100);

    CHECK_FALSE(offered(release("0.6.0", name, "https://github.com/Somebody/Trolli-Slicer/releases/download/v0.6.0/" + name, digest)));
    CHECK_FALSE(offered(release("0.6.0", name, "http://github.com/DerTrolli/Trolli-Slicer/releases/download/v0.6.0/" + name, digest)));
    CHECK_FALSE(offered(release("0.6.0", name, base + "../v0.1.0/" + name, digest)));
    CHECK_FALSE(offered(release("0.6.0", "Trolli-Slicer-0.5.0-Windows-Setup.exe", base + name, digest)));
    CHECK_FALSE(offered(release("0.6.0", name, base + name, "null")));
    CHECK_FALSE(offered(release("0.6.0", name, base + name, "\"md5:123\"")));
    CHECK_FALSE(offered(release("0.6.0", name, base + name, digest, "0")));
    CHECK_FALSE(offered(release("0.6.0", name, base + name, digest, "-5")));
    CHECK_FALSE(offered(release("..", name, base + name, digest)));
    CHECK_FALSE(offered("{\"tag_name\":\"v0.6.0\",\"assets\":[5,null,{}]}"));
}

TEST_CASE("Versions are compared as numbers", "[ForkUpdate]")
{
    CHECK(ForkUpdate::is_newer("v0.6.0", "0.5.3"));
    CHECK(ForkUpdate::is_newer("0.10.0", "0.9.9"));
    CHECK_FALSE(ForkUpdate::is_newer("0.5.3", "0.5.3"));
    CHECK_FALSE(ForkUpdate::is_newer("0.5.2", "0.5.3"));
    CHECK_FALSE(ForkUpdate::is_newer("newest", "0.5.3"));
    CHECK(ForkUpdate::is_skipped("0.6.0", "0.6.0"));
    CHECK_FALSE(ForkUpdate::is_skipped("0.6.1", "0.6.0"));
}
