// The activity in Discord against an imitation of its pipe. It says nothing about the real Discord.
//   g++ -O1 -std=c++20 -DNOMINMAX -DUNICODE -Isrc -static tests/discord_test.cpp src/discord.cpp src/log.cpp -o discord_test.exe
#include "../src/discord.hpp"
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
void Toast(const std::string&, int, int) {}

static int g_checks = 0, g_failed = 0;
#define CHECK(x) do { ++g_checks; if (!(x)) { ++g_failed; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)
using namespace discord;

static HANDLE Server(const std::wstring& n) { return CreateNamedPipeW(n.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_WAIT, 1, 65536, 65536, 0, nullptr); }
static uint32_t g_op;                                    // 99: nothing has come
static std::string Take(HANDLE h) {
    g_op = 99; uint32_t n = 0; DWORD r = 0, have = 0;
    if (!PeekNamedPipe(h, nullptr, 0, nullptr, &have, nullptr) || have < 8) return "";
    ReadFile(h, &g_op, 4, &r, nullptr); ReadFile(h, &n, 4, &r, nullptr);
    std::string t(n, 0); if (n) ReadFile(h, t.data(), n, &r, nullptr);
    return t;
}
static void Give(HANDLE h, uint32_t op, const std::string& t, size_t part = 0, double now = 0) {
    std::string d(8, 0); uint32_t n = (uint32_t)t.size(); memcpy(d.data(), &op, 4); memcpy(d.data() + 4, &n, 4); d += t; DWORD w;
    if (part) { WriteFile(h, d.data(), (DWORD)part, &w, nullptr); Step(now); }
    WriteFile(h, d.data() + part, (DWORD)(d.size() - part), &w, nullptr);
}
static bool Has(const std::string& t, const std::string& p) { return t.find(p) != std::string::npos; }

int main() {
    CHECK(IdIn("ID=\r\n") == "" && IdIn("v 12345 ID=1234567890123456789 x") == "1234567890123456789" && IdIn("123456789012345678901234") == "" && IdIn("") == "");
    Look l; l.on = true; l.details = "В \"доме\"\\\n"; l.state = "x"; l.since = 1700000000; l.label = "Скачать с GitHub"; l.url = "https://github.com/anoplaymc/ZenClient/";
    CHECK(Activity(l, 42, 7) == "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":42,\"activity\":{\"type\":0,\"details\":\"В \\\"доме\\\"\\\\\\u000a\",\"timestamps\":{\"start\":1700000000},"
        "\"buttons\":[{\"label\":\"Скачать с GitHub\",\"url\":\"https://github.com/anoplaymc/ZenClient/\"}]}},\"nonce\":\"7\"}");
    CHECK(l.label.size() <= 32);
    l.details.clear(); for (int i = 0; i < 100; ++i) l.details += "я";
    CHECK(Has(Activity(l, 1, 1), "\"" + l.details.substr(0, 128) + "\"")); l.details = "a" + l.details; CHECK(Has(Activity(l, 1, 1), "\"" + l.details.substr(0, 127) + "\""));      // whole letters only

    const std::wstring name = L"\\\\.\\pipe\\zen-test-" + std::to_wstring(GetCurrentProcessId()) + L"-"; const std::string id = "1234567890123456789";
    l.details = "В доме"; Set(l); Open("", name); Step(0); CHECK(Now() == DS_NoId); Open(id, name); Step(0); CHECK(Now() == DS_NoApp);
    HANDLE h = Server(name + L"3"); Step(1); CHECK(Now() == DS_NoApp); Step(16); CHECK(Now() == DS_Wait);                       // it is looked for again, but not at every step; not only the first pipe
    std::string t = Take(h); CHECK(g_op == 0 && t == "{\"v\":1,\"client_id\":\"" + id + "\"}"); Step(17); Take(h); CHECK(g_op == 99);      // nothing before the answer
    Give(h, 1, "{\"cmd\":\"DISPATCH\",\"data\":{\"v\":1},\"evt\":\"READY\",\"nonce\":null}", 5, 17.5); Take(h); CHECK(g_op == 99); Step(18); t = Take(h);      // the answer comes in two parts
    CHECK(g_op == 1 && Has(t, "SET_ACTIVITY") && Has(t, "В доме") && Has(t, "github.com/anoplaymc/ZenClient/") && Has(t, "\"pid\":" + std::to_string(GetCurrentProcessId())));
    Give(h, 1, "{\"cmd\":\"SET_ACTIVITY\",\"data\":{\"name\":\"ZenClient\"},\"evt\":null,\"nonce\":\"1\"}"); Step(18.5); CHECK(Now() == DS_On); Step(30); Take(h); CHECK(g_op == 99);      // the same is not repeated
    l.details = "На паузе"; Set(l); Step(31); t = Take(h); CHECK(Has(t, "На паузе")); l.details = "В меню"; Set(l); Step(32); Take(h); CHECK(g_op == 99); Step(35.1); t = Take(h); CHECK(Has(t, "В меню"));      // not too often, the last one is not lost
    Give(h, 3, "{\"a\":1}"); Step(36); t = Take(h); CHECK(g_op == 4 && t == "{\"a\":1}");
    Give(h, 1, "{\"cmd\":\"SET_ACTIVITY\",\"data\":{\"code\":4000,\"message\":\"bad \\\"field\\\"\"},\"evt\":\"ERROR\"}"); Step(37); CHECK(Now() == DS_Refused && Why() == "bad \"field\"");
    CloseHandle(h); Step(38); CHECK(Now() == DS_NoApp); h = Server(name + L"0"); Step(40); Take(h); CHECK(g_op == 99); Step(54); Take(h); CHECK(g_op == 0);      // Discord was started again
    Give(h, 2, "{\"code\":4000,\"message\":\"Invalid Client ID\"}"); Step(55); CHECK(Now() == DS_Refused && Why() == "Invalid Client ID"); CloseHandle(h);
    h = Server(name + L"0"); Step(100); Take(h); CHECK(g_op == 99 && Now() == DS_Refused);                                      // it is not asked again and again
    l.on = false; Set(l); Step(101); CHECK(Now() == DS_Off); l.on = true; Set(l); Step(102); Take(h); CHECK(g_op == 0); Give(h, 1, "{\"evt\":\"READY\"}"); Step(103); Take(h); CHECK(g_op == 1);
    l.on = false; Set(l); Step(104); DWORD have; CHECK(Now() == DS_Off && !PeekNamedPipe(h, nullptr, 0, nullptr, &have, nullptr)); CloseHandle(h); Close();      // switched off: the pipe is closed, the activity goes
    printf("discord: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
