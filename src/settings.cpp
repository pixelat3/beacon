#include "settings.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace beacon {

static std::string Trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

static std::string ToLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static bool ParseBool(const std::string& v, bool fallback) {
    std::string l = ToLower(Trim(v));
    if (l == "1" || l == "true" || l == "yes" || l == "on") return true;
    if (l == "0" || l == "false" || l == "no" || l == "off") return false;
    return fallback;
}

std::string SerializeSettings(const AppSettings& s) {
    std::ostringstream out;
    out << "[Beacon]\n";
    out << "dark_theme=" << (s.dark_theme ? "1" : "0") << "\n";
    out << "hide_unnamed=" << (s.hide_unnamed ? "1" : "0") << "\n";
    const char* sort_str = "signal";
    if (s.sort_mode == SortMode::kRecent) sort_str = "recent";
    else if (s.sort_mode == SortMode::kName) sort_str = "name";
    out << "sort_mode=" << sort_str << "\n";
    return out.str();
}

AppSettings ParseSettings(const std::string& content) {
    AppSettings s;
    std::istringstream in(content);
    std::string line;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') {
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = ToLower(Trim(line.substr(0, eq)));
        std::string val = Trim(line.substr(eq + 1));

        if (key == "dark_theme") {
            s.dark_theme = ParseBool(val, s.dark_theme);
        } else if (key == "hide_unnamed") {
            s.hide_unnamed = ParseBool(val, s.hide_unnamed);
        } else if (key == "sort_mode") {
            std::string lv = ToLower(val);
            if (lv == "signal") s.sort_mode = SortMode::kSignal;
            else if (lv == "recent") s.sort_mode = SortMode::kRecent;
            else if (lv == "name") s.sort_mode = SortMode::kName;
        }
    }
    return s;
}

} // namespace beacon
