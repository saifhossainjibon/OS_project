/*
 * B. Screen Edge Cursor Prison  (Chapter 2: system calls / OS services, Win32 API)
 *
 * Compile (MinGW):        g++ cursor_prison.cpp -o cursor_prison.exe
 * Compile (Visual Studio): cl /EHsc cursor_prison.cpp user32.lib
 * Run:     cursor_prison.exe Notepad        (or:  cursor_prison.exe Calculator)
 * Quit:    press  Ctrl + Shift + Q
 *
 * What it does:
 *   While a window whose title contains the target word is in the foreground,
 *   the mouse is kept inside a box in the middle of the screen (50% width, 50% height).
 *   If the cursor leaves the box, it is pushed back 10 pixels inside.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char *argv[]) {
    const char *target = (argc > 1) ? argv[1] : "Notepad";
    SetProcessDPIAware();                       /* so screen sizes are real pixels */

    /* Register the global hotkey Ctrl+Shift+Q. Windows will send us a WM_HOTKEY message. */
    if (!RegisterHotKey(NULL, 1, MOD_CONTROL | MOD_SHIFT, 'Q')) {
        printf("Cannot register Ctrl+Shift+Q (another program uses it)\n");
        return 1;
    }
    printf("Watching for a window with \"%s\" in its title. Press Ctrl+Shift+Q to exit.\n", target);

    bool locked = false, quit = false;
    while (!quit) {
        /* Sleep up to 20 ms, or wake up earlier if a message (hotkey) arrives.
           This is why the program does not use 100% CPU. */
        MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_ALLINPUT);

        MSG msg;
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
            if (msg.message == WM_HOTKEY) quit = true;
        if (quit) break;

        /* Which window is in front? Read its title. */
        HWND front = GetForegroundWindow();
        char title[256] = "", cls[128] = "";
        if (front != NULL) {
            GetWindowTextA(front, title, sizeof title);
            GetClassNameA(front, cls, sizeof cls);
        }
        /* The terminal we started this program from has the word "Notepad" in its title
           (it shows our command line). Ignore terminal windows, otherwise we lock ourselves. */
        bool isTerminal = strcmp(cls, "CASCADIA_HOSTING_WINDOW_CLASS") == 0   /* Windows Terminal */
                       || strcmp(cls, "ConsoleWindowClass") == 0              /* old Command Prompt */
                       || strstr(title, "cursor_prison") != NULL;
        bool targetActive = !isTerminal && (strstr(title, target) != NULL);

        /* Debug line: print every time the front window changes (shows what the program sees) */
        static HWND lastFront = NULL;
        if (front != lastFront) {
            printf("Front window: \"%s\"  [class %s]%s\n", title, cls, targetActive ? "  -> TARGET" : "");
            lastFront = front;
        }

        if (targetActive) {
            /* Safe box = centre of the PRIMARY monitor, half of its width and height */
            int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
            RECT box;
            box.left = sw / 4;  box.right  = box.left + sw / 2;
            box.top  = sh / 4;  box.bottom = box.top  + sh / 2;

            if (!locked) {
                /* Outer fence 10 px bigger than the box: the mouse cannot run far away. */
                RECT fence = { box.left - 10, box.top - 10, box.right + 10, box.bottom + 10 };
                ClipCursor(&fence);
                locked = true;
                printf("LOCKED\n");
            }

            /* If the cursor is outside the box, push it 10 px back inside. */
            POINT p;
            GetCursorPos(&p);
            int x = p.x, y = p.y;
            if (x < box.left)       x = box.left + 10;
            if (x >= box.right)     x = box.right - 10;
            if (y < box.top)        y = box.top + 10;
            if (y >= box.bottom)    y = box.bottom - 10;
            if (x != p.x || y != p.y) SetCursorPos(x, y);
        }
        else if (locked) {
            ClipCursor(NULL);                   /* give the mouse back */
            locked = false;
            printf("UNLOCKED\n");
        }
    }

    ClipCursor(NULL);                           /* always free the mouse before exit */
    UnregisterHotKey(NULL, 1);
    printf("Bye.\n");
    return 0;
}
