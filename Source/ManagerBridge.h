#pragma once

#include "InstallEngine.h"
#include <atomic>
#include <choc/gui/choc_WebView.h>
#include <memory>
#include <mutex>
#include <string>

namespace abd::pm
{

struct BridgeCore
{
    std::mutex mutex;
    choc::ui::WebView* webview = nullptr;
    std::atomic<bool> alive { true };
    ManagerConfig cfg;
    InstalledLedger ledger;
    CatalogState catalog;
};

class ManagerBridge
{
public:
    ManagerBridge();
    ~ManagerBridge();
    void attach(choc::ui::WebView& webview);

private:
    std::string handleInvoke(const std::string& method, const std::string& argsJson);
    std::shared_ptr<BridgeCore> core_;
};

} // namespace abd::pm
