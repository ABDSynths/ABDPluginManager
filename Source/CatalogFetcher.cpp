#include "InstallEngine.h"
#include "HttpClient.h"
#include "JsonSafe.h"
#include "SemVer.h"

#include <fstream>

#if defined(_WIN32)
  #include <windows.h>
#endif

namespace abd::pm
{
namespace
{

std::filesystem::path findLocalSuiteRoot()
{
    std::vector<std::filesystem::path> bases;
    std::error_code ec;
    bases.push_back(std::filesystem::current_path(ec));
#if defined(_WIN32)
    wchar_t buf[MAX_PATH] {};
    if (GetModuleFileNameW(nullptr, buf, MAX_PATH) > 0)
        bases.push_back(std::filesystem::path(buf).parent_path());
#endif
    for (auto dir : bases)
    {
        for (int depth = 0; depth < 6 && !dir.empty(); ++depth)
        {
            if (std::filesystem::exists(dir / "ABDSynths-releases" / "manifests" / "catalog_full.json", ec))
                return dir;
            dir = dir.parent_path();
        }
    }
    return {};
}

std::string toFileUrl(const std::filesystem::path& p)
{
    std::string s = std::filesystem::absolute(p).generic_string();
    return (!s.empty() && s.front() == '/') ? ("file://" + s) : ("file:///" + s);
}

void hydrateLocalStagingAssets(nlohmann::json& item,
                               const std::filesystem::path& suiteRoot,
                               const std::string& channel,
                               const std::string& osKey)
{
    const auto icon = jsonStr(item, "icon");
    if (icon.rfind("icons/", 0) == 0)
    {
        const auto name = icon.substr(6);
        item["icon"] = "/local-icons/" + name;
        item["image"] = "/local-icons/" + name;
    }
    const auto pid = jsonStr(item, "product");
    auto rel = pickChannelRelease(item, channel);
    const auto ver = jsonStr(rel, "version", jsonStr(item, "version", "0.1.0"));
    const auto pkgManifest = suiteRoot / "_releases_staging" / pid / channel / ver / "package_manifest.json";
    std::error_code ec;
    if (!std::filesystem::exists(pkgManifest, ec)) return;
    std::ifstream ifs(pkgManifest);
    if (!ifs) return;
    try
    {
        const auto pm = nlohmann::json::parse(ifs);
        const auto bundle = jsonStr(pm, "bundleFile");
        const auto sha = jsonStr(pm, "sha256");
        const auto zipPath = pkgManifest.parent_path() / bundle;
        if (!bundle.empty() && std::filesystem::exists(zipPath, ec))
        {
            if (!item.contains("assets") || !item["assets"].is_object()) item["assets"] = nlohmann::json::object();
            if (jsonStr(item["assets"], osKey).empty())
            {
                item["assets"][osKey] = toFileUrl(zipPath);
                if (!sha.empty()) item["sha256"][osKey] = sha;
            }
        }
    }
    catch (...) {}
}

nlohmann::json tryFetchRawCatalogIndex()
{
    const auto idxResp = httpGetText("https://raw.githubusercontent.com/ABDSynths/ABDSynths-releases/main/manifests/catalog.json", 6000);
    if (!idxResp.ok) return {};
    try
    {
        const auto idx = nlohmann::json::parse(idxResp.body);
        const auto prods = jsonObj(idx, "products");
        if (prods.empty()) return {};
        const auto base = jsonStr(idx, "manifestBaseUrl", "https://raw.githubusercontent.com/ABDSynths/ABDSynths-releases/main/manifests");
        nlohmann::json out = { { "schemaVersion", "1.0.0" }, { "products", nlohmann::json::array() } };
        for (const auto& [pid, _] : prods.items())
        {
            const auto mResp = httpGetText(base + "/" + pid + ".json", 4000);
            if (!mResp.ok) continue;
            try { out["products"].push_back(nlohmann::json::parse(mResp.body)); } catch (...) {}
        }
        return out["products"].empty() ? nlohmann::json {} : out;
    }
    catch (...) { return {}; }
}

} // namespace

CatalogState fetchCatalogAndMergeState(const ManagerConfig& cfg,
                                       const InstalledLedger& ledger,
                                       const std::filesystem::path& appDataDir)
{
    CatalogState out;
    const auto dataDir = appDataDir.empty() ? defaultAppDataDir() : appDataDir;
    const auto cachePath = dataDir / "catalog_cache.json";
    nlohmann::json rawCatalog = nlohmann::json::object();

    for (const auto& url : cfg.catalogUrls)
    {
        const auto resp = httpGetText(url, 6000);
        if (!resp.ok) continue;
        try
        {
            auto parsed = nlohmann::json::parse(resp.body);
            if (parsed.is_object() && parsed.contains("products") && parsed["products"].is_array())
            {
                rawCatalog = std::move(parsed);
                out.online = true;
                out.sourceUrl = url;
                break;
            }
        }
        catch (...) {}
    }

    const auto suiteRoot = findLocalSuiteRoot();
    const bool allowLocalWorkspace = appDataDir.empty() && !suiteRoot.empty();
    if (!out.online && allowLocalWorkspace)
    {
        std::ifstream ifs(suiteRoot / "ABDSynths-releases" / "manifests" / "catalog_full.json");
        if (ifs)
        {
            try
            {
                auto parsed = nlohmann::json::parse(ifs);
                if (parsed.is_object() && parsed.contains("products") && parsed["products"].is_array())
                {
                    rawCatalog = std::move(parsed);
                    out.online = true;
                    out.sourceUrl = "local:ABDSynths-releases";
                }
            }
            catch (...) {}
        }
    }

    if (!out.online && appDataDir.empty())
    {
        auto liveIdx = tryFetchRawCatalogIndex();
        if (liveIdx.is_object() && liveIdx.contains("products"))
        {
            rawCatalog = std::move(liveIdx);
            out.online = true;
            out.sourceUrl = "github:ABDSynths-releases";
        }
    }

    if (out.online)
    {
        std::error_code ec;
        std::filesystem::create_directories(dataDir, ec);
        std::ofstream ofs(cachePath, std::ios::trunc);
        if (ofs) ofs << safeDump(rawCatalog, 2) << "\n";
    }
    else
    {
        std::ifstream ifs(cachePath);
        if (ifs)
        {
            try
            {
                auto parsed = nlohmann::json::parse(ifs);
                if (parsed.is_object()) { rawCatalog = std::move(parsed); out.sourceUrl = "offline-cache"; }
            }
            catch (...) { out.error = "No se pudo cargar el catalogo remoto ni la cache local"; }
        }
        else { out.error = "Sin conexion con ajabadia.es ni GitHub Releases"; }
    }

    out.manager = jsonObj(rawCatalog, "manager");
    const auto osKey = currentOsKey();
    for (auto item : jsonArr(rawCatalog, "products"))
    {
        if (!item.is_object()) continue;
        if (allowLocalWorkspace) hydrateLocalStagingAssets(item, suiteRoot, cfg.channel, osKey);
        const auto pid = jsonStr(item, "product");
        const auto appName = jsonStr(item, "appName", pid);
        const auto rel = pickChannelRelease(item, cfg.channel);
        const auto availVer = jsonStr(rel, "version", jsonStr(item, "version", "0.1.0"));
        const auto disk = detectProductOnDisk(pid, appName, cfg, ledger);
        const auto assets = rel.contains("assets") && rel["assets"].is_object() ? rel["assets"] : jsonObj(item, "assets");

        nlohmann::json merged = item;
        merged["availableVersion"] = availVer;
        merged["activeChannel"] = jsonStr(rel, "channel", cfg.channel);
        merged["activeRelease"] = rel;
        merged["hasOsPackage"] = !jsonStr(assets, osKey).empty();
        merged["installed"] = disk.isInstalled();
        merged["installedVersion"] = disk.installedVersion;
        merged["installedChannel"] = disk.installedChannel;
        merged["installedFormatPaths"] = disk.formatPaths;
        merged["updateAvailable"] = disk.isInstalled() && !disk.installedVersion.empty()
            && isNewerVersion(availVer, disk.installedVersion);
        out.products.push_back(std::move(merged));
    }
    return out;
}

} // namespace abd::pm
