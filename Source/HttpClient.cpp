#include "HttpClient.h"

#include <array>
#include <fstream>

#if defined(_WIN32)
  #include <windows.h>
  #include <winhttp.h>
#else
  #include <cstdlib>
#endif

namespace abd::pm
{
namespace
{

bool isFileUrl(const std::string& url, std::filesystem::path& outPath)
{
    if (url.rfind("file:///", 0) == 0)
    {
        std::string p = url.substr(8);
#ifndef _WIN32
        p = "/" + p;
#endif
        outPath = std::filesystem::u8path(p);
        return true;
    }
    if (url.rfind("file://", 0) == 0)
    {
        outPath = std::filesystem::u8path(url.substr(7));
        return true;
    }
    return false;
}

#if defined(_WIN32)
struct WinHttpGuard
{
    HINTERNET h = nullptr;
    explicit WinHttpGuard(HINTERNET handle = nullptr) : h(handle) {}
    ~WinHttpGuard() { if (h != nullptr) WinHttpCloseHandle(h); }
    WinHttpGuard(const WinHttpGuard&) = delete;
    WinHttpGuard& operator=(const WinHttpGuard&) = delete;
    explicit operator bool() const noexcept { return h != nullptr; }
};

std::wstring toWide(const std::string& s)
{
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

HttpResponse winHttpFetch(const std::string& url,
                          const std::filesystem::path* destFile,
                          const DownloadProgressFn& onProgress,
                          int timeoutMs)
{
    HttpResponse res;
    if (url.rfind("https://", 0) != 0 && url.rfind("http://", 0) != 0)
    {
        res.error = "Esquema URL invalido";
        return res;
    }
    const std::wstring wUrl = toWide(url);
    URL_COMPONENTS parts {};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(wUrl.c_str(), static_cast<DWORD>(wUrl.size()), 0, &parts))
    {
        res.error = "URL invalida";
        return res;
    }

    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.dwExtraInfoLength > 0 && parts.lpszExtraInfo != nullptr)
        path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    if (path.empty()) path = L"/";

    WinHttpGuard session(WinHttpOpen(L"ABDSynths-PluginManager/1.0",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) { res.error = "No se pudo iniciar WinHTTP"; return res; }
    WinHttpSetTimeouts(session.h, timeoutMs, timeoutMs, timeoutMs, timeoutMs);

    WinHttpGuard conn(WinHttpConnect(session.h, host.c_str(), parts.nPort, 0));
    if (!conn) { res.error = "Error conectando al servidor"; return res; }

    const DWORD flags = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
    WinHttpGuard req(WinHttpOpenRequest(conn.h, L"GET", path.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags));
    if (!req) { res.error = "Error creando peticion HTTP"; return res; }

    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(req.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

    const wchar_t* hdr = L"Accept: application/json, application/octet-stream, */*\r\n";
    if (!WinHttpSendRequest(req.h, hdr, static_cast<DWORD>(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
        || !WinHttpReceiveResponse(req.h, nullptr))
    {
        res.error = "Sin respuesta del servidor";
        return res;
    }

    DWORD statusCode = 0, statusSize = sizeof(statusCode);
    WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
    res.statusCode = static_cast<int>(statusCode);
    if (res.statusCode < 200 || res.statusCode >= 300)
    {
        res.error = "HTTP " + std::to_string(res.statusCode);
        return res;
    }

    std::uint64_t totalBytes = 0;
    wchar_t lenBuf[64] {};
    DWORD lenBufSize = sizeof(lenBuf);
    if (WinHttpQueryHeaders(req.h, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX,
                            lenBuf, &lenBufSize, WINHTTP_NO_HEADER_INDEX))
    {
        totalBytes = _wcstoui64(lenBuf, nullptr, 10);
    }

    std::ofstream ofs;
    if (destFile != nullptr)
    {
        std::error_code ec;
        std::filesystem::create_directories(destFile->parent_path(), ec);
        ofs.open(*destFile, std::ios::binary | std::ios::trunc);
        if (!ofs) { res.error = "No se pudo escribir archivo destino"; return res; }
    }

    std::uint64_t downloaded = 0;
    DWORD avail = 0;
    std::array<char, 65536> buf {};
    while (WinHttpQueryDataAvailable(req.h, &avail) && avail > 0)
    {
        DWORD toRead = avail > buf.size() ? static_cast<DWORD>(buf.size()) : avail;
        DWORD readBytes = 0;
        if (!WinHttpReadData(req.h, buf.data(), toRead, &readBytes))
        {
            res.error = "Error leyendo respuesta HTTP";
            return res;
        }
        if (readBytes == 0) break;
        if (destFile != nullptr) ofs.write(buf.data(), static_cast<std::streamsize>(readBytes));
        else res.body.append(buf.data(), readBytes);
        downloaded += readBytes;
        if (onProgress) onProgress(downloaded, totalBytes);
    }

    res.ok = true;
    return res;
}
#endif

} // namespace

HttpResponse httpGetText(const std::string& url, int timeoutMs)
{
    std::filesystem::path localPath;
    if (isFileUrl(url, localPath))
    {
        std::ifstream ifs(localPath, std::ios::binary);
        if (!ifs) return { false, 404, {}, "Archivo local no encontrado" };
        std::string txt((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        return { true, 200, std::move(txt), {} };
    }
#if defined(_WIN32)
    return winHttpFetch(url, nullptr, {}, timeoutMs);
#else
    (void)timeoutMs;
    return { false, 0, {}, "Solo soportado en Windows WinHTTP por ahora" };
#endif
}

HttpResponse httpDownloadFile(const std::string& url,
                              const std::filesystem::path& destPath,
                              const DownloadProgressFn& onProgress,
                              int timeoutMs)
{
    std::filesystem::path localPath;
    if (isFileUrl(url, localPath))
    {
        std::error_code ec;
        if (!std::filesystem::exists(localPath, ec)) return { false, 404, {}, "Archivo origen no encontrado" };
        std::filesystem::create_directories(destPath.parent_path(), ec);
        std::filesystem::copy_file(localPath, destPath, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) return { false, 500, {}, ec.message() };
        const auto sz = std::filesystem::file_size(destPath, ec);
        if (onProgress) onProgress(sz, sz);
        return { true, 200, {}, {} };
    }
#if defined(_WIN32)
    return winHttpFetch(url, &destPath, onProgress, timeoutMs);
#else
    (void)timeoutMs;
    (void)onProgress;
    return { false, 0, {}, "Solo soportado en Windows WinHTTP por ahora" };
#endif
}

} // namespace abd::pm
