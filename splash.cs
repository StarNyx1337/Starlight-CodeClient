using System;
using System.Runtime.InteropServices;
using System.Threading;

class Splash {
    [DllImport("kernel32.dll")]
    static extern IntPtr GetStdHandle(int n);
    [DllImport("kernel32.dll")]
    static extern bool SetConsoleCursorPosition(IntPtr h, COORD p);
    [DllImport("kernel32.dll")]
    static extern bool SetConsoleTextAttribute(IntPtr h, short attr);
    [DllImport("kernel32.dll")]
    static extern uint GetTickCount();
    [DllImport("shell32.dll")]
    static extern IntPtr ShellExecute(IntPtr h, string op, string file, string p, string dir, int n);

    [StructLayout(LayoutKind.Sequential)]
    struct COORD { public short X; public short Y; }

    const int STD_OUT = -11;
    static IntPtr HOut;
    static short[] grad = { 13, 9, 11, 10, 13 };

    static void Pos(int x, int y) {
        SetConsoleCursorPosition(HOut, new COORD { X = (short)x, Y = (short)y });
    }
    static void Col(short c) { SetConsoleTextAttribute(HOut, c); }

    static void WriteAt(int x, int y, string s, short c) {
        Pos(x, y); Col(c); Console.Write(s);
    }

    static void Main() {
        HOut = GetStdHandle(STD_OUT);
        Console.CursorVisible = false;
        Console.OutputEncoding = System.Text.Encoding.UTF8;
        Console.Clear();

        int w = Console.WindowWidth;
        if (w < 40) w = 40;

        string title = "\u2726 Starlight CodeClient";
        int cx = w / 2;
        uint t0 = GetTickCount();
        float phase = 0;

        while (GetTickCount() - t0 < 5000) {
            uint now = GetTickCount();
            int secs = (int)((5000 - (now - t0) + 999) / 1000);
            int ty = 8;

            // gradient title
            int tx = cx - title.Length / 2;
            for (int i = 0; i < title.Length; i++) {
                float t = (float)i / (title.Length - 1);
                float cp = phase + t * 4.0f;
                int seg = (int)cp % 4;
                float lt = cp - (float)Math.Floor(cp);
                int idx = seg + (lt > 0.5f ? 1 : 0);
                if (idx >= grad.Length) idx = grad.Length - 1;
                WriteAt(tx + i, ty, title[i].ToString(), grad[idx]);
            }

            // subtitle
            float pulse = (float)(Math.Sin((now - t0) * 0.003) + 1) / 2;
            int gray = 6 + (int)(8 * pulse);
            WriteAt(cx - 7, ty + 2, "\u6b63\u5728\u52a0\u8f7d\u4e2d ...", (short)gray);

            // dots
            for (int d = 0; d < 3; d++) {
                bool lit = ((now - t0) / 150) % 3 == d;
                WriteAt(cx - 3 + d * 3, ty + 4, lit ? "\u25CF" : "\u25CB", lit ? (short)11 : (short)8);
            }

            // countdown
            string cd = "\u542f\u52a8\u5012\u8ba1\u65f6 " + secs + " \u79d2";
            WriteAt(cx - cd.Length / 2, ty + 6, cd, 8);

            // clear screen edges
            for (int y = 0; y < Console.WindowHeight; y++) {
                if (y != ty - 1 && y != ty && y != ty + 2 && y != ty + 4 && y != ty + 6) {
                    Pos(0, y); Col(0); Console.Write(new string(' ', w));
                }
            }

            phase += 0.04f;
            Thread.Sleep(50);
        }

        Console.ResetColor();
        Console.Clear();
        Console.CursorVisible = true;
        ShellExecute(IntPtr.Zero, "open", "main.exe", null, null, 1);
    }
}
