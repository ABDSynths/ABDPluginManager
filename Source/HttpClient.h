#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace abd::pm
{

struct HttpResponse
{
    bool ok = false;
    int statusCode = 0;
    std::string body;
    std::string error;
};

using DownloadProgressFn = std::function<void(std::uint64_t bytesDone, std::uint64_t totalBytes)>;

HttpResponse httpGetText(const std::string& url, int timeoutMs = 8000);

HttpResponse httpDownloadFile(const std::string& url,
                              const std::filesystem::path& destPath,
                              const DownloadProgressFn& onProgress = {},
                              int timeoutMs = 30000);

} // namespace abd::pm
