#include "pk/config.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace pk {

std::string Config::upper(std::string s) {
    for (char& c : s) c = (char)std::toupper(static_cast<unsigned char>(c));
    return s;
}

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

bool Config::load_file(const std::string& path) {
    std::ifstream f(path);
    if (!f) return true;   // no file: defaults
    std::string line;
    int n = 0;
    while (std::getline(f, line)) {
        n++;
        std::string t = trim(line);
        if (t.empty() || t[0] == '#') continue;
        if (t.rfind("export ", 0) == 0) t = trim(t.substr(7));
        size_t eq = t.find('=');
        if (eq == std::string::npos || eq == 0) {
            error_ = path + " line " + std::to_string(n) + ": expected KEY=value, got \"" + t + "\"";
            return false;
        }
        std::string key = trim(t.substr(0, eq)), rest = t.substr(eq + 1), value;
        if (!rest.empty() && (rest[0] == '"' || rest[0] == '\'')) {
            char q = rest[0];
            size_t end = rest.find(q, 1);
            if (end == std::string::npos) {
                error_ = path + " line " + std::to_string(n) + ": a quote isn't closed";
                return false;
            }
            value = rest.substr(1, end - 1);
        } else {
            size_t end = rest.find_first_of(" \t#");
            value = rest.substr(0, end);
        }
        values_[upper(key)] = value;
    }
    return true;
}

void Config::load_args(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        size_t eq = a.find('=');
        if (a.rfind("--", 0) == 0 && eq != std::string::npos) {
            std::string key = a.substr(2, eq - 2);
            std::replace(key.begin(), key.end(), '-', '_');
            values_[upper(key)] = a.substr(eq + 1);
        } else {
            rest_.push_back(a);
        }
    }
}

bool Config::has(const std::string& key) const {
    auto it = values_.find(upper(key));
    return it != values_.end() && !it->second.empty();
}

std::string Config::str(const std::string& key, const std::string& def) const {
    auto it = values_.find(upper(key));
    return it == values_.end() || it->second.empty() ? def : it->second;
}

int Config::integer(const std::string& key, int def) const {
    std::string v = str(key);
    if (v.empty()) return def;
    char* end = nullptr;
    long n = std::strtol(v.c_str(), &end, 10);
    return end && *end == '\0' ? (int)n : def;
}

double Config::number(const std::string& key, double def) const {
    std::string v = str(key);
    if (v.empty()) return def;
    char* end = nullptr;
    double d = std::strtod(v.c_str(), &end);
    return end && *end == '\0' ? d : def;
}

bool Config::flag(const std::string& key, bool def) const {
    std::string v = upper(str(key));
    if (v.empty()) return def;
    if (v == "1" || v == "TRUE" || v == "YES" || v == "ON") return true;
    if (v == "0" || v == "FALSE" || v == "NO" || v == "OFF") return false;
    return def;
}

std::vector<std::string> Config::list(const std::string& key) const {
    std::string v = str(key);
    std::replace(v.begin(), v.end(), ',', ' ');
    std::istringstream in(v);
    std::vector<std::string> out;
    for (std::string w; in >> w;) out.push_back(w);
    return out;
}

}  // namespace pk
