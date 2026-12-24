#include "ZipExtractor.h"

#if defined(_WIN32)
  #include <windows.h>
#else
  #include <cstdlib>
#endif

namespace abd::pm
{

#if defined(_WIN32)
namespace
{

std::wstring toWideStr(const std::string& s)
{
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

bool runHiddenProcess(const std::wstring& cmdLine)
{
    STARTUPINFOW si {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi {};
    std::wstring mutableCmd = cmdLine;
    if (!CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
    {
        return false;
    }
    WaitForSingleObject(pi.hProcess, 120000);
    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return exitCode == 0;
}

} // namespace
#endif

bool extractZipArchive(const std::filesystem::path& zipPath,
                       const std::filesystem::path& destDir,
                       std::string& errorOut)
{
    std::error_code ec;
    if (!std::filesystem::exists(zipPath, ec))
    {
        errorOut = "Archivo ZIP no encontrado";
        return false;
    }
    std::filesystem::create_directories(destDir, ec);
    if (ec)
    {
        errorOut = "No se pudo crear carpeta temporal de extraccion";
        return false;
    }

#if defined(_WIN32)
    const std::wstring tarExe = L"C:\\Windows\\System32\\tar.exe";
    const std::wstring wZip = zipPath.wstring();
    const std::wstring wDst = destDir.wstring();
    if (std::filesystem::exists(tarExe, ec))
    {
        const std::wstring cmd = L"\"" + tarExe + L"\" -xf \"" + wZip + L"\" -C \"" + wDst + L"\"";
        if (runHiddenProcess(cmd)) return true;
    }
    const std::wstring psCmd = L"powershell.exe -NoProfile -NonInteractive -Command "
        L"\"Expand-Archive -LiteralPath '" + wZip + L"' -DestinationPath '" + wDst + L"' -Force\"";
    if (runHiddenProcess(psCmd)) return true;
    errorOut = "No se pudo descomprimir el archivo ZIP";
    return false;
#else
    const std::string cmd = "unzip -o -q \"" + zipPath.string() + "\" -d \"" + destDir.string() + "\"";
    if (std::system(cmd.c_str()) == 0) return true;
    errorOut = "Error ejecutando unzip";
    return false;
#endif
}

} // namespace abd::pm
