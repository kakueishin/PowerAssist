/*
 * TimedShutdownGUI v2 - 玻璃拟态(Glassmorphism)界面  2026-12-21
 * 参照毛玻璃风格参考图：淡紫渐变底 + 半透明圆角胶囊按钮 + 蓝色渐变主按钮
 * 交互：点击时间胶囊上半/下半 ±1，或悬停滚轮调节；拖动顶部空白处移动窗口
 * 编译:
 *   windres res.rc -O coff -o res.o
 *   gcc -O2 -Wall -mwindows -o TimedShutdownGUI_v2.exe TimedShutdownGUI_v2.c res.o -lgdiplus
 */
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <powrprof.h>
#include <gdiplus.h>
#include <stdio.h>
#include <time.h>

using namespace Gdiplus;   /* MinGW 下 gdiplus.h 为 C++ 头，本文件按 .c 命名但以 C++ 编译 */

/* ---------- 布局常量 ---------- */
#define WIN_W 400
#define WIN_H 600

static const RECT RC_CLOSE = {356, 16, 384, 44};
static const RECT RC_LANG  = {318, 16, 346, 44};   /* 语言切换按钮（关闭按钮左侧） */
static const RECT RC_HOUR  = {58, 110, 174, 226};
static const RECT RC_MIN   = {226, 110, 342, 226};
static const RECT RC_SET   = {48, 262, 352, 314};
static const RECT RC_CANCEL= {48, 328, 352, 380};
static const RECT RC_NOW   = {48, 394, 352, 446};
static const RECT RC_SLEEP = {48, 460, 194, 506};
static const RECT RC_LOCK  = {206, 460, 352, 506};

/* 命中区编号 */
enum { H_NONE, H_CLOSE, H_LANG, H_HOUR, H_MIN, H_SET, H_CANCEL, H_NOW, H_SLEEP, H_LOCK };

/* ---------- 全局状态 ---------- */
static int g_hour = 23, g_min = 30;
static int g_custom = 0;             /* 是否已手动设定时间：0=跟随系统时间 1=锁定设定值 */
static int g_scheduled = 0;          /* 是否已设定关机任务 */
static time_t g_target = 0;          /* 目标关机时间戳 */
static int g_lang = 0;                 /* 界面语言：0=中文 1=English */
static const wchar_t* T(const wchar_t* zh, const wchar_t* en) { return g_lang ? en : zh; }
static int g_hover = H_NONE;
static int g_focus = 0;              /* 0=无, 1=小时, 2=分钟（键盘输入焦点） */
static int g_caret = 0;              /* 光标闪烁 */
static wchar_t g_edit[8] = L"";      /* 正在输入的数字串 */
static wchar_t g_status[256] = L"";
static ULONG_PTR g_gdip;

/* ---------- 小工具 ---------- */
static BOOL in_rect(int x, int y, const RECT *r) {
    return x >= r->left && x < r->right && y >= r->top && y < r->bottom;
}
static ARGB rgb(BYTE a, BYTE r, BYTE g, BYTE b) {
    return ((ARGB)a << 24) | ((ARGB)r << 16) | ((ARGB)g << 8) | b;
}

static void path_round(GraphicsPath *p, float x, float y, float w, float h, float r) {
    float d = r * 2;
    p->AddArc(x, y, d, d, 180, 90);
    p->AddArc(x + w - d, y, d, d, 270, 90);
    p->AddArc(x + w - d, y + h - d, d, d, 0, 90);
    p->AddArc(x, y + h - d, d, d, 90, 90);
    p->CloseFigure();
}

static void fill_round(Graphics *g, float x, float y, float w, float h, float r, ARGB c) {
    GraphicsPath p; path_round(&p, x, y, w, h, r);
    SolidBrush b{Color(c)};
    g->FillPath(&b, &p);
}
static void stroke_round(Graphics *g, float x, float y, float w, float h, float r, ARGB c, float width) {
    GraphicsPath p; path_round(&p, x, y, w, h, r);
    Pen pen(Color(c), width);
    g->DrawPath(&pen, &p);
}
static void shadow_round(Graphics *g, float x, float y, float w, float h, float r) {
    /* 4 层渐进投影，右下偏移模拟顶部光源；近层深而远层浅，立体感来源 */
    fill_round(g, x + 2, y + 4,  w, h, r, rgb(0x20, 0x48, 0x5C, 0xA8));
    fill_round(g, x + 3, y + 9,  w, h, r, rgb(0x16, 0x48, 0x5C, 0xA8));
    fill_round(g, x + 4, y + 16, w, h, r, rgb(0x0E, 0x48, 0x5C, 0xA8));
    fill_round(g, x + 5, y + 24, w, h, r, rgb(0x08, 0x48, 0x5C, 0xA8));
}

/* 未选中：磨砂毛玻璃（半透磨砂填充 + 弱高光 + 弱投影，平贴感） */
static void fill_round_glass(Graphics *g, float x, float y, float w, float h, float r,
                             BYTE a, bool hover) {
    GraphicsPath p; path_round(&p, x, y, w, h, r);
    /* 磨砂底：更通透（不加高亮，纯磨砂） */
    LinearGradientBrush gb(RectF(x, y, w, h),
                           Color(0x28, 0xFF, 0xFF, 0xFF), Color(0x14, 0xE8, 0xEC, 0xF8),
                           LinearGradientModeVertical);
    g->FillPath(&gb, &p);

    /* 底部内暗边（很淡，不加高亮反光带） */
    GraphicsPath bottom; path_round(&bottom, x + 4, y + h * 0.70f, w - 8, h * 0.28f, r * 0.6f);
    LinearGradientBrush bb(RectF(x, y + h * 0.70f, w, y + h),
                           Color(0x00, 0x5A, 0x68, 0xB0), Color(0x18, 0x5A, 0x68, 0xB0),
                           LinearGradientModeVertical);
    g->FillPath(&bb, &bottom);

    stroke_round(g, x, y, w, h, r, rgb(0xA0, 0xFF, 0xFF, 0xFF), 1.2f);
}

/* 选中（v3 水滴高亮）：内侧左上亮、右下暗 + 左上高光点，通透蓝玻璃 */
static void water_volume_active(Graphics *g, GraphicsPath *p, float x, float y, float w, float h) {
    /* 接触阴影：加强浮起突出感 */
    fill_round(g, x + 2, y + 9, w, h, h / 2, rgb(0x34, 0x3C, 0x60, 0xC0));
    /* 背色加深：更深的通透蓝 */
    SolidBrush base(Color(0x90, 0x4A, 0x86, 0xEC));
    g->FillPath(&base, p);
    g->SetClip(p);
    /* 左上内高光（左上亮 → 右下递减） */
    LinearGradientBrush hi(RectF(x, y, w, h),
                           Color(0x8C, 0xFF, 0xFF, 0xFF), Color(0x00, 0xFF, 0xFF, 0xFF),
                           LinearGradientModeForwardDiagonal);
    g->FillRectangle(&hi, x, y, w, h);
    /* 右下内阴影（左上透明 → 右下暗） */
    LinearGradientBrush dk(RectF(x, y, w, h),
                           Color(0x00, 0x40, 0x58, 0xA0), Color(0x3C, 0x40, 0x58, 0xA0),
                           LinearGradientModeForwardDiagonal);
    g->FillRectangle(&dk, x, y, w, h);
    g->ResetClip();
    /* 左上主/次两个高光点 */
    SolidBrush dot(Color(0xB4, 0xFF, 0xFF, 0xFF));
    g->FillEllipse(&dot, x + w * 0.16f, y + h * 0.12f, w * 0.11f, h * 0.16f);
    SolidBrush dot2(Color(0x90, 0xFF, 0xFF, 0xFF));
    g->FillEllipse(&dot2, x + w * 0.30f, y + h * 0.34f, w * 0.07f, h * 0.10f);
}

static void fill_round_active(Graphics *g, float x, float y, float w, float h, float r) {
    GraphicsPath p; path_round(&p, x, y, w, h, r);
    water_volume_active(g, &p, x, y, w, h);
    stroke_round(g, x, y, w, h, r, rgb(0xC0, 0xFF, 0xFF, 0xFF), 1.2f);
}

/* （圆形图标底座已撤除，恢复原图标样式） */

/* （旧 fill_round_deep 已由 fill_round_active 取代：选中态 = 亮蓝渐变） */

/* 精确垂直居中：按文字实际测量高度定位，保证各按钮文字上下对齐 */
static void draw_text_centered(Graphics *g, Font *f, const wchar_t *s, float x, float y,
                               float w, float h, ARGB c) {
    RectF lr(0, 0, 1000, 1000), bb;
    StringFormat sf;
    g->MeasureString(s, -1, f, lr, &sf, &bb);
    RectF rc(x, y + (h - bb.Height) / 2.0f, w, bb.Height + 2);
    SolidBrush b{Color(c)};
    sf.SetAlignment(StringAlignmentCenter);
    g->DrawString(s, -1, f, rc, &sf, &b);
}

/* 悬停强调底函数已移除：当前方案悬停保持浅底、仅文字变白 */

static void draw_text(Graphics *g, Font *f, const wchar_t *s, float x, float y, float w, float h,
                      ARGB c, bool center = true, bool vcenter = true) {
    RectF rc(x, y, w, h);
    SolidBrush b{Color(c)};
    StringFormat sf;
    sf.SetAlignment(center ? StringAlignmentCenter : StringAlignmentNear);
    sf.SetLineAlignment(vcenter ? StringAlignmentCenter : StringAlignmentNear);
    g->DrawString(s, -1, f, rc, &sf, &b);
}

/* 持久化：把目标关机时间写到 exe 同目录 schedule.dat，启动时读取恢复 */
static void schedule_path(wchar_t *out) {
    GetModuleFileNameW(NULL, out, MAX_PATH);
    wchar_t *p = wcsrchr(out, L'\\'); if (p) *p = 0;
    wcscat_s(out, MAX_PATH, L"\\schedule.dat");
}
static void save_schedule(void) {
    wchar_t path[MAX_PATH]; schedule_path(path);
    FILE *f = _wfopen(path, L"wb");
    if (f) { fwrite(&g_target, sizeof(g_target), 1, f); fclose(f); }
}
static void clear_schedule_file(void) {
    wchar_t path[MAX_PATH]; schedule_path(path);
    DeleteFileW(path);
}
static void load_schedule(void) {
    wchar_t path[MAX_PATH]; schedule_path(path);
    FILE *f = _wfopen(path, L"rb");
    if (!f) return;
    time_t t = 0;
    if (fread(&t, sizeof(t), 1, f) == 1 && t > time(NULL)) {
        g_target = t; g_scheduled = 1; g_custom = 1;
        struct tm lt = *localtime(&t);
        g_hour = lt.tm_hour; g_min = lt.tm_min;
    }
    fclose(f);
    if (!g_scheduled) DeleteFileW(path);   /* 过期则清除 */
}

/* ---------- 业务逻辑（与 v1 相同） ---------- */
static void run_shutdown(const char *args) {
    char cmdline[256];
    snprintf(cmdline, sizeof(cmdline), "shutdown %s", args);
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    if (CreateProcessA("C:\\Windows\\System32\\shutdown.exe", cmdline,
                       NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
}

static void on_set(void) {
    time_t now = time(NULL);
    struct tm lt = *localtime(&now);
    lt.tm_hour = g_hour; lt.tm_min = g_min; lt.tm_sec = 0;
    time_t target = mktime(&lt);
    if (target <= now) target += 86400;

    long secs = (long)difftime(target, now);
    char args[128];
    snprintf(args, sizeof(args), "/s /t %ld /c \"Scheduled shutdown at %02d:%02d\"", secs, g_hour, g_min);
    run_shutdown(args);

    /* 持久化：记录目标时间，界面进入倒计时态 */
    g_target = target;
    g_scheduled = 1;
    save_schedule();

    swprintf(g_status, 256,
             g_lang ? L"Scheduled: %02d:%02d (in %ldh %ldm). Cancel anytime."
                    : L"已设置：%02d:%02d 关机（%ld小时%ld分后），可随时取消。",
             g_hour, g_min, secs / 3600, (secs % 3600) / 60);
}

static void on_sleep(void) {
    /* SetSuspendState 需要 SE_SHUTDOWN_NAME 特权 */
    HANDLE tok;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) {
        TOKEN_PRIVILEGES tp;
        LookupPrivilegeValue(NULL, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid);
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        AdjustTokenPrivileges(tok, FALSE, &tp, sizeof(tp), NULL, NULL);
        CloseHandle(tok);
    }
    SetSuspendState(FALSE, TRUE, FALSE);  /* FALSE=睡眠而非休眠 */
}

/* ---------- 绘制 ---------- */
static void paint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT cr; GetClientRect(hwnd, &cr);
    int W = cr.right, H = cr.bottom;

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, W, H);
    HBITMAP old = (HBITMAP)SelectObject(mem, bmp);

    Graphics g(mem);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);

    /* 背景：淡紫纵向渐变（加重） */
    {
        LinearGradientBrush bg(RectF(0, 0, (REAL)W, (REAL)H),
                               Color(0xFF, 0xEA, 0xEC, 0xF7), Color(0xFF, 0xCC, 0xD2, 0xE8),
                               LinearGradientModeVertical);
        g.FillRectangle(&bg, 0, 0, W, H);
    }
    /* 装饰性色团（更饱和，透出玻璃感） */
    {
        SolidBrush b1(Color(0x46, 0x8E, 0xBC, 0xFF));
        g.FillEllipse(&b1, -70, -70, 240, 240);
        SolidBrush b2(Color(0x42, 0xFF, 0xB4, 0xD4));
        g.FillEllipse(&b2, 250, 30, 220, 220);
        SolidBrush b3(Color(0x38, 0x7E, 0xE8, 0xC8));
        g.FillEllipse(&b3, 190, 400, 260, 260);
        SolidBrush b4(Color(0x30, 0xB0, 0x9A, 0xFF));
        g.FillEllipse(&b4, -60, 300, 190, 190);
    }

    FontFamily fam(L"Microsoft YaHei UI");
    Font fTitle(&fam, 20, FontStyleBold, UnitPixel);
    Font fSub(&fam, 12, FontStyleRegular, UnitPixel);
    Font fNum(&fam, 44, FontStyleBold, UnitPixel);
    Font fBtn(&fam, 15, FontStyleBold, UnitPixel);
    Font fSmall(&fam, 11, FontStyleRegular, UnitPixel);
    Font fArrow(&fam, 10, FontStyleRegular, UnitPixel);
    Font fStatus(&fam, 12, FontStyleRegular, UnitPixel);

    /* 标题 */
    draw_text(&g, &fTitle, T(L"电源辅助", L"Power Assist"), 0, 18, W, 30, rgb(0xFF, 0x3A, 0x3F, 0x55));
    draw_text(&g, &fSub, T(L"选择时间，到点自动关机（已过时间顺延到明天）", L"Pick a time to auto shut down (rolls to tomorrow)"), 0, 52, W, 20, rgb(0xFF, 0x8A, 0x90, 0xA6));

    /* 语言切换按钮（关闭按钮左侧）：中 ⇄ EN */
    {
        bool hv = g_hover == H_LANG;
        shadow_round(&g, RC_LANG.left, RC_LANG.top, 28, 28, 14);
        if (hv) fill_round_active(&g, (float)RC_LANG.left, (float)RC_LANG.top, 28, 28, 14);
        else    fill_round_glass(&g, (float)RC_LANG.left, (float)RC_LANG.top, 28, 28, 14, 0x66, false);
        draw_text(&g, &fSmall, g_lang ? L"中" : L"EN", (float)RC_LANG.left, (float)RC_LANG.top, 28, 28,
                  hv ? rgb(0xFF, 0xFF, 0xFF, 0xFF) : rgb(0xCC, 0x7A, 0x50, 0xD2));
    }

    /* 关闭按钮（毛玻璃小圆） */
    {
        bool hv = g_hover == H_CLOSE;
        shadow_round(&g, RC_CLOSE.left, RC_CLOSE.top, 28, 28, 14);
        if (hv) fill_round_active(&g, (float)RC_CLOSE.left, (float)RC_CLOSE.top, 28, 28, 14);
        else    fill_round_glass(&g, (float)RC_CLOSE.left, (float)RC_CLOSE.top, 28, 28, 14, 0x66, false);
        ARGB xc = hv ? rgb(0xFF, 0xFF, 0xFF, 0xFF) : rgb(0xCC, 0x7A, 0x50, 0xD2);
        draw_text_centered(&g, &fSmall, L"✕", (float)RC_CLOSE.left, (float)RC_CLOSE.top, 28, 28, xc);
    }

    /* 时间胶囊（时 / 分） */
    const RECT *pills[2] = { &RC_HOUR, &RC_MIN };
    const wchar_t *caps[2] = { L"Hour", L"Min" };
    const wchar_t *capsZh[2] = { L"小时", L"分钟" };
    int vals[2] = { g_hour, g_min };
    int hov[2] = { H_HOUR, H_MIN };
    for (int i = 0; i < 2; i++) {
        const RECT *r = pills[i];
        float x = (float)r->left, y = (float)r->top, w = (float)(r->right - r->left), h = (float)(r->bottom - r->top);
        bool hv = g_hover == hov[i];
        shadow_round(&g, x, y, w, h, 30);
        if (hv) fill_round_active(&g, x, y, w, h, 30);
        else    fill_round_glass(&g, x, y, w, h, 30, 0x62, false);

        ARGB ac = hv ? rgb(0xFF, 0xFF, 0xFF, 0xFF) : rgb(0xCC, 0x7A, 0x50, 0xD2);
        bool editing = (g_focus == i + 1);
        /* 编辑态：白色细框标识可输入 */
        if (editing) {
            stroke_round(&g, x + 3, y + 3, w - 6, h - 6, 30, rgb(0xFF, 0xFF, 0xFF, 0xFF), 1.5f);
        }
        draw_text(&g, &fArrow, L"▲", x, y + 4, w, 16, ac);
        draw_text(&g, &fArrow, L"▼", x, y + h - 20, w, 16, ac);
        wchar_t num[8]; swprintf(num, 8, L"%02d", vals[i]);
        /* 数字按实测字高垂直居中（44px 大字含字框空隙，原方案偏上） */
        {
            const wchar_t *show = editing && g_edit[0] ? g_edit : num;
            RectF lr(0, 0, 1000, 1000), nb;
            StringFormat nsf;
            g.MeasureString(show, -1, &fNum, lr, &nsf, &nb);
            float ny = y + (h - nb.Height) / 2.0f;
            StringFormat cs; cs.SetAlignment(StringAlignmentCenter);
            RectF rc(x, ny, w, nb.Height + 2);
            SolidBrush sh{Color(rgb(0x2E, 0x50, 0x60, 0xA0))};
            RectF rc2(x, ny + 2, w, nb.Height + 2);
            g.DrawString(show, -1, &fNum, rc2, &cs, &sh);
            SolidBrush nb2{Color(g_scheduled ? rgb(0xFF, 0xE8, 0x11, 0x23) : rgb(0xFF, 0x3A, 0x3F, 0x55))};
            g.DrawString(show, -1, &fNum, rc, &cs, &nb2);
            /* 编辑光标：数字下方的下划线（闪烁） */
            if (editing && g_caret) {
                Pen cp(Color(rgb(0xFF, 0x3A, 0x3F, 0x55)), 2.0f);
                float lx = x + (w - nb.Width) / 2.0f;
                g.DrawLine(&cp, lx, ny + nb.Height + 3, lx + nb.Width, ny + nb.Height + 3);
            }
        }
        draw_text(&g, &fSmall, g_lang ? caps[i] : capsZh[i], x, y + h + 4, w, 18, rgb(0xFF, 0x8A, 0x90, 0xA6));
    }
    draw_text(&g, &fNum, L":", 174, 110, 52, 116, rgb(0xFF, 0x6A, 0x72, 0x8C));

    /* 主按钮：蓝色渐变 */
    {
        bool hv = g_hover == H_SET;
        float bx = (float)RC_SET.left, by = (float)RC_SET.top;
        shadow_round(&g, bx, by, 304, 52, 26);
        /* 常态半透明紫字，悬停白字 + 亮蓝底（Start 样式）；图标带圆形底座 */
        if (hv) fill_round_active(&g, bx, by, 304, 52, 26);
        else    fill_round_glass(&g, bx, by, 304, 52, 26, 0x62, false);
        ARGB tc = hv ? rgb(0xFF, 0xFF, 0xFF, 0xFF) : rgb(0xCC, 0x7A, 0x50, 0xD2);
        /* ▶ 图标（原样式：颜色随选中态紫/白）+ 文字整体居中 */
        {
            RectF lr(0, 0, 1000, 1000), bb;
            StringFormat sf;
            const wchar_t *setTxt = T(L"确认设定", L"Confirm");
            g.MeasureString(setTxt, -1, &fBtn, lr, &sf, &bb);
            float gx = bx + (304.0f - (20.0f + 8.0f + bb.Width)) / 2.0f;
            SolidBrush ib{Color(tc)};
            PointF tri[3] = { PointF(gx + 3, by + 19), PointF(gx + 16, by + 26), PointF(gx + 3, by + 33) };
            g.FillPolygon(&ib, tri, 3);
            StringFormat tsf; tsf.SetAlignment(StringAlignmentNear);
            RectF trc(gx + 28, by + (52.0f - bb.Height) / 2.0f, bb.Width + 4, bb.Height + 2);
            if (hv) {
                SolidBrush sh{Color(rgb(0x50, 0x3C, 0x70, 0xD8))};
                RectF trc2(trc.X, trc.Y + 1, trc.Width, trc.Height);
                g.DrawString(setTxt, -1, &fBtn, trc2, &tsf, &sh);
            }
            SolidBrush tb{Color(tc)};
            g.DrawString(setTxt, -1, &fBtn, trc, &tsf, &tb);
        }
    }
    /* 次按钮：毛玻璃；取消/设定 常态半透明紫字，悬停白字 */
    struct { const RECT *r; int id; const wchar_t *t; const wchar_t *en; ARGB c; bool purpleRule; } subs[2] = {
        { &RC_CANCEL, H_CANCEL, L"取消设定", L"Cancel", 0, true },
        { &RC_NOW,    H_NOW,    L"立即关机", L"Shut Down",    rgb(0xFF, 0xE8, 0x11, 0x23), false },
    };
    for (int i = 0; i < 2; i++) {
        float x = (float)subs[i].r->left, y = (float)subs[i].r->top;
        bool hv = g_hover == subs[i].id;
        shadow_round(&g, x, y, 304, 52, 26);
        if (hv) fill_round_active(&g, x, y, 304, 52, 26);
        else    fill_round_glass(&g, x, y, 304, 52, 26, 0x62, false);
        ARGB tc = hv ? rgb(0xFF, 0xFF, 0xFF, 0xFF)
                     : (subs[i].purpleRule ? rgb(0xCC, 0x7A, 0x50, 0xD2) : subs[i].c);
        /* 图标+文字整体居中：按组宽(图标20+间距8+文字宽)计算起点 */
        const wchar_t *txt = g_lang ? subs[i].en : subs[i].t;
        RectF lr(0, 0, 304, 52), bb2;
        StringFormat msf;
        g.MeasureString(txt, -1, &fBtn, lr, &msf, &bb2);
        float gx = x + (304.0f - (20.0f + 8.0f + bb2.Width)) / 2.0f;
        float tx = gx + 28.0f;
        float ty = y + (52.0f - bb2.Height) / 2.0f;
        StringFormat tsf; tsf.SetAlignment(StringAlignmentNear);
        RectF trc(tx, ty, bb2.Width + 4, bb2.Height + 2);
        if (hv) {
            SolidBrush sh{Color(rgb(0x50, 0x3C, 0x70, 0xD8))};
            RectF trc2(tx, ty + 1, bb2.Width + 4, bb2.Height + 2);
            g.DrawString(txt, -1, &fBtn, trc2, &tsf, &sh);
        }
        SolidBrush tb{Color(tc)};
        g.DrawString(txt, -1, &fBtn, trc, &tsf, &tb);

        float cx = gx + 10.0f, cy = y + 26.0f;
        if (subs[i].id == H_CANCEL) {
            /* 实心方块（停止），颜色随选中态 */
            SolidBrush ib{Color(tc)};
            g.FillRectangle(&ib, (INT)(cx - 6), (INT)(cy - 6), 12, 12);
        } else {
            /* 电源图标：缺口朝上的弧 + 顶部竖线 */
            Pen ip(Color(tc), 2.2f);
            ip.SetStartCap(LineCapRound);
            ip.SetEndCap(LineCapRound);
            g.DrawArc(&ip, cx - 7.0f, cy - 6.0f, 14.0f, 14.0f, 300.0f, 300.0f);
            g.DrawLine(&ip, cx, cy - 9.0f, cx, cy - 2.0f);
        }
    }

    /* 睡眠 / 锁定：与上方按钮同一规则（常态紫、悬停白+深底），💤/🔒 用 emoji 字体 */
    FontFamily famEmoji(L"Segoe UI Emoji");
    Font fIcon(&famEmoji, 14, FontStyleRegular, UnitPixel);
    struct { const RECT *r; int id; const wchar_t *zh; const wchar_t *en; const wchar_t *icon; } acts[2] = {
        { &RC_SLEEP, H_SLEEP, L"睡眠", L"Sleep", L"\U0001F4A4" },   /* 💤 */
        { &RC_LOCK,  H_LOCK,  L"锁定", L"Lock", L"\U0001F512" },   /* 🔒 */
    };
    for (int i = 0; i < 2; i++) {
        float x = (float)acts[i].r->left, y = (float)acts[i].r->top;
        const wchar_t *atxt = g_lang ? acts[i].en : acts[i].zh;
        bool hv = g_hover == acts[i].id;
        shadow_round(&g, x, y, 146, 46, 23);
        if (hv) fill_round_active(&g, x, y, 146, 46, 23);
        else    fill_round_glass(&g, x, y, 146, 46, 23, 0x62, false);
        ARGB tc = hv ? rgb(0xFF, 0xFF, 0xFF, 0xFF) : rgb(0xCC, 0x7A, 0x50, 0xD2);
        RectF lr(0, 0, 146, 46), bb2;
        StringFormat msf;
        g.MeasureString(atxt, -1, &fBtn, lr, &msf, &bb2);
        SolidBrush ib{Color(tc)};
        StringFormat isf;
        isf.SetAlignment(StringAlignmentCenter);
        isf.SetLineAlignment(StringAlignmentCenter);

        if (acts[i].id == H_LOCK) {
            /* 🔒+文字整体居中（组宽 22+6+文字宽），图标原样式 */
            float gx = x + (146.0f - (22.0f + 6.0f + bb2.Width)) / 2.0f;
            StringFormat tsf; tsf.SetAlignment(StringAlignmentNear);
            RectF trc(gx + 28.0f, y + (46.0f - bb2.Height) / 2.0f, bb2.Width + 4, bb2.Height + 2);
            if (hv) {
                SolidBrush sh{Color(rgb(0x50, 0x3C, 0x70, 0xD8))};
                RectF trc2(trc.X, trc.Y + 1, trc.Width, trc.Height);
                g.DrawString(atxt, -1, &fBtn, trc2, &tsf, &sh);
            }
            g.DrawString(atxt, -1, &fBtn, trc, &tsf, &ib);
            RectF ir(gx, y + 12, 22, 22);
            g.DrawString(acts[i].icon, -1, &fIcon, ir, &isf, &ib);
        } else {
            /* 睡眠：💤+文字整体居中（组宽 22+6+文字宽） */
            float gx = x + (146.0f - (22.0f + 6.0f + bb2.Width)) / 2.0f;
            StringFormat tsf; tsf.SetAlignment(StringAlignmentNear);
            RectF trc(gx + 28.0f, y + (46.0f - bb2.Height) / 2.0f, bb2.Width + 4, bb2.Height + 2);
            if (hv) {
                SolidBrush sh{Color(rgb(0x50, 0x3C, 0x70, 0xD8))};
                RectF trc2(trc.X, trc.Y + 1, trc.Width, trc.Height);
                g.DrawString(atxt, -1, &fBtn, trc2, &tsf, &sh);
            }
            g.DrawString(atxt, -1, &fBtn, trc, &tsf, &ib);
            RectF ir(gx, y + 12, 22, 22);
            g.DrawString(acts[i].icon, -1, &fIcon, ir, &isf, &ib);
        }
    }

    /* 状态栏 */
    const wchar_t *st = g_status[0] ? g_status : T(L"未设置定时任务。", L"No schedule set.");
    draw_text(&g, &fStatus, st, 16, 520, W - 32, 60, rgb(0xFF, 0x8A, 0x90, 0xA6));

    BitBlt(hdc, 0, 0, W, H, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

/* ---------- 命中测试 ---------- */
static int hit_test(int x, int y) {
    if (in_rect(x, y, &RC_CLOSE)) return H_CLOSE;
    if (in_rect(x, y, &RC_LANG)) return H_LANG;
    if (in_rect(x, y, &RC_HOUR)) return H_HOUR;
    if (in_rect(x, y, &RC_MIN)) return H_MIN;
    if (in_rect(x, y, &RC_SET)) return H_SET;
    if (in_rect(x, y, &RC_CANCEL)) return H_CANCEL;
    if (in_rect(x, y, &RC_NOW)) return H_NOW;
    if (in_rect(x, y, &RC_SLEEP)) return H_SLEEP;
    if (in_rect(x, y, &RC_LOCK)) return H_LOCK;
    return H_NONE;
}

static void adjust_time(int x, int y) {
    g_custom = 1;   /* 用户开始调整，锁定为设定值 */
    if (in_rect(x, y, &RC_HOUR)) {
        int mid = (RC_HOUR.top + RC_HOUR.bottom) / 2;
        g_hour = (g_hour + (y < mid ? 25 : 23)) % 24;   /* 上半 +1，下半 -1 */
    } else if (in_rect(x, y, &RC_MIN)) {
        int mid = (RC_MIN.top + RC_MIN.bottom) / 2;
        g_min = (g_min + (y < mid ? 61 : 59)) % 60;
    }
}

/* 键盘直接输入：进入编辑态（清空串，光标闪烁） */
static void begin_edit(int which) {
    g_custom = 1;   /* 进入输入态，锁定为设定值 */
    g_focus = which;
    g_hover = (which == 1) ? H_HOUR : H_MIN;   /* 选中态跟随焦点 */
    g_edit[0] = 0;
    g_caret = 1;
}
static void commit_edit(void) {
    if (!g_focus) return;
    if (g_edit[0]) {
        int v = _wtoi(g_edit);
        int max = (g_focus == 1) ? 23 : 59;
        if (v > max) v = max;
        if (g_focus == 1) g_hour = v; else g_min = v;
    }
    g_focus = 0; g_edit[0] = 0;
    g_hover = H_NONE;   /* 焦点退出，选中态归位 */
}

/* ---------- 窗口过程 ---------- */
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT:
        paint(hwnd);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_NCHITTEST: {
        POINT pt = { LOWORD(lParam), HIWORD(lParam) };
        ScreenToClient(hwnd, &pt);
        if (in_rect(pt.x, pt.y, &RC_CLOSE)) return HTCLIENT;
        if (in_rect(pt.x, pt.y, &RC_LANG)) return HTCLIENT;   /* 语言按钮不进入拖动区 */
        if (pt.y < 100) return HTCAPTION;   /* 顶部可拖动 */
        return HTCLIENT;
    }
    case WM_LBUTTONDOWN: {
        int x = LOWORD(lParam), y = HIWORD(lParam);
        /* 焦点切换：点击非时间区则退出编辑，并把选中态转移到点击部位 */
        if (g_focus && !in_rect(x, y, &RC_HOUR) && !in_rect(x, y, &RC_MIN)) {
            commit_edit();
            g_hover = hit_test(x, y);
        }
        SetFocus(hwnd);
        switch (hit_test(x, y)) {
        case H_CLOSE: DestroyWindow(hwnd); return 0;
        case H_LANG:  g_lang = !g_lang; InvalidateRect(hwnd, NULL, FALSE); return 0;   /* 中 ⇄ EN */
        case H_HOUR:
        case H_MIN:   adjust_time(x, y); InvalidateRect(hwnd, NULL, FALSE); return 0;   /* 单击仅 ±1，不进输入态 */
        case H_SET:   on_set(); InvalidateRect(hwnd, NULL, FALSE); return 0;
        case H_CANCEL:
            run_shutdown("/a");
            g_scheduled = 0; g_custom = 0;   /* 取消后恢复系统时间显示 */
            clear_schedule_file();
            wcscpy_s(g_status, 256, g_lang ? L"Cancel sent. No effect if nothing was scheduled."
                                           : L"已发送取消指令。若原本没有定时任务则无效果。");
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case H_NOW:
            if (MessageBoxW(hwnd, T(L"5 秒后立即关机，确定？", L"Shut down in 5 seconds?"),
                            T(L"立即关机", L"Shut Down"),
                            MB_YESNO | MB_ICONWARNING | MB_TOPMOST) == IDYES) {
                run_shutdown("/s /t 5 /c \"Shutdown in 5 seconds\"");
                wcscpy_s(g_status, 256, g_lang ? L"Shutting down in 5s. Click Cancel to abort."
                                               : L"5 秒后关机。取消请点「取消设定」。");
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        case H_SLEEP:
            wcscpy_s(g_status, 256, g_lang ? L"Going to sleep..." : L"正在进入睡眠…");
            InvalidateRect(hwnd, NULL, FALSE);
            on_sleep();
            return 0;
        case H_LOCK:
            LockWorkStation();
            return 0;
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (g_focus) return 0;          /* 编辑态冻结选中，不随鼠标移动 */
        int x = LOWORD(lParam), y = HIWORD(lParam);
        int h = hit_test(x, y);
        if (h != g_hover) {
            g_hover = h;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE:
        if (g_focus) return 0;          /* 编辑态保持选中，不因离开取消 */
        if (g_hover != H_NONE) { g_hover = H_NONE; InvalidateRect(hwnd, NULL, FALSE); }
        return 0;
    case WM_MOUSEWHEEL: {
        POINT pt = { LOWORD(lParam), HIWORD(lParam) };
        ScreenToClient(hwnd, &pt);
        int d = GET_WHEEL_DELTA_WPARAM(wParam) > 0 ? 1 : -1;
        if (in_rect(pt.x, pt.y, &RC_HOUR))      { g_hour = (g_hour + d + 24) % 24; g_focus = 0; g_custom = 1; }
        else if (in_rect(pt.x, pt.y, &RC_MIN))  { g_min = (g_min + d + 60) % 60; g_focus = 0; g_custom = 1; }
        else return 0;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        /* 双击数字部分才进入输入态 */
        int x = LOWORD(lParam), y = HIWORD(lParam);
        if (in_rect(x, y, &RC_HOUR))      begin_edit(1);
        else if (in_rect(x, y, &RC_MIN))  begin_edit(2);
        else return 0;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_TIMER: {
        g_caret = !g_caret;
        /* 未手动设定时，实时同步系统时间 */
        if (!g_custom) {
            time_t now = time(NULL);
            struct tm lt = *localtime(&now);
            g_hour = lt.tm_hour; g_min = lt.tm_min;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        if (g_focus) InvalidateRect(hwnd, NULL, FALSE);
        /* 已设定关机：状态栏实时倒计时 */
        if (g_scheduled) {
            long rem = (long)difftime(g_target, time(NULL));
            if (rem < 0) rem = 0;
            long h = rem / 3600, m = (rem % 3600) / 60, s = rem % 60;
            swprintf(g_status, 256,
                     g_lang ? L"Shutting down in %ldh %ldm %lds"
                            : L"距离关机还有 %ld小时%ld分%ld秒", h, m, s);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    case WM_CHAR: {
        if (!g_focus) return 0;
        wchar_t c = (wchar_t)wParam;
        if (c >= L'0' && c <= L'9') {
            if (wcslen(g_edit) < 4) {
                int n = (int)wcslen(g_edit);
                g_edit[n] = c; g_edit[n + 1] = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
        } else if (c == L'\r') {        /* Enter 确认 */
            commit_edit();
            InvalidateRect(hwnd, NULL, FALSE);
        } else if (c == 27) {           /* Esc 取消 */
            g_focus = 0; g_edit[0] = 0;
            InvalidateRect(hwnd, NULL, FALSE);
        } else if (c == L'\b') {        /* 退格 */
            int n = (int)wcslen(g_edit);
            if (n > 0) { g_edit[n - 1] = 0; InvalidateRect(hwnd, NULL, FALSE); }
        }
        return 0;
    }
    case WM_KEYDOWN: {
        if (g_focus && wParam == VK_TAB) {   /* Tab 切换时/分 */
            int nxt = (g_focus == 1) ? 2 : 1;
            commit_edit();
            begin_edit(nxt);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {
    /* 启动时关联当前时间：默认 = 当前电脑时间 */
    {
        time_t now = time(NULL);   /* 默认显示当前电脑时间 */
        struct tm lt = *localtime(&now);
        g_hour = lt.tm_hour; g_min = lt.tm_min;
    }
    load_schedule();   /* 启动时恢复已设定的关机任务（若有） */
    GdiplusStartupInput gsi;
    GdiplusStartup(&g_gdip, &gsi, NULL);

    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style         = CS_DBLCLKS;   /* 必须：否则收不到 WM_LBUTTONDBLCLK */
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.lpszClassName = L"TimedShutdownGUIv2";
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    /* 任务栏/窗口图标 = 红色电源图标（资源 ID 2） */
    wc.hIcon   = LoadIconW(hInst, MAKEINTRESOURCEW(2));
    wc.hIconSm = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(2), IMAGE_ICON, 16, 16, 0);
    RegisterClassExW(&wc);

    int sx = (GetSystemMetrics(SM_CXSCREEN) - WIN_W) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - WIN_H) / 2;
    HWND hwnd = CreateWindowExW(0, L"TimedShutdownGUIv2", L"Power Assist",
                                WS_POPUP | WS_VISIBLE,
                                sx, sy, WIN_W, WIN_H, NULL, NULL, hInst, NULL);

    /* Win11 圆角窗口 */
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (dwm) {
        typedef HRESULT (WINAPI *DwmSetAttr_t)(HWND, DWORD, LPCVOID, DWORD);
        DwmSetAttr_t fn = (DwmSetAttr_t)GetProcAddress(dwm, "DwmSetWindowAttribute");
        if (fn) { DWORD pref = 2 /* DWMWCP_ROUND */; fn(hwnd, 33, &pref, sizeof(pref)); }
    }
    SetTimer(hwnd, 1, 530, NULL);   /* 光标闪烁计时器 */

    MSG m;
    while (GetMessage(&m, NULL, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessage(&m);
    }
    GdiplusShutdown(g_gdip);
    return (int)m.wParam;
}
