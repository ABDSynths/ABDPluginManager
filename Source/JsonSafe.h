#pragma once

#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

namespace abd::pm
{

inline std::string pathToUtf8(const std::filesystem::path& p)
{
    const auto u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

inline std::string safeDump(const nlohmann::json& j, int indent = -1)
{
    return j.dump(indent, ' ', false, nlohmann::json::error_handler_t::replace);
}

inline std::string jsonStr(const nlohmann::json& j, const std::string& key, const std::string& def = {})
{
    if (!j.is_object()) return def;
    const auto it = j.find(key);
    if (it == j.end() || !it->is_string()) return def;
    return it->get<std::string>();
}

inline bool jsonBool(const nlohmann::json& j, const std::string& key, bool def = false)
{
    if (!j.is_object()) return def;
    const auto it = j.find(key);
    if (it == j.end() || !it->is_boolean()) return def;
    return it->get<bool>();
}

inline nlohmann::json jsonObj(const nlohmann::json& j, const std::string& key)
{
    if (!j.is_object()) return nlohmann::json::object();
    const auto it = j.find(key);
    if (it == j.end() || !it->is_object()) return nlohmann::json::object();
    return *it;
}

inline nlohmann::json jsonArr(const nlohmann::json& j, const std::string& key)
{
    if (!j.is_object()) return nlohmann::json::array();
    const auto it = j.find(key);
    if (it == j.end() || !it->is_array()) return nlohmann::json::array();
    return *it;
}

} // namespace abd::pm
