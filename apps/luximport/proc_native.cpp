// luximport's plain C++ half (native.h): the child process and the JSON reader.
#include "native.h"
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace nat {

bool start(Child& c, const std::vector<std::string>& argv, bool merge, std::string* why)
{
    int o[2], e[2] = { -1, -1 };
    if (pipe(o) < 0 || (!merge && pipe(e) < 0)) { if (why) *why = strerror(errno); return false; }
    pid_t pid = fork();
    if (pid < 0) { if (why) *why = strerror(errno); return false; }
    if (pid == 0) {
        setpgid(0, 0);   // its own group: stop() ends what it starts (7z, ut-dump) with it
        int nul = open("/dev/null", O_RDONLY);
        dup2(nul, 0);
        dup2(o[1], 1);
        dup2(merge ? o[1] : e[1], 2);
        close(o[0]); close(o[1]);
        if (!merge) { close(e[0]); close(e[1]); }
        std::vector<char*> v;
        for (const std::string& s : argv) v.push_back(const_cast<char*>(s.c_str()));
        v.push_back(nullptr);
        execvp(v[0], v.data());
        fprintf(stderr, "luximport: %s: %s\n", v[0], strerror(errno));
        _exit(127);
    }
    setpgid(pid, pid);
    close(o[1]);
    if (!merge) close(e[1]);
    c = Child();
    c.pid = pid; c.out = o[0]; c.err = merge ? -1 : e[0];
    fcntl(c.out, F_SETFL, O_NONBLOCK);
    if (c.err >= 0) fcntl(c.err, F_SETFL, O_NONBLOCK);
    return true;
}

static bool drain(int& fd, std::string& buf)
{
    if (fd < 0) return false;
    char b[8192];
    bool got = false;
    for (;;) {
        ssize_t n = read(fd, b, sizeof b);
        if (n > 0) { buf.append(b, (size_t)n); got = true; continue; }
        if (n == 0) { close(fd); fd = -1; return true; }
        if (errno == EINTR) continue;
        return got;   // EAGAIN
    }
}

bool poll(Child& c)
{
    if (c.done) return false;
    bool got = drain(c.out, c.obuf);
    got |= drain(c.err, c.ebuf);
    if (c.out < 0 && c.err < 0) {
        int st = 0;
        if (waitpid(c.pid, &st, 0) == c.pid) c.status = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
        c.done = true;
        c.pid = -1;
        return true;
    }
    return got;
}

void stop(Child& c)
{
    if (c.pid > 0 && !c.done) {
        kill(-c.pid, SIGTERM);
        int st;
        for (int i = 0; i < 50 && waitpid(c.pid, &st, WNOHANG) == 0; i++) usleep(20000);
        if (waitpid(c.pid, &st, WNOHANG) == 0) { kill(-c.pid, SIGKILL); waitpid(c.pid, &st, 0); }
        c.done = true;
        c.status = 130;
        c.pid = -1;
    }
    if (c.out >= 0) { close(c.out); c.out = -1; }
    if (c.err >= 0) { close(c.err); c.err = -1; }
}

bool is_root() { return geteuid() == 0; }

std::string find_tool(const std::string& dir, const std::string& name)
{
    for (const std::string& p : { dir + "/" + name, dir + "/../../tools/" + name })
        if (access(p.c_str(), X_OK) == 0) return p;
    return name;   // PATH
}

std::string human(long long b)
{
    char s[32];
    if (b >= (1LL << 30)) snprintf(s, sizeof s, "%.1f GB", b / 1073741824.0);
    else if (b >= (1LL << 20)) snprintf(s, sizeof s, "%lld MB", b >> 20);
    else if (b >= 1024) snprintf(s, sizeof s, "%lld KB", b >> 10);
    else snprintf(s, sizeof s, "%lld bytes", b);
    return s;
}

// ---------------------------------------------------------------- JSON
const Json& Json::operator[](const char* k) const
{
    static Json none;
    for (const auto& kv : o) if (kv.first == k) return kv.second;
    return none;
}

namespace {
struct P {
    const char *p, *end;
    void ws() { while (p < end && (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r')) p++; }
    bool str(std::string& out)
    {
        if (p >= end || *p != '"') return false;
        p++;
        while (p < end && *p != '"') {
            char ch = *p++;
            if (ch != '\\') { out += ch; continue; }
            if (p >= end) return false;
            char e = *p++;
            switch (e) {
            case 'n': out += '\n'; break; case 't': out += '\t'; break; case 'r': out += '\r'; break;
            case 'b': out += '\b'; break; case 'f': out += '\f'; break;
            case 'u': {
                if (end - p < 4) return false;
                unsigned u = (unsigned)strtoul(std::string(p, 4).c_str(), nullptr, 16); p += 4;
                if (u >= 0xd800 && u < 0xdc00 && end - p >= 6 && p[0] == '\\' && p[1] == 'u') {
                    unsigned l = (unsigned)strtoul(std::string(p + 2, 4).c_str(), nullptr, 16);
                    if (l >= 0xdc00 && l < 0xe000) { u = 0x10000 + ((u - 0xd800) << 10) + (l - 0xdc00); p += 6; }
                }
                if (u < 0x80) out += (char)u;
                else if (u < 0x800) { out += (char)(0xc0 | u >> 6); out += (char)(0x80 | (u & 63)); }
                else if (u < 0x10000) { out += (char)(0xe0 | u >> 12); out += (char)(0x80 | (u >> 6 & 63)); out += (char)(0x80 | (u & 63)); }
                else { out += (char)(0xf0 | u >> 18); out += (char)(0x80 | (u >> 12 & 63)); out += (char)(0x80 | (u >> 6 & 63)); out += (char)(0x80 | (u & 63)); }
                break;
            }
            default: out += e;
            }
        }
        if (p >= end) return false;
        p++;
        return true;
    }
    bool val(Json& v, int depth)
    {
        if (depth > 64) return false;
        ws();
        if (p >= end) return false;
        if (*p == '{') {
            v.t = Json::Obj; p++; ws();
            if (p < end && *p == '}') { p++; return true; }
            for (;;) {
                ws();
                std::string k;
                if (!str(k)) return false;
                ws();
                if (p >= end || *p != ':') return false;
                p++;
                v.o.emplace_back(k, Json());
                if (!val(v.o.back().second, depth + 1)) return false;
                ws();
                if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == '}') { p++; return true; }
                return false;
            }
        }
        if (*p == '[') {
            v.t = Json::Arr; p++; ws();
            if (p < end && *p == ']') { p++; return true; }
            for (;;) {
                v.a.emplace_back();
                if (!val(v.a.back(), depth + 1)) return false;
                ws();
                if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == ']') { p++; return true; }
                return false;
            }
        }
        if (*p == '"') { v.t = Json::Str; return str(v.s); }
        if (!strncmp(p, "true", 4)) { v.t = Json::Bool; v.b = true; p += 4; return true; }
        if (!strncmp(p, "false", 5)) { v.t = Json::Bool; p += 5; return true; }
        if (!strncmp(p, "null", 4)) { p += 4; return true; }
        char* e = nullptr;
        v.n = strtod(p, &e);
        if (e == p) return false;
        v.t = Json::Num; p = e;
        return true;
    }
};
}

bool parse_json(const std::string& text, Json& out, std::string* why)
{
    P p{ text.data(), text.data() + text.size() };
    out = Json();
    if (!p.val(out, 0)) { if (why) *why = "not JSON at byte " + std::to_string(p.p - text.data()); return false; }
    return true;
}

} // namespace nat
