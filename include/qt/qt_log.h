// QTTabBar Native Logging & String Conversion Utilities

#pragma once

#include <string>

namespace qt {

std::string  WideToUtf8(const std::wstring& w);
std::wstring Utf8ToWide(const std::string& s);
std::wstring ToLowerW(std::wstring s);
std::wstring TrimW(const std::wstring& s);

void LogInit(bool enabled);
void LogInfo(const std::wstring& msg);
void LogError(const std::wstring& context, const std::wstring& detail);
std::wstring GetLogFilePath();

} // namespace qt
