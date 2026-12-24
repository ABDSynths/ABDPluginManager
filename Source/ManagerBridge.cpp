#include "ManagerBridge.h"
#include "JsonSafe.h"
#include <choc/gui/choc_MessageLoop.h>
#include <thread>

#if defined(_WIN32)
  #include <windows.h>
  #include <shobjidl.h>
  #include <shellapi.h>
#endif

namespace abd::pm
{
namespace
{

std::string pickFolderNative(const std::string& initialPath)
{
#if defined(_WIN32)
    std::string result;
    IFileOpenDialog* dlg = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
    {
        DWORD opts = 0;
        dlg->GetOptions(&opts);
        dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_PATHMUSTEXIST);
        if (!initialPath.empty())
        {
            const auto w = std::filesystem::u8path(initialPath).wstring();
            IShellItem* folderItem = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(w.c_str(), nullptr, IID_PPV_ARGS(&folderItem))))
            {
                dlg->SetFolder(folderItem);
                folderItem->Release();
            }
        }
        if (SUCCEEDED(dlg->Show(nullptr)))
        {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dlg->GetResult(&item)))
            {
                PWSTR path = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path != nullptr)
                {
                    result = pathToUtf8(std::filesystem::path(path));
                    CoTaskMemFree(path);
                }
                item->Release();
            }
        }
        dlg->Release();
    }
    return result;
#else
    (void)initialPath;
    return {};
#endif
}

void openExternalUrl(const std::string& url)
{
    if (url.rfind("https://", 0) != 0 && url.rfind("http://", 0) != 0) return;
#if defined(_WIN32)
    ShellExecuteW(nullptr, L"open", std::filesystem::u8path(url).wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
}

nlohmann::json buildStateJson(const ManagerConfig& cfg, const CatalogState& cat)
{
    return {
        { "config", {
            { "channel", cfg.channel },
            { "locale", cfg.locale },
            { "clapDir", cfg.clapDir },
            { "vst3Dir", cfg.vst3Dir },
            { "vst2Dir", cfg.vst2Dir },
            { "auDir", cfg.auDir },
            { "standaloneDir", cfg.standaloneDir },
            { "banksDir", cfg.banksDir },
            { "defaultFormats", cfg.defaultFormats },
            { "catalogUrls", cfg.catalogUrls },
            { "os", currentOsKey() },
        } },
        { "catalog", {
            { "online", cat.online },
            { "sourceUrl", cat.sourceUrl },
            { "error", cat.error },
            { "manager", cat.manager },
            { "products", cat.products },
        } },
    };
}

void emitEventSafe(const std::shared_ptr<BridgeCore>& core, const std::string& type, const nlohmann::json& payload)
{
    if (!core || !core->alive.load() || core->webview == nullptr) return;
    const auto msg = safeDump(nlohmann::json({ { "type", type }, { "data", payload } }));
    choc::messageloop::postMessage([core, msg] {
        if (!core->alive.load() || core->webview == nullptr) return;
        core->webview->evaluateJavascript("window.__abdMgrDispatch?.(" + msg + ");", {});
    });
}

void runAsyncGuarded(const std::shared_ptr<BridgeCore>& core, std::function<void()> task)
{
    std::thread([core, fn = std::move(task)]() {
        try
        {
            fn();
        }
        catch (const std::exception& e)
        {
            emitEventSafe(core, "toast", { { "ok", false }, { "message", std::string("Error: ") + e.what() } });
        }
        catch (...)
        {
            emitEventSafe(core, "toast", { { "ok", false }, { "message", "Error interno inesperado" } });
        }
    }).detach();
}

} // namespace

ManagerBridge::ManagerBridge()
    : core_(std::make_shared<BridgeCore>())
{
    core_->cfg = loadManagerConfig();
    core_->ledger = loadInstalledLedger();
}

ManagerBridge::~ManagerBridge()
{
    core_->alive.store(false);
    std::lock_guard<std::mutex> lock(core_->mutex);
    core_->webview = nullptr;
}

void ManagerBridge::attach(choc::ui::WebView& webview)
{
    std::lock_guard<std::mutex> lock(core_->mutex);
    core_->webview = &webview;
    webview.bind("abdMgrInvoke", [this](const choc::value::ValueView& args) -> choc::value::Value {
        const std::string method = (args.isArray() && args.size() >= 1) ? args[0].getWithDefault<std::string>("") : "";
        const std::string payload = (args.isArray() && args.size() >= 2) ? args[1].getWithDefault<std::string>("{}") : "{}";
        return choc::value::createString(handleInvoke(method, payload));
    });
}

std::string ManagerBridge::handleInvoke(const std::string& method, const std::string& argsJson)
{
    try
    {
        nlohmann::json args = nlohmann::json::object();
        if (!argsJson.empty())
        {
            try { args = nlohmann::json::parse(argsJson); } catch (...) {}
            if (!args.is_object()) args = nlohmann::json::object();
        }

        auto core = core_;
        if (method == "getState")
        {
            std::lock_guard<std::mutex> lock(core->mutex);
            return safeDump(buildStateJson(core->cfg, core->catalog));
        }

        if (method == "refreshCatalog")
        {
            runAsyncGuarded(core, [core]() {
                std::lock_guard<std::mutex> lock(core->mutex);
                core->catalog = fetchCatalogAndMergeState(core->cfg, core->ledger);
                emitEventSafe(core, "state", buildStateJson(core->cfg, core->catalog));
            });
            return safeDump({ { "ok", true }, { "queued", true } });
        }

        if (method == "saveSettings")
        {
            runAsyncGuarded(core, [core, args]() {
                std::lock_guard<std::mutex> lock(core->mutex);
                core->cfg.channel = jsonStr(args, "channel", core->cfg.channel);
                core->cfg.locale = jsonStr(args, "locale", core->cfg.locale);
                core->cfg.clapDir = jsonStr(args, "clapDir", core->cfg.clapDir);
                core->cfg.vst3Dir = jsonStr(args, "vst3Dir", core->cfg.vst3Dir);
                core->cfg.vst2Dir = jsonStr(args, "vst2Dir", core->cfg.vst2Dir);
                core->cfg.auDir = jsonStr(args, "auDir", core->cfg.auDir);
                core->cfg.standaloneDir = jsonStr(args, "standaloneDir", core->cfg.standaloneDir);
                core->cfg.banksDir = jsonStr(args, "banksDir", core->cfg.banksDir);
                saveManagerConfig(core->cfg);
                core->catalog = fetchCatalogAndMergeState(core->cfg, core->ledger);
                emitEventSafe(core, "state", buildStateJson(core->cfg, core->catalog));
                emitEventSafe(core, "toast", { { "ok", true }, { "message", "Configuracion guardada" } });
            });
            return safeDump({ { "ok", true } });
        }

        if (method == "pickFolder")
        {
            const auto picked = pickFolderNative(jsonStr(args, "initialPath"));
            return safeDump({ { "ok", !picked.empty() }, { "path", picked } });
        }

        if (method == "openUrl")
        {
            openExternalUrl(jsonStr(args, "url"));
            return safeDump({ { "ok", true } });
        }

        if (method == "installProduct" || method == "uninstallProduct" || method == "updateAll")
        {
            runAsyncGuarded(core, [core, method, args]() {
                std::lock_guard<std::mutex> lock(core->mutex);
                auto progressCb = [core](const std::string& pid, int pct, const std::string& stage) {
                    emitEventSafe(core, "progress", { { "productId", pid }, { "percent", pct }, { "stage", stage } });
                };
                if (method == "updateAll")
                {
                    int okCount = 0;
                    for (const auto& prod : core->catalog.products)
                    {
                        if (!jsonBool(prod, "updateAvailable")) continue;
                        std::vector<std::string> fmts;
                        for (const auto& [k, _] : jsonObj(prod, "installedFormatPaths").items()) fmts.push_back(k);
                        if (fmts.empty()) fmts = core->cfg.defaultFormats;
                        if (installOrUpdateProduct(prod, fmts, core->cfg, core->ledger, progressCb).ok) ++okCount;
                    }
                    core->catalog = fetchCatalogAndMergeState(core->cfg, core->ledger);
                    emitEventSafe(core, "state", buildStateJson(core->cfg, core->catalog));
                    emitEventSafe(core, "toast", { { "ok", true }, { "message", "Actualizados: " + std::to_string(okCount) } });
                    return;
                }
                const auto pid = jsonStr(args, "productId");
                std::vector<std::string> fmts, removeFmts;
                for (const auto& f : jsonArr(args, "formats")) if (f.is_string()) fmts.push_back(f.get<std::string>());
                for (const auto& f : jsonArr(args, "removeFormats")) if (f.is_string()) removeFmts.push_back(f.get<std::string>());
                nlohmann::json found = nlohmann::json::object();
                for (const auto& p : core->catalog.products) if (jsonStr(p, "product") == pid) { found = p; break; }
                ActionResult res;
                if (method == "uninstallProduct")
                {
                    res = uninstallProductFormats(pid, jsonStr(found, "appName", jsonStr(args, "appName", pid)), fmts, core->cfg, core->ledger);
                }
                else
                {
                    if (!removeFmts.empty() && !found.empty())
                        uninstallProductFormats(pid, jsonStr(found, "appName", pid), removeFmts, core->cfg, core->ledger);
                    res = fmts.empty() ? ActionResult { true, pid, "", "", {} }
                        : installOrUpdateProduct(found, fmts, core->cfg, core->ledger, progressCb);
                }
                core->catalog = fetchCatalogAndMergeState(core->cfg, core->ledger);
                emitEventSafe(core, "state", buildStateJson(core->cfg, core->catalog));
                emitEventSafe(core, "toast", { { "ok", res.ok }, { "message", res.ok ? "Operacion completada: " + pid : res.error } });
            });
            return safeDump({ { "ok", true }, { "queued", true } });
        }

        return safeDump({ { "ok", false }, { "error", "Metodo desconocido" } });
    }
    catch (const std::exception& e)
    {
        return safeDump({ { "ok", false }, { "error", e.what() } });
    }
    catch (...)
    {
        return safeDump({ { "ok", false }, { "error", "Error interno" } });
    }
}

} // namespace abd::pm
