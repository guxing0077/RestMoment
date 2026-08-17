#include "AppSettings.h"
#include "AppPaths.h"
#include <windows.h>
#include <fstream>
#include <sstream>
#include <algorithm>

namespace {
  std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
  }

  std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
    return w;
  }

  std::string EscapeJson(const std::string& s) {
    std::string o;
    o.reserve(s.size() + 8);
    for (char c : s) {
      switch (c) {
        case '\\': o += "\\\\"; break;
        case '"': o += "\\\""; break;
        case '\n': o += "\\n"; break;
        case '\r': o += "\\r"; break;
        case '\t': o += "\\t"; break;
        default: o += c; break;
      }
    }
    return o;
  }

  std::string UnescapeJson(const std::string& s) {
    std::string o;
    o.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
      if (s[i] == '\\' && i + 1 < s.size()) {
        char n = s[++i];
        if (n == 'n') o += '\n';
        else if (n == 'r') o += '\r';
        else if (n == 't') o += '\t';
        else o += n;
      } else o += s[i];
    }
    return o;
  }

  bool FindInt(const std::string& json, const char* key, int& out) {
    std::string pat = std::string("\"") + key + "\"";
    auto p = json.find(pat);
    if (p == std::string::npos) return false;
    p = json.find(':', p);
    if (p == std::string::npos) return false;
    ++p;
    while (p < json.size() && (json[p] == ' ' || json[p] == '\t')) ++p;
    try {
      size_t idx = 0;
      out = std::stoi(json.substr(p), &idx);
      return true;
    } catch (...) { return false; }
  }

  bool FindBool(const std::string& json, const char* key, bool& out) {
    std::string pat = std::string("\"") + key + "\"";
    auto p = json.find(pat);
    if (p == std::string::npos) return false;
    p = json.find(':', p);
    if (p == std::string::npos) return false;
    auto t = json.find("true", p);
    auto f = json.find("false", p);
    if (t != std::string::npos && (f == std::string::npos || t < f)) { out = true; return true; }
    if (f != std::string::npos) { out = false; return true; }
    return false;
  }

  bool FindString(const std::string& json, const char* key, std::wstring& out) {
    std::string pat = std::string("\"") + key + "\"";
    auto p = json.find(pat);
    if (p == std::string::npos) return false;
    p = json.find(':', p);
    if (p == std::string::npos) return false;
    p = json.find('"', p);
    if (p == std::string::npos) return false;
    ++p;
    std::string raw;
    for (; p < json.size(); ++p) {
      if (json[p] == '\\' && p + 1 < json.size()) {
        raw += json[p++];
        raw += json[p];
      } else if (json[p] == '"') break;
      else raw += json[p];
    }
    out = Utf8ToWide(UnescapeJson(raw));
    return true;
  }
}

AppSettings AppSettings::CreateDefault() { return AppSettings{}; }

AppSettings AppSettings::Load() {
  AppSettings s;
  try {
    AppPaths::EnsureInitialized();
    std::ifstream in(AppPaths::SettingsFile(), std::ios::binary);
    if (!in) return s;
    std::ostringstream ss;
    ss << in.rdbuf();
    auto json = ss.str();
    int v = 0;
    if (FindInt(json, "IntervalMinutes", v)) s.IntervalMinutes = v;
    if (FindInt(json, "RestMinutes", v)) s.RestMinutes = v;
    if (FindInt(json, "PreNotifyMinutes", v)) s.PreNotifyMinutes = v;
    if (FindInt(json, "ReminderMode", v)) s.ReminderModeValue = (ReminderMode)std::clamp(v, 0, 3);
    FindString(json, "ReminderTitle", s.ReminderTitle);
    FindString(json, "ReminderContent", s.ReminderContent);
    FindBool(json, "AutoStart", s.AutoStart);
  } catch (...) {}
  return s;
}

void AppSettings::Save() const {
  AppPaths::EnsureInitialized();
  std::ostringstream o;
  o << "{\n"
    << "  \"IntervalMinutes\": " << IntervalMinutes << ",\n"
    << "  \"RestMinutes\": " << RestMinutes << ",\n"
    << "  \"PreNotifyMinutes\": " << PreNotifyMinutes << ",\n"
    << "  \"ReminderMode\": " << (int)ReminderModeValue << ",\n"
    << "  \"ReminderTitle\": \"" << EscapeJson(WideToUtf8(ReminderTitle)) << "\",\n"
    << "  \"ReminderContent\": \"" << EscapeJson(WideToUtf8(ReminderContent)) << "\",\n"
    << "  \"AutoStart\": " << (AutoStart ? "true" : "false") << "\n"
    << "}\n";
  std::ofstream out(AppPaths::SettingsFile(), std::ios::binary | std::ios::trunc);
  out << o.str();
}
