// ZenClient - the activity in Discord ("Playing ZenClient" with a button). Only the Discord that runs on this computer is
// spoken to, through its local pipe; nothing is sent anywhere else. Without Discord nothing happens.
#pragma once
#include <string>

namespace discord {
struct Look {                       // what the others see
    bool on = false;
    std::string details, state;     // the two lines under the name; an empty one is not shown
    long long since = 0;            // unix seconds, 0: no clock
    std::string label, url;         // the button; without a label there is none
    bool operator==(const Look&) const = default;
};
enum State { DS_Off, DS_NoId, DS_NoApp, DS_Wait, DS_On, DS_Refused };
void Set(const Look& l);            // from the interface, as often as it likes
State Now();
std::string Why();                  // DS_Refused: what Discord has answered

std::string IdIn(const std::string& text);                      // the first number that looks like an id of an application
std::string Activity(const Look& l, unsigned pid, int nonce);   // the message with the activity
void Start(const std::string& id);                              // the thread
// The work step by step, for the thread and for the tests; pipe: the name without the digit at its end.
void Open(const std::string& id, const std::wstring& pipe);
void Step(double now);
void Close();
} // namespace discord
