#define _CRT_SECURE_NO_WARNINGS
#include <easyx.h>
#include <ctime>

const int segTable[10][7] = { {1,1,1,1,1,1,0},{0,1,1,0,0,0,0},{1,1,0,1,1,0,1},{1,1,1,1,0,0,1},{0,1,1,0,0,1,1},{1,0,1,1,0,1,1},{1,0,1,1,1,1,1},{1,1,1,0,0,0,0},{1,1,1,1,1,1,1},{1,1,1,1,0,1,1} };

void draw7seg(int x, int y, int h, int d)
{
    setlinecolor(WHITE);
    setlinestyle(PS_SOLID, h / 8);
    int w = h / 2, g = h / 10;
    if (segTable[d][0]) line(x + g, y, x + 2 * w - g, y);
    if (segTable[d][5]) line(x, y + g, x, y + w - g);
    if (segTable[d][1]) line(x + 2 * w, y + g, x + 2 * w, y + w - g);
    if (segTable[d][6]) line(x + g, y + w, x + 2 * w - g, y + w);
    if (segTable[d][4]) line(x, y + w + g, x, y + h - g);
    if (segTable[d][2]) line(x + 2 * w, y + w + g, x + 2 * w, y + h - g);
    if (segTable[d][3]) line(x + g, y + h, x + 2 * w - g, y + h);
}

int main()
{
    initgraph(2400, 700);
    setbkcolor(BLACK);
    cleardevice();

    int sh = 150, gap = 45;

    while (1)
    {
        BeginBatchDraw();   // 开启批量绘图，防闪烁
        cleardevice();

        time_t now = time(NULL);
        tm* t = localtime(&now); // 修复时间BUG，直接读取本地时间

        int h1 = t->tm_hour / 10, h2 = t->tm_hour % 10;
        int m1 = t->tm_min / 10, m2 = t->tm_min % 10;
        int s1 = t->tm_sec / 10, s2 = t->tm_sec % 10;
        int sec = t->tm_sec;    // 获取秒数，用于冒号闪烁

        int total = sh * 6 + gap * 5 + 60;
        int sx = 45;
        int sy = (getheight() - sh) / 2;

        draw7seg(sx, sy, sh, h1);
        draw7seg(sx + sh + gap, sy, sh, h2);

        int cx = sx + sh * 2 + gap * 2;
        setfillcolor(WHITE);
        // ===== 第一组冒号：时:分，闪烁 =====
        if (sec % 2 == 1)
        {
            solidcircle(cx, sy + sh * 3 / 10, 8);
            solidcircle(cx, sy + sh * 7 / 10, 8);
        }

        int ms = cx + 30;
        draw7seg(ms, sy, sh, m1);
        draw7seg(ms + sh + gap, sy, sh, m2);

        cx = ms + sh * 2 + gap * 2;
        // ===== 第二组冒号：分:秒，闪烁 =====
        if (sec % 2 == 1)
        {
            solidcircle(cx, sy + sh * 3 / 10, 8);
            solidcircle(cx, sy + sh * 7 / 10, 8);
        }

        int ss = cx + 30;
        draw7seg(ss, sy, sh, s1);
        draw7seg(ss + sh + gap, sy, sh, s2);

        Sleep(1000);
        EndBatchDraw();     // 一次性刷新画面
    }

    closegraph();
    return 0;
}
