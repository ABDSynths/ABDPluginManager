#pragma once

#include <filesystem>
#include <string>

namespace abd::pm
{

bool extractZipArchive(const std::filesystem::path& zipPath,
                       const std::filesystem::path& destDir,
                       std::string& errorOut);

} // namespace abd::pm
