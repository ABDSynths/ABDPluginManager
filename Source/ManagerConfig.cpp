#include "ManagerConfig.h"
#include "JsonSafe.h"

#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>

namespace abd::pm
{
namespace
{

std::string envOr(const char* name, const std::string& fallback)
{
    const char* val = std::getenv(name);
    return (val != nullptr && val[0] != '\0') ? std::string(val) : fallback;
}

std::string readSuiteBanksRoot(const std::filesystem::path& appDataRoot)
{
    const auto suiteCfg = appDataRoot.parent_path() / "ABDSynths" / "suite_config.json";
    std::ifstream ifs(suiteCfg);
    if (!ifs) return {};
    try
    {
        auto j = nlohmann::json::parse(ifs);
        return j.value("banksRootDir", "");
    }
    catch (...) { return {}; }
}

void writeSuiteBanksRoot(const std::filesystem::path& appDataRoot, const std::string& banksDir)
{
    if (banksDir.empty()) return;
    const auto suiteCfg = appDataRoot.parent_path() / "ABDSynths" / "suite_config.json";
    nlohmann::json j = nlohmann::json::object();
    if (std::filesystem::exists(suiteCfg))
    {
        std::ifstream ifs(suiteCfg);
        try { if (ifs) j = nlohmann::json::parse(ifs); } catch (...) {}
    }
    j["banksRootDir"] = banksDir;
    std::error_code ec;
    std::filesystem::create_directories(suiteCfg.parent_path(), ec);
    std::ofstream ofs(suiteCfg, std::ios::trunc);
    if (ofs) ofs << j.dump(2) << "\n";
}

} // namespace

std::filesystem::path defaultAppDataDir()
{
#if defined(_WIN32)
    const auto base = std::filesystem::u8path(envOr("APPDATA", envOr("USERPROFILE", ".")));
    return base / "ABDSynths" / "PluginManager";
#elif defined(__APPLE__)
    const auto home = std::filesystem::u8path(envOr("HOME", "."));
    return home / "Library" / "Application Support" / "ABDSynths" / "PluginManager";
#else
    const auto xdg = std::filesystem::u8path(envOr("XDG_CONFIG_HOME", envOr("HOME", ".") + "/.config"));
    return xdg / "ABDSynths" / "PluginManager";
#endif
}

ManagerConfig createDefaultConfig(const std::filesystem::path& appDataDir)
{
    const auto dir = appDataDir.empty() ? defaultAppDataDir() : appDataDir;
    ManagerConfig cfg;
#if defined(_WIN32)
    const auto common = std::filesystem::u8path(envOr("COMMONPROGRAMFILES", "C:\\Program Files\\Common Files"));
    const auto progFiles = std::filesystem::u8path(envOr("ProgramFiles", "C:\\Program Files"));
    const auto localApp = std::filesystem::u8path(envOr("LOCALAPPDATA", envOr("USERPROFILE", ".")));
    const auto home = std::filesystem::u8path(envOr("USERPROFILE", "."));
    cfg.clapDir = pathToUtf8(common / "CLAP" / "ABDSynths");
    cfg.vst3Dir = pathToUtf8(common / "VST3" / "ABDSynths");
    cfg.vst2Dir = pathToUtf8(progFiles / "VSTPlugins" / "ABDSynths");
    cfg.standaloneDir = pathToUtf8(localApp / "Programs" / "ABDSynths");
    const auto existingBanks = readSuiteBanksRoot(dir);
    cfg.banksDir = existingBanks.empty() ? pathToUtf8(home / "Documents" / "ABDSynths") : existingBanks;
#elif defined(__APPLE__)
    const auto home = std::filesystem::u8path(envOr("HOME", "."));
    const auto plugins = home / "Library" / "Audio" / "Plug-Ins";
    cfg.clapDir = pathToUtf8(plugins / "CLAP" / "ABDSynths");
    cfg.vst3Dir = pathToUtf8(plugins / "VST3" / "ABDSynths");
    cfg.vst2Dir = pathToUtf8(plugins / "VST" / "ABDSynths");
    cfg.auDir = pathToUtf8(plugins / "Components");
    cfg.standaloneDir = pathToUtf8(home / "Applications" / "ABDSynths");
    cfg.banksDir = pathToUtf8(home / "Documents" / "ABDSynths");
#else
    const auto home = std::filesystem::u8path(envOr("HOME", "."));
    cfg.clapDir = pathToUtf8(home / ".clap" / "ABDSynths");
    cfg.vst3Dir = pathToUtf8(home / ".vst3" / "ABDSynths");
    cfg.vst2Dir = pathToUtf8(home / ".vst" / "ABDSynths");
    cfg.standaloneDir = pathToUtf8(home / ".local" / "bin" / "ABDSynths");
    cfg.banksDir = pathToUtf8(home / "Documents" / "ABDSynths");
#endif
    return cfg;
}

ManagerConfig loadManagerConfig(const std::filesystem::path& appDataDir)
{
    const auto dir = appDataDir.empty() ? defaultAppDataDir() : appDataDir;
    auto cfg = createDefaultConfig(dir);
    std::ifstream ifs(dir / "plugin_manager_config.json");
    if (!ifs) return cfg;
    try
    {
        const auto j = nlohmann::json::parse(ifs);
        cfg.channel = j.value("channel", cfg.channel);
        cfg.locale = j.value("locale", cfg.locale);
        cfg.clapDir = j.value("clapDir", cfg.clapDir);
        cfg.vst3Dir = j.value("vst3Dir", cfg.vst3Dir);
        cfg.vst2Dir = j.value("vst2Dir", cfg.vst2Dir);
        cfg.auDir = j.value("auDir", cfg.auDir);
        cfg.standaloneDir = j.value("standaloneDir", cfg.standaloneDir);
        cfg.banksDir = j.value("banksDir", cfg.banksDir);
        if (j.contains("defaultFormats") && j["defaultFormats"].is_array())
            cfg.defaultFormats = j["defaultFormats"].get<std::vector<std::string>>();
        if (j.contains("catalogUrls") && j["catalogUrls"].is_array() && !j["catalogUrls"].empty())
            cfg.catalogUrls = j["catalogUrls"].get<std::vector<std::string>>();
    }
    catch (...) {}
    return cfg;
}

bool saveManagerConfig(const ManagerConfig& cfg, const std::filesystem::path& appDataDir)
{
    const auto dir = appDataDir.empty() ? defaultAppDataDir() : appDataDir;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    nlohmann::json j = {
        { "channel", cfg.channel },
        { "locale", cfg.locale },
        { "clapDir", cfg.clapDir },
        { "vst3Dir", cfg.vst3Dir },
        { "vst2Dir", cfg.vst2Dir },
        { "auDir", cfg.auDir },
        { "standaloneDir", cfg.standaloneDir },
        { "banksDir", cfg.banksDir },
        { "defaultFormats", cfg.defaultFormats },
        { "catalogUrls", cfg.catalogUrls },
    };
    std::ofstream ofs(dir / "plugin_manager_config.json", std::ios::trunc);
    if (!ofs) return false;
    ofs << safeDump(j, 2) << "\n";
    if (appDataDir.empty()) writeSuiteBanksRoot(dir, cfg.banksDir);
    return true;
}

InstalledLedger loadInstalledLedger(const std::filesystem::path& appDataDir)
{
    const auto dir = appDataDir.empty() ? defaultAppDataDir() : appDataDir;
    InstalledLedger ledger;
    std::ifstream ifs(dir / "plugin_manager_state.json");
    if (!ifs) return ledger;
    try
    {
        const auto j = nlohmann::json::parse(ifs);
        ledger.schemaVersion = j.value("schemaVersion", 1);
        if (j.contains("products") && j["products"].is_object())
        {
            for (const auto& [k, v] : j["products"].items())
            {
                InstalledProductRecord rec;
                rec.version = v.value("version", "");
                rec.channel = v.value("channel", "prod");
                rec.installedAt = v.value("installedAt", "");
                if (v.contains("formatPaths") && v["formatPaths"].is_object())
                {
                    for (const auto& [fk, fv] : v["formatPaths"].items())
                    {
                        if (fv.is_array()) rec.formatPaths[fk] = fv.get<std::vector<std::string>>();
                    }
                }
                ledger.products[k] = std::move(rec);
            }
        }
    }
    catch (...) {}
    return ledger;
}

bool saveInstalledLedger(const InstalledLedger& ledger, const std::filesystem::path& appDataDir)
{
    const auto dir = appDataDir.empty() ? defaultAppDataDir() : appDataDir;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    nlohmann::json prods = nlohmann::json::object();
    for (const auto& [k, rec] : ledger.products)
    {
        prods[k] = {
            { "version", rec.version },
            { "channel", rec.channel },
            { "installedAt", rec.installedAt },
            { "formatPaths", rec.formatPaths },
        };
    }
    nlohmann::json j = { { "schemaVersion", ledger.schemaVersion }, { "products", prods } };
    const auto tmp = dir / "plugin_manager_state.json.tmp";
    std::ofstream ofs(tmp, std::ios::trunc);
    if (!ofs) return false;
    ofs << safeDump(j, 2) << "\n";
    ofs.close();
    std::filesystem::rename(tmp, dir / "plugin_manager_state.json", ec);
    return !ec;
}

std::string currentOsKey()
{
#if defined(_WIN32)
    return "windows";
#elif defined(__APPLE__)
    return "macos";
#else
    return "linux";
#endif
}

std::string folderForFormat(const ManagerConfig& cfg, const std::string& format)
{
    if (format == "clap") return cfg.clapDir;
    if (format == "vst3") return cfg.vst3Dir;
    if (format == "vst2") return cfg.vst2Dir;
    if (format == "au") return cfg.auDir;
    if (format == "standalone") return cfg.standaloneDir;
    if (format == "banks") return cfg.banksDir;
    return {};
}

} // namespace abd::pm
