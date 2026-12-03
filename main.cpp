#include <graphics.h>
#include <tchar.h>
#include <windows.h>
#include <mmsystem.h>
#include <shlwapi.h>
#include <vector>
#include <string>
#include <ctime>

#pragma comment(lib, "Winmm.lib")
#pragma comment(lib, "Shlwapi.lib")

#include "EasyXPng.h"

// ================== CONFIG (YOUR ABSOLUTE PATHS) ==================
static const int   WIN_W = 960;
static const int   WIN_H = 640;

// Put files here exactly:
static const TCHAR* BG_PATH = _T("C:\\Users\\Faraz\\source\\repos\\16octp2\\images\\bg.png");
static const TCHAR* SPRITE_DIR = _T("C:\\Users\\Faraz\\source\\repos\\16octp2\\images\\anim\\"); // trailing slash required
static const int    SPRITE_COUNT = 8;      // frame0.png .. frame7.png
static const int    FRAME_MS = 120;    // animation speed (ms)

// NEW MP3
static const TCHAR* MUSIC_MP3 = _T("C:\\Users\\Faraz\\source\\repos\\16octp2\\music\\bgm.mp3");

// ================== UTILS ==================
static void windowFixed(HWND hwnd, int w, int h) {
    LONG style = GetWindowLong(hwnd, GWL_STYLE);
    style |= (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX);
    style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    SetWindowLong(hwnd, GWL_STYLE, style);

    RECT r{ 0,0,w,h };
    AdjustWindowRect(&r, style, FALSE);
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int ww = r.right - r.left, hh = r.bottom - r.top;
    SetWindowPos(hwnd, HWND_TOP, (sw - ww) / 2, (sh - hh) / 2, ww, hh, SWP_SHOWWINDOW);
}
static void failBox(LPCTSTR title, LPCTSTR text) {
    MessageBox(GetHWnd(), text, title, MB_OK | MB_ICONERROR);
}
static void showMCI(MCIERROR e, LPCTSTR ctx) {
    if (!e) return;
    TCHAR buf[256]{ 0 }, msg[512]{ 0 };
    mciGetErrorString(e, buf, 256);
    _stprintf_s(msg, _T("%s\n%s"), ctx, buf);
    failBox(_T("Audio Error"), msg);
}

// ================== AUDIO (MP3 LOOP) ==================
static bool g_muted = false;

// robust MP3 open: try with "type mpegvideo" then auto-detect
static bool play_mp3_loop(LPCTSTR path) {
    mciSendString(_T("stop bgm"), nullptr, 0, nullptr);
    mciSendString(_T("close bgm"), nullptr, 0, nullptr);

    if (GetFileAttributes(path) == INVALID_FILE_ATTRIBUTES) {
        TCHAR m[700]; _stprintf_s(m, _T("Missing file:\n%s"), path);
        failBox(_T("Audio Not Found"), m);
        return false;
    }

    TCHAR cmd[800];
    // Try 1: specify type
    _stprintf_s(cmd, _T("open \"%s\" type mpegvideo alias bgm"), path);
    MCIERROR e = mciSendString(cmd, nullptr, 0, nullptr);
    if (e) {
        // Try 2: let MCI auto-detect
        mciSendString(_T("close bgm"), nullptr, 0, nullptr);
        _stprintf_s(cmd, _T("open \"%s\" alias bgm"), path);
        e = mciSendString(cmd, nullptr, 0, nullptr);
        if (e) { showMCI(e, _T("open mp3")); return false; }
    }

    // volume + play
    mciSendString(_T("setaudio bgm on"), nullptr, 0, nullptr);
    mciSendString(_T("setaudio bgm volume to 1000"), nullptr, 0, nullptr);

    e = mciSendString(_T("play bgm repeat"), nullptr, 0, nullptr);
    if (e) { showMCI(e, _T("play mp3 repeat")); mciSendString(_T("close bgm"), nullptr, 0, nullptr); return false; }

    if (g_muted) mciSendString(_T("setaudio bgm off"), nullptr, 0, nullptr);
    return true;
}
static void toggle_mute() {
    g_muted = !g_muted;
    mciSendString(g_muted ? _T("setaudio bgm off") : _T("setaudio bgm on"), nullptr, 0, nullptr);
}
static void stop_audio() {
    mciSendString(_T("stop bgm"), nullptr, 0, nullptr);
    mciSendString(_T("close bgm"), nullptr, 0, nullptr);
}

// ================== ASSET CHECKS ==================
static bool checkImageLoaded(const IMAGE& im, LPCTSTR label, LPCTSTR path) {
    if (im.getwidth() == 0 || im.getheight() == 0) {
        TCHAR m[800]; _stprintf_s(m, _T("%s not found or unreadable:\n%s"), label, path);
        failBox(_T("Image Error"), m);
        return false;
    }
    return true;
}

// ================== MAIN ==================
int main() {
    initgraph(WIN_W, WIN_H, SHOWCONSOLE);
    windowFixed(GetHWnd(), WIN_W, WIN_H);
    setbkmode(TRANSPARENT);
    srand((unsigned)time(nullptr));

    // Background
    IMAGE bg; loadimage(&bg, BG_PATH);
    if (!checkImageLoaded(bg, _T("Background"), BG_PATH)) return 0;

    // Frames
    std::vector<IMAGE> frames(SPRITE_COUNT);
    for (int i = 0; i < SPRITE_COUNT; ++i) {
        TCHAR path[MAX_PATH];
        _stprintf_s(path, _T("%sframe%d.png"), SPRITE_DIR, i);
        loadimage(&frames[i], path);
        if (!checkImageLoaded(frames[i], _T("Sprite frame"), path)) return 0;
    }

    // Music (MP3)
    play_mp3_loop(MUSIC_MP3);

    // Animation state
    int frame = 0;
    DWORD lastTick = GetTickCount();
    int x = WIN_W / 2 - frames[0].getwidth() / 2;
    int y = WIN_H / 2 - frames[0].getheight() / 2;
    int vx = 0;

    BeginBatchDraw();
    while (true) {
        if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) break;
        if (GetAsyncKeyState('M') & 0x8000) { toggle_mute(); Sleep(150); }

        // Move
        vx = 0;
        if (GetAsyncKeyState(VK_LEFT) & 0x8000) vx = -4;
        if (GetAsyncKeyState(VK_RIGHT) & 0x8000) vx = +4;
        x += vx;
        x = max(0, min(WIN_W - frames[0].getwidth(), x));

        // Animate
        DWORD now = GetTickCount();
        if (now - lastTick >= (DWORD)FRAME_MS) { frame = (frame + 1) % SPRITE_COUNT; lastTick = now; }

        // Draw
        cleardevice();
        putimagePng(0, 0, &bg);
        putimagePng(x, y, &frames[frame]);

        settextstyle(22, 0, _T("Consolas"));
        settextcolor(WHITE);
        outtextxy(10, 10, _T("Project 2 • Animation + Music   [LEFT/RIGHT] move   [M] mute   [ESC] quit"));

        FlushBatchDraw();
        Sleep(10);
    }
    EndBatchDraw();

    stop_audio();
    closegraph();
    return 0;
}
