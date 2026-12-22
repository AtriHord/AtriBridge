// Which server was this exe downloaded from? That server is where its updates come from (see README, Updates).
//
//  1. The file name: an AtriHord server saves the download as  atribridge-1.4.0@music.example.org.exe
//     ("_8443" for a port; a browser's " (1)" behind it is ignored).
//  2. Else the source address Windows keeps with a downloaded file (the Zone.Identifier stream): an AtriHord
//     download address, or the GitHub project whose release page it was clicked on.
//
// The answer decides only where to LOOK for updates and which music page may connect. What gets installed must still
// carry the signature checked in update.h, so a wrong or forged address cannot bring in code.
#pragma once
#include <cctype>
#include <cstdio>
#include <string>
#include <vector>

namespace upd {

struct Source { std::string server, github; bool empty() const { return server.empty() && github.empty(); } };

// "https://host" or "https://host:port", nothing behind it.
inline bool valid_server(const std::string &s) {
    if (s.rfind("https://", 0) != 0) return false;
    std::string h = s.substr(8), port;
    size_t c = h.find(':');
    if (c != std::string::npos) {
        port = h.substr(c + 1); h.resize(c);
        if (port.empty() || port.size() > 5) return false;
        for (char ch : port) if (!std::isdigit((unsigned char)ch)) return false;
    }
    if (h.empty() || h.size() > 253 || h.front() == '.' || h.front() == '-') return false;
    for (char ch : h) if (!std::isalnum((unsigned char)ch) && ch != '.' && ch != '-') return false;
    return true;
}

inline std::string server_from_name(std::string name) {
    size_t at = name.rfind('@');
    if (at == std::string::npos) return std::string();
    std::string h = name.substr(at + 1);
    if (h.size() > 4 && _stricmp(h.c_str() + h.size() - 4, ".exe") == 0) h.resize(h.size() - 4);
    size_t sp = h.find(' ');                                  // "host (1)"
    if (sp != std::string::npos) h.resize(sp);
    size_t us = h.rfind('_');
    if (us != std::string::npos) h[us] = ':';
    h = "https://" + h;
    return valid_server(h) ? h : std::string();
}

inline Source source_from_zone(const std::string &zone) {
    auto field = [&](const char *key) {
        size_t p = zone.find(std::string(key) + "=");
        if (p == std::string::npos) return std::string();
        p += std::string(key).size() + 1;
        size_t e = zone.find_first_of("\r\n", p);
        return zone.substr(p, e == std::string::npos ? std::string::npos : e - p);
    };
    Source s;
    const std::string host_url = field("HostUrl"), ref = field("ReferrerUrl");
    size_t cut = host_url.find("/app/atribridge.exe");
    if (cut != std::string::npos && valid_server(host_url.substr(0, cut))) { s.server = host_url.substr(0, cut); return s; }
    const std::string gh = "https://github.com/";
    for (const std::string &u : {ref, host_url}) {
        if (u.rfind(gh, 0) != 0) continue;
        size_t a = u.find('/', gh.size());
        size_t b = a == std::string::npos ? a : u.find_first_of("/?#", a + 1);
        if (b == std::string::npos || u.compare(b, 9, "/releases") != 0) continue;
        std::string repo = u.substr(gh.size(), b - gh.size());
        bool ok = !repo.empty();
        for (char ch : repo) if (!std::isalnum((unsigned char)ch) && ch != '-' && ch != '_' && ch != '.' && ch != '/') ok = false;
        if (ok) { s.github = repo; return s; }
    }
    return s;
}

inline std::string read_small(const std::wstring &path) {
    std::string out;
    std::FILE *f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) return out;
    char b[1024];
    for (size_t n; out.size() < 65536 && (n = std::fread(b, 1, sizeof(b), f)) > 0;) out.append(b, n);
    std::fclose(f);
    return out;
}

inline Source download_source() {
    wchar_t self[MAX_PATH]{};
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    std::wstring path = self;
    char name[1024]{};
    WideCharToMultiByte(CP_UTF8, 0, path.c_str() + path.find_last_of(L'\\') + 1, -1, name, sizeof(name) - 1, nullptr, nullptr);
    Source s;
    s.server = server_from_name(name);
    return s.server.empty() ? source_from_zone(read_small(path + L":Zone.Identifier")) : s;
}

// Keeps the source in spatial-bridge.conf. The newest download decides: an earlier server= stops being the update
// source, but its music page may still connect (origin=). All other lines stay as they are.
inline std::string conf_with_source(const std::string &conf, const Source &src) {
    const std::string line = src.server.empty() ? "update-github=" + src.github : "server=" + src.server;
    std::vector<std::string> keep;
    bool there = false;
    for (size_t p = 0; p < conf.size();) {
        size_t e = conf.find('\n', p);
        std::string l = conf.substr(p, e == std::string::npos ? std::string::npos : e - p);
        p = e == std::string::npos ? conf.size() : e + 1;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (l == line) there = true;
        else if (l.rfind("server=", 0) == 0) {
            if (src.server.empty()) { keep.push_back(l); continue; }     // a copy from GitHub: the known server stays
            l = "origin=" + l.substr(7);
        }
        bool dup = false;
        for (const auto &k : keep) dup = dup || (!l.empty() && k == l);
        if (!dup) keep.push_back(l);
    }
    if (!there) keep.push_back(line);
    std::string out;
    for (const auto &k : keep) out += k + "\n";
    return out;
}

// keep_known: an address already in the file wins (a normal start of the installed copy, whose conf may be hand-edited).
inline void remember_source(const std::wstring &conf_path, const Source &src, bool keep_known = false) {
    if (src.empty()) return;
    const std::string before = read_small(conf_path);
    if (keep_known && ("\n" + before).find("\nserver=") != std::string::npos) return;
    const std::string after = conf_with_source(before, src);
    if (after == before) return;
    std::FILE *f = nullptr;
    if (_wfopen_s(&f, conf_path.c_str(), L"wb") != 0 || !f) return;
    std::fwrite(after.data(), 1, after.size(), f);
    std::fclose(f);
}

}  // namespace upd
