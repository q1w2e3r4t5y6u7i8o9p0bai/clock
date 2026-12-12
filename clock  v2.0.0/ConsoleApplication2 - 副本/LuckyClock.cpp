// LuckyClock.cpp
// 开始菜单 + 大转盘 + 北京时间(七段数码管时钟)
// 环境: Windows 10, VC++ (Visual Studio 2019/2022), 使用 Win32 API
// 编译: cl /EHsc /O2 /utf-8 LuckyClock.cpp user32.lib gdi32.lib
//       或在 VS 中新建"Windows 桌面应用程序"项目，替换本文件编译。

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>

// ---------------------------------------------------------------------
// 菜单项 ID
// ---------------------------------------------------------------------
#define IDM_BIGWHEEL   4001
#define IDM_BEIJING    4002
#define IDM_EXIT       4003

// ---------------------------------------------------------------------
// 全局数据
// ---------------------------------------------------------------------
enum AppView { VIEW_WHEEL, VIEW_CLOCK };

HINSTANCE g_hInst = NULL;
HWND  g_hWnd    = NULL;
AppView g_view  = VIEW_WHEEL;

// ---- 转盘数据 ----
const int   WHEEL_SLICES     = 8;
const int   WHEEL_SLICE_ANG  = 360 / WHEEL_SLICES;   // 每扇区 45°
const wchar_t* g_slices[WHEEL_SLICES] = {
    L"一等奖", L"二等奖", L"三等奖", L"谢谢参与",
    L"二等奖", L"三等奖", L"四等奖", L"再来一次"
};
COLORREF g_sliceColors[WHEEL_SLICES] = {
    RGB(220, 60, 60),  RGB(60, 140, 220), RGB(70, 180, 100), RGB(220, 160, 60),
    RGB(160, 90, 200), RGB(70, 180, 100), RGB(60, 140, 220), RGB(220, 60, 60)
};

// 当前旋转角度(度)与旋转速度(度/秒)。speed > 0 表示正在旋转。
double g_wheelAngle = 0.0;
double g_wheelSpeed = 0.0;
bool   g_spinning   = false;

// 旋转配置：起始速度、减速度(度/秒^2)
const double SPIN_START_VEL = 720.0;  // 2 圈/秒
const double SPIN_DECEL     = 540.0;  // 每秒减速 540°/s

// ---- 时钟数据 ----
// 七段数码管: a,b,c,d,e,f,g 段位掩码
static const BYTE SEG_MASK[10] = {
    0x3F, // 0
    0x06, // 1
    0x5B, // 2
    0x4F, // 3
    0x66, // 4
    0x6D, // 5
    0x7D, // 6
    0x07, // 7
    0x7F, // 8
    0x6F  // 9
};

// ---------------------------------------------------------------------
// 七段数码管: 在指定矩形内绘制一个数字(黑底白字)
// ---------------------------------------------------------------------
void DrawSegmentDigit(HDC hdc, int digit, RECT rc, bool on)
{
    if (digit < 0 || digit > 9) return;
    BYTE seg = SEG_MASK[digit];

    int w = rc.right  - rc.left;
    int h = rc.bottom - rc.top;
    int t = max(2, w / 12);                 // 段厚度
    int hw = w / 2;                          // 半宽
    int hh = h / 2;                          // 半高

    // 每段为一个细长矩形
    RECT segs[7];
    // a: 顶横
    segs[0] = { rc.left + t, rc.top,            rc.right - t, rc.top + t };
    // b: 右上竖
    segs[1] = { rc.right - t, rc.top,           rc.right,     rc.top + hh };
    // c: 右下竖
    segs[2] = { rc.right - t, rc.top + hh,      rc.right,     rc.bottom };
    // d: 底横
    segs[3] = { rc.left + t,  rc.bottom - t,    rc.right - t, rc.bottom };
    // e: 左下竖
    segs[4] = { rc.left,      rc.top + hh,      rc.left + t,  rc.bottom };
    // f: 左上竖
    segs[5] = { rc.left,      rc.top,           rc.left + t,  rc.top + hh };
    // g: 中横
    segs[6] = { rc.left + t,  rc.top + hh - t/2, rc.right - t, rc.top + hh + t/2 };

    for (int i = 0; i < 7; ++i) {
        if (seg & (1 << i)) {
            HBRUSH br = CreateSolidBrush(on ? RGB(255, 255, 255) : RGB(40, 40, 40));
            FillRect(hdc, &segs[i], br);
            DeleteObject(br);
        }
    }
}

// ---------------------------------------------------------------------
// 时钟绘制: 黑底 + 大号白色七段数字 HH:MM:SS, 冒号每秒闪烁
// ---------------------------------------------------------------------
void DrawClock(HDC hdc, HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;

    // 黑底
    HBRUSH bg = CreateSolidBrush(RGB(0, 0, 0));
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    // 当前时间
    SYSTEMTIME st;
    GetLocalTime(&st);
    int hh = st.wHour, mm = st.wMinute, ss = st.wSecond;

    // 冒号闪烁: 秒数为偶数时显示
    bool colonOn = (ss % 2 == 0);

    // 数字区几何: [digits H:M:S] + 两个冒号
    int digitH = (int)(H * 0.55);
    int digitW = (int)(digitH * 0.55);                 // 每个数字宽
    int colonW = (int)(digitW * 0.45);                 // 冒号宽
    int gap    = digitW / 6;

    int totalW = digitW * 6 + colonW * 2 + gap * 7;
    int startX = (W - totalW) / 2;
    int y0     = (H - digitH) / 2;

    int x = startX;
    int digits[6] = { hh / 10, hh % 10, mm / 10, mm % 10, ss / 10, ss % 10 };

    for (int i = 0; i < 6; ++i) {
        RECT d = { x, y0, x + digitW, y0 + digitH };
        DrawSegmentDigit(hdc, digits[i], d, true);
        x += digitW + gap;
        // 在第2和第4个数字之后插入冒号
        if (i == 1 || i == 3) {
            int cw = colonW;
            int ctop = y0 + digitH / 4;
            int cbot = y0 + digitH / 4 + digitH / 3; // 上点
            // 上点
            RECT c1 = { x, ctop, x + cw, ctop + cw };
            // 下点
            RECT c2 = { x, y0 + digitH - digitH/4 - cw, x + cw, y0 + digitH - digitH/4 };
            if (colonOn) {
                HBRUSH br = CreateSolidBrush(RGB(255, 255, 255));
                FillRect(hdc, &c1, br);
                FillRect(hdc, &c2, br);
                DeleteObject(br);
            }
            x += cw + gap;
        }
    }
}

// ---------------------------------------------------------------------
// 转盘绘制
// ---------------------------------------------------------------------
void DrawWheel(HDC hdc, HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;

    // 背景
    HBRUSH bg = CreateSolidBrush(RGB(30, 30, 40));
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    int cx = W / 2;
    int radius = (int)((H < W ? H : W) * 0.36);
    int cy = (int)(H * 0.44);

    // 指针(固定在正上方, 指向 12 点方向)
    POINT ptr[3] = {
        { cx,        cy - radius - 8 },
        { cx - 12,   cy - radius + 30 },
        { cx + 12,   cy - radius + 30 }
    };
    HBRUSH ptrBr = CreateSolidBrush(RGB(255, 40, 40));
    HPEN   ptrPen = CreatePen(PS_SOLID, 1, RGB(255, 40, 40));
    HGDIOBJ oldPen = SelectObject(hdc, ptrPen);
    HGDIOBJ oldBr  = SelectObject(hdc, ptrBr);
    Polygon(hdc, ptr, 3);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(ptrBr);
    DeleteObject(ptrPen);

    // 扇区
    double startDeg = g_wheelAngle;
    for (int i = 0; i < WHEEL_SLICES; ++i) {
        double a0 = (startDeg + i * WHEEL_SLICE_ANG) * 3.141592653589793 / 180.0;
        double a1 = (startDeg + (i + 1) * WHEEL_SLICE_ANG) * 3.141592653589793 / 180.0;

        HBRUSH br = CreateSolidBrush(g_sliceColors[i]);
        HGDIOBJ ob = SelectObject(hdc, br);
        // 画饼状扇区
        BeginPath(hdc);
        MoveToEx(hdc, cx, cy, NULL);
        LineTo(hdc, cx + (int)(radius * cos(a0)), cy - (int)(radius * sin(a0)));
        Arc(hdc,
            cx - radius, cy - radius,
            cx + radius, cy + radius,
            cx + (int)(radius * cos(a0)), cy - (int)(radius * sin(a0)),
            cx + (int)(radius * cos(a1)), cy - (int)(radius * sin(a1)));
        LineTo(hdc, cx + (int)(radius * cos(a1)), cy - (int)(radius * sin(a1)));
        CloseFigure(hdc);
        EndPath(hdc);
        FillPath(hdc);
        SelectObject(hdc, ob);
        DeleteObject(br);

        // 文字(沿扇区中线)
        double am = (a0 + a1) / 2.0;
        int tx = cx + (int)(radius * 0.62 * cos(am));
        int ty = cy - (int)(radius * 0.62 * sin(am));

        HFONT font = CreateFont(18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                                DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
        HGDIOBJ of = SelectObject(hdc, font);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(255, 255, 255));
        RECT tr = { tx - 70, ty - 12, tx + 70, ty + 12 };
        DrawTextW(hdc, g_slices[i], -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, of);
        DeleteObject(font);
    }

    // 圆心
    HBRUSH hub = CreateSolidBrush(RGB(255, 255, 255));
    Ellipse(hdc, cx - 20, cy - 20, cx + 20, cy + 20);
    DeleteObject(hub);

    // 按钮
    const wchar_t* btnText = g_spinning ? L"停止" : L"开始";
    RECT brc = { cx - 60, (int)(H * 0.82), cx + 60, (int)(H * 0.82) + 44 };
    HBRUSH btnBr = CreateSolidBrush(RGB(60, 120, 220));
    FillRect(hdc, &brc, btnBr);
    DeleteObject(btnBr);

    HFONT bf = CreateFont(22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                          CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                          DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
    HGDIOBJ bof = SelectObject(hdc, bf);
    SetTextColor(hdc, RGB(255, 255, 255));
    DrawTextW(hdc, btnText, -1, &brc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, bof);
    DeleteObject(bf);

    // 结果文字
    if (!g_spinning && g_wheelSpeed == 0.0) {
        // 指针所指扇区 = 12点方向对应的扇区
        double angleAtTop = fmod(g_wheelAngle + 90.0, 360.0);
        if (angleAtTop < 0) angleAtTop += 360.0;
        int idx = (int)(angleAtTop / WHEEL_SLICE_ANG) % WHEEL_SLICES;
        std::wstring msg = L"恭喜你抽到：" + std::wstring(g_slices[idx]);
        HFONT rf = CreateFont(26, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                              CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                              DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
        HGDIOBJ rof = SelectObject(hdc, rf);
        SetTextColor(hdc, RGB(255, 220, 80));
        RECT mrc = { 0, 20, W, 60 };
        DrawTextW(hdc, msg.c_str(), -1, &mrc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, rof);
        DeleteObject(rf);
    }
}

// ---------------------------------------------------------------------
// 时钟计时器: 每秒触发一次重绘
// ---------------------------------------------------------------------
void CALLBACK ClockTimerProc(HWND hwnd, UINT, UINT_PTR, DWORD)
{
    InvalidateRect(hwnd, NULL, FALSE);
}

// ---------------------------------------------------------------------
// 转盘动画计时器: 每 16ms 更新角度
// ---------------------------------------------------------------------
void CALLBACK WheelTimerProc(HWND hwnd, UINT, UINT_PTR, DWORD)
{
    if (!g_spinning) return;

    const double dt = 0.016; // 秒
    g_wheelSpeed -= SPIN_DECEL * dt;
    if (g_wheelSpeed <= 0) {
        g_wheelSpeed = 0;
        g_spinning = false;
    }
    g_wheelAngle += g_wheelSpeed * dt;
    while (g_wheelAngle >= 360.0) g_wheelAngle -= 360.0;

    InvalidateRect(hwnd, NULL, FALSE);
}

// ---------------------------------------------------------------------
// 开始/停止按钮点击检测
// ---------------------------------------------------------------------
bool HitStartButton(HWND hwnd, int mx, int my)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int cx = rc.right / 2;
    RECT brc = { cx - 60, (int)(rc.bottom * 0.82), cx + 60, (int)(rc.bottom * 0.82) + 44 };
    return (mx >= brc.left && mx <= brc.right && my >= brc.top && my <= brc.bottom);
}

// ---------------------------------------------------------------------
// 切换视图
// ---------------------------------------------------------------------
void SwitchView(HWND hwnd, AppView v)
{
    g_view = v;
    KillTimer(hwnd, 1);
    KillTimer(hwnd, 2);
    if (v == VIEW_CLOCK) {
        SetTimer(hwnd, 1, 1000, ClockTimerProc);
    } else {
        SetTimer(hwnd, 2, 16, WheelTimerProc);
    }
    InvalidateRect(hwnd, NULL, TRUE);
}

// ---------------------------------------------------------------------
// 窗口过程
// ---------------------------------------------------------------------
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        SwitchView(hwnd, VIEW_WHEEL);
        return 0;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        if (g_view == VIEW_CLOCK)
            DrawClock(hdc, hwnd);
        else
            DrawWheel(hdc, hwnd);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_LBUTTONDOWN:
    {
        if (g_view == VIEW_WHEEL) {
            int mx = GET_X_LPARAM(lp), my = GET_Y_LPARAM(lp);
            if (HitStartButton(hwnd, mx, my)) {
                if (!g_spinning) {
                    g_spinning = true;
                    g_wheelSpeed = SPIN_START_VEL;
                } else {
                    // 停止: 立即减速到 0
                    g_wheelSpeed = 0;
                    g_spinning = false;
                }
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDM_BIGWHEEL: SwitchView(hwnd, VIEW_WHEEL);  return 0;
        case IDM_BEIJING:  SwitchView(hwnd, VIEW_CLOCK);  return 0;
        case IDM_EXIT:     DestroyWindow(hwnd);           return 0;
        }
        break;

    case WM_DESTROY:
        KillTimer(hwnd, 1);
        KillTimer(hwnd, 2);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------
// 创建菜单: "开始" -> 大转盘 / 北京时间 / 退出
// ---------------------------------------------------------------------
HMENU CreateAppMenu(void)
{
    HMENU hMain = CreateMenu();
    HMENU hStart = CreatePopupMenu();
    AppendMenuW(hStart, MF_STRING, IDM_BIGWHEEL, L"大转盘(&W)");
    AppendMenuW(hStart, MF_STRING, IDM_BEIJING,  L"北京时间(&T)");
    AppendMenuW(hStart, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hStart, MF_STRING, IDM_EXIT, L"退出(&X)");
    AppendMenuW(hMain, MF_POPUP, (UINT_PTR)hStart, L"开始(&S)");
    return hMain;
}

// ---------------------------------------------------------------------
// 入口
// ---------------------------------------------------------------------
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow)
{
    g_hInst = hInstance;

    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInstance;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"LuckyClockWnd";
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowW(
        L"LuckyClockWnd", L"开始菜单 - 大转盘 / 北京时间",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 720, 640,
        NULL, CreateAppMenu(), hInstance, NULL);
    if (!hwnd) return 0;
    g_hWnd = hwnd;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
