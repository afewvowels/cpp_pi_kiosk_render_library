// pk/config.h - settings from a commented, config.sh-style file, plus --KEY=value on the command line.
//
//     # comments on their own line or after a value
//     SIZE=""            # empty: let the program choose
//     CAM="stand overhead"
//     SCALE=0.75
//
// The same file can be sourced by a shell script (kiosk.sh does), so the syntax stays shell-safe:
// KEY=value or KEY="value with spaces". Command-line --KEY=value (or --key=value) wins over the file.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace pk {

class Config {
public:
    // Reads `path` if it exists (missing is fine: everything has defaults). Returns false and fills
    // error() if the file exists but a line can't be read.
    bool load_file(const std::string& path);
    // --KEY=value and --key=value arguments (other arguments are left alone and listed in rest()).
    void load_args(int argc, char** argv);
    void set(const std::string& key, const std::string& value) { values_[upper(key)] = value; }

    bool has(const std::string& key) const;   // present and not empty
    std::string str(const std::string& key, const std::string& def = "") const;
    int integer(const std::string& key, int def = 0) const;
    double number(const std::string& key, double def = 0) const;
    bool flag(const std::string& key, bool def = false) const;   // 1/0, true/false, yes/no, on/off
    // "stand overhead" or "stand,overhead" -> {"stand", "overhead"}
    std::vector<std::string> list(const std::string& key) const;

    const std::string& error() const { return error_; }
    const std::vector<std::string>& rest() const { return rest_; }
    const std::map<std::string, std::string>& all() const { return values_; }

private:
    static std::string upper(std::string s);
    std::map<std::string, std::string> values_;
    std::vector<std::string> rest_;
    std::string error_;
};

}  // namespace pk
