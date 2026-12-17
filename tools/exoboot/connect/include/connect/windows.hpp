// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "connect/core.hpp"
#include <string>
#include <vector>

namespace exoboot::connect {
inline constexpr GUID kMeapiInterface{0x2f04eaa7,0x451b,0x4e50,{0x98,0xa3,0x86,0x2b,0x6f,0x7b,0x7b,0x9d}};
enum class Theme { System, Dark, Light };
enum class Language { Russian, English };
struct Preferences {
    Endpoint endpoint;
    Theme theme{Theme::Dark};
    Language language{Language::Russian};
    bool guest{}, notifications{true};
};
struct DevicePresence { std::wstring id, name; bool operator==(const DevicePresence&) const = default; };
struct Inventory { std::vector<DevicePresence> devices; std::wstring error; };
// Metadata only: never CreateFile on an interface, WinUSB, claim or reset.
Inventory DiscoverDevices();
Observation PollStatus(Endpoint,std::uint64_t configuration);

std::wstring Wide(std::string_view);
std::string Utf8(std::wstring_view);
std::wstring WindowsError(DWORD);
std::wstring ExecutablePath();
std::wstring UserSid();
bool SystemDark() noexcept;
Preferences LoadPreferences(bool offline,std::wstring& warning);
bool SavePreferences(const Preferences&,bool offline,std::wstring& error);
bool ReadAutostart() noexcept;
bool WriteAutostart(bool enabled,std::wstring& error);
bool OpenBrowser(const Endpoint&,std::wstring& error);
} // namespace exoboot::connect
