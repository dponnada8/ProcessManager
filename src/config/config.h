#pragma once

#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <unordered_map>

namespace processmanager {

struct ProcessLimitConfig {
    std::optional<double> cpu_limit_percent;
    std::optional<double> mem_warn_mb;
};

struct AppConfig {
    double      refresh_rate_sec{1.0};
    std::string theme{"dark"};           // "dark" or "light"
    std::string sort_column{"cpu"};      // column key: "cpu","mem","pid","name",...
    bool        sort_descending{true};

    // keyed by process name, not pid
    std::unordered_map<std::string, ProcessLimitConfig> limits;
};

class Config {
public:
    // load from ~/.processmanager/config.json, creating defaults if absent
    static Config load();
    void save() const;

    AppConfig&       app()       { return cfg_; }
    const AppConfig& app() const { return cfg_; }

    const std::string& path() const { return path_; }

private:
    AppConfig   cfg_;
    std::string path_;
    std::string dir_;

    static std::string resolve_path();
    void ensure_dir() const;

    static AppConfig from_json(const nlohmann::json& j);
    static nlohmann::json to_json(const AppConfig& cfg);
};

}  // namespace processmanager
