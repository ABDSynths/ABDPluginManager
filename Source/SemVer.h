#pragma once

#include <algorithm>
#include <cctype>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

namespace abd::pm
{

struct ParsedSemVer
{
    std::vector<int> core { 0, 0, 0 };
    std::vector<std::string> pre;
};

inline ParsedSemVer parseSemVer(std::string raw)
{
    if (!raw.empty() && (raw.front() == 'v' || raw.front() == 'V')) raw.erase(raw.begin());
    ParsedSemVer out;
    const auto dash = raw.find('-');
    const std::string coreStr = dash == std::string::npos ? raw : raw.substr(0, dash);
    const std::string preStr = dash == std::string::npos ? "" : raw.substr(dash + 1);

    out.core.clear();
    std::stringstream ss(coreStr);
    std::string seg;
    while (std::getline(ss, seg, '.'))
    {
        try { out.core.push_back(std::stoi(seg)); } catch (...) { out.core.push_back(0); }
    }
    while (out.core.size() < 3) out.core.push_back(0);

    if (!preStr.empty())
    {
        std::stringstream ps(preStr);
        while (std::getline(ps, seg, '.'))
            if (!seg.empty()) out.pre.push_back(seg);
    }
    return out;
}

inline bool isNumericToken(const std::string& s)
{
    return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
}

inline bool isNewerVersion(const std::string& remote, const std::string& local)
{
    if (remote.empty()) return false;
    if (local.empty()) return true;
    const auto r = parseSemVer(remote);
    const auto l = parseSemVer(local);
    const auto n = std::max(r.core.size(), l.core.size());
    for (std::size_t i = 0; i < n; ++i)
    {
        const int rv = i < r.core.size() ? r.core[i] : 0;
        const int lv = i < l.core.size() ? l.core[i] : 0;
        if (rv != lv) return rv > lv;
    }
    if (r.pre == l.pre) return false;
    if (r.pre.empty()) return true;
    if (l.pre.empty()) return false;
    const auto pn = std::max(r.pre.size(), l.pre.size());
    for (std::size_t i = 0; i < pn; ++i)
    {
        if (i >= r.pre.size()) return false;
        if (i >= l.pre.size()) return true;
        const auto& a = r.pre[i];
        const auto& b = l.pre[i];
        if (isNumericToken(a) && isNumericToken(b))
        {
            const int ai = std::stoi(a), bi = std::stoi(b);
            if (ai != bi) return ai > bi;
        }
        else if (a != b)
        {
            return a > b;
        }
    }
    return false;
}

inline nlohmann::json pickChannelRelease(const nlohmann::json& manifest, const std::string& channel)
{
    if (manifest.contains("channels") && manifest["channels"].is_object())
    {
        const auto& ch = manifest["channels"];
        if (ch.contains(channel) && ch[channel].is_object() && ch[channel].contains("version"))
            return ch[channel];
        if (channel == "alpha" && ch.contains("beta") && ch["beta"].is_object())
            return ch["beta"];
        if (ch.contains("prod") && ch["prod"].is_object())
            return ch["prod"];
    }
    return manifest;
}

} // namespace abd::pm
