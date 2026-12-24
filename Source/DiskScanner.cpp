#include "DiskScanner.h"
#include "JsonSafe.h"

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace abd::pm
{
namespace
{

std::string toLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

void addIfExists(std::vector<std::string>& out, const std::filesystem::path& p)
{
    std::error_code ec;
    if (!p.empty() && std::filesystem::exists(p, ec))
    {
        const auto s = pathToUtf8(p);
        if (std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
    }
}

void scanDirForName(const std::string& dirStr,
                    const std::string& appLower,
                    const std::string& pidLower,
                    const std::string& extLower,
                    std::vector<std::string>& out)
{
    if (dirStr.empty()) return;
    std::error_code ec;
    const auto dir = std::filesystem::u8path(dirStr);
    if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) return;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec))
    {
        const auto nameLower = toLower(entry.path().filename().string());
        const auto ext = toLower(entry.path().extension().string());
        if (ext != extLower) continue;
        if (nameLower.find(appLower) != std::string::npos || nameLower.find(pidLower) != std::string::npos)
            addIfExists(out, entry.path());
    }
}

} // namespace

DetectedProductState detectProductOnDisk(const std::string& productId,
                                           const std::string& appName,
                                           const ManagerConfig& cfg,
                                           const InstalledLedger& ledger)
{
    DetectedProductState state;
    const auto it = ledger.products.find(productId);
    if (it != ledger.products.end())
    {
        state.installedVersion = it->second.version;
        state.installedChannel = it->second.channel;
        for (const auto& [fmt, paths] : it->second.formatPaths)
        {
            for (const auto& p : paths)
            {
                std::error_code ec;
                if (std::filesystem::exists(std::filesystem::u8path(p), ec))
                    state.formatPaths[fmt].push_back(p);
            }
        }
    }

    const auto appLower = toLower(appName);
    const auto pidLower = toLower(productId);
    scanDirForName(cfg.clapDir, appLower, pidLower, ".clap", state.formatPaths["clap"]);
    scanDirForName(cfg.vst3Dir, appLower, pidLower, ".vst3", state.formatPaths["vst3"]);
    scanDirForName(cfg.vst2Dir, appLower, pidLower, ".dll", state.formatPaths["vst2"]);
    scanDirForName(cfg.auDir, appLower, pidLower, ".component", state.formatPaths["au"]);
#if defined(_WIN32)
    scanDirForName(cfg.standaloneDir, appLower, pidLower, ".exe", state.formatPaths["standalone"]);
#elif defined(__APPLE__)
    scanDirForName(cfg.standaloneDir, appLower, pidLower, ".app", state.formatPaths["standalone"]);
#endif

    if (!cfg.banksDir.empty())
    {
        const auto factoryDir = std::filesystem::u8path(cfg.banksDir) / "ABDSynths" / appName / "Banks" / "Factory";
        std::error_code ec;
        if (std::filesystem::exists(factoryDir, ec) && !std::filesystem::is_empty(factoryDir, ec))
            addIfExists(state.formatPaths["banks"], factoryDir);
    }

    for (auto fit = state.formatPaths.begin(); fit != state.formatPaths.end();)
    {
        if (fit->second.empty()) fit = state.formatPaths.erase(fit);
        else ++fit;
    }

    if (state.formatPaths.empty())
    {
        state.installedVersion.clear();
        state.installedChannel.clear();
    }
    return state;
}

} // namespace abd::pm
