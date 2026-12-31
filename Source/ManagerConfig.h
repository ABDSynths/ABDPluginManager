#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace abd::pm
{

struct ManagerConfig
{
    std::string channel = "prod";
    std::string locale = "es";
    std::string clapDir;
    std::string vst3Dir;
    std::string vst2Dir;
    std::string auDir;
    std::string standaloneDir;
    std::string banksDir;
    std::vector<std::string> defaultFormats { "clap", "vst3", "standalone", "banks" };
    std::vector<std::string> catalogUrls {
        "https://ajabadia.es/api/plugins/catalog",
        "https://abdsynths.github.io/ABDSynths-releases/manifests/catalog_full.json",
        "https://raw.githubusercontent.com/ABDSynths/ABDSynths-releases/main/manifests/catalog_full.json"
    };
};

struct InstalledProductRecord
{
    std::string version;
    std::string channel = "prod";
    std::string installedAt;
    std::map<std::string, std::vector<std::string>> formatPaths;
};

struct InstalledLedger
{
    int schemaVersion = 1;
    std::map<std::string, InstalledProductRecord> products;
};

std::filesystem::path defaultAppDataDir();
ManagerConfig createDefaultConfig(const std::filesystem::path& appDataDir = {});
ManagerConfig loadManagerConfig(const std::filesystem::path& appDataDir = {});
bool saveManagerConfig(const ManagerConfig& cfg, const std::filesystem::path& appDataDir = {});

InstalledLedger loadInstalledLedger(const std::filesystem::path& appDataDir = {});
bool saveInstalledLedger(const InstalledLedger& ledger, const std::filesystem::path& appDataDir = {});

std::string currentOsKey();
std::string folderForFormat(const ManagerConfig& cfg, const std::string& format);

} // namespace abd::pm
