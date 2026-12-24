#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace abd::pm
{

struct FileOp
{
    std::string kind; // "copy" | "remove"
    std::string src;
    std::string dst;
};

bool executeFileOps(const std::vector<FileOp>& ops, bool allowElevation, std::string& errorOut);
int applyJobFromFile(const std::filesystem::path& jobFile);

} // namespace abd::pm
