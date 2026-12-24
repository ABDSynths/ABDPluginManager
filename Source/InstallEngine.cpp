#include "InstallEngine.h"
#include "ElevatedWorker.h"
#include "HttpClient.h"
#include "JsonSafe.h"
#include "SemVer.h"
#include "Sha256.h"
#include "ZipExtractor.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>

namespace abd::pm
{
namespace
{

std::string toLowerStr(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string nowIsoUtc()
{
    const auto t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tm {};
#if defined(_WIN32)
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    char buf[32] {};
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return std::string(buf);
}

std::string classifyFormat(const std::filesystem::path& p, const std::filesystem::path& root)
{
    const auto ext = toLowerStr(p.extension().string());
    if (ext == ".clap") return "clap";
    if (ext == ".vst3") return "vst3";
    if (ext == ".component") return "au";
    if (ext == ".app" || ext == ".exe") return "standalone";
    if (ext == ".abdbank" || ext == ".syx") return "banks";
    const auto rel = toLowerStr(std::filesystem::relative(p, root).string());
    if (ext == ".dll" || ext == ".so")
        return (rel.find("vst2") != std::string::npos) ? "vst2" : "";
    return "";
}

void collectPayloadArtifacts(const std::filesystem::path& extractDir,
                             std::map<std::string, std::vector<std::filesystem::path>>& byFormat)
{
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(extractDir, ec);
         it != std::filesystem::recursive_directory_iterator(); ++it)
    {
        const auto& p = it->path();
        const auto ext = toLowerStr(p.extension().string());
        const auto fmt = classifyFormat(p, extractDir);
        if (fmt.empty()) continue;
        byFormat[fmt].push_back(p);
        if (it->is_directory() && (ext == ".vst3" || ext == ".component" || ext == ".app"))
            it.disable_recursion_pending();
    }
}

bool downloadAndVerifyZip(const std::string& url,
                          const std::string& expectedSha,
                          const std::filesystem::path& destZip,
                          const std::string& productId,
                          const ProgressCallback& onProgress,
                          std::string& errorOut)
{
    const auto dl = httpDownloadFile(url, destZip, [&](std::uint64_t done, std::uint64_t total) {
        if (onProgress)
        {
            const int pct = total > 0 ? static_cast<int>((done * 70) / total) : 35;
            onProgress(productId, std::clamp(pct, 5, 70), "downloading");
        }
    });
    if (!dl.ok) { errorOut = dl.error; return false; }

    if (onProgress) onProgress(productId, 75, "verifying");
    if (!expectedSha.empty() && expectedSha != "<sha256-on-publish>")
    {
        const auto actual = sha256FileHex(destZip);
        if (toLowerStr(actual) != toLowerStr(expectedSha))
        {
            std::error_code ec;
            std::filesystem::remove(destZip, ec);
            errorOut = "SHA-256 mismatch";
            return false;
        }
    }
    return true;
}

} // namespace

ActionResult installOrUpdateProduct(const nlohmann::json& productEntry,
                                    const std::vector<std::string>& formats,
                                    const ManagerConfig& cfg,
                                    InstalledLedger& ledger,
                                    const ProgressCallback& onProgress,
                                    const std::filesystem::path& appDataDir,
                                    bool allowElevation)
{
    ActionResult res;
    res.productId = jsonStr(productEntry, "product");
    const auto appName = jsonStr(productEntry, "appName", res.productId);
    const auto rel = productEntry.contains("activeRelease") && productEntry["activeRelease"].is_object()
        ? productEntry["activeRelease"] : pickChannelRelease(productEntry, cfg.channel);
    res.version = jsonStr(rel, "version", jsonStr(productEntry, "version", "0.1.0"));
    const auto osKey = currentOsKey();
    const auto assets = rel.contains("assets") && rel["assets"].is_object() ? rel["assets"] : jsonObj(productEntry, "assets");
    const auto shaMap = rel.contains("sha256") && rel["sha256"].is_object() ? rel["sha256"] : jsonObj(productEntry, "sha256");
    const std::string pkgUrl = jsonStr(assets, osKey);

    if (pkgUrl.empty())
    {
        res.error = "Esta version aun no tiene paquete binario publicado para tu sistema operativo";
        return res;
    }

    const auto dataDir = appDataDir.empty() ? defaultAppDataDir() : appDataDir;
    const auto workDir = dataDir / "tmp" / res.productId;
    std::error_code ec;
    std::filesystem::remove_all(workDir, ec);
    std::filesystem::create_directories(workDir, ec);

    const auto zipPath = workDir / "package.zip";
    const auto extractDir = workDir / "extracted";
    if (!downloadAndVerifyZip(pkgUrl, jsonStr(shaMap, osKey), zipPath, res.productId, onProgress, res.error))
        return res;

    if (onProgress) onProgress(res.productId, 82, "extracting");
    if (!extractZipArchive(zipPath, extractDir, res.error)) return res;

    std::map<std::string, std::vector<std::filesystem::path>> byFormat;
    collectPayloadArtifacts(extractDir, byFormat);

    std::vector<FileOp> ops;
    auto& rec = ledger.products[res.productId];
    rec.version = res.version;
    rec.channel = jsonStr(rel, "channel", cfg.channel);
    rec.installedAt = nowIsoUtc();

    for (const auto& fmt : formats)
    {
        if (fmt == "banks") continue;
        const auto dstBase = folderForFormat(cfg, fmt);
        if (dstBase.empty() || byFormat[fmt].empty()) continue;
        rec.formatPaths[fmt].clear();
        for (const auto& srcPath : byFormat[fmt])
        {
            const auto dstPath = std::filesystem::u8path(dstBase) / srcPath.filename();
            ops.push_back({ "copy", pathToUtf8(srcPath), pathToUtf8(dstPath) });
            rec.formatPaths[fmt].push_back(pathToUtf8(dstPath));
        }
        res.installedFormats.push_back(fmt);
    }

    const bool wantBanks = std::find(formats.begin(), formats.end(), "banks") != formats.end();
    if (wantBanks && !cfg.banksDir.empty())
    {
        const auto bankDstDir = std::filesystem::u8path(cfg.banksDir) / "ABDSynths" / appName / "Banks" / "Factory";
        const std::string banksUrl = jsonStr(rel, "banksAsset");
        if (!banksUrl.empty())
        {
            const auto bZip = workDir / "banks.zip";
            const auto bExt = workDir / "banks_ext";
            if (downloadAndVerifyZip(banksUrl, jsonStr(rel, "banksSha256"), bZip, res.productId, onProgress, res.error)
                && extractZipArchive(bZip, bExt, res.error))
            {
                collectPayloadArtifacts(bExt, byFormat);
            }
        }
        if (!byFormat["banks"].empty())
        {
            rec.formatPaths["banks"].clear();
            for (const auto& bSrc : byFormat["banks"])
            {
                const auto dst = bankDstDir / bSrc.filename();
                ops.push_back({ "copy", pathToUtf8(bSrc), pathToUtf8(dst) });
                rec.formatPaths["banks"].push_back(pathToUtf8(dst));
            }
            res.installedFormats.push_back("banks");
        }
    }

    if (ops.empty())
    {
        res.error = "El paquete descargado no contiene los formatos seleccionados";
        return res;
    }

    if (onProgress) onProgress(res.productId, 92, "installing");
    if (!executeFileOps(ops, allowElevation, res.error)) return res;

    saveInstalledLedger(ledger, appDataDir);
    std::filesystem::remove_all(workDir, ec);
    if (onProgress) onProgress(res.productId, 100, "done");
    res.ok = true;
    return res;
}

ActionResult uninstallProductFormats(const std::string& productId,
                                     const std::string& appName,
                                     const std::vector<std::string>& formats,
                                     const ManagerConfig& cfg,
                                     InstalledLedger& ledger,
                                     const std::filesystem::path& appDataDir,
                                     bool allowElevation)
{
    ActionResult res;
    res.productId = productId;
    const auto disk = detectProductOnDisk(productId, appName, cfg, ledger);
    std::vector<FileOp> ops;
    auto& rec = ledger.products[productId];

    for (const auto& fmt : formats)
    {
        const auto it = disk.formatPaths.find(fmt);
        if (it != disk.formatPaths.end())
        {
            for (const auto& p : it->second) ops.push_back({ "remove", "", p });
        }
        rec.formatPaths.erase(fmt);
    }

    if (!ops.empty() && !executeFileOps(ops, allowElevation, res.error)) return res;
    if (rec.formatPaths.empty()) ledger.products.erase(productId);
    saveInstalledLedger(ledger, appDataDir);
    res.ok = true;
    return res;
}

} // namespace abd::pm
