#pragma once
#include <string>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <Windows.h>

// Basit INI parser
class Config {
    std::unordered_map<std::string, std::string> data;
    std::string path;

public:
    Config(const char* filePath) : path(filePath) {}

    void Load() {
        std::ifstream f(path);
        if (!f.is_open()) return;
        std::string line, section;
        while (std::getline(f, line)) {
            if (line.empty() || line[0] == '#' || line[0] == ';') continue;
            if (line[0] == '[') {
                section = line.substr(1, line.find(']') - 1);
                continue;
            }
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string key = section.empty() ? line.substr(0, eq)
                             : section + "." + line.substr(0, eq);
            std::string val = line.substr(eq + 1);
            data[key] = val;
        }
    }

    void Save() {
        std::ofstream f(path);
        if (!f.is_open()) return;
        for (auto& [k, v] : data)
            f << k << "=" << v << "\n";
    }

    bool GetBool(const char* key, bool def = false) {
        auto it = data.find(key);
        if (it == data.end()) return def;
        return it->second == "1" || it->second == "true" || it->second == "yes";
    }
    int GetInt(const char* key, int def = 0) {
        auto it = data.find(key);
        if (it == data.end()) return def;
        return std::stoi(it->second);
    }
    float GetFloat(const char* key, float def = 0) {
        auto it = data.find(key);
        if (it == data.end()) return def;
        return std::stof(it->second);
    }
    std::string GetStr(const char* key, const char* def = "") {
        auto it = data.find(key);
        if (it == data.end()) return def;
        return it->second;
    }

    void SetBool(const char* key, bool v)  { data[key] = v ? "1" : "0"; }
    void SetInt(const char* key, int v)    { data[key] = std::to_string(v); }
    void SetFloat(const char* key, float v){ data[key] = std::to_string(v); }
    void SetStr(const char* key, const char* v) { data[key] = v; }
};
