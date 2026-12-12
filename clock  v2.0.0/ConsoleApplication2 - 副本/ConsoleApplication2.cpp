// LuckyClock_EasyX.cpp
// 开始菜单 + 大转盘 + 北京时间(七段数码管时钟) - EasyX 图形库版本
// 环境: Windows 10, Visual Studio 控制台项目 + EasyX 图形库
// 说明: 单文件, 入口 int main(), 在装有 EasyX 的 VS 控制台项目中直接编译运行

#define _CRT_SECURE_NO_WARNINGS
// 确保 GetTickCount64 可用 (要求 Windows Vista 及以上 SDK 特性)
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#include <easyx.h>
#include <ctime>
#include <cmath>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

// ---------------------------------------------------------------------
// 全局状态
// ---------------------------------------------------------------------
enum AppView { VIEW_MENU, VIEW_WHEEL_SELECT, VIEW_WHEEL, VIEW_CLOCK, VIEW_PROB, VIEW_ROOT, VIEW_BOOT };
AppView g_view = VIEW_MENU;

const int WIN_W = 1280; // 适配 1280x720 屏幕，避免窗口超界
const int WIN_H = 670;

// 返回菜单按钮(右上角)
const int BACK_BTN_L = WIN_W - 200;
const int BACK_BTN_T = 24;
const int BACK_BTN_R = WIN_W - 40;
const int BACK_BTN_B = 74;

// ---------------------------------------------------------------------
// 转盘数据
// ---------------------------------------------------------------------
const int WHEEL_SLICES = 8;
const int WHEEL_SLICE_ANG = 360 / WHEEL_SLICES; // 每扇区 45°
const wchar_t* g_slices[WHEEL_SLICES] = {
    L"免死金牌", L"免作业牌", L"250ml可口可乐", L"小火鸡面",
    L"糖", L"再来一次", L"谢谢参与", L"谢谢参与"
};
COLORREF g_sliceColors[WHEEL_SLICES] = {
    RGB(220, 60, 60),  RGB(60, 140, 220), RGB(70, 180, 100), RGB(160, 90, 200),
    RGB(220, 160, 60), RGB(70, 180, 100), RGB(60, 140, 220), RGB(220, 60, 60)
};

double g_wheelAngle = 67.5; // 初始 67.5° = 45° + 22.5°，使指针(12点方向)正对第1扇区正中间
double g_wheelSpeed = 0.0;
bool   g_spinning = false;

// 可调概率权重数组(与 g_slices 奖项顺序一一对应):
// 免死金牌/免作业牌/250ml可口可乐/小火鸡面/糖/再来一次/谢谢参与/谢谢参与
// 每项代表该奖项的权重, 数值越大抽中概率越高; 可自由调整;
// 程序会自动按权重归一化并映射扇区, 权重总和不必为 100
int g_weights[WHEEL_SLICES] = { 1, 10, 15, 8, 30, 15, 8, 13 };

// ---------------------------------------------------------------------
// 双大转盘模式: 奖励 / 痛苦 (各自独立奖项与权重, 概率设置界面分 tab 调节)
// ---------------------------------------------------------------------
enum WheelMode { WHEEL_REWARD, WHEEL_PAIN };
WheelMode g_wheelMode = WHEEL_REWARD; // 当前转盘模式, 由转盘选择界面设置

// 痛苦转盘奖项(惩罚项, 默认内容可自行修改; 第 1 项为谢谢参与, 连点 3 下必中该项)
const wchar_t* g_slicesPain[WHEEL_SLICES] = {
    L"谢谢参与", L"再来一次", L"指甲挠书页30秒", L"背课文",
    L"抄课文（可用免作业）", L"深蹲60个", L"一张试卷（不可用卡）", L"一张试卷（可用卡）"
};
// 痛苦转盘权重(与 g_slicesPain 顺序一一对应, 默认值可与奖励不同, 可自由调整)
int g_weightsPain[WHEEL_SLICES] = { 5, 10, 15, 8, 30, 15, 8, 9 };

// 无随机数抽奖状态: 系统计时器(GetTickCount64) + 全局抽奖计数器作为熵源
ULONGLONG g_drawCounter = 0; // 全局抽奖计数器(每次抽奖自增)
double g_targetAngle = 0.0;  // 本次抽奖的目标停止角度(指针停在目标扇区中央)
double g_remainDeg   = 0.0;  // 本次抽奖剩余需正向旋转的角度

const double SPIN_START_VEL = 720.0; // 原固定起始角速度(度/秒), 现开始抽奖时按目标扇区动态计算 v0, 此常量仅作参考
const double SPIN_DECEL     = 540.0; // 减速度(度/秒^2)

// ---------------------------------------------------------------------
// 隐藏管理入口: 连点开始按钮 5 次弹出密码框 / 密码错误锁定 / 概率设置内修改密码
// ---------------------------------------------------------------------
wchar_t    g_adminPwd[64] = L"bzzx20476"; // 管理密码(初始值, 可在概率设置界面修改)
wchar_t    g_rootPwd[64]  = L"bzzxhraq20476dwd"; // root 权限密码(初始默认值, 本轮不提供界面修改, 随配置保存)
int        g_loginLevel   = 0;    // 登录级别: 0=未登录/取消, 1=普通管理密码, 2=root 密码
int        g_fontSize     = 16;   // 转盘扇区文字字号(10~40, root 高级设置可调)
int        g_textColorIdx = 0;    // 转盘扇区文字颜色索引(查预置色表, root 高级设置可调)
bool       g_cheatEnabled = true; // 连点3次必中作弊开关(root 高级设置可调)
const COLORREF g_textColors[6] = { RGB(255,255,255), RGB(255,220,80), RGB(255,60,60), RGB(90,230,90), RGB(80,160,255), RGB(255,150,50) };
const wchar_t* g_textColorNames[6] = { L"白", L"黄", L"红", L"绿", L"蓝", L"橙" };
int        g_clickCount   = 0;    // 连点开始按钮计数
DWORD      g_lastClickT   = 0;    // 上次点击开始按钮时刻(ms), 用于 600ms 连点判定
ULONGLONG  g_lockUntil    = 0;    // 密码锁定截止时刻(GetTickCount64), 当前时刻<该值表示锁定中
int        g_pwdErrCount  = 0;    // 密码连续错误计数(达 3 次锁定 3 分钟)
bool       g_lockHint     = false; // 是否显示"密码已锁定, 剩余xx秒"提示
DWORD      g_lockHintUntil = 0;   // 锁定提示显示截止时刻(ms)
bool       g_pwdOkHint    = false; // 概率设置界面是否显示"密码已更新"提示
DWORD      g_pwdOkHintUntil = 0;  // "密码已更新"提示显示截止时刻(ms)

// ---------------------------------------------------------------------
// 配置持久化: 概率权重与管理密码保存到 exe 同目录配置文件
// 文件格式(UTF-8 文本, 逐行):
//   weights:1,10,15,8,30,15,8,13
//   weightsPain:5,10,15,8,30,15,8,9
//   pwd:bzzx20476
//   rootPwd:bzzxhraq20476dwd
//   fontSize:16
//   textColorIdx:0
//   cheatEnabled:1
// 文件缺失或解析失败时静默使用默认值, 不报错不弹窗
// ---------------------------------------------------------------------
const wchar_t CONFIG_FILE_NAME[] = L"ConsoleApplication2_config.txt";

// 拼接 exe 同目录下的配置文件完整路径
static void GetConfigPath(wchar_t* buf, size_t cap)
{
    GetModuleFileNameW(NULL, buf, (DWORD)cap);
    wchar_t* slash = wcsrchr(buf, L'\\');
    if (slash == NULL) slash = wcsrchr(buf, L'/');
    if (slash != NULL) *(slash + 1) = L'\0';
    wcscat_s(buf, cap, CONFIG_FILE_NAME);
}

// 保存: 权重数组(逗号分隔) + 密码(UTF-8 编码, 支持中文)
static void SaveConfig()
{
    wchar_t path[MAX_PATH];
    GetConfigPath(path, MAX_PATH);

    char weightsBuf[128], painBuf[128];
    int pos = 0;
    for (int i = 0; i < WHEEL_SLICES; ++i)
    {
        if (i > 0) weightsBuf[pos++] = ',';
        pos += sprintf(weightsBuf + pos, "%d", g_weights[i]);
    }
    weightsBuf[pos] = '\0';
    pos = 0;
    for (int i = 0; i < WHEEL_SLICES; ++i)
    {
        if (i > 0) painBuf[pos++] = ',';
        pos += sprintf(painBuf + pos, "%d", g_weightsPain[i]);
    }
    painBuf[pos] = '\0';

    char pwdUtf8[256];
    int pwdLen = WideCharToMultiByte(CP_UTF8, 0, g_adminPwd, -1,
                                     pwdUtf8, sizeof(pwdUtf8), NULL, NULL);
    if (pwdLen <= 0) return;

    char rootPwdUtf8[256];
    int rootPwdLen = WideCharToMultiByte(CP_UTF8, 0, g_rootPwd, -1,
                                         rootPwdUtf8, sizeof(rootPwdUtf8), NULL, NULL);
    if (rootPwdLen <= 0) return;

    FILE* fp = _wfopen(path, L"wb");
    if (fp == NULL) return;
    fprintf(fp, "weights:%s\n", weightsBuf);
    fprintf(fp, "weightsPain:%s\n", painBuf);
    fprintf(fp, "pwd:%s\n", pwdUtf8);
    fprintf(fp, "rootPwd:%s\n", rootPwdUtf8);
    fprintf(fp, "fontSize:%d\n", g_fontSize);
    fprintf(fp, "textColorIdx:%d\n", g_textColorIdx);
    fprintf(fp, "cheatEnabled:%d\n", g_cheatEnabled ? 1 : 0);
    fclose(fp);
}

// 加载: 存在则覆盖权重与密码; 缺失/解析失败静默保持默认
static void LoadConfig()
{
    wchar_t path[MAX_PATH];
    GetConfigPath(path, MAX_PATH);

    FILE* fp = _wfopen(path, L"rb");
    if (fp == NULL) return;

    char line[512];
    while (fgets(line, sizeof(line), fp))
    {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';

        if (strncmp(line, "weights:", 8) == 0)
        {
            int vals[WHEEL_SLICES];
            int cnt = 0;
            char* p = line + 8;
            char* tok = strtok(p, ",");
            while (cnt < WHEEL_SLICES && tok != NULL)
            {
                int v = atoi(tok);
                vals[cnt++] = (v < 0) ? 0 : (v > 100 ? 100 : v);
                tok = strtok(NULL, ",");
            }
            if (cnt == WHEEL_SLICES)
                for (int i = 0; i < WHEEL_SLICES; ++i) g_weights[i] = vals[i];
        }
        else if (strncmp(line, "weightsPain:", 12) == 0)
        {
            int vals[WHEEL_SLICES];
            int cnt = 0;
            char* p = line + 12;
            char* tok = strtok(p, ",");
            while (cnt < WHEEL_SLICES && tok != NULL)
            {
                int v = atoi(tok);
                vals[cnt++] = (v < 0) ? 0 : (v > 100 ? 100 : v);
                tok = strtok(NULL, ",");
            }
            if (cnt == WHEEL_SLICES)
                for (int i = 0; i < WHEEL_SLICES; ++i) g_weightsPain[i] = vals[i];
        }
        else if (strncmp(line, "pwd:", 4) == 0)
        {
            int wlen = MultiByteToWideChar(CP_UTF8, 0, line + 4, -1, NULL, 0);
            if (wlen > 1 && wlen <= 64) // 非空且不超长才覆盖
            {
                wchar_t wbuf[64];
                MultiByteToWideChar(CP_UTF8, 0, line + 4, -1, wbuf, 64);
                wcscpy_s(g_adminPwd, 64, wbuf);
            }
        }
        else if (strncmp(line, "rootPwd:", 8) == 0)
        {
            int wlen = MultiByteToWideChar(CP_UTF8, 0, line + 8, -1, NULL, 0);
            if (wlen > 1 && wlen <= 64) // 非空且不超长才覆盖
            {
                wchar_t wbuf[64];
                MultiByteToWideChar(CP_UTF8, 0, line + 8, -1, wbuf, 64);
                wcscpy_s(g_rootPwd, 64, wbuf);
            }
        }
        else if (strncmp(line, "fontSize:", 9) == 0)
        {
            int v = atoi(line + 9);
            if (v >= 10 && v <= 40) g_fontSize = v; // 越界静默保持默认
        }
        else if (strncmp(line, "textColorIdx:", 13) == 0)
        {
            int v = atoi(line + 13);
            if (v >= 0 && v <= 5) g_textColorIdx = v; // 越界静默保持默认
        }
        else if (strncmp(line, "cheatEnabled:", 13) == 0)
        {
            int v = atoi(line + 13);
            if (v == 0 || v == 1) g_cheatEnabled = (v == 1); // 非法值静默保持默认
        }
    }
    fclose(fp);
}

// ---------------------------------------------------------------------
// 七段数码管(用户提供的 EasyX 版本, 黑底白字)
// ---------------------------------------------------------------------
const int segTable[10][7] = {
    {1,1,1,1,1,1,0},{0,1,1,0,0,0,0},{1,1,0,1,1,0,1},{1,1,1,1,0,0,1},{0,1,1,0,0,1,1},
    {1,0,1,1,0,1,1},{1,0,1,1,1,1,1},{1,1,1,0,0,0,0},{1,1,1,1,1,1,1},{1,1,1,1,0,1,1}
};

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

// ---------------------------------------------------------------------
// 小工具: 按钮命中检测 / 按钮绘制
// ---------------------------------------------------------------------
bool HitButton(int x, int y, int l, int t, int r, int b)
{
    return x >= l && x <= r && y >= t && y <= b;
}

void SetBoldFont(int size)
{
    settextstyle(size, 0, L"微软雅黑", 0, 0, FW_BOLD, false, false, false,
                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                 DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS);
}

void DrawButton(const wchar_t* text, int l, int t, int r, int b, COLORREF fill, int fontSize, bool bold = false)
{
    setfillcolor(fill);
    setlinecolor(WHITE);
    setlinestyle(PS_SOLID, 2);
    fillrectangle(l, t, r, b);
    if (bold) SetBoldFont(fontSize);
    else      settextstyle(fontSize, 0, L"微软雅黑");
    settextcolor(WHITE);
    setbkmode(TRANSPARENT);
    RECT rc = { l, t, r, b };
    drawtext(text, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void DrawBackButton()
{
    DrawButton(L"返回菜单", BACK_BTN_L, BACK_BTN_T, BACK_BTN_R, BACK_BTN_B, RGB(70, 70, 90), 20);
}

// ---------------------------------------------------------------------
// Boot 引导界面: 甜菜OS v2.0.0，输入密码 dwdnb666 才能进入主程序
// ---------------------------------------------------------------------
void RunBoot()
{
    const wchar_t* bootPwd = L"dwdnb666"; // 引导密码
    wchar_t buf[64] = L"";
    int pos = 0;
    bool errShown = false;
    DWORD errHintUntil = 0;

    while (g_view == VIEW_BOOT)
    {
        BeginBatchDraw();
        cleardevice();

        setfillcolor(BLACK);
        solidrectangle(0, 0, WIN_W, WIN_H);

        // 标题: 甜菜OS (字号较大居中)
        settextstyle(56, 0, L"微软雅黑");
        settextcolor(WHITE);
        setbkmode(TRANSPARENT);
        RECT titleRc = { 0, 170, WIN_W, 250 };
        drawtext(L"甜菜OS", &titleRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // 副标题 v2.0.0 (居中)
        settextstyle(30, 0, L"微软雅黑");
        RECT subRc = { 0, 260, WIN_W, 310 };
        drawtext(L"v2.0.0", &subRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // 底部提示文字
        RECT tipRc = { 0, WIN_H - 90, WIN_W, WIN_H - 44 };
        drawtext(L"请输入密码以继续", &tipRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // 密码输入框 (模态遮罩层自绘)
        int boxL = (WIN_W - 400) / 2, boxT = WIN_H - 180;
        int boxR = boxL + 400, boxB = boxT + 60;
        setfillcolor(RGB(30, 30, 40));
        fillrectangle(boxL, boxT, boxR, boxB);
        setlinecolor(WHITE);
        setlinestyle(PS_SOLID, 2);
        rectangle(boxL, boxT, boxR, boxB);

        wchar_t mask[128] = L"";
        for (int i = 0; i < pos; ++i) mask[i] = L'*';
        settextstyle(24, 0, L"微软雅黑");
        settextcolor(WHITE);
        RECT inRc = { boxL + 16, boxT + 6, boxR - 16, boxB - 6 };
        drawtext(mask, &inRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        // 密码错误提示 (约 1 秒)
        if (errShown && GetTickCount() < errHintUntil)
        {
            settextstyle(20, 0, L"微软雅黑");
            settextcolor(RGB(255, 110, 110));
            RECT errRc = { 0, boxB + 10, WIN_W, boxB + 46 };
            drawtext(L"密码错误", &errRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        EndBatchDraw();

        ExMessage msg;
        while (peekmessage(&msg))
        {
            if (msg.message == WM_CHAR)
            {
                if (msg.ch == 8) // 退格删除
                {
                    if (pos > 0) buf[--pos] = L'\0';
                }
                else if (msg.ch >= 32 && pos < 63)
                {
                    buf[pos++] = (wchar_t)msg.ch;
                    buf[pos] = L'\0';
                }
            }
            else if (msg.message == WM_KEYDOWN)
            {
                if (msg.vkcode == VK_RETURN)
                {
                    if (wcscmp(buf, bootPwd) == 0)
                    {
                        g_view = VIEW_MENU; // 密码正确，关闭遮罩层并返回，由调用方继续主循环进入菜单
                        return;
                    }
                    // 密码错误: 清空输入框并短暂显示「密码错误」提示约 1 秒
                    buf[0] = L'\0'; pos = 0; errShown = true;
                    errHintUntil = GetTickCount() + 1000;
                }
                else if (msg.vkcode == VK_ESCAPE)
                {
                    closegraph();
                    exit(0); // Esc 取消则结束程序
                }
            }
        }
        Sleep(30);
    }
}

// ---------------------------------------------------------------------
// 界面1: 开始菜单 (2 个选项: 大转盘 / 北京时间)
//        概率设置无公开入口, 仅能通过大转盘连点 5 下输入管理密码进入
// ---------------------------------------------------------------------
void RunMenu()
{
    const int btnW = 500, btnH = 110;
    const int btnL = (WIN_W - btnW) / 2, btnR = btnL + btnW;
    const int btn1T = 250, btn1B = btn1T + btnH;
    const int btn2T = 380, btn2B = btn2T + btnH;

    while (g_view == VIEW_MENU)
    {
        BeginBatchDraw();
        cleardevice();

        settextstyle(64, 0, L"微软雅黑");
        settextcolor(WHITE);
        setbkmode(TRANSPARENT);
        RECT titleRc = { 0, 80, WIN_W, 200 };
        drawtext(L"开始菜单", &titleRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        DrawButton(L"大转盘", btnL, btn1T, btnR, btn1B, RGB(60, 120, 220), 36);
        DrawButton(L"北京时间", btnL, btn2T, btnR, btn2B, RGB(60, 120, 220), 36);

        EndBatchDraw();

        ExMessage msg;
        while (peekmessage(&msg))
        {
            if (msg.message == WM_LBUTTONDOWN)
            {
                if (HitButton(msg.x, msg.y, btnL, btn1T, btnR, btn1B)) g_view = VIEW_WHEEL_SELECT;
                else if (HitButton(msg.x, msg.y, btnL, btn2T, btnR, btn2B)) g_view = VIEW_CLOCK;
            }
        }
        Sleep(30);
    }
}

// ---------------------------------------------------------------------
// 界面1.5: 转盘选择 (奖励大转盘 / 痛苦大转盘, 布局参照 RunMenu)
// ---------------------------------------------------------------------
void RunWheelSelect()
{
    const int btnW = 500, btnH = 110;
    const int btnL = (WIN_W - btnW) / 2, btnR = btnL + btnW;
    const int btn1T = 250, btn1B = btn1T + btnH;
    const int btn2T = 380, btn2B = btn2T + btnH;

    while (g_view == VIEW_WHEEL_SELECT)
    {
        BeginBatchDraw();
        cleardevice();

        settextstyle(64, 0, L"微软雅黑");
        settextcolor(WHITE);
        setbkmode(TRANSPARENT);
        RECT titleRc = { 0, 80, WIN_W, 200 };
        drawtext(L"选择大转盘", &titleRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        DrawButton(L"奖励大转盘", btnL, btn1T, btnR, btn1B, RGB(60, 120, 220), 36);
        DrawButton(L"痛苦大转盘", btnL, btn2T, btnR, btn2B, RGB(220, 120, 60), 36);

        DrawBackButton();

        EndBatchDraw();

        ExMessage msg;
        while (peekmessage(&msg))
        {
            if (msg.message == WM_LBUTTONDOWN)
            {
                if (HitButton(msg.x, msg.y, btnL, btn1T, btnR, btn1B))
                {
                    g_wheelMode = WHEEL_REWARD;
                    g_view = VIEW_WHEEL;
                }
                else if (HitButton(msg.x, msg.y, btnL, btn2T, btnR, btn2B))
                {
                    g_wheelMode = WHEEL_PAIN;
                    g_view = VIEW_WHEEL;
                }
                else if (HitButton(msg.x, msg.y, BACK_BTN_L, BACK_BTN_T, BACK_BTN_R, BACK_BTN_B))
                    g_view = VIEW_MENU;
            }
        }
        Sleep(30);
    }
}

// ---------------------------------------------------------------------
// 界面2: 北京时间 (七段数码管时钟, 严格采用用户提供代码:
//          黑底白字、冒号每秒闪烁、BeginBatchDraw 防闪烁, 增加返回菜单)
// ---------------------------------------------------------------------
void RunClock()
{
    int sh = 150, gap = 45;

    while (g_view == VIEW_CLOCK)
    {
        BeginBatchDraw();   // 开启批量绘图，防闪烁
        cleardevice();

        time_t now = time(NULL);
        tm* t = localtime(&now); // 读取本地时间

        int h1 = t->tm_hour / 10, h2 = t->tm_hour % 10;
        int m1 = t->tm_min / 10, m2 = t->tm_min % 10;
        int s1 = t->tm_sec / 10, s2 = t->tm_sec % 10;
        int sec = t->tm_sec;    // 获取秒数，用于冒号闪烁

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

        DrawBackButton();

        EndBatchDraw();     // 一次性刷新画面

        // 检测鼠标: 点击右上角"返回菜单"
        ExMessage msg;
        while (peekmessage(&msg))
        {
            if (msg.message == WM_LBUTTONDOWN)
            {
                if (HitButton(msg.x, msg.y, BACK_BTN_L, BACK_BTN_T, BACK_BTN_R, BACK_BTN_B))
                    g_view = VIEW_MENU;
            }
        }
        Sleep(50);
    }
}

// ---------------------------------------------------------------------
// 模态密码输入框 (EasyX ExMessage: WM_CHAR 取字符/退格, WM_KEYDOWN 取 VK_RETURN/VK_ESCAPE)
//  - 深色遮罩覆盖全屏模拟半透明, 中央绘制提示 + 输入框(掩码 *)
//  - ShowAdminPwdBox: 校验 g_adminPwd, 错误累计 3 次锁定 180 秒
//  - ShowChangePwdBox: 回车后把新密码写回 g_adminPwd
// ---------------------------------------------------------------------
// 返回: 0=失败/取消/锁定, 1=普通管理密码, 2=root 密码
int ShowAdminPwdBox()
{
    wchar_t buf[64] = L"";
    int pos = 0;
    bool errShown = false;

    while (true)
    {
        // 若已锁定, 不弹框: 交回调用方显示锁定提示
        if (GetTickCount64() < g_lockUntil)
        {
            g_lockHint = true;
            g_lockHintUntil = GetTickCount() + 2000;
            return 0;
        }

        BeginBatchDraw();
        cleardevice();

        setfillcolor(RGB(15, 15, 30));
        solidrectangle(0, 0, WIN_W, WIN_H); // 遮罩

        const int boxL = (WIN_W - 460) / 2, boxT = (WIN_H - 200) / 2 - 20;
        const int boxR = boxL + 460, boxB = boxT + 100;
        DrawButton(L"", boxL, boxT, boxR, boxB, RGB(45, 45, 65), 24);

        settextstyle(22, 0, L"微软雅黑");
        settextcolor(WHITE);
        setbkmode(TRANSPARENT);
        RECT tipRc = { boxL - 40, boxT - 70, boxR + 40, boxT - 20 };
        drawtext(L"请输入管理密码，回车确认，Esc 取消", &tipRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        if (errShown)
        {
            settextstyle(18, 0, L"微软雅黑");
            settextcolor(RGB(255, 110, 110));
            RECT errRc = { boxL - 40, boxB + 6, boxR + 40, boxB + 46 };
            drawtext(L"密码错误，请重新输入", &errRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        wchar_t mask[128] = L"";
        for (int i = 0; i < pos; ++i) mask[i] = L'*';
        settextstyle(24, 0, L"微软雅黑");
        settextcolor(RGB(255, 220, 80));
        RECT inRc = { boxL + 20, boxT, boxR - 20, boxB };
        drawtext(mask, &inRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        EndBatchDraw();

        ExMessage msg;
        while (peekmessage(&msg))
        {
            if (msg.message == WM_CHAR)
            {
                if (msg.ch == 8) // 退格
                {
                    if (pos > 0) { buf[--pos] = L'\0'; }
                }
                else if (msg.ch >= 32 && pos < 63)
                {
                    buf[pos++] = (wchar_t)msg.ch;
                    buf[pos] = L'\0';
                }
            }
            else if (msg.message == WM_KEYDOWN)
            {
                if (msg.vkcode == VK_RETURN)
                {
                    // 分级: 2=root 密码, 1=普通管理密码
                    if (wcscmp(buf, g_rootPwd) == 0) return 2;
                    if (wcscmp(buf, g_adminPwd) == 0) return 1;

                    // 密码错误
                    buf[0] = L'\0'; pos = 0; errShown = true;
                    ++g_pwdErrCount;
                    if (g_pwdErrCount >= 3)
                    {
                        g_lockUntil = GetTickCount64() + 180000ULL; // 锁定 3 分钟
                        g_pwdErrCount = 0;
                        g_lockHint = true;
                        g_lockHintUntil = GetTickCount() + 2000;
                        return 0;
                    }
                }
                else if (msg.vkcode == VK_ESCAPE)
                {
                    return 0; // 取消
                }
            }
        }
        Sleep(30);
    }
}

bool ShowChangePwdBox()
{
    wchar_t buf[64] = L"";
    int pos = 0;
    bool errShown = false;

    while (true)
    {
        BeginBatchDraw();
        cleardevice();

        setfillcolor(RGB(15, 15, 30));
        solidrectangle(0, 0, WIN_W, WIN_H); // 遮罩

        const int boxL = (WIN_W - 460) / 2, boxT = (WIN_H - 200) / 2 - 20;
        const int boxR = boxL + 460, boxB = boxT + 100;
        DrawButton(L"", boxL, boxT, boxR, boxB, RGB(45, 45, 65), 24);

        settextstyle(22, 0, L"微软雅黑");
        settextcolor(WHITE);
        setbkmode(TRANSPARENT);
        RECT tipRc = { boxL - 40, boxT - 70, boxR + 40, boxT - 20 };
        drawtext(L"请输入新密码（回车确认，Esc 取消）", &tipRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        if (errShown)
        {
            settextstyle(18, 0, L"微软雅黑");
            settextcolor(RGB(255, 110, 110));
            RECT errRc = { boxL - 40, boxB + 6, boxR + 40, boxB + 46 };
            drawtext(L"新密码不能为空", &errRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        wchar_t mask[128] = L"";
        for (int i = 0; i < pos; ++i) mask[i] = L'*';
        settextstyle(24, 0, L"微软雅黑");
        settextcolor(RGB(255, 220, 80));
        RECT inRc = { boxL + 20, boxT, boxR - 20, boxB };
        drawtext(mask, &inRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        EndBatchDraw();

        ExMessage msg;
        while (peekmessage(&msg))
        {
            if (msg.message == WM_CHAR)
            {
                if (msg.ch == 8) // 退格
                {
                    if (pos > 0) { buf[--pos] = L'\0'; }
                }
                else if (msg.ch >= 32 && pos < 63)
                {
                    buf[pos++] = (wchar_t)msg.ch;
                    buf[pos] = L'\0';
                }
            }
            else if (msg.message == WM_KEYDOWN)
            {
                if (msg.vkcode == VK_RETURN)
                {
                    if (pos == 0) { errShown = true; break; } // 不允许空密码
                    wcscpy_s(g_adminPwd, 64, buf);            // 写回新密码
                    SaveConfig();                              // 立即保存到配置文件
                    return true;
                }
                else if (msg.vkcode == VK_ESCAPE)
                {
                    return false; // 取消
                }
            }
        }
        Sleep(30);
    }
}

// ---------------------------------------------------------------------
// 界面3: 抽奖概率设置 (运行时直接调整 g_weights 权重, 即时生效)
// ---------------------------------------------------------------------
void RunProb()
{
    static int probTab = 0; // 0=奖励大转盘, 1=痛苦大转盘 (两个转盘概率独立)

    // 布局: 8 行, 每行 奖项名 | 当前权重 | [−] | [+], 整体居中于 1240x640 窗口
    const int rowH  = 40;
    const int rowTop = 175; // 顶部让位给 tab 切换按钮
    const int nameL  = 320, nameR = 560;   // 奖项名
    const int wgtL   = 580, wgtR = 680;    // 当前权重数字
    const int minusL = 720, minusR = 780;  // [−] 按钮
    const int plusL  = 800, plusR = 860;   // [+] 按钮
    // 顶部 tab 切换按钮(原副说明区域): 奖励 / 痛苦, 当前选中高亮
    const int TAB_L1 = 385, TAB_R1 = 605, TAB_L2 = 635, TAB_R2 = 855;
    const int TAB_T  = 118, TAB_B = 158;
    // 修改密码按钮(8 行下方居中, 不超 1240x640)
    const int CHG_PWD_L = 500, CHG_PWD_R = 740;
    const int CHG_PWD_T = 528, CHG_PWD_B = 568;
    // root 高级设置按钮(仅 root 登录时显示, 修改密码右侧)
    const int ADV_SET_L = 760, ADV_SET_R = 1000;

    while (g_view == VIEW_PROB)
    {
        // 当前 tab 对应的奖项/权重数组(每次循环重新取, tab 切换即时生效)
        const wchar_t* const* rowNames = (probTab == 1) ? g_slicesPain : g_slices;
        int* weights = (probTab == 1) ? g_weightsPain : g_weights;

        BeginBatchDraw();
        cleardevice();

        // 标题(随 tab 显示)
        settextstyle(42, 0, L"微软雅黑");
        settextcolor(WHITE);
        setbkmode(TRANSPARENT);
        RECT titleRc = { 0, 45, WIN_W, 110 };
        drawtext(probTab == 1 ? L"痛苦大转盘概率设置" : L"奖励大转盘概率设置",
                 &titleRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // tab 切换按钮: 当前选中高亮
        DrawButton(L"奖励大转盘", TAB_L1, TAB_T, TAB_R1, TAB_B,
                   probTab == 0 ? RGB(60, 120, 220) : RGB(70, 70, 90), 22, true);
        DrawButton(L"痛苦大转盘", TAB_L2, TAB_T, TAB_R2, TAB_B,
                   probTab == 1 ? RGB(220, 120, 60) : RGB(70, 70, 90), 22, true);

        // 8 行奖项: 奖项名 + 当前权重 + [−] / [+] (按当前 tab 数组)
        for (int i = 0; i < WHEEL_SLICES; ++i)
        {
            int t = rowTop + i * (rowH + 3);
            int b = t + rowH;

            SetBoldFont(24);
            settextcolor(WHITE);
            RECT nameRc = { nameL, t, nameR, b };
            drawtext(rowNames[i], &nameRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            settextcolor(RGB(255, 220, 80));
            wchar_t wbuf[16];
            wsprintf(wbuf, L"%d", weights[i]);
            RECT wgtRc = { wgtL, t, wgtR, b };
            drawtext(wbuf, &wgtRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            DrawButton(L"−", minusL, t, minusR, b, RGB(70, 70, 90), 24, true);
            DrawButton(L"+", plusL, t, plusR, b, RGB(60, 120, 220), 24, true);
        }

        // 修改密码按钮(8 行下方居中)
        DrawButton(L"修改密码", CHG_PWD_L, CHG_PWD_T, CHG_PWD_R, CHG_PWD_B, RGB(150, 90, 60), 22, true);

        // root 高级设置按钮(仅 root 登录时显示, 位于修改密码右侧)
        if (g_loginLevel == 2)
            DrawButton(L"高级设置", ADV_SET_L, CHG_PWD_T, ADV_SET_R, CHG_PWD_B, RGB(60, 120, 220), 22, true);

        // "密码已更新"提示(改密码成功后显示 ≥2 秒)
        if (g_pwdOkHint && GetTickCount() < g_pwdOkHintUntil)
        {
            settextstyle(20, 0, L"微软雅黑");
            settextcolor(RGB(120, 230, 130));
            setbkmode(TRANSPARENT);
            RECT okRc = { 0, CHG_PWD_B + 8, WIN_W, CHG_PWD_B + 56 };
            drawtext(L"密码已更新", &okRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        DrawBackButton();

        EndBatchDraw();

        // 检测鼠标: 返回菜单 / tab 切换 / 调整权重 (0~100, 即时写回)
        ExMessage msg;
        while (peekmessage(&msg))
        {
            if (msg.message == WM_LBUTTONDOWN)
            {
                if (HitButton(msg.x, msg.y, BACK_BTN_L, BACK_BTN_T, BACK_BTN_R, BACK_BTN_B))
                {
                    g_view = VIEW_MENU;
                    continue;
                }
                // tab 切换编辑对象
                if (HitButton(msg.x, msg.y, TAB_L1, TAB_T, TAB_R1, TAB_B))
                {
                    probTab = 0;
                    continue;
                }
                if (HitButton(msg.x, msg.y, TAB_L2, TAB_T, TAB_R2, TAB_B))
                {
                    probTab = 1;
                    continue;
                }
                // 修改密码按钮
                if (HitButton(msg.x, msg.y, CHG_PWD_L, CHG_PWD_T, CHG_PWD_R, CHG_PWD_B))
                {
                    if (ShowChangePwdBox())
                    {
                        g_pwdOkHint = true;
                        g_pwdOkHintUntil = GetTickCount() + 2000;
                    }
                    continue;
                }
                // root 高级设置按钮(仅 root 登录时响应)
                if (g_loginLevel == 2 && HitButton(msg.x, msg.y, ADV_SET_L, CHG_PWD_T, ADV_SET_R, CHG_PWD_B))
                {
                    g_view = VIEW_ROOT;
                    continue;
                }
                for (int i = 0; i < WHEEL_SLICES; ++i)
                {
                    int t = rowTop + i * (rowH + 3);
                    int b = t + rowH;
                    if (HitButton(msg.x, msg.y, minusL, t, minusR, b))
                    {
                        if (weights[i] > 0) { --weights[i]; SaveConfig(); }
                    }
                    else if (HitButton(msg.x, msg.y, plusL, t, plusR, b))
                    {
                        if (weights[i] < 100) { ++weights[i]; SaveConfig(); }
                    }
                }
            }
        }
        Sleep(30);
    }
}

// ---------------------------------------------------------------------
// Root 高级设置界面: 字体大小 / 文字颜色 / 连点3次必中作弊开关
// 仅当 g_loginLevel==2(root 密码登录)时可由概率设置界面进入
// 设置即时写回并 SaveConfig 持久化
// ---------------------------------------------------------------------
void RunRootSettings()
{
    // 三行设置项 + 两个返回按钮, 布局控制在 1240x640 内不超界
    const int rowH = 56;
    const int rowGap = 26;
    const int rowTop = 138;
    const int labelL = 360, labelR = 570;    // 行标签
    // 字体大小行: 当前值 + [−]/[+]
    const int valL = 580, valR = 680;
    const int minusL = 700, minusR = 750;
    const int plusL  = 770, plusR = 820;
    // 文字颜色行: 6 个预置色块
    const int swL0 = 580, swW = 52, swGap = 62, swH = 40;
    // 作弊开关行
    const int swBtnL = 580, swBtnR = 720;
    // 底部返回菜单按钮
    const int MENU_BTN_L = 500, MENU_BTN_R = 740;
    const int MENU_BTN_T = 470, MENU_BTN_B = 522;

    while (g_view == VIEW_ROOT)
    {
        BeginBatchDraw();
        cleardevice();

        setfillcolor(RGB(20, 20, 32));
        solidrectangle(0, 0, WIN_W, WIN_H);

        // 标题
        settextstyle(42, 0, L"微软雅黑");
        settextcolor(WHITE);
        setbkmode(TRANSPARENT);
        RECT titleRc = { 0, 40, WIN_W, 110 };
        drawtext(L"Root 高级设置", &titleRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // 行1: 字体大小 (当前值 + [−]/[+], 步进 2, 范围 10~40)
        int t1 = rowTop, b1 = t1 + rowH;
        SetBoldFont(24);
        settextcolor(WHITE);
        RECT lab1 = { labelL, t1, labelR, b1 };
        drawtext(L"字体大小", &lab1, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        settextcolor(RGB(255, 220, 80));
        wchar_t valBuf[16];
        wsprintf(valBuf, L"%d", g_fontSize);
        RECT val1 = { valL, t1, valR, b1 };
        drawtext(valBuf, &val1, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        DrawButton(L"−", minusL, t1, minusR, b1, RGB(70, 70, 90), 24, true);
        DrawButton(L"+", plusL, t1, plusR, b1, RGB(60, 120, 220), 24, true);

        // 行2: 文字颜色 (6 个预置色块, 选中高亮白边框)
        int t2 = t1 + rowH + rowGap, b2 = t2 + rowH;
        int swT = t2 + (rowH - swH) / 2;
        SetBoldFont(24);
        settextcolor(WHITE);
        RECT lab2 = { labelL, t2, labelR, b2 };
        drawtext(L"文字颜色", &lab2, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        for (int i = 0; i < 6; ++i)
        {
            int sl = swL0 + i * swGap, sr = sl + swW;
            setfillcolor(g_textColors[i]);
            setlinestyle(PS_SOLID, 3);
            setlinecolor((i == g_textColorIdx) ? WHITE : RGB(90, 90, 110)); // 选中高亮边框
            fillrectangle(sl, swT, sr, swT + swH);
        }

        // 行3: 连点3次必中作弊开关 (点击切换)
        int t3 = t2 + rowH + rowGap, b3 = t3 + rowH;
        SetBoldFont(24);
        settextcolor(WHITE);
        RECT lab3 = { labelL, t3, labelR, b3 };
        drawtext(L"连点3次必中", &lab3, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        DrawButton(g_cheatEnabled ? L"开" : L"关", swBtnL, t3, swBtnR, b3,
                   g_cheatEnabled ? RGB(70, 180, 100) : RGB(120, 60, 60), 24, true);

        // 底部返回菜单按钮
        DrawButton(L"返回菜单", MENU_BTN_L, MENU_BTN_T, MENU_BTN_R, MENU_BTN_B, RGB(70, 70, 90), 22, true);

        // 右上角返回概率设置按钮
        DrawButton(L"返回概率设置", BACK_BTN_L, BACK_BTN_T, BACK_BTN_R, BACK_BTN_B, RGB(90, 70, 150), 20, true);

        EndBatchDraw();

        // 鼠标: 返回概率设置 / 返回菜单 / 字体步进 / 选颜色 / 切作弊开关
        ExMessage msg;
        while (peekmessage(&msg))
        {
            if (msg.message == WM_LBUTTONDOWN)
            {
                if (HitButton(msg.x, msg.y, BACK_BTN_L, BACK_BTN_T, BACK_BTN_R, BACK_BTN_B))
                {
                    g_view = VIEW_PROB;
                    continue;
                }
                if (HitButton(msg.x, msg.y, MENU_BTN_L, MENU_BTN_T, MENU_BTN_R, MENU_BTN_B))
                {
                    g_view = VIEW_MENU;
                    continue;
                }
                // 行1: 字体大小步进 2 (范围 10~40)
                if (HitButton(msg.x, msg.y, minusL, t1, minusR, b1))
                {
                    if (g_fontSize > 10) { g_fontSize -= 2; SaveConfig(); }
                    continue;
                }
                if (HitButton(msg.x, msg.y, plusL, t1, plusR, b1))
                {
                    if (g_fontSize < 40) { g_fontSize += 2; SaveConfig(); }
                    continue;
                }
                // 行2: 点击色块选中颜色
                bool colorHandled = false;
                for (int i = 0; i < 6; ++i)
                {
                    int sl = swL0 + i * swGap, sr = sl + swW;
                    if (HitButton(msg.x, msg.y, sl, swT, sr, swT + swH))
                    {
                        g_textColorIdx = i;
                        SaveConfig();
                        colorHandled = true;
                        break;
                    }
                }
                if (colorHandled) continue;
                // 行3: 切换作弊开关
                if (HitButton(msg.x, msg.y, swBtnL, t3, swBtnR, b3))
                {
                    g_cheatEnabled = !g_cheatEnabled;
                    SaveConfig();
                    continue;
                }
            }
        }
        Sleep(30);
    }
}

// ---------------------------------------------------------------------
// 无随机数(不调用 rand/srand)的加权抽奖:
// 以高精度性能计数器 QueryPerformanceCounter(纳秒级)为主熵源,
// 全局抽奖计数器(乘黄金分割常数)作为附加扰动;
// 对总权重取模后按权重区间映射到对应扇区
// ---------------------------------------------------------------------
int DrawWeightedSlice()
{
    // 按当前转盘模式选择对应权重数组(奖励 / 痛苦独立概率)
    const int* weights = (g_wheelMode == WHEEL_PAIN) ? g_weightsPain : g_weights;

    ULONGLONG total = 0;
    for (int i = 0; i < WHEEL_SLICES; ++i)
        total += (weights[i] > 0 ? weights[i] : 0);
    if (total <= 0) return 0; // 权重全为 0 时退回扇区 0, 避免除零

    // 熵源: QPC 纳秒级计数为主(同毫秒内多次抽奖每次取值都不同),
    // 再与抽奖计数器(乘黄金分割常数)异或混合, 破坏低位规律,
    // 保证快速连点/同毫秒连续抽奖时结果不可预测
    LARGE_INTEGER pc;
    QueryPerformanceCounter(&pc);
    ULONGLONG entropy = ((ULONGLONG)pc.QuadPart ^ (g_drawCounter * 2654435761ULL));
    ULONGLONG r = entropy % total;

    ULONGLONG acc = 0;
    for (int i = 0; i < WHEEL_SLICES; ++i)
    {
        acc += (weights[i] > 0 ? weights[i] : 0);
        if (r < acc) return i;
    }
    return WHEEL_SLICES - 1;
}

// ---------------------------------------------------------------------
// 界面3: 大转盘 (8 个奖项扇区 + 开始/停止按钮 + 顶部固定指针)
//         绘制改用 Win32 GDI (GetImageHDC 取 HDC 后使用
//         BeginPath/FillPath、Arc、Polygon、Ellipse、DrawTextW 等接口)
//         命中公式与初始角度保持 fmod(90-g_wheelAngle,360)/45、67.5°
// ---------------------------------------------------------------------
void RunWheel()
{
    while (g_view == VIEW_WHEEL)
    {
        int cx = WIN_W / 2;
        int radius = (int)((WIN_H < WIN_W ? WIN_H : WIN_W) * 0.36);
        int cy = (int)(WIN_H * 0.44);

        BeginBatchDraw();
        HDC hdc = GetImageHDC(); // 获取 EasyX 绘图缓冲对应的 GDI 设备上下文

        // 背景 (深灰/黑)
        RECT rcAll = { 0, 0, WIN_W, WIN_H };
        HBRUSH hBg = CreateSolidBrush(RGB(30, 30, 40));
        FillRect(hdc, &rcAll, hBg);
        DeleteObject(hBg);

        // 扇区: GDI BeginPath/FillPath 填充扇形, 不画轮廓(无白描边)
        double startDeg = g_wheelAngle;
        for (int i = 0; i < WHEEL_SLICES; ++i)
        {
            double a0 = (startDeg + i * WHEEL_SLICE_ANG) * 3.141592653589793 / 180.0;
            double a1 = (startDeg + (i + 1) * WHEEL_SLICE_ANG) * 3.141592653589793 / 180.0;
            int x0 = cx + (int)(radius * cos(a0));
            int y0 = cy - (int)(radius * sin(a0));
            int x1 = cx + (int)(radius * cos(a1));
            int y1 = cy - (int)(radius * sin(a1));

            HBRUSH hBr = CreateSolidBrush(g_sliceColors[i]);
            HGDIOBJ hOld = SelectObject(hdc, hBr);
            BeginPath(hdc);
            MoveToEx(hdc, cx, cy, NULL);
            LineTo(hdc, x0, y0);
            Arc(hdc, cx - radius, cy - radius, cx + radius, cy + radius, x0, y0, x1, y1);
            LineTo(hdc, x1, y1);
            CloseFigure(hdc);
            EndPath(hdc);
            FillPath(hdc); // 仅填充, 无描边
            SelectObject(hdc, hOld);
            DeleteObject(hBr);

            // 扇区文字 (沿中线, 加粗; 字号/颜色由 root 高级设置控制)
            double am = (a0 + a1) / 2.0;
            int tx = cx + (int)(radius * 0.62 * cos(am));
            int ty = cy - (int)(radius * 0.62 * sin(am));
            HFONT hF = CreateFont(g_fontSize, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                  CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                                  DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
            HGDIOBJ hFOld = SelectObject(hdc, hF);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, g_textColors[g_textColorIdx]);
            // 文字区域随字号适当加宽: 水平 tx±(80+字号*2), 垂直随字号半高微调, 避免重叠/裁剪/越界
            int halfW = 80 + g_fontSize * 2;
            int halfH = g_fontSize / 2 + 6;
            RECT tr = { tx - halfW, ty - halfH, tx + halfW, ty + halfH };
            const wchar_t* sliceName = (g_wheelMode == WHEEL_PAIN) ? g_slicesPain[i] : g_slices[i];
            DrawTextW(hdc, sliceName, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, hFOld);
            DeleteObject(hF);
        }

        // 指针: 红色倒三角, 固定顶部正中 (GDI Polygon)
        HPEN   hPtrPen = CreatePen(PS_SOLID, 1, RGB(255, 40, 40));
        HBRUSH hPtrBr  = CreateSolidBrush(RGB(255, 40, 40));
        HGDIOBJ hOldPen = SelectObject(hdc, hPtrPen);
        HGDIOBJ hOldBr  = SelectObject(hdc, hPtrBr);
        POINT ptr[3] = {
            { cx,        cy - radius - 8 },
            { cx - 12,   cy - radius + 30 },
            { cx + 12,   cy - radius + 30 }
        };
        Polygon(hdc, ptr, 3);
        SelectObject(hdc, hOldBr);
        SelectObject(hdc, hOldPen);
        DeleteObject(hPtrBr);
        DeleteObject(hPtrPen);

        // 圆心: 白色实心圆, 无描边 (GDI Ellipse + NULL_PEN)
        HBRUSH hHub = CreateSolidBrush(RGB(255, 255, 255));
        HGDIOBJ hHubOld = SelectObject(hdc, hHub);
        HGDIOBJ hNullPen = SelectObject(hdc, GetStockObject(NULL_PEN));
        Ellipse(hdc, cx - 20, cy - 20, cx + 20, cy + 20);
        SelectObject(hdc, hNullPen);
        SelectObject(hdc, hHubOld);
        DeleteObject(hHub);

        // 开始/停止按钮: 蓝色矩形 + 白色加粗文字
        int btnT = (int)(WIN_H * 0.82), btnB = btnT + 44;
        RECT brc = { cx - 60, btnT, cx + 60, btnB };
        HBRUSH hBtn = CreateSolidBrush(RGB(60, 120, 220));
        FillRect(hdc, &brc, hBtn);
        DeleteObject(hBtn);
        {
            HFONT hBF = CreateFont(22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                   CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                                   DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
            HGDIOBJ hBOld = SelectObject(hdc, hBF);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(255, 255, 255));
            const wchar_t* btnText = g_spinning ? L"旋转中…" : L"开始";
            DrawTextW(hdc, btnText, -1, &brc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, hBOld);
            DeleteObject(hBF);
        }

        // 结果文字: 黄色带黑色阴影 (顶部居中)
        if (!g_spinning && g_wheelSpeed == 0.0)
        {
            // 指针固定在正上方(数学角90°)，命中扇区 = (90° - 转盘角度) 所在扇区
            double angleAtTop = fmod(90.0 - g_wheelAngle, 360.0);
            if (angleAtTop < 0) angleAtTop += 360.0;
            int idx = (int)(angleAtTop / WHEEL_SLICE_ANG) % WHEEL_SLICES;
            wchar_t buf[128];
            const wchar_t* resName = (g_wheelMode == WHEEL_PAIN) ? g_slicesPain[idx] : g_slices[idx];
            wsprintfW(buf, L"恭喜你抽到：%s", resName);
            HFONT hRF = CreateFont(26, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                   CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                                   DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
            HGDIOBJ hROld = SelectObject(hdc, hRF);
            SetBkMode(hdc, TRANSPARENT);
            RECT shd = { 2, 22, WIN_W + 2, 62 };
            RECT mrc = { 0, 20, WIN_W, 60 };
            SetTextColor(hdc, RGB(0, 0, 0));         // 阴影
            DrawTextW(hdc, buf, -1, &shd, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SetTextColor(hdc, RGB(255, 220, 80));   // 主文字
            DrawTextW(hdc, buf, -1, &mrc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, hROld);
            DeleteObject(hRF);
        }

        // 返回菜单按钮 (右上角, GDI 绘制)
        {
            RECT brc2 = { BACK_BTN_L, BACK_BTN_T, BACK_BTN_R, BACK_BTN_B };
            HBRUSH hBB = CreateSolidBrush(RGB(70, 70, 90));
            FillRect(hdc, &brc2, hBB);
            DeleteObject(hBB);
            HFONT hBF = CreateFont(20, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                   CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                                   DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
            HGDIOBJ hBOld = SelectObject(hdc, hBF);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(255, 255, 255));
            DrawTextW(hdc, L"返回菜单", -1, &brc2, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, hBOld);
            DeleteObject(hBF);
        }

        // 锁定提示: 连点触发后显示"密码已锁定, 剩余xx秒"(≥2 秒, 按钮下方)
        if (g_lockHint && GetTickCount() < g_lockHintUntil)
        {
            DWORD remainSec = (g_lockUntil > GetTickCount64())
                              ? (DWORD)((g_lockUntil - GetTickCount64()) / 1000) : 0;
            wchar_t lockBuf[128];
            wsprintfW(lockBuf, L"密码已锁定，剩余 %u 秒", remainSec);
            HFONT hLF = CreateFont(22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                   CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                                   DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
            HGDIOBJ hLOld = SelectObject(hdc, hLF);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(255, 110, 110));
            RECT lockRc = { 0, WIN_H - 64, WIN_W, WIN_H - 16 };
            DrawTextW(hdc, lockBuf, -1, &lockRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, hLOld);
            DeleteObject(hLF);
        }

        EndBatchDraw();

        // 鼠标: 开始/停止 与 返回菜单
        ExMessage msg;
        while (peekmessage(&msg))
        {
            if (msg.message == WM_LBUTTONDOWN)
            {
                if (HitButton(msg.x, msg.y, cx - 60, btnT, cx + 60, btnB))
                {
                    // 隐藏管理入口: 连点 5 次(与上次间隔 ≤600ms)弹出管理密码框
                    // 奖励转盘快速连点 3 次(间隔 ≤600ms)必中一等奖(免死金牌)
                    bool openedAdmin = false; // 本次点击是否触发了管理密码框(取消后不额外启动旋转)
                    bool forcedJackpot = false; // 本次点击是否触发了必中一等奖
                    DWORD now = GetTickCount();
                    g_clickCount = (now - g_lastClickT <= 600) ? g_clickCount + 1 : 1;
                    g_lastClickT = now;

                    // a) 计数==3: 按当前模式强制必中目标扇区(仅当 root 高级设置中作弊开关开启)
                    //    奖励转盘 -> idx=1 免作业牌; 痛苦转盘 -> idx=0 谢谢参与(第 1 项);
                    //    计数不清零, 继续累加保证连点 5 下仍能触发密码框
                    if (g_clickCount == 3 && g_cheatEnabled)
                    {
                        int jackpotIdx = (g_wheelMode == WHEEL_PAIN) ? 0 : 1;
                        forcedJackpot = true;

                        // 目标停止角 = 目标扇区中央(命中公式 fmod(90-angle,360)/45)
                        g_targetAngle = fmod(90.0 - (jackpotIdx * WHEEL_SLICE_ANG + WHEEL_SLICE_ANG / 2.0), 360.0);
                        if (g_targetAngle < 0) g_targetAngle += 360.0;

                        // 由当前角度正向计算到达目标的总位移 (至少 3 整圈)
                        double cur = fmod(g_wheelAngle, 360.0);
                        if (cur < 0) cur += 360.0;
                        double delta = g_targetAngle - cur;
                        if (delta < 0) delta += 360.0;
                        g_remainDeg = delta + 360.0 * 3;

                        // v0 = sqrt(2 * 减速度 * 总位移): 未旋转时直接启动旋转;
                        // 若正在旋转则重设速度中途改写目标, 使转盘改停在首扇区中央
                        g_wheelSpeed = sqrt(2.0 * SPIN_DECEL * g_remainDeg);
                        g_spinning = true;
                    }

                    // b) 计数>=5: 弹出管理密码框(含锁定判定), 触发后计数清零
                    if (g_clickCount >= 5)
                    {
                        g_clickCount = 0;
                        if (GetTickCount64() < g_lockUntil)
                        {
                            // 锁定中: 不弹密码框, 显示"密码已锁定, 剩余xx秒"提示(≥2 秒)
                            g_lockHint = true;
                            g_lockHintUntil = GetTickCount() + 2000;
                            openedAdmin = true;
                        }
                        else
                        {
                            openedAdmin = true;
                            int pwdLevel = ShowAdminPwdBox(); // 0=失败/取消, 1=普通, 2=root
                            if (pwdLevel > 0) // 密码正确进入概率设置, 取消/锁定则留在转盘
                            {
                                g_loginLevel = pwdLevel; // 记录登录级别(1=普通管理密码, 2=root 密码)
                                g_view = VIEW_PROB;
                                continue;
                            }
                        }
                    }

                    // c) 其它计数(1/2/4 等)且未旋转: 正常按权重抽取启动旋转
                    if (!g_spinning && !openedAdmin && !forcedJackpot)
                    {
                        // 点击开始: 先按权重抽取目标扇区, 再动态计算初速, 使指针精确停在扇区中央
                        int idx = DrawWeightedSlice();
                        g_drawCounter++; // 全局抽奖计数器自增, 作为熵源的一部分

                        // 指针固定正上方(数学角90°), 目标停止角需满足命中公式:
                        // fmod(90.0 - g_wheelAngle, 360.0) == idx*45 + 22.5 (扇区中央)
                        g_targetAngle = fmod(90.0 - (idx * WHEEL_SLICE_ANG + WHEEL_SLICE_ANG / 2.0), 360.0);
                        if (g_targetAngle < 0) g_targetAngle += 360.0;

                        // 由当前角度正向计算到达目标的总位移 (至少 3 整圈)
                        double cur = fmod(g_wheelAngle, 360.0);
                        if (cur < 0) cur += 360.0;
                        double delta = g_targetAngle - cur;
                        if (delta < 0) delta += 360.0;
                        g_remainDeg = delta + 360.0 * 3;

                        // v0 = sqrt(2 * 减速度 * 总位移), 配合现有减速动画, 停止时正好转完总位移
                        g_wheelSpeed = sqrt(2.0 * SPIN_DECEL * g_remainDeg);
                        g_spinning = true;
                    }
                    // 旋转中点击不再停止(按需求已取消停止键)
                }
                if (HitButton(msg.x, msg.y, BACK_BTN_L, BACK_BTN_T, BACK_BTN_R, BACK_BTN_B))
                    g_view = VIEW_MENU;
            }
        }

        // 旋转动画
        if (g_spinning)
        {
            const double dt = 0.016; // 秒
            g_wheelSpeed -= SPIN_DECEL * dt;
            if (g_wheelSpeed <= 0) { g_wheelSpeed = 0; g_spinning = false; }
            g_wheelAngle += g_wheelSpeed * dt;
            while (g_wheelAngle >= 360.0) g_wheelAngle -= 360.0;
        }
        Sleep(16);
    }
}

// ---------------------------------------------------------------------
// 入口 (int main, 适配控制台项目)
// ---------------------------------------------------------------------
int main()
{
    initgraph(WIN_W, WIN_H);
    setbkcolor(BLACK);
    LoadConfig(); // 启动加载配置文件(权重/密码); 文件缺失或解析失败时静默保持默认值

    g_view = VIEW_BOOT; // 启动引导界面: 甜菜OS v2.0.0，输入密码 dwdnb666 进入主程序

    // 将窗口移动到屏幕中央，避免超出屏幕边界
    {
        HWND hwnd = GetHWnd();
        int sw = GetSystemMetrics(SM_CXSCREEN);
        int sh = GetSystemMetrics(SM_CYSCREEN);
        SetWindowPos(hwnd, HWND_TOP, (sw - WIN_W) / 2, (sh - WIN_H) / 2, 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER);
    }

    while (true)
    {
        if      (g_view == VIEW_MENU)         RunMenu();
        else if (g_view == VIEW_BOOT)         RunBoot();
        else if (g_view == VIEW_WHEEL_SELECT) RunWheelSelect();
        else if (g_view == VIEW_WHEEL)        RunWheel();
        else if (g_view == VIEW_CLOCK)        RunClock();
        else if (g_view == VIEW_PROB)         RunProb();
        else if (g_view == VIEW_ROOT)         RunRootSettings();
        else break;
    }

    SaveConfig(); // 退出前兜底保存, 确保最新权重与密码不丢失
    closegraph();
    return 0;
}
