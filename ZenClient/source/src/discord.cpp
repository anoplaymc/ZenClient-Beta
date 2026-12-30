// ZenClient - the activity in Discord. The pipe carries packets: a number of the kind, a length, a text in JSON.
#include "discord.hpp"
#include "log.hpp"
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace discord {
namespace {
enum Op : uint32_t { OP_Hello, OP_Frame, OP_Close, OP_Ping, OP_Pong };
constexpr double kAgain = 15, kRefused = 120, kPause = 4;       // to look for Discord again; after a refusal; between two activities (Discord takes five in 20 seconds)
std::mutex g_m;
Look g_want;
State g_state = DS_Off;
std::string g_why;

std::string g_id;
std::wstring g_name;
HANDLE g_pipe = INVALID_HANDLE_VALUE;
std::string g_in;
bool g_ready = false, g_shown = false;
Look g_sent;
double g_next = 0, g_sentAt = 0;
int g_nonce = 0;

void Say(State s, const std::string& why = "") { std::lock_guard<std::mutex> lk(g_m); g_state = s; g_why = why; }
void Drop() {
    if (g_pipe != INVALID_HANDLE_VALUE) CloseHandle(g_pipe);
    g_pipe = INVALID_HANDLE_VALUE; g_in.clear(); g_ready = g_shown = false;
}
bool Send(uint32_t op, const std::string& t) {
    std::string d(8, '\0');
    const uint32_t n = (uint32_t)t.size();
    memcpy(d.data(), &op, 4); memcpy(d.data() + 4, &n, 4); d += t;
    DWORD w = 0;
    return WriteFile(g_pipe, d.data(), (DWORD)d.size(), &w, nullptr) && w == d.size();
}
std::string Json(const std::string& t) {
    std::string o = "\"";
    char b[8];
    for (unsigned char c : t) {
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
        else if (c < 0x20) { snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += (char)c;
    }
    return o + "\"";
}
std::string Cut(std::string t, size_t most) {              // never in the middle of a letter
    if (t.size() > most) { while (most && ((unsigned char)t[most] & 0xC0) == 0x80) --most; t.resize(most); }
    return t;
}
std::string Field(const std::string& t, const char* name) {
    const std::string k = "\"" + std::string(name) + "\":";
    size_t p = t.find(k);
    if (p == std::string::npos) return "";
    p += k.size();
    while (p < t.size() && t[p] == ' ') ++p;
    if (p >= t.size() || t[p] != '"') return "";
    std::string o;
    for (++p; p < t.size() && t[p] != '"'; ++p) { if (t[p] == '\\' && p + 1 < t.size()) ++p; o += t[p]; }
    return o;
}
bool Read() {                                                // false: the pipe is gone
    for (;;) {
        DWORD have = 0;
        if (!PeekNamedPipe(g_pipe, nullptr, 0, nullptr, &have, nullptr)) return false;
        if (!have) return true;
        char b[4096]; DWORD n = 0;
        if (!ReadFile(g_pipe, b, std::min<DWORD>(have, sizeof b), &n, nullptr) || !n) return false;
        g_in.append(b, n);
        if (g_in.size() > (1u << 20)) return false;
    }
}
} // namespace

void Set(const Look& l) { std::lock_guard<std::mutex> lk(g_m); if (!(g_want == l)) g_want = l; }
State Now() { std::lock_guard<std::mutex> lk(g_m); return g_state; }
std::string Why() { std::lock_guard<std::mutex> lk(g_m); return g_why; }

std::string IdIn(const std::string& t) {
    for (size_t i = 0; i < t.size();) {
        size_t e = i;
        while (e < t.size() && t[e] >= '0' && t[e] <= '9') ++e;
        if (e - i >= 17 && e - i <= 20) return t.substr(i, e - i);
        i = e > i ? e : i + 1;
    }
    return "";
}
std::string Activity(const Look& l, unsigned pid, int nonce) {
    std::string a = "{\"type\":0";
    const std::string d = Cut(l.details, 128), s = Cut(l.state, 128), b = Cut(l.label, 32);
    if (d.size() > 1) a += ",\"details\":" + Json(d);        // one letter is refused by Discord
    if (s.size() > 1) a += ",\"state\":" + Json(s);
    if (l.since > 0) a += ",\"timestamps\":{\"start\":" + std::to_string(l.since) + "}";
    if (!b.empty() && !l.url.empty()) a += ",\"buttons\":[{\"label\":" + Json(b) + ",\"url\":" + Json(l.url) + "}]";
    return "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string(pid) + ",\"activity\":" + a + "}},\"nonce\":\"" + std::to_string(nonce) + "\"}";
}

void Open(const std::string& id, const std::wstring& pipe) { Drop(); g_id = id; g_name = pipe; g_next = g_sentAt = -1000; g_sent = Look(); }
void Close() { Drop(); Say(DS_Off); }
void Step(double now) {
    Look want;
    { std::lock_guard<std::mutex> lk(g_m); want = g_want; }
    if (!want.on) {                                          // Discord removes the activity together with the pipe
        if (g_pipe != INVALID_HANDLE_VALUE) { Drop(); LOG("discord: switched off"); }
        g_next = now; Say(DS_Off); return;
    }
    if (g_id.empty()) { Say(DS_NoId); return; }
    if (g_pipe == INVALID_HANDLE_VALUE) {
        if (now < g_next) return;
        for (int i = 0; i < 10 && g_pipe == INVALID_HANDLE_VALUE; ++i)
            g_pipe = CreateFileW((g_name + std::to_wstring(i)).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        g_next = now + kAgain;
        if (g_pipe == INVALID_HANDLE_VALUE) { Say(DS_NoApp); return; }
        if (!Send(OP_Hello, "{\"v\":1,\"client_id\":\"" + g_id + "\"}")) { Drop(); Say(DS_NoApp); return; }
        Say(DS_Wait);
    }
    const bool alive = Read();
    while (g_in.size() >= 8) {
        uint32_t op, n;
        memcpy(&op, g_in.data(), 4); memcpy(&n, g_in.data() + 4, 4);
        if (n > (1u << 20)) { Drop(); Say(DS_NoApp); return; }
        if (g_in.size() < 8 + (size_t)n) break;
        const std::string t = g_in.substr(8, n);
        g_in.erase(0, 8 + (size_t)n);
        if (op == OP_Close) {
            LOG("discord: refused, %s", t.substr(0, 200).c_str());
            Drop(); g_next = now + kRefused; Say(DS_Refused, Field(t, "message")); return;
        }
        if (op == OP_Ping) { if (!Send(OP_Pong, t)) { Drop(); Say(DS_NoApp); return; } }
        else if (op == OP_Frame) {
            const std::string evt = Field(t, "evt");
            if (evt == "READY") { g_ready = true; LOG("discord: connected"); }
            else if (evt == "ERROR") { LOG("discord: an error, %s", t.substr(0, 300).c_str()); Say(DS_Refused, Field(t, "message")); }
            else if (g_shown && Field(t, "cmd") == "SET_ACTIVITY") Say(DS_On);
        }
    }
    if (!alive) { LOG("discord: closed"); Drop(); g_next = now + kAgain; Say(DS_NoApp); return; }
    if (g_ready && now - g_sentAt >= kPause && (!g_shown || !(want == g_sent))) {
        if (!Send(OP_Frame, Activity(want, GetCurrentProcessId(), ++g_nonce))) { Drop(); g_next = now + kAgain; Say(DS_NoApp); return; }
        g_sent = want; g_sentAt = now; g_shown = true;
    }
}

namespace { DWORD WINAPI Work(LPVOID) { for (;;) { Step(GetTickCount64() / 1000.0); Sleep(500); } } }
void Start(const std::string& id) {
    LOG("discord: %s", id.empty() ? "no id of the application" : "ready to look for it");
    Open(id, L"\\\\.\\pipe\\discord-ipc-");
    if (HANDLE t = CreateThread(nullptr, 0, Work, nullptr, 0, nullptr)) CloseHandle(t);
}
} // namespace discord
