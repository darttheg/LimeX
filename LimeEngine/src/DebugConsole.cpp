#include "DebugConsole.h"

#include "Application.h"

#include <iostream>
#include <chrono>
#include <iomanip>
#include <ctime>
#include <sstream>
#include <fstream>

#ifdef __ANDROID__
#include <android/log.h>
static void LogToLogcat(MESSAGE_TYPE type, const std::string& line) {
    int priority = ANDROID_LOG_INFO;
    if (type == MESSAGE_TYPE::RED) priority = ANDROID_LOG_ERROR;
    else if (type == MESSAGE_TYPE::YELLOW) priority = ANDROID_LOG_WARN;
    __android_log_write(priority, "Lime", line.c_str());
}
#else
static void CreateDebugConsole() {
    AllocConsole();

    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    FILE* fp = nullptr;
    freopen_s(&fp, "CONOUT$", "w", stdout);
    freopen_s(&fp, "CONOUT$", "w", stderr);
    freopen_s(&fp, "CONOUT$", "r", stdin);
    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);
}
#endif

const char* getTime() {
    auto now = std::chrono::system_clock::now();
    std::time_t now_c = std::chrono::system_clock::to_time_t(now);
    std::tm now_tm;
#ifdef __ANDROID__
    localtime_r(&now_c, &now_tm);
#else
    localtime_s(&now_tm, &now_c);
#endif
    std::stringstream ss;
    ss << std::put_time(&now_tm, "[%H:%M:%S]");
    static std::string timeStr;
    timeStr = ss.str();
    return timeStr.c_str();
}

#ifdef _WIN32
static WORD getColorFromType(MESSAGE_TYPE type) {
    switch (type) {
    case MESSAGE_TYPE::RED: return FOREGROUND_RED | FOREGROUND_INTENSITY;
        break;
    case MESSAGE_TYPE::GREEN: return FOREGROUND_GREEN | FOREGROUND_INTENSITY;
        break;
    case MESSAGE_TYPE::BLUE: return FOREGROUND_BLUE | FOREGROUND_INTENSITY;
        break;
    case MESSAGE_TYPE::YELLOW: return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
        break;
    default: return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    }
}
#endif

DebugConsole::DebugConsole(Application* owner) {
    app = owner;
}

DebugConsole::~DebugConsole() {
    Close(true);
}

void DebugConsole::Close(bool endApp) {
    if (endApp)
        WriteOutputLog();

    if (!created) return;

    Clear();
    created = false;

#ifdef _WIN32
    if (endApp)
        FreeConsole();
#endif
}

#ifndef __ANDROID__
void DebugConsole::SetEnable(bool v) {
    HWND h = GetConsoleWindow();
    if (h)
        ShowWindow(h, v ? SW_SHOW : SW_HIDE);
    else if (!created)
        Create();
}
#endif

#ifndef __ANDROID__
void DebugConsole::ClearConsole() {
    HWND h = GetConsoleWindow();
    if (!h) return;

    COORD coord = { 0,0 };
    DWORD written;
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    GetConsoleScreenBufferInfo(consoleHandle, &csbi);
    FillConsoleOutputCharacter(consoleHandle, ' ', csbi.dwSize.X * csbi.dwSize.Y, coord, &written);
    FillConsoleOutputAttribute(consoleHandle, csbi.wAttributes, csbi.dwSize.X * csbi.dwSize.Y, coord, &written);
    SetConsoleCursorPosition(consoleHandle, coord);
}
#endif

void DebugConsole::Clear() {
    consoleLines.clear();
}

#ifndef __ANDROID__
void DebugConsole::Create() {
    if (created) return;

    CreateDebugConsole();
    SetConsoleTitleW(L"Lime Console");
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    consoleHandle = (void*)hOut;

    DWORD mode;
    GetConsoleMode(hIn, &mode);
    SetConsoleMode(hIn, mode & ~ENABLE_QUICK_EDIT_MODE);

    CONSOLE_SCREEN_BUFFER_INFO info{};
    if (GetConsoleScreenBufferInfo(hOut, &info))
        defaultAttr = info.wAttributes;
    else
        defaultAttr = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;

    SetWindowPos(GetConsoleWindow(), nullptr, 0, 0, 420, 480, SWP_NOMOVE | SWP_NOZORDER);

    if (hOut && !consoleLines.empty()) {
        for (const Line& line : consoleLines)
            AddLineToConsole(line);
    }

    created = true;
}
#endif

#ifndef __ANDROID__
void DebugConsole::AddLineToConsole(Line l) {
    SetConsoleTextAttribute(consoleHandle, getColorFromType(l.type));
    DWORD written = 0;
    WriteConsoleA(consoleHandle, l.content.c_str(), (DWORD)l.content.size(), &written, nullptr);
    WriteConsoleA(consoleHandle, "\n", 1, &written, nullptr);
    SetConsoleTextAttribute(consoleHandle, defaultAttr);
}
#endif

void DebugConsole::Log(const char* msg, MESSAGE_TYPE type) {
    std::string time = getTime();
    std::string full = time + " " + msg;

    consoleLines.push_back(Line(type, full));
#ifdef __ANDROID__
    LogToLogcat(type, msg);
#else
    if (created) AddLineToConsole(Line(type, full));
#endif
}

void DebugConsole::Log(std::string msg, MESSAGE_TYPE type) {
    Log(msg.c_str(), type);
}

void DebugConsole::PostError(const char* msg, bool close, bool loc) {
    if (endOnError) close = true;

    std::string full = "ERROR: ";
    if (loc) full += app->GetLuaLocation() + ": ";
    full += std::string(msg);
    Log(full.c_str(), MESSAGE_TYPE::RED);
    errCount++;

    if (close) {
#ifdef _WIN32
        if (!app || !app->GetConfig().headless) {
            std::string src = std::string("Lime encountered an error:\n" + std::string(msg)).c_str();
            if (loc) src += "\n" + app->GetLuaLocation();

            std::wstring wStr = std::wstring(src.begin(), src.end());
            const wchar_t* wCharStr = wStr.c_str();
            MessageBox(nullptr, wStr.c_str(), TEXT("Lime Error"), MB_ICONEXCLAMATION);
        }
#endif

        if (app) app->Stop();
    }
}

void DebugConsole::PostError(std::string msg, bool close, bool loc) {
    PostError(msg.c_str(), close, loc);
}

void DebugConsole::Warn(const char* msg, bool loc) {
    if (!suppressWarnings) {
        std::string full = "WARNING: ";
        if (loc) full += app->GetLuaLocation() + ": ";
        full += msg;
        Log(full.c_str(), MESSAGE_TYPE::YELLOW);
    }
    warnCount++;
}

void DebugConsole::Warn(std::string msg, bool loc) {
    Warn(msg.c_str(), loc);
}

void DebugConsole::Update(int memMB) {
    memUsed = memMB;

#ifdef _WIN32
    if (!created) return;
    std::wstring out = L"Lime | mem: " + std::to_wstring(memMB) + L" mb";
    SetConsoleTitleW(out.c_str());
#endif
}

void DebugConsole::WriteOutputLog() {
    if (!writeOutput) return;
    std::ofstream outLog("output.log", std::ios::out | std::ios::trunc);
    if (!outLog.is_open()) return;

    for (const Line& line : consoleLines)
        outLog << line.content << "\n";

    outLog.close();
    writeOutput = false;
}