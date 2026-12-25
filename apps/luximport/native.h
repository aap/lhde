// luximport's plain C++ half (native.cpp, without the Win32 headers): the lhde-import child it runs and reads, and the JSON
// of lhde-import --inspect --json / --list --json.
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace nat {

// a child process with its stdout (and stderr: merged, or kept apart) read without blocking
struct Child {
    int pid = -1, out = -1, err = -1, status = 0;
    bool done = false;
    std::string obuf, ebuf;
};
bool start(Child& c, const std::vector<std::string>& argv, bool merge_stderr, std::string* why);
bool poll(Child& c);      // reads what is there; true when something new came or it ended (c.done, c.status: the exit code)
void stop(Child& c);      // SIGTERM to its process group, then reaped: a child is never left behind
bool is_root();
std::string find_tool(const std::string& exe_dir, const std::string& name);   // beside us, the tree's tools/, PATH

// JSON: a value, enough for lhde-import's reports
struct Json {
    enum Type { Null, Bool, Num, Str, Arr, Obj } t = Null;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Json> a;
    std::vector<std::pair<std::string, Json>> o;
    const Json& operator[](const char* k) const;
    const Json& operator[](size_t i) const { static Json none; return i < a.size() ? a[i] : none; }
    const Json& operator[](int i) const { return (*this)[(size_t)i]; }
    size_t size() const { return t == Arr ? a.size() : t == Obj ? o.size() : 0; }
    std::string str() const { return t == Str ? s : t == Num ? std::to_string((long long)n) : ""; }
    long long num() const { return t == Num ? (long long)n : 0; }
    bool truth() const { return t == Bool ? b : t == Num ? n != 0 : t == Str ? !s.empty() : t == Arr || t == Obj ? size() > 0 : false; }
};
bool parse_json(const std::string& text, Json& out, std::string* why);

std::string human(long long bytes);   // 1.2 GB, 34 MB, 12 KB

} // namespace nat
