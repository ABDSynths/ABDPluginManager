#include "ElevatedWorker.h"
#include "EmbeddedResources.h"
#include "ManagerBridge.h"

#include <choc/gui/choc_DesktopWindow.h>
#include <choc/gui/choc_MessageLoop.h>
#include <choc/gui/choc_WebView.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#ifdef _WIN32
  #include <windows.h>
  #include <objbase.h>
  #include <shellapi.h>
#endif

namespace
{

std::string normalizePath(std::string raw)
{
    if (const auto q = raw.find('?'); q != std::string::npos) raw.resize(q);
    if (const auto h = raw.find('#'); h != std::string::npos) raw.resize(h);
    if (raw.empty() || raw == "/") return "/index.html";
    if (raw.front() != '/') raw.insert(raw.begin(), '/');
    return raw;
}

std::filesystem::path findLocalIconsDir()
{
    std::error_code ec;
    auto dir = std::filesystem::current_path(ec);
#ifdef _WIN32
    wchar_t buf[MAX_PATH] {};
    if (GetModuleFileNameW(nullptr, buf, MAX_PATH) > 0)
        dir = std::filesystem::path(buf).parent_path();
#endif
    for (int i = 0; i < 6 && !dir.empty(); ++i)
    {
        const auto cand = dir / "ABDSynths-releases" / "icons";
        if (std::filesystem::exists(cand, ec)) return cand;
        dir = dir.parent_path();
    }
    return {};
}

constexpr const char* kInitBridgeJs = R"JS(
(() => {
  if (window.__abdMgrDispatch) return;
  const listeners = new Set();
  window.__abdMgrDispatch = (evt) => {
    for (const fn of Array.from(listeners)) {
      try { fn(evt); } catch (e) { console.error(e); }
    }
  };
  window.__ABD_PM_EVENTS__ = {
    subscribe: (fn) => { listeners.add(fn); return () => listeners.delete(fn); }
  };
})();
)JS";

} // namespace

#ifdef _WIN32
void applyWin32WindowIcon(HWND hwnd) noexcept
{
    if (hwnd == nullptr) return;
    struct FindCtx { HICON bigIcon { nullptr }; HICON smallIcon { nullptr }; } ctx {};
    EnumResourceNamesW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(14),
        [](HMODULE hMod, LPCWSTR, LPWSTR lpName, LONG_PTR lParam) -> BOOL {
            auto* c = reinterpret_cast<FindCtx*>(lParam);
            c->bigIcon = static_cast<HICON>(LoadImageW(hMod, lpName, IMAGE_ICON,
                GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR | LR_SHARED));
            c->smallIcon = static_cast<HICON>(LoadImageW(hMod, lpName, IMAGE_ICON,
                GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR | LR_SHARED));
            return FALSE;
        },
        reinterpret_cast<LONG_PTR>(&ctx));
    if (ctx.bigIcon != nullptr) SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(ctx.bigIcon));
    if (ctx.smallIcon != nullptr) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(ctx.smallIcon));
}
#endif

int runPluginManagerApp()
{
#ifdef _WIN32
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
#endif
    choc::ui::setWindowsDPIAwareness();

    choc::ui::DesktopWindow window({ 90, 60, 1240, 820 });
    window.setWindowTitle("ABDSynths Plugin Manager");
#ifdef _WIN32
    applyWin32WindowIcon(static_cast<HWND>(window.getWindowHandle()));
#endif
    window.setResizable(true);
    window.setMinimumSize(860, 560);
    window.windowClosed = [] { choc::messageloop::stop(); };

    abd::pm::ManagerBridge bridge;
    const auto localIconsDir = findLocalIconsDir();
    choc::ui::WebView::Options opts;
    opts.enableDebugMode = true;
    opts.enableDebugInspector = false;
    opts.customSchemeURI = "https://abdpm.local";
    opts.fetchResource = [localIconsDir](const std::string& rawPath) -> std::optional<choc::ui::WebView::Options::Resource> {
        const auto rel = normalizePath(rawPath);
        if (rel.rfind("/local-icons/", 0) == 0 && !localIconsDir.empty() && rel.find("..") == std::string::npos)
        {
            const auto iconPath = localIconsDir / std::filesystem::u8path(rel.substr(13));
            std::ifstream ifs(iconPath, std::ios::binary);
            if (ifs)
            {
                std::string bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
                return choc::ui::WebView::Options::Resource(bytes, "image/png");
            }
        }
        for (const auto& res : abd::pm::getEmbeddedUiResources())
        {
            if (res.path != nullptr && rel == res.path)
            {
                std::string bytes(reinterpret_cast<const char*>(res.data), res.size);
                return choc::ui::WebView::Options::Resource(bytes, res.mimeType ? res.mimeType : "application/octet-stream");
            }
        }
        return std::nullopt;
    };
    opts.webviewIsReady = [&](choc::ui::WebView& view) {
        view.addInitScript(kInitBridgeJs);
        bridge.attach(view);
        view.navigate("https://abdpm.local/index.html");
    };

    choc::ui::WebView webview(opts);
    window.setContent(webview.getViewHandle());
    window.toFront();
    choc::messageloop::run();
#ifdef _WIN32
    CoUninitialize();
#endif
    return 0;
}

#ifdef _WIN32
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv != nullptr)
    {
        for (int i = 1; i + 1 < argc; ++i)
        {
            if (std::wcscmp(argv[i], L"--apply-job") == 0)
            {
                const int rc = abd::pm::applyJobFromFile(std::filesystem::path(argv[i + 1]));
                LocalFree(argv);
                return rc;
            }
        }
        LocalFree(argv);
    }
    return runPluginManagerApp();
}
#else
int main(int argc, char** argv)
{
    for (int i = 1; i + 1 < argc; ++i)
    {
        if (std::strcmp(argv[i], "--apply-job") == 0)
            return abd::pm::applyJobFromFile(std::filesystem::u8path(argv[i + 1]));
    }
    return runPluginManagerApp();
}
#endif
