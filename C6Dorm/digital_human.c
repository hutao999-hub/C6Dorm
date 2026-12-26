/* ============================================================
   C6 宿舍水电费平摊与账单系统 —— 数字人虚拟助手（纯 GDI 自绘）
   科技感虚拟助手：呼吸、眨眼、视线跟随、粒子环绕、状态气泡；
   与业务数据联动：登录欢迎 / 功能引导 / 催促警示 / 待办播报 / 节能贴士
   独立局部双缓冲重绘，不触碰表单与列表，保持防闪效果
   ============================================================ */
#include "digital_human.h"
#include <wchar.h>

#define DH_S(v) ((int)((v) * s.scale + 0.5))
#define DH_W DH_S(320)
#define DH_H DH_S(236)
#define DH_COLLAPSED_W DH_S(62)
#define DH_COLLAPSED_H DH_S(62)

typedef enum {
    DH_IDLE = 0, DH_WELCOME, DH_GUIDE, DH_ALERT, DH_DONE, DH_TIP
} DhState;

static DhStyle s;
static HWND g_hDh = NULL;
static int g_frame = 0;
static int g_expire = 0;
static int g_standbyIdx = 0;
static int g_collapsed = 0;
static int g_hover = 0;
static int g_tipIdx = 0;
static int g_clickFlash = 0;
static int g_alertUntil = 0;
static int g_mouseX = -9999, g_mouseY = -9999;
static DhState g_state = DH_IDLE;
static char g_bubble[128] = "";
static char g_bubbleSub[128] = "";

static const char *g_funcGuide[11] = {
    "",
    "点列表行回填，可增改成员",
    "录入本月读数，自动带出上月",
    "设置当月水价、电价",
    "选分摊 → 核算 → 全员确认",
    "按宿舍与月份查历史账单",
    "选缴费方式生成对应二维码",
    "导出对账单，可发宿舍群",
    "查看欠费名单并生成提醒",
    "柱状图看水电趋势与节能",
    "查看通知催促，发送消息"
};

static const char *g_energyTips[5] = {
    "空调设 26℃，一晚约省 0.5 度",
    "人走断电，插排待机也耗电",
    "洗漱随手关水，月省约 1 吨",
    "衣物集中洗，满载更省水电",
    "核对表读数，异常及时反馈"
};

static int dhHash(int n)
{
    n = (n ^ 61) ^ (n >> 16);
    n += n << 3;
    n ^= n >> 4;
    n = n * 0x27d4eb2d;
    n ^= n >> 15;
    return (n < 0) ? -n : n;
}

static COLORREF dhBlend(COLORREF a, COLORREF b, int pct)
{
    int r, g, bl;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    r = (int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * pct / 100);
    g = (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * pct / 100);
    bl = (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * pct / 100);
    return RGB(r, g, bl);
}

static void dhUtf8(const char *utf8, wchar_t *w, int cap)
{
    w[0] = L'\0';
    if (utf8 == NULL || utf8[0] == '\0') return;
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, cap);
}

static void dhSay(DhState st, const char *a, const char *b, int frames)
{
    g_state = st;
    snprintf(g_bubble, sizeof(g_bubble), "%s", a ? a : "");
    snprintf(g_bubbleSub, sizeof(g_bubbleSub), "%s", b ? b : "");
    g_expire = g_frame + frames;
}

static void dhStandby(char *a, char *b, int size)
{
    int unconfirmed = 0, unpaid = 0, unread = 0;
    Bill *p;
    BillItem *it;
    Message *m;
    for (p = g_bills; p; p = p->next)
        for (it = p->items; it; it = it->next) {
            if (!it->confirmed) unconfirmed++;
            if (!it->paid) unpaid++;
        }
    for (m = g_messages; m; m = m->next)
        if (strcmp(m->toStuId, g_currentUser.stuId) == 0 && !m->read) unread++;
    switch (g_standbyIdx % 4) {
    case 0:
        snprintf(a, size, "待确认 %d 笔 · 未缴 %d 笔", unconfirmed, unpaid);
        snprintf(b, size, "点击我查看节能小贴士");
        break;
    case 1:
        snprintf(a, size, "未读消息 %d 条", unread);
        snprintf(b, size, "可在功能 10 集中处理");
        break;
    case 2:
        snprintf(a, size, "绿色低碳 · 智慧能耗");
        snprintf(b, size, "%s", g_energyTips[g_tipIdx % 5]);
        break;
    default:
        snprintf(a, size, "你好，我是 C6 助手");
        snprintf(b, size, "随时候命，点我互动");
        break;
    }
    g_standbyIdx++;
}

static void dhFillGradient(HDC hdc, const RECT *rc, COLORREF top, COLORREF bot)
{
    int y, h = rc->bottom - rc->top;
    int step = DH_S(4);
    HBRUSH oldBr;
    if (h <= 0 || rc->right <= rc->left) return;
    if (step < 3) step = 3;
    oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    for (y = rc->top; y < rc->bottom; y += step) {
        RECT line = { rc->left, y, rc->right, y + step };
        HBRUSH br;
        if (line.bottom > rc->bottom) line.bottom = rc->bottom;
        br = CreateSolidBrush(dhBlend(top, bot, (y - rc->top) * 100 / h));
        FillRect(hdc, &line, br);
        DeleteObject(br);
    }
    SelectObject(hdc, oldBr);
}

static void dhText(HDC hdc, const char *utf8, int x, int y, int w, int h,
                   COLORREF color, HFONT font, UINT align)
{
    wchar_t buf[256];
    RECT r;
    HFONT old;
    dhUtf8(utf8, buf, (int)(sizeof(buf) / sizeof(buf[0])));
    r.left = x; r.top = y; r.right = x + w; r.bottom = y + h;
    old = (HFONT)SelectObject(hdc, font);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, color);
    DrawTextW(hdc, buf, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | align);
    SelectObject(hdc, old);
}

/* 绘制数字人主体（头、目镜、躯干、手臂、环绕粒子） */
static void dhDrawBody(HDC hdc, int w, int h, int breath, int gaze, int blink, int alert)
{
    int cx = w / 2;
    int headY = DH_S(108) - breath / 2;
    int headW = DH_S(64), headH = DH_S(48);
    int bodyY = headY + headH + DH_S(6);
    COLORREF mainTop = alert ? s.alertHi : s.green;
    COLORREF mainBot = alert ? dhBlend(s.alert, s.bgTop, 35) : s.greenDim;
    COLORREF eye = alert ? s.alertHi : s.cyan;
    HPEN pen;
    HBRUSH br;
    int i;

    /* 环绕能量粒子：64 步平滑圆周插值，避免伪随机跳变造成闪烁 */
    {
        static const int cos16[16] = {
            256, 237, 181, 100, 0, -100, -181, -237,
            -256, -237, -181, -100, 0, 100, 181, 237
        };
        for (i = 0; i < 10; i++) {
            int phase = (g_frame + i * 6) % 64;
            int seg = phase / 4, frac = phase % 4;
            int c0 = cos16[seg], c1 = cos16[(seg + 1) % 16];
            int s0 = cos16[(seg + 4) % 16], s1 = cos16[(seg + 5) % 16];
            int cv = c0 + (c1 - c0) * frac / 4;
            int sv = s0 + (s1 - s0) * frac / 4;
            int rad = DH_S(58) + (dhHash(i * 17 + 3) % DH_S(24));
            int px = cx + rad * cv / 256;
            int py = DH_S(150) + rad * sv / 256;
            int sz = DH_S(2) + (i % 2);
            RECT d;
            br = CreateSolidBrush(dhBlend(eye, s.cardTop, 35 + (i % 3) * 15));
            d.left = px; d.top = py; d.right = px + sz; d.bottom = py + sz;
            FillRect(hdc, &d, br);
            DeleteObject(br);
        }
    }

    /* 天线与呼吸灯 */
    pen = CreatePen(PS_SOLID, DH_S(2), eye);
    SelectObject(hdc, pen);
    MoveToEx(hdc, cx, headY, NULL);
    LineTo(hdc, cx, headY - DH_S(14));
    DeleteObject(pen);
    {
        int pulse = 30 + ((g_frame * 2) % 40);
        RECT orb = { cx - DH_S(5), headY - DH_S(22), cx + DH_S(5), headY - DH_S(12) };
        br = CreateSolidBrush(dhBlend(s.greenDim, eye, pulse));
        SelectObject(hdc, br);
        Ellipse(hdc, orb.left, orb.top, orb.right, orb.bottom);
        DeleteObject(br);
    }

    /* 头部（圆角渐变 + 描边） */
    {
        RECT head = { cx - headW / 2, headY, cx + headW / 2, headY + headH };
        RECT visor = { cx - headW / 2 + DH_S(7), headY + DH_S(10),
                       cx + headW / 2 - DH_S(7), headY + DH_S(34) };
        dhFillGradient(hdc, &head, mainTop, mainBot);
        pen = CreatePen(PS_SOLID, 1, alert ? s.alertHi : s.cyan);
        SelectObject(hdc, pen);
        SelectObject(hdc, GetStockObject(NULL_BRUSH));
        RoundRect(hdc, head.left, head.top, head.right, head.bottom, DH_S(16), DH_S(16));
        br = CreateSolidBrush(dhBlend(s.bgTop, s.cardTop, 60));
        SelectObject(hdc, br);
        RoundRect(hdc, visor.left, visor.top, visor.right, visor.bottom, DH_S(10), DH_S(10));
        DeleteObject(br);
        DeleteObject(pen);

        /* 双眼：视线跟随 + 定时眨眼 + 警示形态 */
        {
            int ex = gaze * DH_S(4);
            int ey = (visor.top + visor.bottom) / 2;
            int lx = cx - DH_S(13) + ex, rx = cx + DH_S(13) + ex;
            br = CreateSolidBrush(eye);
            SelectObject(hdc, br);
            if (blink) {
                RECT le = { lx - DH_S(5), ey - DH_S(1), lx + DH_S(5), ey + DH_S(1) };
                RECT re = { rx - DH_S(5), ey - DH_S(1), rx + DH_S(5), ey + DH_S(1) };
                FillRect(hdc, &le, br);
                FillRect(hdc, &re, br);
            } else if (alert) {
                MoveToEx(hdc, lx - DH_S(5), ey - DH_S(4), NULL);
                LineTo(hdc, lx + DH_S(5), ey);
                LineTo(hdc, lx - DH_S(5), ey + DH_S(4));
                MoveToEx(hdc, rx + DH_S(5), ey - DH_S(4), NULL);
                LineTo(hdc, rx - DH_S(5), ey);
                LineTo(hdc, rx + DH_S(5), ey + DH_S(4));
            } else {
                Ellipse(hdc, lx - DH_S(4), ey - DH_S(4), lx + DH_S(4), ey + DH_S(4));
                Ellipse(hdc, rx - DH_S(4), ey - DH_S(4), rx + DH_S(4), ey + DH_S(4));
            }
            DeleteObject(br);
        }
        /* 说话时嘴部能量条微动 */
        {
            int mw = DH_S(10) + ((g_frame / 2) % 3) * DH_S(2);
            RECT mouth = { cx - mw / 2, headY + DH_S(39), cx + mw / 2, headY + DH_S(42) };
            br = CreateSolidBrush(eye);
            FillRect(hdc, &mouth, br);
            DeleteObject(br);
        }
    }

    /* 躯干 + 双臂 + 胸前能量核心 */
    {
        POINT poly[4];
        HBRUSH oldBr;
        poly[0].x = cx - DH_S(20); poly[0].y = bodyY;
        poly[1].x = cx + DH_S(20); poly[1].y = bodyY;
        poly[2].x = cx + DH_S(32); poly[2].y = bodyY + DH_S(44);
        poly[3].x = cx - DH_S(32); poly[3].y = bodyY + DH_S(44);
        oldBr = (HBRUSH)SelectObject(hdc, CreateSolidBrush(dhBlend(mainTop, mainBot, 55)));
        Polygon(hdc, poly, 4);
        DeleteObject(SelectObject(hdc, oldBr));
        pen = CreatePen(PS_SOLID, 1, mainTop);
        SelectObject(hdc, pen);
        MoveToEx(hdc, poly[0].x, poly[0].y, NULL);
        LineTo(hdc, poly[1].x, poly[1].y);
        LineTo(hdc, poly[2].x, poly[2].y);
        LineTo(hdc, poly[3].x, poly[3].y);
        LineTo(hdc, poly[0].x, poly[0].y);
        DeleteObject(pen);

        br = CreateSolidBrush(eye);
        {
            RECT armL = { cx - DH_S(38), bodyY + DH_S(8) + breath / 3,
                          cx - DH_S(30), bodyY + DH_S(32) + breath / 3 };
            RECT armR = { cx + DH_S(30), bodyY + DH_S(8) + breath / 3,
                          cx + DH_S(38), bodyY + DH_S(32) + breath / 3 };
            FillRect(hdc, &armL, br);
            FillRect(hdc, &armR, br);
        }
        {
            int cy = bodyY + DH_S(20);
            POINT core[4];
            core[0].x = cx;         core[0].y = cy - DH_S(7);
            core[1].x = cx + DH_S(7); core[1].y = cy;
            core[2].x = cx;         core[2].y = cy + DH_S(7);
            core[3].x = cx - DH_S(7); core[3].y = cy;
            SelectObject(hdc, br);
            Polygon(hdc, core, 4);
        }
        DeleteObject(br);
    }
    (void)h;
}

static void dhDrawCollapsed(HDC hdc, int alert)
{
    RECT r = { 0, 0, DH_COLLAPSED_W, DH_COLLAPSED_H };
    RECT orb = { DH_S(9), DH_S(9), DH_COLLAPSED_W - DH_S(9), DH_COLLAPSED_H - DH_S(9) };
    HPEN pen;
    dhFillGradient(hdc, &r, s.cardTop, s.cardBottom);
    pen = CreatePen(PS_SOLID, 1, alert ? s.alert : s.green);
    SelectObject(hdc, pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    RoundRect(hdc, r.left, r.top, r.right, r.bottom, DH_S(12), DH_S(12));
    DeleteObject(pen);
    dhFillGradient(hdc, &orb, alert ? s.alertHi : s.green, alert ? s.alert : s.greenDim);
    {
        int cx = DH_COLLAPSED_W / 2, cy = DH_COLLAPSED_H / 2;
        RECT visor = { cx - DH_S(14), cy - DH_S(8), cx + DH_S(14), cy + DH_S(6) };
        HBRUSH br = CreateSolidBrush(dhBlend(s.bgTop, s.cardTop, 60));
        SelectObject(hdc, br);
        RoundRect(hdc, visor.left, visor.top, visor.right, visor.bottom, DH_S(5), DH_S(5));
        DeleteObject(br);
        br = CreateSolidBrush(s.cyan);
        SelectObject(hdc, br);
        Ellipse(hdc, cx - DH_S(8), cy - DH_S(4), cx - DH_S(3), cy + DH_S(1));
        Ellipse(hdc, cx + DH_S(3), cy - DH_S(4), cx + DH_S(8), cy + DH_S(1));
        DeleteObject(br);
    }
}

static LRESULT CALLBACK DhWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        HDC winDc, mem;
        RECT cr, bubble, scan;
        HBITMAP bmp, oldBmp;
        HPEN pen;
        HBRUSH br;
        int w, h, alert, breath, blink, gaze, i;

        GetClientRect(hwnd, &cr);
        w = cr.right; h = cr.bottom;
        winDc = hdc;
        mem = CreateCompatibleDC(winDc);
        bmp = CreateCompatibleBitmap(winDc, w, h);
        oldBmp = (HBITMAP)SelectObject(mem, bmp);
        hdc = mem;

        alert = (g_state == DH_ALERT && g_frame < g_alertUntil);
        dhFillGradient(hdc, &cr, s.cardTop, s.cardBottom);
        pen = CreatePen(PS_SOLID, 1, alert ? s.alert : s.greenDim);
        SelectObject(hdc, pen);
        SelectObject(hdc, GetStockObject(NULL_BRUSH));
        RoundRect(hdc, 0, 0, w, h, DH_S(12), DH_S(12));
        DeleteObject(pen);

        if (g_collapsed) {
            dhDrawCollapsed(hdc, alert);
        } else {
            /* 气泡区 */
            bubble.left = DH_S(8); bubble.top = DH_S(8);
            bubble.right = w - DH_S(8); bubble.bottom = DH_S(72);
            br = CreateSolidBrush(dhBlend(s.bgTop, s.cardBottom, 45));
            SelectObject(hdc, br);
            RoundRect(hdc, bubble.left, bubble.top, bubble.right, bubble.bottom,
                      DH_S(8), DH_S(8));
            DeleteObject(br);
            pen = CreatePen(PS_SOLID, 1, alert ? s.alertHi : s.line);
            SelectObject(hdc, pen);
            SelectObject(hdc, GetStockObject(NULL_BRUSH));
            RoundRect(hdc, bubble.left, bubble.top, bubble.right, bubble.bottom,
                      DH_S(8), DH_S(8));
            DeleteObject(pen);
            dhText(hdc, g_bubble, bubble.left + DH_S(8), bubble.top + DH_S(6),
                   bubble.right - bubble.left - DH_S(16), DH_S(24),
                   alert ? s.alertHi : s.text, s.fontBold, DT_LEFT);
            dhText(hdc, g_bubbleSub, bubble.left + DH_S(8), bubble.top + DH_S(32),
                   bubble.right - bubble.left - DH_S(16), DH_S(22),
                   s.textDim, s.font, DT_LEFT);

            /* 顶部流动扫描光带：小步平滑移动，低对比避免边缘闪动 */
            i = (g_frame * DH_S(4)) % (w + DH_S(80)) - DH_S(40);
            scan.left = i; scan.top = DH_S(2);
            scan.right = i + DH_S(36); scan.bottom = DH_S(4);
            br = CreateSolidBrush(dhBlend(s.greenDim, alert ? s.alertHi : s.cyan, 38));
            FillRect(hdc, &scan, br);
            DeleteObject(br);

            /* 呼吸、眨眼、视线跟随 */
            breath = (g_frame % 40) * 10 / 40;
            if (breath > 5) breath = 10 - breath;
            blink = ((g_frame % 42) < 2) ? 1 : 0;
            gaze = 0;
            if (g_mouseX > -9000) {
                RECT wr;
                GetWindowRect(hwnd, &wr);
                gaze = g_mouseX - (wr.left + w / 2);
                if (gaze > 80) gaze = 80;
                if (gaze < -80) gaze = -80;
                gaze /= 80;
            }
            dhDrawBody(hdc, w, h, breath, gaze, blink, alert);

            /* 折叠按钮与互动提示 */
            dhText(hdc, "×", w - DH_S(26), DH_S(4), DH_S(20), DH_S(20),
                   s.textDim, s.fontBold, DT_CENTER);
            dhText(hdc, g_hover ? "点击获取节能贴士" : "点击互动 · 可收起",
                   DH_S(8), h - DH_S(24), w - DH_S(16), DH_S(20),
                   s.textDim, s.font, DT_CENTER);
        }
        if (g_clickFlash > 0) {
            /* 点击反馈只闪边框，不遮挡人物与气泡 */
            HPEN fp = CreatePen(PS_SOLID, DH_S(2),
                                dhBlend(s.greenDim, s.cyan, g_clickFlash * 20));
            SelectObject(hdc, fp);
            SelectObject(hdc, GetStockObject(NULL_BRUSH));
            RoundRect(hdc, 1, 1, w - 1, h - 1, DH_S(12), DH_S(12));
            DeleteObject(fp);
        }
        BitBlt(winDc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldBmp);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int x = (short)LOWORD(lParam), y = (short)HIWORD(lParam);
        if (g_collapsed) {
            g_collapsed = 0;
            dhResize(0, 0);
            dhSay(DH_TIP, "C6 虚拟助手已展开", g_energyTips[g_tipIdx % 5], 45);
        } else if (x >= DH_W - DH_S(30) && y <= DH_S(26)) {
            g_collapsed = 1;
            dhResize(0, 0);
        } else {
            g_tipIdx++;
            g_clickFlash = 4;
            dhSay(DH_TIP, "节能小贴士", g_energyTips[g_tipIdx % 5], 50);
        }
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int old = g_hover;
        g_hover = 1;
        if (!old) InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_MOUSELEAVE:
        g_hover = 0;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

HWND dhCreate(HWND parent, const DhStyle *style)
{
    WNDCLASSW wc;
    if (style == NULL) return NULL;
    s = *style;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = DhWndProc;
    wc.hInstance = s.inst;
    wc.lpszClassName = L"C6DormDigitalHuman";
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassW(&wc);
    g_hDh = CreateWindowExW(0, L"C6DormDigitalHuman", L"",
                            WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                            0, 0, DH_W, DH_H, parent, NULL, s.inst, NULL);
    return g_hDh;
}

void dhResize(int paneW, int paneH)
{
    HWND parent;
    int w, h, x, y;
    if (g_hDh == NULL) return;
    parent = GetParent(g_hDh);
    if (paneW <= 0 || paneH <= 0) {
        RECT pr;
        GetClientRect(parent, &pr);
        paneW = pr.right;
        paneH = pr.bottom;
    }
    w = g_collapsed ? DH_COLLAPSED_W : DH_W;
    h = g_collapsed ? DH_COLLAPSED_H : DH_H;
    x = paneW - w - DH_S(14);
    y = paneH - h - DH_S(14);
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    SetWindowPos(g_hDh, HWND_TOP, x, y, w, h, SWP_NOACTIVATE);
}

void dhTick(void)
{
    char a[128], b[128];
    g_frame++;
    if (g_clickFlash > 0) g_clickFlash--;
    if (g_bubble[0] != '\0' && g_frame >= g_expire) {
        g_bubble[0] = '\0';
        g_bubbleSub[0] = '\0';
        g_state = DH_IDLE;
    }
    if (g_bubble[0] == '\0' && (g_frame % 55) == 0) {
        dhStandby(a, b, sizeof(a));
        dhSay(DH_IDLE, a, b, 52);
    }
    if (g_hDh != NULL && IsWindowVisible(g_hDh))
        InvalidateRect(g_hDh, NULL, FALSE);
}

void dhOnLogin(const char *name)
{
    char a[128];
    snprintf(a, sizeof(a), "欢迎回来，%s！", name ? name : "同学");
    dhSay(DH_WELCOME, a, "今天也要节约用水用电哦", 50);
}

void dhOnLogout(void)
{
    g_state = DH_IDLE;
    g_bubble[0] = '\0';
    g_bubbleSub[0] = '\0';
    g_expire = 0;
    g_alertUntil = 0;
}

void dhOnFuncChange(int funcId)
{
    if (funcId < 1 || funcId > 10) return;
    if (g_state == DH_ALERT && g_frame < g_alertUntil) return;
    dhSay(DH_GUIDE, g_funcGuide[funcId], "点我可看节能小贴士", 35);
}

void dhOnUrge(int unread)
{
    char a[128];
    if (unread <= 0) return;
    snprintf(a, sizeof(a), "有 %d 条紧急催促！", unread);
    g_alertUntil = g_frame + 80;
    dhSay(DH_ALERT, a, "请尽快确认或缴费", 80);
}

void dhOnAction(int ok, const char *msg)
{
    if (!ok || msg == NULL || msg[0] == '\0') return;
    if (g_state == DH_ALERT && g_frame < g_alertUntil) return;
    dhSay(DH_DONE, "操作已完成", msg, 30);
}

void dhOnMouseMove(int screenX, int screenY)
{
    g_mouseX = screenX;
    g_mouseY = screenY;
}
