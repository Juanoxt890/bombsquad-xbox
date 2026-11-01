#pragma once

#include <string_view>

void InitXboxLogger();
void BootLog(const char* fmt, ...);
void CloseXboxLogger();
