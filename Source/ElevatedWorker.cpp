#include "ElevatedWorker.h"

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

#if defined(_WIN32)
  #include <windows.h>
  #include <shellapi.h>
#endif

namespace abd::pm
{
namespace
{

bool runSingleOp(const FileOp& op, std::error_code& ec)
{
    if (op.kind == "copy")
    {
        const auto src = std::filesystem::u8path(op.src);
        const auto dst = std::filesystem::u8path(op.dst);
        std::filesystem::create_directories(dst.parent_path(), ec);
        if (ec) return false;
        if (std::filesystem::is_directory(src, ec))
        {
            std::filesystem::remove_all(dst, ec);
            ec.clear();
            std::filesystem::copy(src, dst,
                std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
            return !ec;
        }
        std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec);
        return !ec;
    }
    if (op.kind == "remove")
    {
        const auto dst = std::filesystem::u8path(op.dst);
        if (!std::filesystem::exists(dst, ec)) return true;
        std::filesystem::remove_all(dst, ec);
        return !ec;
    }
    return false;
}

#if defined(_WIN32)
bool runElevatedJob(const std::vector<FileOp>& ops, std::string& errorOut)
{
    const auto tempDir = std::filesystem::temp_directory_path() / "abd_pm_jobs";
    std::error_code ec;
    std::filesystem::create_directories(tempDir, ec);
    const auto jobPath = tempDir / ("job_" + std::to_string(GetCurrentProcessId()) + ".json");

    nlohmann::json arr = nlohmann::json::array();
    for (const auto& op : ops)
        arr.push_back({ { "kind", op.kind }, { "src", op.src }, { "dst", op.dst } });
    std::ofstream ofs(jobPath, std::ios::trunc);
    if (!ofs) { errorOut = "No se pudo crear job elevado"; return false; }
    ofs << nlohmann::json({ { "ops", arr } }).dump(2) << "\n";
    ofs.close();

    wchar_t exeBuf[MAX_PATH] {};
    GetModuleFileNameW(nullptr, exeBuf, MAX_PATH);
    const std::wstring params = L"--apply-job \"" + jobPath.wstring() + L"\"";

    SHELLEXECUTEINFOW sei {};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";
    sei.lpFile = exeBuf;
    sei.lpParameters = params.c_str();
    sei.nShow = SW_HIDE;

    if (!ShellExecuteExW(&sei))
    {
        std::filesystem::remove(jobPath, ec);
        errorOut = "Permisos de administrador cancelados o denegados";
        return false;
    }
    WaitForSingleObject(sei.hProcess, 60000);
    DWORD exitCode = 1;
    GetExitCodeProcess(sei.hProcess, &exitCode);
    CloseHandle(sei.hProcess);
    std::filesystem::remove(jobPath, ec);
    if (exitCode != 0) errorOut = "Error aplicando cambios con elevacion";
    return exitCode == 0;
}
#endif

} // namespace

bool executeFileOps(const std::vector<FileOp>& ops, bool allowElevation, std::string& errorOut)
{
    bool needsElevation = false;
    for (const auto& op : ops)
    {
        std::error_code ec;
        if (!runSingleOp(op, ec))
        {
            if (ec == std::errc::permission_denied) { needsElevation = true; break; }
            errorOut = ec.message();
            return false;
        }
    }
    if (!needsElevation) return true;
#if defined(_WIN32)
    if (allowElevation) return runElevatedJob(ops, errorOut);
#else
    (void)allowElevation;
#endif
    errorOut = "Permiso denegado";
    return false;
}

int applyJobFromFile(const std::filesystem::path& jobFile)
{
    std::ifstream ifs(jobFile);
    if (!ifs) return 1;
    try
    {
        const auto j = nlohmann::json::parse(ifs);
        for (const auto& item : j.value("ops", nlohmann::json::array()))
        {
            FileOp op { item.value("kind", ""), item.value("src", ""), item.value("dst", "") };
            std::error_code ec;
            if (!runSingleOp(op, ec)) return 2;
        }
        return 0;
    }
    catch (...) { return 3; }
}

} // namespace abd::pm
