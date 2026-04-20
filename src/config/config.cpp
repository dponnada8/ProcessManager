#include "config.h"

#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <sys/stat.h>

namespace processmanager {

std::string Config::resolve_path() {
    const char* home = std::getenv("HOME");
    if (!home || home[0] == '\0')
        throw std::runtime_error("$HOME is not set");
    return std::string(home) + "/.processmanager/config.json";
}

void Config::ensure_dir() const {
    // mkdir -p dir_ (ignore EEXIST)
    ::mkdir(dir_.c_str(), 0755);
}

Config Config::load() {
    Config cfg;
    cfg.path_ = resolve_path();
    cfg.dir_  = cfg.path_.substr(0, cfg.path_.rfind('/'));

    cfg.ensure_dir();

    std::ifstream f(cfg.path_);
    if (!f.is_open()) {
        cfg.save();
        return cfg;
    }

    try {
        nlohmann::json j;
        f >> j;
        cfg.cfg_ = from_json(j);
    } catch (...) {
        cfg.cfg_ = AppConfig{};
        cfg.save();
    }
    return cfg;
}

void Config::save() const {
    ensure_dir();
    std::ofstream f(path_);
    if (!f.is_open())
        throw std::runtime_error("Cannot write config: " + path_);
    f << to_json(cfg_).dump(4) << '\n';
}

AppConfig Config::from_json(const nlohmann::json& j) {
    AppConfig cfg;

    if (j.contains("refresh_rate_sec") && j["refresh_rate_sec"].is_number())
        cfg.refresh_rate_sec = j["refresh_rate_sec"].get<double>();

    if (j.contains("theme") && j["theme"].is_string())
        cfg.theme = j["theme"].get<std::string>();

    if (j.contains("sort_column") && j["sort_column"].is_string())
        cfg.sort_column = j["sort_column"].get<std::string>();

    if (j.contains("sort_descending") && j["sort_descending"].is_boolean())
        cfg.sort_descending = j["sort_descending"].get<bool>();

    if (j.contains("limits") && j["limits"].is_object()) {
        for (auto& [name, lj] : j["limits"].items()) {
            ProcessLimitConfig lc;
            if (lj.contains("cpu_limit_percent") && lj["cpu_limit_percent"].is_number())
                lc.cpu_limit_percent = lj["cpu_limit_percent"].get<double>();
            if (lj.contains("mem_warn_mb") && lj["mem_warn_mb"].is_number())
                lc.mem_warn_mb = lj["mem_warn_mb"].get<double>();
            cfg.limits[name] = lc;
        }
    }
    return cfg;
}

nlohmann::json Config::to_json(const AppConfig& cfg) {
    nlohmann::json j;
    j["refresh_rate_sec"] = cfg.refresh_rate_sec;
    j["theme"]            = cfg.theme;
    j["sort_column"]      = cfg.sort_column;
    j["sort_descending"]  = cfg.sort_descending;

    j["limits"] = nlohmann::json::object();
    for (auto& [name, lc] : cfg.limits) {
        nlohmann::json lj = nlohmann::json::object();
        if (lc.cpu_limit_percent)
            lj["cpu_limit_percent"] = *lc.cpu_limit_percent;
        if (lc.mem_warn_mb)
            lj["mem_warn_mb"] = *lc.mem_warn_mb;
        j["limits"][name] = lj;
    }
    return j;
}

}  // namespace processmanager
