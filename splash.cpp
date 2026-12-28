#include <iostream>
#include <windows.h>
#include <cmath>

const int WIDTH = 80;
const int HEIGHT = 25;

struct Color {
    int r, g, b;
    Color(int r = 0, int g = 0, int b = 0) : r(r), g(g), b(b) {}
    Color mix(const Color& other, float t) const {
        return Color(
            r + (other.r - r) * t,
            g + (other.g - g) * t,
            b + (other.b - b) * t
        );
    }
};

const Color COLORS[] = {
    {167, 139, 250}, // purple
    { 96, 165, 250}, // blue
    { 52, 211, 153}, // green
    {167, 139, 250}, // purple
};
const int NUM_COLORS = 4;

void setCursor(int x, int y) {
    COORD c = { (SHORT)x, (SHORT)y };
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), c);
}

void hideCursor() {
    CONSOLE_CURSOR_INFO ci;
    GetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &ci);
    ci.bVisible = FALSE;
    SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &ci);
}

void setConsoleColor(int r, int g, int b) {
    printf("\033[38;2;%d;%d;%dm", r, g, b);
}

void resetColor() {
    printf("\033[0m");
}

void clearScreen() {
    system("cls");
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    hideCursor();
    clearScreen();

    const char* text = "✦ Starlight CodeClient";
    int len = strlen(text);
    int startX = (WIDTH - len) / 2;
    int startY = HEIGHT / 2 - 2;

    float phase = 0;
    DWORD startTime = GetTickCount();

    while (GetTickCount() - startTime < 5000) {
        for (int y = 0; y < HEIGHT; ++y) {
            for (int x = 0; x < WIDTH; ++x) {
                setCursor(x, y);
                if (y == startY && x >= startX && x < startX + len) {
                    int ci = x - startX;
                    float t = (float)ci / (len - 1);
                    float colorPhase = phase + t * 4.0f;
                    int seg = (int)colorPhase % (NUM_COLORS - 1);
                    float localT = colorPhase - floor(colorPhase);
                    Color c = COLORS[seg].mix(COLORS[seg + 1], localT);
                    setConsoleColor(c.r, c.g, c.b);
                    putchar(text[ci]);
                    resetColor();
                } else if (y == startY + 2 && x >= WIDTH / 2 - 6 && x < WIDTH / 2 + 6) {
                    static const char* dots[] = { "●○○ ○○○", "○●○ ○○○", "○○● ○○○", "○○○ ●○○", "○○○ ○●○", "○○○ ○○●" };
                    static int frame = 0;
                    if (x == WIDTH / 2 - 6) {
                        putchar(' ');
                        for (int i = 0; i < 6; ++i) {
                            putchar(dots[frame % 6][i]);
                        }
                        setCursor(x + 7, y);
                    }
                    if (x == WIDTH / 2 + 5) {
                        frame++;
                    }
                } else {
                    putchar(' ');
                }
            }
        }

        DWORD remaining = 5000 - (GetTickCount() - startTime);
        int secs = (remaining + 999) / 1000;
        char buf[48];
        snprintf(buf, sizeof(buf), "Starlight CodeClient v1.0  (%d 秒后启动)", secs);
        int blen = strlen(buf);
        setCursor((WIDTH - blen) / 2, startY + 4);
        setConsoleColor(100, 120, 140);
        printf("%s", buf);
        resetColor();

        char loading[] = "Loading...";
        setCursor((WIDTH - 9) / 2, startY + 6);
        setConsoleColor(80, 100, 120);
        printf("%s", loading);
        resetColor();

        phase += 0.02f;
        Sleep(30);
    }

    resetColor();
    CONSOLE_CURSOR_INFO ci;
    GetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &ci);
    ci.bVisible = TRUE;
    SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &ci);
    clearScreen();

    ShellExecuteA(NULL, "open", "main.exe", NULL, NULL, SW_SHOWNORMAL);
    return 0;
}
