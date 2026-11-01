#include "xbox_logger.h"

#include <windows.h>
#include <cstdio>
#include <cstdarg>
#include <mutex>
#include <exception>
#include <winrt/Windows.Storage.h>

static FILE* g_log_file = nullptr;
static std::mutex g_log_mutex;

static LONG WINAPI XboxCrashHandler(EXCEPTION_POINTERS* ep) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    if (!ep || !ep->ExceptionRecord) {
        BootLog("[CRASH] Unknown crash occurred (null ExceptionPointers)");
        return EXCEPTION_CONTINUE_SEARCH;
    }

    BootLog("================== CRASH DETECTED ==================");
    BootLog("ExceptionCode:    0x%08X", ep->ExceptionRecord->ExceptionCode);
    BootLog("ExceptionAddress: %p", ep->ExceptionRecord->ExceptionAddress);
    BootLog("ExceptionFlags:   0x%08X", ep->ExceptionRecord->ExceptionFlags);

    void* stack[32];
    WORD frames = CaptureStackBackTrace(0, 32, stack, nullptr);
    BootLog("Stack BackTrace (%d frames):", frames);
    for (WORD i = 0; i < frames; ++i) {
        BootLog("  [%02d] %p", i, stack[i]);
    }
    BootLog("====================================================");

    if (g_log_file) {
        fflush(g_log_file);
        fclose(g_log_file);
        g_log_file = nullptr;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void InitXboxLogger() {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    if (g_log_file) return;

    try {
        auto localFolder = winrt::Windows::Storage::ApplicationData::Current().LocalFolder().Path();
        std::wstring logPath = std::wstring(localFolder.c_str()) + L"\\boot_log.txt";
        g_log_file = _wfopen(logPath.c_str(), L"w");
        if (g_log_file) {
            fprintf(g_log_file, "=== BombSquad Xbox Boot Log Started ===\n");
            fflush(g_log_file);
        }
    } catch (...) {}

    SetUnhandledExceptionFilter(XboxCrashHandler);

    std::set_terminate([]() {
        {
            std::lock_guard<std::mutex> lock(g_log_mutex);
            BootLog("================== TERMINATE CALLED ==================");
            if (auto eptr = std::current_exception()) {
                try {
                    std::rethrow_exception(eptr);
                } catch (const std::exception& e) {
                    BootLog("std::exception what(): %s", e.what());
                } catch (...) {
                    BootLog("Non-std::exception thrown.");
                }
            } else {
                BootLog("std::terminate called with no active exception.");
            }

            void* stack[32];
            WORD frames = CaptureStackBackTrace(0, 32, stack, nullptr);
            BootLog("Stack BackTrace (%d frames):", frames);
            for (WORD i = 0; i < frames; ++i) {
                BootLog("  [%02d] %p", i, stack[i]);
            }
            BootLog("======================================================");

            if (g_log_file) {
                fflush(g_log_file);
                fclose(g_log_file);
                g_log_file = nullptr;
            }
        }
        std::abort();
    });
}

#include "xbox_console_renderer.h"

void BootLog(const char* fmt, ...) {
    char buffer[2048];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    OutputDebugStringA(buffer);
    OutputDebugStringA("\n");

    if (g_log_file) {
        fprintf(g_log_file, "%s\n", buffer);
        fflush(g_log_file);
    }

    BombSquad::XboxConsoleRenderer::Instance().AddLogLine(buffer);
}

void CloseXboxLogger() {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    if (g_log_file) {
        fprintf(g_log_file, "=== BombSquad Xbox Log Closed Normally ===\n");
        fflush(g_log_file);
        fclose(g_log_file);
        g_log_file = nullptr;
    }
}
