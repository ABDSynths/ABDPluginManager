#include "InstallEngine.h"
#include "SemVer.h"
#include "Sha256.h"

#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace abd::pm;

namespace
{

std::string toFileUrl(const std::filesystem::path& p)
{
    std::string s = std::filesystem::absolute(p).generic_string();
    if (!s.empty() && s.front() == '/') return "file://" + s;
    return "file:///" + s;
}

void createZipFromDir(const std::filesystem::path& srcDir, const std::filesystem::path& outZip)
{
#if defined(_WIN32)
    const std::string cmd = "C:\\Windows\\System32\\tar.exe -a -cf \"" + outZip.string() + "\" -C \"" + srcDir.string() + "\" .";
#else
    const std::string cmd = "cd \"" + srcDir.string() + "\" && zip -r -q \"" + outZip.string() + "\" .";
#endif
    const int rc = std::system(cmd.c_str());
    assert(rc == 0);
}

void writeFile(const std::filesystem::path& p, const std::string& content)
{
    std::filesystem::create_directories(p.parent_path());
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    ofs << content;
}

} // namespace

int main()
{
    assert(sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

    assert(isNewerVersion("1.0.0", "1.0.0-beta.1"));
    assert(isNewerVersion("1.0.0-beta.2", "1.0.0-beta.1"));
    assert(isNewerVersion("1.0.0-beta.1", "1.0.0-alpha.9"));
    assert(!isNewerVersion("1.0.0-beta.1", "1.0.0"));

    // Unreachable catalog + empty cache must never throw
    {
        const auto offlineDir = std::filesystem::temp_directory_path() / "abd_pm_offline_test";
        std::filesystem::remove_all(offlineDir);
        ManagerConfig offCfg;
        offCfg.catalogUrls = { "file:///nonexistent_catalog_xyz.json" };
        InstalledLedger offLedger;
        const auto offCat = fetchCatalogAndMergeState(offCfg, offLedger, offlineDir);
        assert(!offCat.online);
        assert(offCat.products.empty());
        std::filesystem::remove_all(offlineDir);
    }

    const auto tmp = std::filesystem::temp_directory_path() / "abd_pm_cpp_tests";
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);

    const auto payloadV1 = tmp / "payload_v1";
    writeFile(payloadV1 / "CLAP" / "ABDRD50.clap", "CLAP_V1");
    writeFile(payloadV1 / "VST3" / "ABDRD50.vst3" / "Contents" / "x86_64-win" / "ABDRD50.vst3", "VST3_V1");
    writeFile(payloadV1 / "VST2" / "ABDRD50.dll", "VST2_V1");
    writeFile(payloadV1 / "Standalone" / "ABDRD50.exe", "EXE_V1");
    writeFile(payloadV1 / "Banks" / "Factory.abdbank", "BANK_V1");

    const auto zipV1 = tmp / "abdrd50_v1.zip";
    createZipFromDir(payloadV1, zipV1);
    const auto shaV1 = sha256FileHex(zipV1);

    const auto osKey = currentOsKey();
    nlohmann::json catalogJson = {
        { "schemaVersion", "1.0.0" },
        { "products", nlohmann::json::array({ {
            { "product", "abdrd50" },
            { "appName", "ABDRD50" },
            { "archetype", "dedicated_synth" },
            { "version", "1.0.0" },
            { "channel", "prod" },
            { "assets", { { osKey, toFileUrl(zipV1) } } },
            { "sha256", { { osKey, shaV1 } } },
            { "channels", {
                { "prod", {
                    { "version", "1.0.0" },
                    { "channel", "prod" },
                    { "assets", { { osKey, toFileUrl(zipV1) } } },
                    { "sha256", { { osKey, shaV1 } } }
                } }
            } }
        } }) }
    };

    const auto catalogFile = tmp / "catalog_full.json";
    writeFile(catalogFile, catalogJson.dump(2));

    const auto appData = tmp / "appdata";
    ManagerConfig cfg;
    cfg.channel = "prod";
    cfg.clapDir = (tmp / "dest" / "CLAP").string();
    cfg.vst3Dir = (tmp / "dest" / "VST3").string();
    cfg.vst2Dir = (tmp / "dest" / "VST2").string();
    cfg.standaloneDir = (tmp / "dest" / "Standalone").string();
    cfg.banksDir = (tmp / "dest" / "BanksRoot").string();
    cfg.catalogUrls = { toFileUrl(catalogFile) };
    saveManagerConfig(cfg, appData);

    InstalledLedger ledger;
    auto cat = fetchCatalogAndMergeState(cfg, ledger, appData);
    assert(cat.online);
    assert(cat.products.size() == 1);
    assert(!cat.products[0].value("installed", true));

    // Wrong SHA-256 must fail
    auto badProd = cat.products[0];
    badProd["activeRelease"]["sha256"][osKey] = "0000000000000000000000000000000000000000000000000000000000000000";
    auto badRes = installOrUpdateProduct(badProd, { "clap" }, cfg, ledger, {}, appData, false);
    assert(!badRes.ok);

    // Install CLAP + VST3 + Banks
    auto okRes = installOrUpdateProduct(cat.products[0], { "clap", "vst3", "banks" }, cfg, ledger, {}, appData, false);
    assert(okRes.ok);
    assert(std::filesystem::exists(tmp / "dest" / "CLAP" / "ABDRD50.clap"));
    assert(std::filesystem::exists(tmp / "dest" / "VST3" / "ABDRD50.vst3"));
    assert(std::filesystem::exists(tmp / "dest" / "BanksRoot" / "ABDSynths" / "ABDRD50" / "Banks" / "Factory" / "Factory.abdbank"));

    // User bank must survive uninstallation
    const auto userBank = tmp / "dest" / "BanksRoot" / "ABDSynths" / "ABDRD50" / "Banks" / "User" / "MyPatches.abdbank";
    writeFile(userBank, "USER_PATCH");

    // Partial uninstall: remove only VST3
    auto partUninst = uninstallProductFormats("abdrd50", "ABDRD50", { "vst3" }, cfg, ledger, appData, false);
    assert(partUninst.ok);
    assert(!std::filesystem::exists(tmp / "dest" / "VST3" / "ABDRD50.vst3"));
    assert(std::filesystem::exists(tmp / "dest" / "CLAP" / "ABDRD50.clap"));

    // Full uninstall: remove CLAP + Factory Banks, preserve User bank
    auto fullUninst = uninstallProductFormats("abdrd50", "ABDRD50", { "clap", "banks" }, cfg, ledger, appData, false);
    assert(fullUninst.ok);
    assert(!std::filesystem::exists(tmp / "dest" / "CLAP" / "ABDRD50.clap"));
    assert(std::filesystem::exists(userBank));

    std::filesystem::remove_all(tmp);
    std::cout << "[ABDPluginManager_Tests] All C++20 tests passed.\n";
    return 0;
}
