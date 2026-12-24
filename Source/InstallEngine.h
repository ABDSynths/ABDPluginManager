#pragma once

#include "DiskScanner.h"
#include "ManagerConfig.h"
#include <filesystem>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace abd::pm
{

struct CatalogState
{
    bool online = false;
    std::string sourceUrl;
    std::string error;
    nlohmann::json manager = nlohmann::json::object();
    nlohmann::json products = nlohmann::json::array();
};

struct ActionResult
{
    bool ok = false;
    std::string productId;
    std::string version;
    std::string error;
    std::vector<std::string> installedFormats;
};

using ProgressCallback = std::function<void(const std::string& productId, int percent, const std::string& stage)>;

CatalogState fetchCatalogAndMergeState(const ManagerConfig& cfg,
                                       const InstalledLedger& ledger,
                                       const std::filesystem::path& appDataDir = {});

ActionResult installOrUpdateProduct(const nlohmann::json& productEntry,
                                    const std::vector<std::string>& formats,
                                    const ManagerConfig& cfg,
                                    InstalledLedger& ledger,
                                    const ProgressCallback& onProgress = {},
                                    const std::filesystem::path& appDataDir = {},
                                    bool allowElevation = true);

ActionResult uninstallProductFormats(const std::string& productId,
                                     const std::string& appName,
                                     const std::vector<std::string>& formats,
                                     const ManagerConfig& cfg,
                                     InstalledLedger& ledger,
                                     const std::filesystem::path& appDataDir = {},
                                     bool allowElevation = true);

} // namespace abd::pm
