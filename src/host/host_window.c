/*
 * The simulator in a window (Windows only): the pedal's screen at a whole-number scale, pixel for pixel, the mouse as
 * the finger and the keyboard as the pedal's controls. Time passes as on the clock. The script's command "window"
 * opens it where the script stands and goes on when it is closed (host/main_host.c).
 */
#include "host/host.h"
#include "platform/controls.h"
#include "platform/display.h"
#include <stdio.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define TICK_MS  10                     /* the main loop's (main_host.c) */
#define LATE_MS  200                    /* time owed beyond this is dropped (the window was dragged, a breakpoint) */
#define DOCK_Y   (DISPLAY_H - 60)       /* the knobs' cards: the wheel over one turns its knob */
#define POT_STEP 256
#define SCALE_MAX 4

static const char help[] =
    "\n"
    "  mouse             the finger: click, drag, hold\n"
    "  wheel             the MENU knob; over the three cards along the bottom: knob 1, 2 or 3\n"
    "  Left / Right      the MENU knob        Enter  push MENU        Esc  EXIT\n"
    "  1 2 / 3 4 / 5 6   knob 1 / 2 / 3, down and up\n"
    "  A B C D           the footswitches (hold the key for a long press, two keys for a pair)\n"
    "  Up / Down         BANK + / BANK -\n"
    "  E  EFX     S  SAVE     R  DRUM     G  GLOBAL     T  CTRL     X  the pedal's toe switch\n"
    "  F1 F2             the external footswitches\n"
    "  PgUp / PgDn       expression pedal 1\n"
    "  F5 F6 F7 F8       theme: Dark, Midnight, Carbon, Light\n"
    "  Y                 theme: Dark Rainbow, Rainbow, Warm, in turn\n"
    "  N                 a 220 Hz tone on the guitar input, on and off\n"
    "  F9                the window's size: 1x to 4x\n"
    "  F12               a picture of the screen into the --out folder\n"
    "\n";

static const struct { WPARAM key; uint32_t button; } keys[] = {
    { VK_RETURN, BTN_MENU }, { VK_ESCAPE, BTN_EXIT }, { 'E', BTN_EFX }, { 'S', BTN_SAVE }, { 'R', BTN_DRUM },
    { 'G', BTN_GLOBAL }, { 'T', BTN_CTRL }, { 'X', BTN_EXP }, { 'A', BTN_FS_A }, { 'B', BTN_FS_B },
    { 'C', BTN_FS_C }, { 'D', BTN_FS_D }, { VK_UP, BTN_BANK_UP }, { VK_DOWN, BTN_BANK_DOWN },
    { VK_F1, BTN_EXT1 }, { VK_F2, BTN_EXT2 },
};
static const struct { WPARAM key; int8_t enc, by; } turns[] = {
    { VK_LEFT, ENC_MENU, -1 }, { VK_RIGHT, ENC_MENU, 1 }, { '1', ENC_KNOB1, -1 }, { '2', ENC_KNOB1, 1 },
    { '3', ENC_KNOB2, -1 }, { '4', ENC_KNOB2, 1 }, { '5', ENC_KNOB3, -1 }, { '6', ENC_KNOB3, 1 },
};

static struct {
    HWND wnd;
    void (*command)(const char *cmd);
    const char *dir;                    /* where the pictures go */
    int scale;
    int open;
    int touching;                       /* the finger is down for the application */
    int fresh;                          /* and no time has passed since: a release waits for some */
    int lift;                           /* the button came up meanwhile */
    int x, y;
    int pedal;                          /* expression pedal 1, 0..4095 */
    int tone;
    int shots;
    int wheel;                          /* the wheel's turn not yet a whole notch (touchpads send fractions) */
} w;

static void size_to_scale(void)
{
    RECT r = { 0, 0, DISPLAY_W * w.scale, DISPLAY_H * w.scale };
    AdjustWindowRect(&r, (DWORD)GetWindowLongA(w.wnd, GWL_STYLE), FALSE);
    SetWindowPos(w.wnd, 0, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
}

static void paint(HDC dc)
{
    BITMAPINFO bi = { .bmiHeader = { .biSize = sizeof bi.bmiHeader, .biWidth = DISPLAY_W, .biHeight = -DISPLAY_H,
                                     .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB } };
    SetStretchBltMode(dc, COLORONCOLOR);        /* each pixel a square: nothing smoothed */
    StretchDIBits(dc, 0, 0, DISPLAY_W * w.scale, DISPLAY_H * w.scale, 0, 0, DISPLAY_W, DISPLAY_H,
                  host_display_pixels(), &bi, DIB_RGB_COLORS, SRCCOPY);
}

static void finger(LPARAM at)
{
    int x = (short)LOWORD(at) / w.scale, y = (short)HIWORD(at) / w.scale;
    w.x = x < 0 ? 0 : x >= DISPLAY_W ? DISPLAY_W - 1 : x;
    w.y = y < 0 ? 0 : y >= DISPLAY_H ? DISPLAY_H - 1 : y;
}

static void key_down(WPARAM key, int again)
{
    char cmd[64];
    for (unsigned i = 0; i < sizeof turns / sizeof turns[0]; i++)
        if (turns[i].key == key)
            host_encoder_turn(turns[i].enc, turns[i].by);
    if (key == VK_PRIOR || key == VK_NEXT) {
        w.pedal += key == VK_PRIOR ? POT_STEP : -POT_STEP;
        w.pedal = w.pedal < 0 ? 0 : w.pedal > 4095 ? 4095 : w.pedal;
        host_pot_set(POT_EXP1, (uint16_t)w.pedal);
    }
    if (again)                                  /* the keyboard's own repeat: a held button stays one press */
        return;
    for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++)
        if (keys[i].key == key)
            host_buttons_set(keys[i].button, 1);
    if (key >= VK_F5 && key <= VK_F8) {
        snprintf(cmd, sizeof cmd, "theme:%d", (int)(key - VK_F5));
        w.command(cmd);
    } else if (key == 'Y') {
        static int next;                        /* the themes past F5-F8 */
        snprintf(cmd, sizeof cmd, "theme:%d", 4 + next++ % 3);
        w.command(cmd);
    } else if (key == 'N') {
        w.tone = !w.tone;
        w.command(w.tone ? "tone:220" : "tone:0");
    } else if (key == VK_F9) {
        w.scale = w.scale % SCALE_MAX + 1;
        size_to_scale();
    } else if (key == VK_F12) {
        w.command("shot:window");                /* then kept under the first number not taken yet */
        char from[600], to[600];
        snprintf(from, sizeof from, "%s/window.png", w.dir);
        do
            snprintf(to, sizeof to, "%s/window_%03d.png", w.dir, ++w.shots);
        while (GetFileAttributesA(to) != INVALID_FILE_ATTRIBUTES);
        if (MoveFileA(from, to))
            printf("%s\n", to);
        fflush(stdout);
    }
}

static LRESULT CALLBACK proc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_LBUTTONDOWN:
        SetCapture(wnd);
        finger(lp);
        w.touching = w.fresh = 1;
        w.lift = 0;
        host_touch_set(1, w.x, w.y);
        return 0;
    case WM_MOUSEMOVE:
        if (w.touching && !w.lift) {
            finger(lp);
            host_touch_set(1, w.x, w.y);
        }
        return 0;
    case WM_LBUTTONUP:
        ReleaseCapture();
        if (w.touching)
            w.lift = 1;                         /* lifted in the loop, once the touch has lasted */
        return 0;
    case WM_MOUSEWHEEL: {
        POINT p = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ScreenToClient(wnd, &p);
        w.wheel += GET_WHEEL_DELTA_WPARAM(wp);
        int n = w.wheel / WHEEL_DELTA, x = p.x / w.scale, y = p.y / w.scale;
        w.wheel -= n * WHEEL_DELTA;
        if (y >= DOCK_Y && y < DISPLAY_H && x >= 0 && x < DISPLAY_W)
            host_encoder_turn(ENC_KNOB1 + x * 3 / DISPLAY_W, n);        /* up: more */
        else
            host_encoder_turn(ENC_MENU, -n);                            /* down: the next one of a list */
        return 0;
    }
    case WM_KEYDOWN:
        key_down(wp, (lp & 0x40000000) != 0);
        return 0;
    case WM_KEYUP:
        for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++)
            if (keys[i].key == wp)
                host_buttons_set(keys[i].button, 0);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        paint(BeginPaint(wnd, &ps));
        EndPaint(wnd, &ps);
        return 0;
    }
    case WM_KILLFOCUS:                          /* keys released elsewhere are never seen */
        for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++)
            host_buttons_set(keys[i].button, 0);
        return 0;
    case WM_CLOSE:
        w.open = 0;
        return 0;
    }
    return DefWindowProcA(wnd, msg, wp, lp);
}

void host_window(void (*run)(uint32_t ms), void (*command)(const char *cmd), const char *dir, int scale)
{
    SetProcessDPIAware();               /* or Windows stretches the window, smoothed, on a scaled desktop */
    WNDCLASSA wc = { .lpfnWndProc = proc, .hInstance = GetModuleHandleA(0), .lpszClassName = "waveod-sim",
                     .hCursor = LoadCursorA(0, (LPCSTR)IDC_ARROW) };
    RegisterClassA(&wc);
    w.command = command;
    w.dir = dir;
    w.scale = scale < 1 ? 2 : scale > SCALE_MAX ? SCALE_MAX : scale;
    w.wnd = CreateWindowA("waveod-sim", "waveod simulator", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                          CW_USEDEFAULT, CW_USEDEFAULT, 100, 100, 0, 0, wc.hInstance, 0);
    if (!w.wnd) {
        fprintf(stderr, "cannot open a window\n");
        return;
    }
    size_to_scale();
    ShowWindow(w.wnd, SW_SHOW);
    SetForegroundWindow(w.wnd);
    fputs(help, stdout);
    fflush(stdout);
    w.open = 1;
    ULONGLONG last = GetTickCount64();
    unsigned owed = 0;
    while (w.open) {
        MSG m;
        while (PeekMessageA(&m, 0, 0, 0, PM_REMOVE))
            DispatchMessageA(&m);
        ULONGLONG now = GetTickCount64();
        owed += (unsigned)(now - last);
        last = now;
        if (owed > LATE_MS)
            owed = LATE_MS;
        if (owed < TICK_MS) {
            Sleep(2);
            continue;
        }
        unsigned ms = owed / TICK_MS * TICK_MS;
        run(ms);
        owed -= ms;
        if (w.touching && w.fresh && !w.lift)
            w.fresh = 0;
        else if (w.touching && w.lift && w.fresh)
            w.fresh = 0;                        /* a click shorter than a step: down for this one, up at the next */
        else if (w.touching && w.lift) {
            host_touch_set(0, w.x, w.y);
            w.touching = w.lift = 0;
        }
        HDC dc = GetDC(w.wnd);
        paint(dc);
        ReleaseDC(w.wnd, dc);
    }
    host_touch_set(0, w.x, w.y);
    for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++)
        host_buttons_set(keys[i].button, 0);
    DestroyWindow(w.wnd);
    UnregisterClassA("waveod-sim", wc.hInstance);
}

#else

void host_window(void (*run)(uint32_t ms), void (*command)(const char *cmd), const char *dir, int scale)
{
    (void)run, (void)command, (void)dir, (void)scale;
    fprintf(stderr, "window: only on Windows\n");
}

#endif
