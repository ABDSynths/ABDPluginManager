#pragma once

#include "ManagerConfig.h"
#include <map>
#include <string>
#include <vector>

namespace abd::pm
{

struct DetectedProductState
{
    std::string installedVersion;
    std::string installedChannel;
    std::map<std::string, std::vector<std::string>> formatPaths;
    bool isInstalled() const noexcept { return !formatPaths.empty(); }
};

DetectedProductState detectProductOnDisk(const std::string& productId,
                                           const std::string& appName,
                                           const ManagerConfig& cfg,
                                           const InstalledLedger& ledger);

} // namespace abd::pm
