/* ============================================================
   C6 宿舍水电费平摊与账单系统 —— Win32 图形界面
   纯 C + windows.h / commctrl.h，无第三方库
   所有业务均调用 svc.c 的统一服务层，与控制台模式共用内核
   ============================================================ */
#include "dorm.h"
#include "ui.h"
#include "qr.h"
#include "digital_human.h"
#include <commctrl.h>
#include <ctype.h>
#include <stdarg.h>
#include <wchar.h>

/* 网页式大窗口布局：默认占工作区约 92%，并随窗口大小与 DPI 自适应重排 */
#define UI_SCALE(v) ((int)((v) * g_scale + 0.5))
#define MAIN_MIN_W  UI_SCALE(1180)
#define MAIN_MIN_H  UI_SCALE(760)
#define LOGIN_W     UI_SCALE(1240)
#define LOGIN_H     UI_SCALE(620)
#define NAV_W       UI_SCALE(220)
#define BANNER_H    UI_SCALE(72)
#define PANE_PAD    UI_SCALE(18)

#define MAX_FIELDS  10
#define MAX_BTNS    8
#define MAX_COLS    10
#define MAX_CHART   32

#define ID_LOGIN_NAME   500
#define ID_LOGIN_ID     501
#define ID_LOGIN_OK     502
#define ID_LOGIN_CANCEL 503
#define ID_LOGIN_TITLE  504
#define ID_LOGIN_SUB    505
#define ID_LOGIN_CARD   506
#define ID_LOGIN_FOOT1  507
#define ID_LOGIN_FOOT2  508
#define ID_LOGIN_QUICK_BASE  520
#define ID_LOGIN_DEL_BASE    530
#define ID_LOGIN_CLEAR_QUICK 540
#define ID_LOGIN_QUICK_TITLE 541
#define ID_LOGIN_QUICK_TIP   542
#define ID_LOGIN_EMPTY       543

#define ID_FIELD_BASE   100
#define ID_BTN_BASE     200
#define ID_LIST         300
#define ID_MEMO         301
#define ID_MEMO_LABEL   302
#define ID_NAV_BASE     400
#define ID_LOGOUT       411
#define ID_BANNER       420
#define ID_ANIM_TIMER   9001
#define ID_URGE_TEXT    701
#define ID_URGE_OK      702
#define ID_URGE_GO      703

typedef enum { FLD_NONE = 0, FLD_EDIT, FLD_COMBO } FieldType;

typedef struct {
    FieldType type;
    const char *label;
    const char *opt[6];
} FieldDef;

typedef struct {
    const char *title;
    FieldDef f[MAX_FIELDS];
    const char *btn[MAX_BTNS];
    const char *col[MAX_COLS];
    int colW[MAX_COLS];
    int colCount;
} FuncDef;

static HINSTANCE g_hInst;
static HWND g_hLogin, g_hMain, g_hPane, g_hList, g_hHeader, g_hMemo, g_hMemoLabel;
static WNDPROC g_oldHeaderProc = NULL;
static HWND g_hFields[MAX_FIELDS];
static HWND g_hLabels[MAX_FIELDS];
static HWND g_hBtns[MAX_BTNS];
static HWND g_hNav[11];
static HFONT g_hFont, g_hFontBold, g_hFontBanner;
static HFONT g_hFontLoginTitle, g_hFontLoginSub, g_hFontLoginCard;
static HBRUSH g_hBannerBrush, g_hNavBrush, g_hAccentBrush, g_hEditBrush, g_hBgBrush, g_hHeaderBrush;
static HBRUSH g_hCardBrush, g_hFootBrush;
static FuncDef g_defs[11];
static int g_activeFunc = 0;
static int g_uiRunning = 1;
static char g_selStuId[MAX_ID];
static char g_selBillId[24];

/* 运行时布局尺寸（主窗口客户区 / 功能面板）与 DPI 缩放 */
static double g_scale = 1.0;
static int g_cw = 1320, g_ch = 840;
static int g_paneW = 1100, g_paneH = 768;
static int g_qrX = 114, g_qrY = 122, g_qrSize = 168;
static int g_chartX = 20, g_chartY = 460, g_chartW = 1060, g_chartH = 280;

static QrMatrix g_qr;
static int g_qrReady = 0;
static char g_qrChannel[24];
static char g_qrContent[256];
static void refreshPayQr(void);

static int g_colCount = 0;
static int g_chartCount = 0;
static char g_chartMonth[MAX_CHART][8];
static double g_chartWater[MAX_CHART];
static double g_chartElec[MAX_CHART];
static double g_chartTotal[MAX_CHART];

/* ---------------- 主题：河北环境工程学院「环保绿 × 未来科技」 ----------------
   环保绿取自校旗主色，深空墨绿为底、科技青为辅助；自绘 HJ 环保翼徽章
   （校徽 H 似打开的书本、树叶与飞鸟翅膀）。配色集中定义，换肤只需改本段。 */
#define THEME_BG_TOP      RGB(7, 24, 30)
#define THEME_BG_BOTTOM   RGB(10, 35, 42)
#define THEME_CARD_TOP    RGB(15, 44, 51)
#define THEME_CARD_BOTTOM RGB(12, 34, 41)
#define THEME_NAV_TOP     RGB(6, 26, 32)
#define THEME_NAV_BOTTOM  RGB(9, 38, 43)
#define THEME_HEAD_TOP    RGB(6, 52, 48)
#define THEME_HEAD_BOTTOM RGB(8, 72, 74)
#define THEME_HEAD_MID    RGB(7, 62, 61)
#define THEME_GREEN       RGB(46, 226, 168)
#define THEME_CYAN        RGB(56, 205, 255)
#define THEME_GREEN_DIM   RGB(24, 118, 92)
#define THEME_LINE        RGB(28, 84, 94)
#define THEME_GRID        RGB(15, 48, 56)
#define THEME_TEXT        RGB(226, 246, 240)
#define THEME_TEXT_DIM    RGB(148, 188, 188)
#define THEME_BTN_TOP     RGB(18, 60, 68)
#define THEME_BTN_BOTTOM  RGB(13, 44, 52)
#define THEME_BTN_BORDER  RGB(44, 138, 138)
#define THEME_SELECT      RGB(20, 100, 88)
#define THEME_ROW_A       RGB(13, 38, 45)
#define THEME_ROW_B       RGB(17, 48, 55)
#define THEME_WARN        RGB(255, 138, 110)
#define THEME_ALERT       RGB(255, 52, 86)      /* 科技红：催促/警示主色 */
#define THEME_ALERT_HI    RGB(255, 108, 132)    /* 科技红高光 */
#define THEME_ALERT_DIM   RGB(148, 28, 56)      /* 科技红暗部 */
#define THEME_ALERT_BG    RGB(34, 10, 20)       /* 弹框深红底 */
#define THEME_ALERT_CARD  RGB(52, 14, 28)       /* 弹框内容卡底 */

static int g_activeNav = 0;
static int g_tick = 0;              /* 动画帧计数，定时器 100ms 递增 2（保持流速） */
static HWND g_hover = NULL;         /* 当前鼠标悬停的按钮 */
static int g_chartStart = -1;       /* 柱状图生长动画起始帧 */
static char g_bannerText[512] = ""; /* 顶栏文字，直接由主窗口自绘，避免 Static 遮挡动画 */
/* 各功能表单输入缓存：切换功能时保存/恢复，避免重建控件后输入丢失 */
#define FIELD_CACHE_LEN 256
static char g_fieldCache[11][MAX_FIELDS][FIELD_CACHE_LEN];
static int g_fieldCacheValid[11];
/* 登录页快捷登录控件 */
static HWND g_hQuickBtn[MAX_LOGIN_CACHE];
static HWND g_hQuickDel[MAX_LOGIN_CACHE];
static HWND g_hQuickClear, g_hQuickEmpty;

static COLORREF blendColor(COLORREF a, COLORREF b, int pct);

/* 三角波 0..100，避免引入 math.h 依赖 */
static int pulseWave(int period)
{
    int t = g_tick % period;
    int half = period / 2;
    if (half < 1) half = 1;
    return (t < half) ? (t * 100 / half) : ((period - t) * 100 / (period - half));
}

static COLORREF pulseColor(COLORREF a, COLORREF b, int period)
{
    return blendColor(a, b, pulseWave(period));
}

/* 横向流动的科技扫描光带（纯 GDI 分层条带，无透明混合依赖） */
static void drawScanBeam(HDC hdc, const RECT *rc, COLORREF base, int period)
{
    int span = (rc->right - rc->left) + UI_SCALE(160);
    int pos = (g_tick % period) * span / period - UI_SCALE(80);
    int beamW = UI_SCALE(120), strips = 18, i;
    if (rc->right <= rc->left || rc->bottom <= rc->top) return;
    for (i = 0; i < strips; i++) {
        int x = pos + i * beamW / strips;
        int w = beamW / strips + 1;
        int d = (i <= strips / 2) ? (strips / 2 - i) : (i - strips / 2);
        int pct = 15 - d * 2;
        RECT s;
        HBRUSH br;
        if (pct < 2 || x + w < rc->left || x > rc->right) continue;
        s.left = (x < rc->left) ? rc->left : x;
        s.right = (x + w > rc->right) ? rc->right : x + w;
        s.top = rc->top;
        s.bottom = rc->bottom;
        br = CreateSolidBrush(blendColor(base, THEME_GREEN, pct));
        FillRect(hdc, &s, br);
        DeleteObject(br);
    }
}

/* 沿水平亮线跑动的光点与刻度脉冲 */
static void drawFlowLine(HDC hdc, int x1, int x2, int y, int period)
{
    int span = x2 - x1;
    int px, i;
    if (span <= 0) return;
    px = x1 + (g_tick % period) * span / period;
    for (i = 0; i < 3; i++) {
        int x = px - i * UI_SCALE(12);
        RECT d;
        HBRUSH br;
        if (x < x1 || x > x2) continue;
        d.left = x - UI_SCALE(2); d.top = y - UI_SCALE(2);
        d.right = x + UI_SCALE(2); d.bottom = y + UI_SCALE(2);
        br = CreateSolidBrush(blendColor(THEME_GREEN_DIM, THEME_GREEN, 100 - i * 30));
        FillRect(hdc, &d, br);
        DeleteObject(br);
    }
}

/* 网格交点随机闪烁的数据脉冲点（确定性，随帧缓慢移动） */
static COLORREF blendColor(COLORREF a, COLORREF b, int pct)
{
    int r = (int)GetRValue(a) + ((int)GetRValue(b) - (int)GetRValue(a)) * pct / 100;
    int g = (int)GetGValue(a) + ((int)GetGValue(b) - (int)GetGValue(a)) * pct / 100;
    int bl = (int)GetBValue(a) + ((int)GetBValue(b) - (int)GetBValue(a)) * pct / 100;
    return RGB(r, g, bl);
}

/* 内存双缓冲：所有自绘先画在内存位图上，再一次性 BitBlt 上屏，消除刷新闪烁 */
typedef struct {
    HDC hdc;
    HDC mem;
    HBITMAP bmp;
    HBITMAP old;
    int w, h;
} PaintBuf;

static void paintBegin(HDC hdc, const RECT *rc, COLORREF bg, PaintBuf *pb)
{
    RECT r;
    HBRUSH br;
    pb->hdc = hdc;
    pb->w = rc->right - rc->left;
    pb->h = rc->bottom - rc->top;
    pb->mem = CreateCompatibleDC(hdc);
    pb->bmp = CreateCompatibleBitmap(hdc, pb->w, pb->h);
    pb->old = (HBITMAP)SelectObject(pb->mem, pb->bmp);
    r.left = 0; r.top = 0; r.right = pb->w; r.bottom = pb->h;
    br = CreateSolidBrush(bg);
    FillRect(pb->mem, &r, br);
    DeleteObject(br);
}

static void paintEnd(PaintBuf *pb)
{
    BitBlt(pb->hdc, 0, 0, pb->w, pb->h, pb->mem, 0, 0, SRCCOPY);
    SelectObject(pb->mem, pb->old);
    DeleteObject(pb->bmp);
    DeleteDC(pb->mem);
}

/* 仅将脏区从内存位图一次性上屏：静态区域即使参与构图也不会被重复覆盖 */
static void paintEndClip(PaintBuf *pb, const RECT *clip)
{
    int x = clip->left, y = clip->top;
    int w = clip->right - clip->left, h = clip->bottom - clip->top;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x + w > pb->w) w = pb->w - x;
    if (y + h > pb->h) h = pb->h - y;
    if (w > 0 && h > 0)
        BitBlt(pb->hdc, x, y, w, h, pb->mem, x, y, SRCCOPY);
    SelectObject(pb->mem, pb->old);
    DeleteObject(pb->bmp);
    DeleteDC(pb->mem);
}

static void fillVertGradient(HDC hdc, const RECT *rc, COLORREF top, COLORREF bottom)
{
    int y, h = rc->bottom - rc->top;
    int step;
    if (h <= 0 || rc->right <= rc->left) return;
    step = h / 48;
    if (step < 3) step = 3;
    for (y = 0; y < h; y += step) {
        RECT line;
        HBRUSH br;
        int pct = y * 100 / h;
        line.left = rc->left;
        line.right = rc->right;
        line.top = rc->top + y;
        line.bottom = rc->top + y + step;
        if (line.bottom > rc->bottom) line.bottom = rc->bottom;
        br = CreateSolidBrush(blendColor(top, bottom, pct));
        FillRect(hdc, &line, br);
        DeleteObject(br);
    }
}

/* drift=1 时网格缓慢漂移形成数据流；drift=0 时静止，避免大面积背景抖动 */
static void drawTechGrid(HDC hdc, const RECT *rc, int step, COLORREF col, int drift)
{
    int x, y, off;
    HPEN pen, old;
    if (step <= 0) return;
    off = drift ? ((g_tick * step / 40) % step) : 0;
    pen = CreatePen(PS_SOLID, 1, col);
    old = (HPEN)SelectObject(hdc, pen);
    for (x = rc->left + off; x < rc->right; x += step) {
        MoveToEx(hdc, x, rc->top, NULL);
        LineTo(hdc, x, rc->bottom);
    }
    for (y = rc->top + off; y < rc->bottom; y += step) {
        MoveToEx(hdc, rc->left, y, NULL);
        LineTo(hdc, rc->right, y);
    }
    SelectObject(hdc, old);
    DeleteObject(pen);
}

/* 自绘「HJ 环保翼」徽章：六边形科技外框 + 书本/叶片/飞翼 + 呼吸光晕 + 轨道光点 */
static void drawEcoBadge(HDC hdc, int cx, int cy, int s)
{
    POINT hex[6], outer[6];
    int i, r = s / 2, h866 = r * 866 / 1000;
    int ro = r + UI_SCALE(5), ho = ro * 866 / 1000;
    int p = pulseWave(60);
    int seg, t, ax, ay, bx, by, ox, oy;
    HPEN green, cyan, oldPen;
    HBRUSH dark, oldBr;
    RECT dot;

    hex[0].x = cx + r;     hex[0].y = cy;
    hex[1].x = cx + r / 2; hex[1].y = cy + h866;
    hex[2].x = cx - r / 2; hex[2].y = cy + h866;
    hex[3].x = cx - r;     hex[3].y = cy;
    hex[4].x = cx - r / 2; hex[4].y = cy - h866;
    hex[5].x = cx + r / 2; hex[5].y = cy - h866;

    outer[0].x = cx + ro;     outer[0].y = cy;
    outer[1].x = cx + ro / 2; outer[1].y = cy + ho;
    outer[2].x = cx - ro / 2; outer[2].y = cy + ho;
    outer[3].x = cx - ro;     outer[3].y = cy;
    outer[4].x = cx - ro / 2; outer[4].y = cy - ho;
    outer[5].x = cx + ro / 2; outer[5].y = cy - ho;

    green = CreatePen(PS_SOLID, UI_SCALE(2), THEME_GREEN);
    cyan  = CreatePen(PS_SOLID, 1, THEME_CYAN);
    dark  = CreateSolidBrush(RGB(7, 40, 45));
    oldBr = (HBRUSH)SelectObject(hdc, dark);
    oldPen = (HPEN)SelectObject(hdc, green);
    Polygon(hdc, hex, 6);

    SelectObject(hdc, cyan);
    MoveToEx(hdc, cx, cy + s / 6, NULL);
    LineTo(hdc, cx, cy - s / 5);
    for (i = 1; i <= 3; i++) {
        int dx = r * i / 4;
        int dy = s / 8 * (4 - i);
        MoveToEx(hdc, cx, cy - s / 5, NULL);
        LineTo(hdc, cx - dx, cy - s / 5 + dy);
        LineTo(hdc, cx - dx / 2, cy + s / 6);
        MoveToEx(hdc, cx, cy - s / 5, NULL);
        LineTo(hdc, cx + dx, cy - s / 5 + dy);
        LineTo(hdc, cx + dx / 2, cy + s / 6);
    }
    dot.left = cx - UI_SCALE(3); dot.top = cy - UI_SCALE(3);
    dot.right = cx + UI_SCALE(3); dot.bottom = cy + UI_SCALE(3);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    {
        HPEN core = CreatePen(PS_SOLID, 1, pulseColor(THEME_GREEN_DIM, THEME_GREEN, 60));
        SelectObject(hdc, core);
        Ellipse(hdc, dot.left, dot.top, dot.right, dot.bottom);
        /* 呼吸外六边形光环（仅描边，不遮挡内部徽章） */
        SelectObject(hdc, core);
        Polygon(hdc, outer, 6);
        DeleteObject(core);
    }

    /* 沿外六边形匀速运行的数据光点 */
    seg = (g_tick * 6 / 60) % 6;
    t = (g_tick * 6 % 60) * 100 / 60;
    ax = outer[seg].x; ay = outer[seg].y;
    bx = outer[(seg + 1) % 6].x; by = outer[(seg + 1) % 6].y;
    ox = ax + (bx - ax) * t / 100;
    oy = ay + (by - ay) * t / 100;
    {
        HBRUSH orb = CreateSolidBrush(THEME_CYAN);
        RECT o = { ox - UI_SCALE(2), oy - UI_SCALE(2),
                   ox + UI_SCALE(3), oy + UI_SCALE(3) };
        FillRect(hdc, &o, orb);
        DeleteObject(orb);
    }
    (void)p;

    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBr);
    DeleteObject(green);
    DeleteObject(cyan);
    DeleteObject(dark);
}

/* 科技感卡片装饰角标 */
static void drawCornerTicks(HDC hdc, const RECT *rc, int len)
{
    HPEN pen = CreatePen(PS_SOLID, UI_SCALE(2), pulseColor(THEME_GREEN_DIM, THEME_GREEN, 60));
    HPEN old = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, rc->left, rc->top + len, NULL); LineTo(hdc, rc->left, rc->top); LineTo(hdc, rc->left + len, rc->top);
    MoveToEx(hdc, rc->right - len, rc->top, NULL); LineTo(hdc, rc->right, rc->top); LineTo(hdc, rc->right, rc->top + len);
    MoveToEx(hdc, rc->left, rc->bottom - len, NULL); LineTo(hdc, rc->left, rc->bottom); LineTo(hdc, rc->left + len, rc->bottom);
    MoveToEx(hdc, rc->right - len, rc->bottom, NULL); LineTo(hdc, rc->right, rc->bottom); LineTo(hdc, rc->right, rc->bottom - len);
    SelectObject(hdc, old);
    DeleteObject(pen);
}

/* 自绘按钮：kind 0 功能/导航 1 导航选中 2 主操作(环保绿) 3 退出/警示 */
static void drawThemedButton(HDC hdc, const RECT *rc, const wchar_t *text,
                             DWORD state, int kind, int hover)
{
    COLORREF top, bot, border, txt;
    RECT r = *rc;
    HPEN pen, oldPen;
    HBRUSH oldBr;
    int disabled = (state & ODS_DISABLED) ? 1 : 0;

    if (disabled) {
        top = RGB(18, 34, 38); bot = RGB(14, 28, 32);
        border = RGB(34, 58, 62); txt = RGB(86, 112, 114);
    } else if (kind == 2) {
        top = hover ? RGB(76, 240, 186) : RGB(46, 226, 168);
        bot = hover ? RGB(30, 194, 146) : RGB(22, 170, 128);
        border = THEME_GREEN; txt = RGB(4, 28, 26);
    } else if (kind == 1) {
        top = hover ? RGB(32, 128, 110) : RGB(24, 104, 92);
        bot = hover ? RGB(18, 90, 84) : RGB(14, 70, 68);
        border = THEME_GREEN; txt = THEME_TEXT;
    } else if (kind == 4) {
        top = hover ? RGB(255, 92, 118) : THEME_ALERT;
        bot = hover ? RGB(214, 34, 68) : RGB(186, 24, 56);
        border = THEME_ALERT_HI; txt = RGB(255, 250, 250);
    } else if (kind == 3) {
        top = hover ? RGB(72, 52, 58) : RGB(48, 40, 46);
        bot = hover ? RGB(44, 34, 42) : RGB(30, 28, 36);
        border = hover ? RGB(210, 130, 132) : RGB(140, 92, 96);
        txt = RGB(245, 200, 196);
    } else {
        top = hover ? blendColor(THEME_BTN_TOP, THEME_GREEN, 16) : THEME_BTN_TOP;
        bot = hover ? blendColor(THEME_BTN_BOTTOM, THEME_GREEN, 10) : THEME_BTN_BOTTOM;
        border = hover ? THEME_GREEN : THEME_BTN_BORDER;
        txt = THEME_TEXT;
    }
    fillVertGradient(hdc, &r, top, bot);
    pen = CreatePen(PS_SOLID, 1, border);
    oldPen = (HPEN)SelectObject(hdc, pen);
    oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, r.left, r.top, r.right, r.bottom);
    if (kind == 1 && !disabled) {
        RECT bar = r;
        HBRUSH br = CreateSolidBrush(THEME_GREEN);
        bar.right = r.left + UI_SCALE(4);
        FillRect(hdc, &bar, br);
        DeleteObject(br);
    }
    if (hover && !disabled) {
        RECT glow = r;
        HBRUSH br = CreateSolidBrush(THEME_CYAN);
        glow.left = r.right - UI_SCALE(3);
        glow.top = r.top + UI_SCALE(6);
        glow.bottom = r.bottom - UI_SCALE(6);
        FillRect(hdc, &glow, br);
        DeleteObject(br);
    }
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, txt);
    SelectObject(hdc, (kind == 2) ? g_hFontBold : g_hFont);
    DrawTextW(hdc, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (state & ODS_FOCUS) {
        RECT f = r;
        f.left += UI_SCALE(3); f.top += UI_SCALE(3);
        f.right -= UI_SCALE(3); f.bottom -= UI_SCALE(3);
        DrawFocusRect(hdc, &f);
    }
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

/* ---------------- UTF-8 <-> UTF-16 转换 ---------------- */

static int utf8ToWide(const char *s, wchar_t *w, int wcap)
{
    int n;
    if (w == NULL || wcap <= 0) return 0;
    w[0] = L'\0';
    if (s == NULL || s[0] == '\0') return 0;
    n = MultiByteToWideChar(CP_UTF8, 0, s, -1, w, wcap);
    if (n <= 0) { w[0] = L'\0'; return 0; }
    return n - 1;
}

static void wideToUtf8(const wchar_t *w, char *s, int cap)
{
    int n;
    if (s == NULL || cap <= 0) return;
    s[0] = '\0';
    if (w == NULL) return;
    n = WideCharToMultiByte(CP_UTF8, 0, w, -1, s, cap, NULL, NULL);
    if (n <= 0) s[0] = '\0';
}

static void setTextUtf8(HWND h, const char *s)
{
    wchar_t w[8192];
    if (h == NULL) return;
    utf8ToWide(s, w, (int)(sizeof(w) / sizeof(w[0])));
    SetWindowTextW(h, w);
}

static void getTextUtf8(HWND h, char *s, int cap)
{
    wchar_t w[1024];
    if (h == NULL || s == NULL || cap <= 0) { if (s) s[0] = '\0'; return; }
    GetWindowTextW(h, w, (int)(sizeof(w) / sizeof(w[0])));
    wideToUtf8(w, s, cap);
    trim(s);
}

static int msgBoxUtf8(HWND h, const char *text, const char *cap, UINT flags)
{
    wchar_t wt[4096], wc[128];
    utf8ToWide(text, wt, (int)(sizeof(wt) / sizeof(wt[0])));
    utf8ToWide(cap, wc, (int)(sizeof(wc) / sizeof(wc[0])));
    return MessageBoxW(h, wt, wc, flags);
}

static void showInfo(const char *msg)
{
    msgBoxUtf8(g_hMain ? g_hMain : g_hLogin, msg, "操作结果", MB_OK | MB_ICONINFORMATION);
}

static void showWarn(const char *msg)
{
    msgBoxUtf8(g_hMain ? g_hMain : g_hLogin, msg, "提示", MB_OK | MB_ICONWARNING);
}

static void showResult(int rc, const char *msg)
{
    dhOnAction(rc == SVC_OK, msg);
    if (rc == SVC_OK) showInfo(msg);
    else showWarn(msg);
}

static void setMemo(const char *text)
{
    if (g_hMemo != NULL) setTextUtf8(g_hMemo, text);
}

/* ---------------- 控件与 ListView 辅助 ---------------- */

static void applyFont(HWND h, HFONT f)
{
    if (h != NULL) SendMessageW(h, WM_SETFONT, (WPARAM)f, TRUE);
}

static HWND addCtrl(HWND parent, const char *cls, const char *text,
                    DWORD style, int x, int y, int w, int h, int id, DWORD ex)
{
    wchar_t wc[256], wcls[64];
    HWND ctrl;
    utf8ToWide(cls, wcls, (int)(sizeof(wcls) / sizeof(wcls[0])));
    utf8ToWide(text, wc, (int)(sizeof(wc) / sizeof(wc[0])));
    ctrl = CreateWindowExW(ex, wcls, wc, style, x, y, w, h, parent,
                           (HMENU)(INT_PTR)id, g_hInst, NULL);
    applyFont(ctrl, g_hFont);
    return ctrl;
}

static void lvInsertCols(const FuncDef *d)
{
    LVCOLUMNW col;
    wchar_t w[64];
    int i;
    if (g_hList == NULL) return;
    for (i = 0; i < g_colCount; i++)
        SendMessageW(g_hList, LVM_DELETECOLUMN, 0, 0);
    g_colCount = 0;
    for (i = 0; i < d->colCount; i++) {
        memset(&col, 0, sizeof(col));
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        col.cx = d->colW[i];
        col.iSubItem = i;
        utf8ToWide(d->col[i], w, (int)(sizeof(w) / sizeof(w[0])));
        col.pszText = w;
        SendMessageW(g_hList, LVM_INSERTCOLUMNW, (WPARAM)i, (LPARAM)&col);
        g_colCount++;
    }
}

static void lvClear(void)
{
    if (g_hList != NULL) ListView_DeleteAllItems(g_hList);
}

/* row 为 '|' 分隔的文本行 */
static void lvAddRow(const char *row)
{
    LVITEMW item;
    wchar_t w[256];
    char part[256];
    const char *p = row;
    int idx, sub = 0;

    if (g_hList == NULL || row == NULL) return;
    memset(&item, 0, sizeof(item));
    item.mask = LVIF_TEXT;
    item.iItem = ListView_GetItemCount(g_hList);
    item.iSubItem = 0;
    if (*p) {
        const char *q = strchr(p, '|');
        int len = q ? (int)(q - p) : (int)strlen(p);
        if (len >= (int)sizeof(part)) len = (int)sizeof(part) - 1;
        memcpy(part, p, len);
        part[len] = '\0';
        utf8ToWide(part, w, (int)(sizeof(w) / sizeof(w[0])));
        item.pszText = w;
    } else {
        w[0] = L'\0';
        item.pszText = w;
    }
    idx = (int)SendMessageW(g_hList, LVM_INSERTITEMW, 0, (LPARAM)&item);
    if (idx < 0) return;
    p = strchr(p, '|');
    while (p != NULL && sub < MAX_COLS - 1) {
        const char *q;
        int len;
        p++;
        q = strchr(p, '|');
        len = q ? (int)(q - p) : (int)strlen(p);
        if (len >= (int)sizeof(part)) len = (int)sizeof(part) - 1;
        memcpy(part, p, len);
        part[len] = '\0';
        utf8ToWide(part, w, (int)(sizeof(w) / sizeof(w[0])));
        sub++;
        {
            LVITEMW subItem;
            memset(&subItem, 0, sizeof(subItem));
            subItem.iItem = idx;
            subItem.iSubItem = sub;
            subItem.pszText = w;
            SendMessageW(g_hList, LVM_SETITEMTEXTW, (WPARAM)idx, (LPARAM)&subItem);
        }
        p = q;
    }
}

static void lvGetCell(int row, int col, char *buf, int size)
{
    wchar_t w[256];
    if (buf == NULL || size <= 0) return;
    buf[0] = '\0';
    if (g_hList == NULL) return;
    {
        LVITEMW item;
        memset(&item, 0, sizeof(item));
        item.iItem = row;
        item.iSubItem = col;
        item.cchTextMax = (int)(sizeof(w) / sizeof(w[0]));
        item.pszText = w;
        SendMessageW(g_hList, LVM_GETITEMTEXTW, (WPARAM)row, (LPARAM)&item);
    }
    wideToUtf8(w, buf, size);
}

static void moneyText(int cents, char *buf, int size)
{
    int neg = 0;
    if (cents < 0) { neg = 1; cents = -cents; }
    snprintf(buf, size, "%s%d.%02d", neg ? "-" : "", cents / 100, cents % 100);
}

/* ---------------- 字段配置表 ---------------- */

static void setFieldEdit(FuncDef *d, int idx, const char *label)
{
    memset(&d->f[idx], 0, sizeof(d->f[idx]));
    d->f[idx].type = FLD_EDIT;
    d->f[idx].label = label;
}

static void setFieldCombo(FuncDef *d, int idx, const char *label, ...)
{
    va_list ap;
    int k;
    memset(&d->f[idx], 0, sizeof(d->f[idx]));
    d->f[idx].type = FLD_COMBO;
    d->f[idx].label = label;
    va_start(ap, label);
    for (k = 0; k < 6; k++) {
        const char *opt = va_arg(ap, const char *);
        if (opt == NULL) break;
        d->f[idx].opt[k] = opt;
    }
    va_end(ap);
}

static void initDefs(void)
{
    int fn, i;
    for (i = 0; i < 11; i++) memset(&g_defs[i], 0, sizeof(FuncDef));

#define F_EDIT(idx, lab)  setFieldEdit(&g_defs[fn], idx, lab)
#define F_COMBO(idx, lab, ...) setFieldCombo(&g_defs[fn], idx, lab, __VA_ARGS__, NULL)
#define B(idx, lab)       g_defs[fn].btn[idx] = lab
#define C(idx, lab, w)    do { g_defs[fn].col[idx] = lab; g_defs[fn].colW[idx] = w; } while (0)

    /* 功能 1：成员信息管理 */
    fn = 1;
    g_defs[fn].title = "功能 1：宿舍成员信息管理（管理员）";
    F_EDIT(0, "宿舍号"); F_EDIT(1, "学号"); F_EDIT(2, "姓名"); F_EDIT(3, "联系方式");
    F_COMBO(4, "角色", "管理员", "宿舍长", "普通学生", NULL, NULL, NULL);
    F_EDIT(5, "入住日期"); F_EDIT(6, "退宿日期");
    B(0, "刷新列表"); B(1, "新增成员"); B(2, "修改成员"); B(3, "退宿标记");
    B(4, "设为宿舍长"); B(5, "删除成员"); B(6, "新增宿舍");
    C(0, "宿舍", 80); C(1, "学号", 115); C(2, "姓名", 75); C(3, "电话", 100);
    C(4, "角色", 80); C(5, "入住", 90); C(6, "退宿", 90);
    g_defs[fn].colCount = 7;

    /* 功能 2：水电表读数录入 */
    fn = 2;
    g_defs[fn].title = "功能 2：水电表读数录入（管理员全楼 / 宿舍长本宿舍）";
    F_EDIT(0, "宿舍号"); F_EDIT(1, "月份");
    F_EDIT(2, "上期水表"); F_EDIT(3, "本期水表");
    F_EDIT(4, "上期电表"); F_EDIT(5, "本期电表");
    F_EDIT(6, "抄表日期"); F_EDIT(7, "照片路径"); F_EDIT(8, "操作人");
    B(0, "带出上期"); B(1, "试算费用"); B(2, "保存读数"); B(3, "刷新列表"); B(4, "清空表单");
    C(0, "账单编号", 110); C(1, "宿舍", 70); C(2, "月份", 65); C(3, "上期水", 65);
    C(4, "本期水", 65); C(5, "上期电", 65); C(6, "本期电", 65); C(7, "抄表日期", 85);
    C(8, "操作人", 65); C(9, "凭证路径", 110);
    g_defs[fn].colCount = 10;

    /* 功能 3：单价配置 */
    fn = 3;
    g_defs[fn].title = "功能 3：水电单价配置（仅管理员）";
    F_EDIT(0, "生效月份"); F_EDIT(1, "水价元/吨"); F_EDIT(2, "电价元/度");
    B(0, "刷新列表"); B(1, "保存单价"); B(2, "删除月份");
    C(0, "生效月份", 140); C(1, "水价元/吨", 180); C(2, "电价元/度", 180);
    g_defs[fn].colCount = 3;

    /* 功能 4：分摊规则与全员确认 */
    fn = 4;
    g_defs[fn].title = "功能 4：分摊规则、电器能耗与确认倒计时（宿舍长/管理员）";
    F_EDIT(0, "宿舍号"); F_EDIT(1, "月份");
    F_COMBO(2, "分摊模式", "平均分摊", "能耗加权", "自定义权重", NULL, NULL, NULL);
    F_EDIT(3, "成员学号"); F_EDIT(4, "电器名称"); F_EDIT(5, "功率 W"); F_EDIT(6, "时长 h");
    F_EDIT(7, "倒计时(时)");
    B(0, "初始化账单"); B(1, "保存模式"); B(2, "录入电器"); B(3, "核算账单");
    B(4, "未确认名单"); B(5, "设倒计时"); B(6, "刷新明细"); B(7, "催促未确认");
    C(0, "学号", 115); C(1, "姓名", 75); C(2, "权值Wh", 90); C(3, "应付(元)", 90);
    C(4, "确认", 65); C(5, "缴费", 65); C(6, "方式", 70); C(7, "备注", 150);
    g_defs[fn].colCount = 8;

    /* 功能 5：账单记录与历史查询 */
    fn = 5;
    g_defs[fn].title = "功能 5：账单记录与历史查询（含舍友确认入口）";
    F_EDIT(0, "宿舍筛选"); F_EDIT(1, "月份筛选"); F_EDIT(2, "账单编号"); F_EDIT(3, "确认学号");
    B(0, "刷新列表"); B(1, "查看明细"); B(2, "确认本期数据"); B(3, "导出文本");
    C(0, "账单编号", 145); C(1, "宿舍", 70); C(2, "账期", 70); C(3, "模式", 165);
    C(4, "水费(元)", 75); C(5, "电费(元)", 75); C(6, "合计(元)", 75);
    C(7, "全员确认", 70); C(8, "截止/状态", 100);
    g_defs[fn].colCount = 9;

    /* 功能 6：缴费状态管理 */
    fn = 6;
    g_defs[fn].title = "功能 6：缴费状态管理（未缴 / 已缴 + 备注）";
    F_EDIT(0, "账单编号"); F_EDIT(1, "成员学号");
    F_COMBO(2, "缴费方式", PAY_CHANNEL_LIST, NULL);
    F_EDIT(3, "备注");
    B(0, "刷新列表"); B(1, "标记已缴"); B(2, "撤销已缴"); B(3, "查看账单明细");
    B(4, "催促未缴");
    C(0, "账单编号", 145); C(1, "宿舍", 70); C(2, "账期", 70); C(3, "模式", 165);
    C(4, "水费(元)", 75); C(5, "电费(元)", 75); C(6, "合计(元)", 75);
    C(7, "全员确认", 70); C(8, "截止/状态", 100);
    g_defs[fn].colCount = 9;

    /* 功能 7：账单导出与对账展示 */
    fn = 7;
    g_defs[fn].title = "功能 7：账单导出与对账展示（可一键复制发宿舍群）";
    F_EDIT(0, "账单编号");
    B(0, "刷新列表"); B(1, "生成对账单"); B(2, "保存 TXT"); B(3, "复制发群");
    C(0, "账单编号", 145); C(1, "宿舍", 70); C(2, "账期", 70); C(3, "模式", 165);
    C(4, "水费(元)", 75); C(5, "电费(元)", 75); C(6, "合计(元)", 75);
    C(7, "全员确认", 70); C(8, "截止/状态", 100);
    g_defs[fn].colCount = 9;

    /* 功能 8：欠费提醒 */
    fn = 8;
    g_defs[fn].title = "功能 8：欠费提醒（宿舍号留空=查看权限内全部宿舍）";
    F_EDIT(0, "宿舍筛选");
    B(0, "生成提醒"); B(1, "保存 reminder.txt"); B(2, "复制文本"); B(3, "发送催促消息");
    C(0, "宿舍", 90); C(1, "账单编号", 115); C(2, "账期", 80);
    C(3, "学号", 120); C(4, "姓名", 80); C(5, "应付(元)", 100);
    g_defs[fn].colCount = 6;

    /* 功能 9：每月水电趋势统计 */
    fn = 9;
    g_defs[fn].title = "功能 9：每月水电趋势统计（GDI 柱状图 + trend.csv）";
    B(0, "刷新趋势"); B(1, "导出 trend.csv"); B(2, "保存趋势 TXT");
    C(0, "月份", 110); C(1, "用水(吨)", 120); C(2, "用电(度)", 120);
    C(3, "水费(元)", 120); C(4, "电费(元)", 120); C(5, "合计(元)", 120);
    g_defs[fn].colCount = 6;

    /* 功能 10：站内消息与催促通知 */
    fn = 10;
    g_defs[fn].title = "功能 10：消息中心与催促通知（管理员/宿舍长发送，成员接收）";
    F_EDIT(0, "接收人学号");
    F_COMBO(1, "消息类型", "普通通知", "催促未确认", "催促未缴费", NULL, NULL, NULL);
    F_EDIT(2, "宿舍筛选"); F_EDIT(3, "账期月份");
    F_EDIT(4, "通知内容");
    B(0, "刷新消息"); B(1, "发送通知"); B(2, "催促未确认");
    B(3, "催促未缴费"); B(4, "全部已读"); B(5, "清空已读");
    C(0, "状态", 70); C(1, "类型", 105); C(2, "发送人", 90);
    C(3, "时间", 135); C(4, "消息内容", 560); C(5, "关联账单", 150);
    g_defs[fn].colCount = 6;

#undef F_EDIT
#undef F_COMBO
#undef B
#undef C
}

/* ---------------- 字段读写 ---------------- */

static void setField(int idx, const char *value)
{
    HWND h;
    if (idx < 0 || idx >= MAX_FIELDS) return;
    h = g_hFields[idx];
    if (h == NULL) return;
    if (g_defs[g_activeFunc].f[idx].type == FLD_COMBO) {
        wchar_t w[256];
        int k;
        utf8ToWide(value, w, (int)(sizeof(w) / sizeof(w[0])));
        k = (int)SendMessageW(h, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)w);
        if (k >= 0) SendMessageW(h, CB_SETCURSEL, (WPARAM)k, 0);
    } else {
        setTextUtf8(h, value);
    }
}

static void setFieldInt(int idx, int value)
{
    HWND h;
    if (idx < 0 || idx >= MAX_FIELDS) return;
    h = g_hFields[idx];
    if (h == NULL) return;
    if (g_defs[g_activeFunc].f[idx].type == FLD_COMBO)
        SendMessageW(h, CB_SETCURSEL, (WPARAM)value, 0);
    else {
        char buf[64];
        snprintf(buf, sizeof(buf), "%d", value);
        setTextUtf8(h, buf);
    }
}

static void getField(int idx, char *buf, int size)
{
    if (buf == NULL || size <= 0) return;
    buf[0] = '\0';
    if (idx < 0 || idx >= MAX_FIELDS || g_hFields[idx] == NULL) return;
    getTextUtf8(g_hFields[idx], buf, size);
}

static int getFieldInt(int idx)
{
    char buf[64];
    if (idx < 0 || idx >= MAX_FIELDS || g_hFields[idx] == NULL) return 0;
    if (g_defs[g_activeFunc].f[idx].type == FLD_COMBO)
        return (int)SendMessageW(g_hFields[idx], CB_GETCURSEL, 0, 0);
    getField(idx, buf, sizeof(buf));
    return atoi(buf);
}

static void saveFieldCache(void)
{
    int f = g_activeFunc, i;
    if (f < 1 || f > 10) return;
    for (i = 0; i < MAX_FIELDS; i++) {
        if (g_defs[f].f[i].type == FLD_NONE || g_defs[f].f[i].label == NULL) continue;
        getField(i, g_fieldCache[f][i], FIELD_CACHE_LEN);
    }
    g_fieldCacheValid[f] = 1;
}

static void clearFieldCache(void)
{
    memset(g_fieldCache, 0, sizeof(g_fieldCache));
    memset(g_fieldCacheValid, 0, sizeof(g_fieldCacheValid));
}

/* 刷新登录页「快捷登录」按钮：显示已缓存的最近登录账号 */
static void refreshQuickLoginPane(HWND hwnd)
{
    int i;
    char label[160];
    for (i = 0; i < MAX_LOGIN_CACHE; i++) {
        if (i < g_loginCacheCount) {
            Role r = (Role)g_loginCache[i].role;
            if ((int)r < 0 || (int)r > 2) r = ROLE_MEMBER;
            snprintf(label, sizeof(label), "%s  ·  %s  ·  %s",
                     g_loginCache[i].name, g_loginCache[i].stuId, roleName(r));
            setTextUtf8(g_hQuickBtn[i], label);
            ShowWindow(g_hQuickBtn[i], SW_SHOW);
            ShowWindow(g_hQuickDel[i], SW_SHOW);
        } else {
            ShowWindow(g_hQuickBtn[i], SW_HIDE);
            ShowWindow(g_hQuickDel[i], SW_HIDE);
        }
    }
    ShowWindow(g_hQuickClear, g_loginCacheCount > 0 ? SW_SHOW : SW_HIDE);
    ShowWindow(g_hQuickEmpty, g_loginCacheCount > 0 ? SW_HIDE : SW_SHOW);
    (void)hwnd;
}

/* ---------------- 剪贴板与文本保存 ---------------- */

static int copyUtf8ToClipboard(const char *utf8)
{
    int n;
    HGLOBAL hMem;
    wchar_t *p;
    if (utf8 == NULL || utf8[0] == '\0') return 0;
    if (!OpenClipboard(g_hMain)) return 0;
    EmptyClipboard();
    n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    hMem = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)n * sizeof(wchar_t));
    if (hMem == NULL) { CloseClipboard(); return 0; }
    p = (wchar_t *)GlobalLock(hMem);
    if (p == NULL) { GlobalFree(hMem); CloseClipboard(); return 0; }
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, p, n);
    GlobalUnlock(hMem);
    if (SetClipboardData(CF_UNICODETEXT, hMem) == NULL) {
        GlobalFree(hMem);
        CloseClipboard();
        return 0;
    }
    CloseClipboard();
    return 1;
}

/* ---------------- 各功能的 ListView 刷新 ---------------- */

static void fillBillList(const char *filterDorm, const char *filterMonth)
{
    Bill *b;
    char w[32], e[32], t[32], when[64], line[512];
    lvClear();
    for (b = g_bills; b; b = b->next) {
        if (!inScope(&g_currentUser, b->dormId)) continue;
        if (filterDorm && filterDorm[0] && strcmp(filterDorm, b->dormId) != 0) continue;
        if (filterMonth && filterMonth[0] && strcmp(filterMonth, b->period) != 0) continue;
        moneyText(b->totalWaterCents, w, sizeof(w));
        moneyText(b->totalElecCents, e, sizeof(e));
        moneyText(b->totalCents, t, sizeof(t));
        if (b->confirmDeadline == 0) strcpy(when, "-");
        else if (b->allConfirmed) strcpy(when, b->autoConfirmed ? "已自动确认" : "已确认");
        else formatDeadline(b->confirmDeadline, when, sizeof(when));
        snprintf(line, sizeof(line), "%s|%s|%s|%s|%s|%s|%s|%s|%s",
                 b->billId, b->dormId, b->period, modeName(b->mode),
                 w, e, t, b->allConfirmed ? "是" : "否", when);
        lvAddRow(line);
    }
}

static void fillBillItems(Bill *b)
{
    BillItem *it;
    char pay[32], line[512];
    lvClear();
    if (b == NULL) return;
    for (it = b->items; it; it = it->next) {
        if (!it->active) continue;
        moneyText(it->payCents, pay, sizeof(pay));
        snprintf(line, sizeof(line), "%s|%s|%ld|%s|%s|%s|%s|%s",
                 it->stuId, it->name, it->weight, pay,
                 it->confirmed ? "已确认" : "未确认",
                 it->paid ? "已缴" : "未缴",
                 it->payMethod[0] ? it->payMethod : "-",
                 it->remark[0] ? it->remark : "-");
        lvAddRow(line);
    }
}

static void refreshFunc(int funcId)
{
    char buf[8192], csv[8192], msg[SVC_MSG_SIZE];
    char dorm[64], month[16];
    Bill *b;
    Reading *r;
    PriceConfig *p;
    Member *m;
    int cnt = 0;

    g_chartCount = 0;
    if (funcId == 9) g_chartStart = g_tick;
    switch (funcId) {
    case 1:
        lvClear();
        for (m = g_members; m; m = m->next) {
            if (!inScope(&g_currentUser, m->dormId)) continue;
            snprintf(buf, sizeof(buf), "%s|%s|%s|%s|%s|%d|%d",
                     m->dormId, m->stuId, m->name, m->phone,
                     roleName(m->role), m->checkInDate, m->checkOutDate);
            lvAddRow(buf);
        }
        setMemo("提示：点击列表行可把该成员信息带入上方表单，修改后点【修改成员】；退宿成员自动停止参与后续分摊。");
        break;
    case 2:
        lvClear();
        for (r = g_readings; r; r = r->next) {
            if (!inScope(&g_currentUser, r->dormId)) continue;
            snprintf(buf, sizeof(buf), "%s|%s|%s|%.2f|%.2f|%.2f|%.2f|%s|%s|%s",
                     r->billId, r->dormId, r->month,
                     r->waterPrev, r->waterCurr, r->elecPrev, r->elecCurr,
                     r->date, r->operator, r->photoPath[0] ? r->photoPath : "-");
            lvAddRow(buf);
        }
        setMemo("提示：月份格式 YYYYMM（如 202612）；先填宿舍号与月份，点【带出上期】读取上月读数；本期必须 >= 上期，同月不可重复录入。");
        break;
    case 3:
        lvClear();
        for (p = g_prices; p; p = p->next) {
            snprintf(buf, sizeof(buf), "%s|%.2f|%.2f", p->month, p->waterPrice, p->elecPrice);
            lvAddRow(buf);
        }
        setMemo("提示：月份格式 YYYYMM（如 202612）；水价 元/吨、电价 元/度。学校调价时新增生效月份，旧单价保留用于历史对账。");
        break;
    case 4:
        getField(0, dorm, sizeof(dorm));
        getField(1, month, sizeof(month));
        if (dorm[0] && month[0]) {
            b = findBill(dorm, month);
            if (b) {
                fillBillItems(b);
                svcCheckBillTimeout(b);
            } else lvClear();
        } else {
            lvClear();
            for (b = g_bills; b; b = b->next) {
                BillItem *it;
                if (!inScope(&g_currentUser, b->dormId)) continue;
                for (it = b->items; it; it = it->next) {
                    char pay[32];
                    if (!it->active) continue;
                    moneyText(it->payCents, pay, sizeof(pay));
                    snprintf(buf, sizeof(buf), "%s|%s|%ld|%s|%s|%s|%s|%s",
                             it->stuId, it->name, it->weight, pay,
                             it->confirmed ? "已确认" : "未确认",
                             it->paid ? "已缴" : "未缴",
                             it->payMethod[0] ? it->payMethod : "-",
                             it->remark[0] ? it->remark : "-");
                    lvAddRow(buf);
                }
            }
        }
        setMemo("提示：月份格式 YYYYMM（如 202612）。电费按各成员电器 Σ(功率W×时长h) 加权，水费按在宿人数均摊；最大余数法补尾差，总额一分不差。");
        break;
    case 5:
    case 6:
    case 7:
        getField(0, dorm, sizeof(dorm));
        getField(1, month, sizeof(month));
        if (funcId == 6) { dorm[0] = '\0'; month[0] = '\0'; }
        if (funcId == 7) { month[0] = '\0'; }
        fillBillList(dorm, month);
        if (funcId == 6)
            setMemo("提示：缴费方式下方实时显示对应支付二维码（微信/支付宝/银行），扫码付款后请在备注填写单号；收款链接可在 paycodes.txt 中改成自己的真实收款码。");
        else
            setMemo("提示：点击账单行可自动填入账单编号；先在功能 2 录入读数、功能 4 完成核算与全员确认后再查看明细。");
        break;
    case 8:
        lvClear();
        getField(0, dorm, sizeof(dorm));
        if (svcBuildReminder(dorm[0] ? dorm : NULL, buf, sizeof(buf), &cnt) == SVC_OK) {
            Bill *bb;
            BillItem *it;
            for (bb = g_bills; bb; bb = bb->next) {
                if (!inScope(&g_currentUser, bb->dormId)) continue;
                if (dorm[0] && strcmp(dorm, bb->dormId) != 0) continue;
                for (it = bb->items; it; it = it->next) {
                    char pay[32], line[400];
                    if (!it->active || it->paid || bb->totalCents <= 0) continue;
                    moneyText(it->payCents, pay, sizeof(pay));
                    snprintf(line, sizeof(line), "%s|%s|%s|%s|%s|%s",
                             bb->dormId, bb->billId, bb->period,
                             it->stuId, it->name, pay);
                    lvAddRow(line);
                }
            }
            setMemo(buf);
        }
        break;
    case 9:
        svcBuildTrend(buf, sizeof(buf), csv, sizeof(csv));
        {
            const char *p = strchr(csv, '\n');
            int n = 0;
            g_chartCount = 0;
            if (p != NULL) {
                p++;
                while (*p && n < MAX_CHART) {
                    const char *q = strchr(p, '\n');
                    int len = q ? (int)(q - p) : (int)strlen(p);
                    char line[256], mon[16];
                    double wu, eu, wc, ec, tot;
                    if (len >= (int)sizeof(line)) len = (int)sizeof(line) - 1;
                    memcpy(line, p, len);
                    line[len] = '\0';
                    if (sscanf(line, "%15[^,],%lf,%lf,%lf,%lf,%lf",
                               mon, &wu, &eu, &wc, &ec, &tot) == 6) {
                        strcpy(g_chartMonth[n], mon);
                        g_chartWater[n] = wc;
                        g_chartElec[n] = ec;
                        g_chartTotal[n] = tot;
                        n++;
                    }
                    p = q ? q + 1 : NULL;
                }
            }
            g_chartCount = n;
        }
        lvClear();
        {
            const char *p = strchr(csv, '\n');
            if (p != NULL) {
                p++;
                while (*p) {
                    const char *q = strchr(p, '\n');
                    int len = q ? (int)(q - p) : (int)strlen(p);
                    char line[256], mon[16], wu[32], eu[32], wc[32], ec[32], tot[32];
                    if (len >= (int)sizeof(line)) len = (int)sizeof(line) - 1;
                    memcpy(line, p, len);
                    line[len] = '\0';
                    if (sscanf(line, "%15[^,],%31[^,],%31[^,],%31[^,],%31[^,],%31[^,]",
                               mon, wu, eu, wc, ec, tot) == 6) {
                        char row[400];
                        snprintf(row, sizeof(row), "%s|%s|%s|%s|%s|%s", mon, wu, eu, wc, ec, tot);
                        lvAddRow(row);
                    }
                    p = q ? q + 1 : NULL;
                }
            }
        }
        if (g_chartCount == 0) setMemo("暂无读数记录，请先在功能 2 录入水电表读数。");
        break;
    case 10: {
        int total = 0, unread = 0, urges = 0;
        Message *p;
        lvClear();
        for (p = g_messages; p; p = p->next) {
            if (strcmp(p->toStuId, g_currentUser.stuId) != 0) continue;
            total++;
            if (!p->read) unread++;
            if (!p->read && p->type != MSG_NOTICE) urges++;
        }
        /* 最新消息显示在最上方 */
        for (p = g_messages; p; p = p->next) {
            char when[64], row[1024];
            struct tm *lt;
            if (strcmp(p->toStuId, g_currentUser.stuId) != 0) continue;
            lt = p->createdAt ? localtime(&p->createdAt) : NULL;
            if (lt) strftime(when, sizeof(when), "%Y-%m-%d %H:%M", lt);
            else strcpy(when, "未知时间");
            snprintf(row, sizeof(row), "%s|%s|%s|%s|%s|%s",
                     p->read ? "已读" : "未读", msgTypeName(p->type),
                     p->fromName, when, p->content,
                     p->billId[0] ? p->billId : "-");
            lvAddRow(row);
        }
        snprintf(buf, sizeof(buf),
                 "消息统计：共 %d 条，未读 %d 条（其中催促 %d 条）。\n"
                 "管理员或宿舍长可发送普通通知、催促未确认与未缴费用；成员登录后会自动弹出未读催促提醒。\n"
                 "提示：点击【全部已读】清除未读标记，【清空已读】仅删除自己已读的消息。",
                 total, unread, urges);
        setMemo(buf);
        break;
    }
    default:
        break;
    }
    (void)msg;
    InvalidateRect(g_hPane, NULL, FALSE);
}

/* ---------------- 功能 9 柱状图绘制 ---------------- */

/* 柱状图生长缓动：约 0.5 秒完成，进入/刷新时重播 */
static int chartAnimPct(void)
{
    int p;
    if (g_chartStart < 0) return 100;
    p = (g_tick - g_chartStart) * 10;
    if (p >= 100) return 100;
    if (p < 0) p = 0;
    return 100 - (100 - p) * (100 - p) / 100;
}

/* 确定性粒子哈希：避免 rand 全局状态，保证每帧图案稳定、仅亮度轻微律动 */
static unsigned chartHash(int a, int b, int c)
{
    unsigned x = (unsigned)(a * 374761393 + b * 668265263 + c * 1442695041);
    x = (x ^ (x >> 13)) * 1274126177u;
    return x ^ (x >> 16);
}

static void chartDot(HDC hdc, int x, int y, COLORREF c, int big)
{
    SetPixelV(hdc, x, y, c);
    if (big) {
        SetPixelV(hdc, x + 1, y, c);
        SetPixelV(hdc, x, y + 1, c);
        SetPixelV(hdc, x + 1, y + 1, c);
    }
}

/* 柱体颗粒纹理：在矩形段内铺确定性磨砂颗粒 */
static void chartGrain(HDC hdc, int x, int y, int w, int h,
                       COLORREF base, int seed, int drift)
{
    int gx, gy, stepX = UI_SCALE(5), stepY = UI_SCALE(5);
    if (w <= 2 || h <= 2) return;
    if (stepX < 4) stepX = 4;
    if (stepY < 4) stepY = 4;
    for (gy = 2; gy < h - 2; gy += stepY) {
        for (gx = 2; gx < w - 2; gx += stepX) {
            unsigned r = chartHash(seed, gx, gy);
            int kind = (int)(r % 10);
            int jitterX = (int)((r >> 4) % 3) - 1;
            int jitterY = (int)((r >> 8) % 3) - 1;
            COLORREF c;
            if (kind > 7) continue;
            if (kind < 4)
                c = blendColor(base, RGB(255, 255, 255), 28 + (int)((r >> 12) % 30));
            else
                c = blendColor(base, RGB(2, 18, 24), 22 + (int)((r >> 16) % 24));
            if (drift) {
                int glow = (int)((g_tick / 20 + (int)(r >> 20)) % 12);
                if (glow == 0) c = blendColor(c, THEME_TEXT, 18);
            }
            chartDot(hdc, x + gx + jitterX, y + gy + jitterY, c,
                     kind == 0 || kind == 1);
        }
    }
}

/* 柱段内数值标注：深色胶囊底 + 彩色粗体，空间不足时自动省略 */
static void chartLabelInBar(HDC hdc, int x, int y, int w, int h,
                            const char *text, COLORREF fg)
{
    wchar_t wtext[128];
    SIZE sz;
    int tx, ty;
    RECT r;
    HBRUSH br;
    if (w < UI_SCALE(58) || h < UI_SCALE(14)) return;
    utf8ToWide(text, wtext, (int)(sizeof(wtext) / sizeof(wtext[0])));
    SelectObject(hdc, g_hFontBold);
    GetTextExtentPoint32W(hdc, wtext, (int)wcslen(wtext), &sz);
    if (sz.cx + UI_SCALE(10) > w) return;
    tx = x + (w - sz.cx) / 2;
    ty = y + (h - sz.cy) / 2;
    r.left = tx - UI_SCALE(5); r.top = ty - UI_SCALE(1);
    r.right = tx + sz.cx + UI_SCALE(5); r.bottom = ty + sz.cy + UI_SCALE(1);
    br = CreateSolidBrush(RGB(6, 30, 38));
    FillRect(hdc, &r, br);
    DeleteObject(br);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, fg);
    TextOutW(hdc, tx, ty, wtext, (int)wcslen(wtext));
}

static void drawChart(HDC hdc)
{
    RECT rc, hdr, seg;
    int i, n = g_chartCount, anim = chartAnimPct();
    double maxV = 1.0;
    int left, right, top, bottom;
    int plotW, plotH, step, barW;
    HPEN hPen, hGrid;
    HFONT hOldFont;
    char txt[64];
    wchar_t wt[128];
    SIZE sz;

    rc.left = g_chartX; rc.top = g_chartY;
    rc.right = g_chartX + g_chartW; rc.bottom = g_chartY + g_chartH;
    left = rc.left + UI_SCALE(64);
    right = rc.right - UI_SCALE(22);
    top = rc.top + UI_SCALE(76);
    bottom = rc.bottom - UI_SCALE(38);

    hOldFont = (HFONT)SelectObject(hdc, g_hFont);
    if (right <= left + 40 || bottom <= top + 40) {
        SelectObject(hdc, hOldFont);
        return;
    }
    fillVertGradient(hdc, &rc, RGB(14, 48, 56), RGB(6, 20, 27));
    drawTechGrid(hdc, &rc, UI_SCALE(44), THEME_GRID, 0);

    /* 标题栏：左侧亮青标识条 + 渐变头 */
    hdr = rc;
    hdr.bottom = rc.top + UI_SCALE(42);
    fillVertGradient(hdc, &hdr, RGB(12, 72, 78), RGB(10, 46, 54));
    seg = hdr; seg.right = seg.left + UI_SCALE(5);
    {
        HBRUSH br = CreateSolidBrush(THEME_GREEN);
        FillRect(hdc, &seg, br);
        DeleteObject(br);
    }
    {
        RECT beam = hdr;
        drawScanBeam(hdc, &beam, RGB(12, 72, 78), 120);
    }
    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_hFontBold);
    SetTextColor(hdc, THEME_TEXT);
    utf8ToWide("每月用电 / 水费趋势 · 费用对比（元）", wt, 128);
    TextOutW(hdc, rc.left + UI_SCALE(16), rc.top + UI_SCALE(10), wt, (int)wcslen(wt));

    /* 右上图例：青色水费、绿色电费 */
    {
        int lx = rc.right - UI_SCALE(210);
        int ly = rc.top + UI_SCALE(14);
        HBRUSH br;
        br = CreateSolidBrush(THEME_CYAN);
        seg.left = lx; seg.top = ly; seg.right = lx + UI_SCALE(12); seg.bottom = ly + UI_SCALE(12);
        FillRect(hdc, &seg, br); DeleteObject(br);
        SelectObject(hdc, g_hFont);
        SetTextColor(hdc, THEME_TEXT_DIM);
        utf8ToWide("水费", wt, 128);
        TextOutW(hdc, lx + UI_SCALE(16), ly - UI_SCALE(2), wt, (int)wcslen(wt));

        lx += UI_SCALE(92);
        br = CreateSolidBrush(THEME_GREEN);
        seg.left = lx; seg.top = ly; seg.right = lx + UI_SCALE(12); seg.bottom = ly + UI_SCALE(12);
        FillRect(hdc, &seg, br); DeleteObject(br);
        utf8ToWide("电费", wt, 128);
        TextOutW(hdc, lx + UI_SCALE(16), ly - UI_SCALE(2), wt, (int)wcslen(wt));
    }

    hPen = CreatePen(PS_SOLID, 1, THEME_LINE);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    SelectObject(hdc, hPen);
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    drawCornerTicks(hdc, &rc, UI_SCALE(18));

    /* 背景星尘颗粒：低对比度柔和呼吸，不闪 */
    {
        int gx, gy, gw = right - left, gh = bottom - top;
        int gap = UI_SCALE(26);
        if (gap < 18) gap = 18;
        for (gy = 8; gy < gh - 8; gy += gap) {
            for (gx = 8; gx < gw - 8; gx += gap) {
                unsigned r = chartHash(gx, gy, 99);
                int ox = (int)((r >> 3) % 16) - 8;
                int oy = (int)((r >> 9) % 16) - 8;
                int glow = (int)((g_tick / 20 + (int)(r >> 15)) % 14);
                COLORREF c = blendColor(THEME_GRID, THEME_CYAN, glow < 5 ? 38 : 25);
                chartDot(hdc, left + gx + ox, top + gy + oy, c, (r & 3) == 0);
            }
        }
    }

    SetBkMode(hdc, TRANSPARENT);
    if (n <= 0) {
        SetTextColor(hdc, THEME_TEXT_DIM);
        utf8ToWide("暂无数据", wt, 64);
        TextOutW(hdc, rc.left + UI_SCALE(16), top + UI_SCALE(30), wt, (int)wcslen(wt));
        SelectObject(hdc, hOldFont);
        DeleteObject(hPen);
        return;
    }
    for (i = 0; i < n; i++)
        if (g_chartTotal[i] > maxV) maxV = g_chartTotal[i];

    plotW = right - left;
    plotH = bottom - top;
    step = plotW / n;
    barW = step - UI_SCALE(26);
    if (barW > UI_SCALE(96)) barW = UI_SCALE(96);
    if (barW < 14) barW = 14;

    /* 虚线网格与刻度 */
    hGrid = CreatePen(PS_DOT, 1, THEME_LINE);
    SelectObject(hdc, hGrid);
    SetTextColor(hdc, THEME_TEXT_DIM);
    for (i = 0; i <= 4; i++) {
        int y = bottom - i * plotH / 4;
        MoveToEx(hdc, left, y, NULL);
        LineTo(hdc, right, y);
        snprintf(txt, sizeof(txt), "%.0f", maxV * i / 4.0);
        GetTextExtentPoint32A(hdc, txt, (int)strlen(txt), &sz);
        TextOutA(hdc, left - sz.cx - UI_SCALE(8), y - UI_SCALE(8), txt, (int)strlen(txt));
    }
    SelectObject(hdc, hPen);
    MoveToEx(hdc, left, bottom, NULL);
    LineTo(hdc, right, bottom);
    DeleteObject(hGrid);

    for (i = 0; i < n; i++) {
        int x = left + i * step + (step - barW) / 2;
        int hw = (int)((double)g_chartWater[i] / maxV * plotH * anim / 100);
        int he = (int)((double)g_chartElec[i] / maxV * plotH * anim / 100);
        int yWater, yElec, barTop;
        if (hw < 1 && g_chartWater[i] > 0) hw = 1;
        if (he < 1 && g_chartElec[i] > 0) he = 1;
        yWater = bottom - hw;
        yElec = yWater - he;
        barTop = yElec;

        /* 柱底柔和投影 */
        seg.left = x - UI_SCALE(3); seg.top = bottom;
        seg.right = x + barW + UI_SCALE(3); seg.bottom = bottom + UI_SCALE(4);
        {
            HBRUSH br = CreateSolidBrush(RGB(4, 14, 18));
            FillRect(hdc, &seg, br);
            DeleteObject(br);
        }
        /* 水费段：科技青渐变 + 颗粒纹理 */
        if (hw > 0) {
            seg.left = x; seg.top = yWater; seg.right = x + barW; seg.bottom = bottom;
            fillVertGradient(hdc, &seg, THEME_CYAN, RGB(14, 96, 138));
            chartGrain(hdc, x, yWater, barW, hw, THEME_CYAN, i * 31 + 1, 1);
            seg.left = x; seg.top = yWater; seg.right = x + UI_SCALE(3); seg.bottom = bottom;
            {
                HBRUSH br = CreateSolidBrush(blendColor(THEME_CYAN, THEME_TEXT, 45));
                FillRect(hdc, &seg, br);
                DeleteObject(br);
            }
            seg.left = x; seg.top = yWater; seg.right = x + barW; seg.bottom = yWater + UI_SCALE(3);
            {
                HBRUSH br = CreateSolidBrush(blendColor(THEME_CYAN, THEME_TEXT, 60));
                FillRect(hdc, &seg, br);
                DeleteObject(br);
            }
            if (anim >= 95) {
                snprintf(txt, sizeof(txt), "水 %.1f", g_chartWater[i]);
                chartLabelInBar(hdc, x, yWater, barW, hw, txt,
                                blendColor(THEME_CYAN, THEME_TEXT, 55));
            }
        }
        /* 电费段：环保绿渐变 + 颗粒纹理 */
        if (he > 0) {
            seg.left = x; seg.top = yElec; seg.right = x + barW; seg.bottom = yWater;
            fillVertGradient(hdc, &seg, THEME_GREEN, RGB(14, 128, 96));
            chartGrain(hdc, x, yElec, barW, he, THEME_GREEN, i * 31 + 7, 1);
            seg.left = x; seg.top = yElec; seg.right = x + UI_SCALE(3); seg.bottom = yWater;
            {
                HBRUSH br = CreateSolidBrush(blendColor(THEME_GREEN, THEME_TEXT, 45));
                FillRect(hdc, &seg, br);
                DeleteObject(br);
            }
            seg.left = x; seg.top = yElec; seg.right = x + barW; seg.bottom = yElec + UI_SCALE(3);
            {
                HBRUSH br = CreateSolidBrush(pulseColor(THEME_GREEN, THEME_TEXT, 40 + i * 5));
                FillRect(hdc, &seg, br);
                DeleteObject(br);
            }
            if (anim >= 95) {
                snprintf(txt, sizeof(txt), "电 %.1f", g_chartElec[i]);
                chartLabelInBar(hdc, x, yElec, barW, he, txt,
                                blendColor(THEME_GREEN, THEME_TEXT, 55));
            }
        }
        /* 柱顶升腾粒子：缓慢上浮、低对比度局部重绘 */
        {
            int k;
            for (k = 0; k < 12; k++) {
                unsigned r = chartHash(i, k, 53);
                int phase = (int)((g_tick + (int)(r >> 5)) % 56);
                int py = barTop - UI_SCALE(4) - phase;
                int px = x + (int)(r % (unsigned)(barW > 2 ? barW - 2 : 1));
                COLORREF c;
                if (py <= top + 2) continue;
                c = blendColor((k & 1) ? THEME_GREEN : THEME_CYAN,
                               THEME_TEXT, 78 - phase);
                chartDot(hdc, px, py, c, phase < 16 && (r & 3) == 0);
            }
        }
        /* 柱顶合计胶囊 + 醒目数字 */
        snprintf(txt, sizeof(txt), "%.1f", g_chartTotal[i]);
        SelectObject(hdc, g_hFontBold);
        SetTextColor(hdc, THEME_GREEN);
        GetTextExtentPoint32A(hdc, txt, (int)strlen(txt), &sz);
        {
            int cy = barTop - UI_SCALE(30);
            int cx = x + (barW - sz.cx) / 2 - UI_SCALE(8);
            int cw = sz.cx + UI_SCALE(16);
            int ch = UI_SCALE(22);
            HBRUSH br = CreateSolidBrush(RGB(8, 40, 44));
            if (cy < top + UI_SCALE(4)) cy = top + UI_SCALE(4);
            seg.left = cx; seg.top = cy; seg.right = cx + cw; seg.bottom = cy + ch;
            FillRect(hdc, &seg, br);
            DeleteObject(br);
            SelectObject(hdc, hPen);
            Rectangle(hdc, seg.left, seg.top, seg.right, seg.bottom);
            TextOutA(hdc, cx + UI_SCALE(8), cy + UI_SCALE(2), txt, (int)strlen(txt));
        }
        /* 月份标签 */
        SetTextColor(hdc, THEME_TEXT_DIM);
        SelectObject(hdc, g_hFontBold);
        GetTextExtentPoint32A(hdc, g_chartMonth[i], (int)strlen(g_chartMonth[i]), &sz);
        TextOutA(hdc, x + (barW - sz.cx) / 2, bottom + UI_SCALE(10),
                 g_chartMonth[i], (int)strlen(g_chartMonth[i]));
    }
    SelectObject(hdc, hOldFont);
    DeleteObject(hPen);
}

/* ---------------- 行选中回填表单 ---------------- */

static void onRowSelect(int row)
{
    char c0[256], c1[256], c2[256], c3[256], c4[256], c5[256];
    char c6[256], c7[256], c8[256];
    lvGetCell(row, 0, c0, sizeof(c0));
    lvGetCell(row, 1, c1, sizeof(c1));
    lvGetCell(row, 2, c2, sizeof(c2));
    lvGetCell(row, 3, c3, sizeof(c3));
    lvGetCell(row, 4, c4, sizeof(c4));
    lvGetCell(row, 5, c5, sizeof(c5));
    lvGetCell(row, 6, c6, sizeof(c6));
    lvGetCell(row, 7, c7, sizeof(c7));
    lvGetCell(row, 8, c8, sizeof(c8));

    switch (g_activeFunc) {
    case 1:
        setField(0, c0); setField(1, c1); setField(2, c2); setField(3, c3);
        if (strcmp(c4, "管理员") == 0) setFieldInt(4, 0);
        else if (strcmp(c4, "宿舍长") == 0) setFieldInt(4, 1);
        else setFieldInt(4, 2);
        setField(5, c5); setField(6, c6);
        strcpy(g_selStuId, c1);
        break;
    case 2:
        setField(0, c1); setField(1, c2);
        setField(2, c3); setField(3, c4); setField(4, c5); setField(5, c6);
        setField(6, c7); setField(7, c7); setField(8, c8);
        break;
    case 3:
        setField(0, c0); setField(1, c1); setField(2, c2);
        break;
    case 4:
        setField(3, c0);
        strcpy(g_selStuId, c0);
        break;
    case 5:
        setField(0, c1); setField(1, c2); setField(2, c0);
        strcpy(g_selBillId, c0);
        break;
    case 6:
    case 7:
        setField(0, c0);
        strcpy(g_selBillId, c0);
        break;
    case 8:
        setField(0, c0);
        break;
    case 10:
        if (c5[0] && strcmp(c5, "-") != 0) strcpy(g_selBillId, c5);
        break;
    default:
        break;
    }
}

/* ---------------- 各功能按钮动作 ---------------- */

static void onAction(int idx)
{
    char msg[SVC_MSG_SIZE], buf[8192], csv[8192];
    char f0[256], f1[256], f2[256], f3[256], f4[256], f5[256], f6[256], f7[256], f8[256];
    int rc;
    Bill *b;
    Reading rd;
    Member m;
    char line[512];

    getField(0, f0, sizeof(f0));
    getField(1, f1, sizeof(f1));
    getField(2, f2, sizeof(f2));
    getField(3, f3, sizeof(f3));
    getField(4, f4, sizeof(f4));
    getField(5, f5, sizeof(f5));
    getField(6, f6, sizeof(f6));
    getField(7, f7, sizeof(f7));
    getField(8, f8, sizeof(f8));

    switch (g_activeFunc) {
    /* ===== 功能 1：成员管理 ===== */
    case 1:
        if (idx == 0) { refreshFunc(1); return; }
        if (idx == 6) {
            rc = svcAddDorm(f0, msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(1);
            return;
        }
        if (idx == 5) {
            if (msgBoxUtf8(g_hMain, "确认删除该成员？删除后不可恢复。", "确认删除",
                           MB_YESNO | MB_ICONQUESTION) != IDYES) return;
            rc = svcDeleteMember(f1[0] ? f1 : g_selStuId, msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(1);
            return;
        }
        if (idx == 3) {
            rc = svcSetCheckOut(f1[0] ? f1 : g_selStuId, atoi(f6), msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(1);
            return;
        }
        if (idx == 4) {
            rc = svcAssignLeader(f0, f1[0] ? f1 : g_selStuId, msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(1);
            return;
        }
        memset(&m, 0, sizeof(m));
        strcpy(m.dormId, f0);
        strcpy(m.stuId, f1);
        strcpy(m.name, f2);
        strcpy(m.phone, f3);
        m.role = (Role)getFieldInt(4);
        m.checkInDate = atoi(f5);
        m.checkOutDate = atoi(f6);
        if (idx == 1) rc = svcAddMember(&m, msg, sizeof(msg));
        else if (idx == 2) rc = svcUpdateMember(g_selStuId[0] ? g_selStuId : f1, &m, msg, sizeof(msg));
        else return;
        showResult(rc, msg);
        refreshFunc(1);
        break;

    /* ===== 功能 2：读数录入 ===== */
    case 2:
        if (idx == 4) {
            setField(2, ""); setField(3, ""); setField(4, ""); setField(5, "");
            setField(6, ""); setField(7, "");
            return;
        }
        if (idx == 3) { refreshFunc(2); return; }
        memset(&rd, 0, sizeof(rd));
        strcpy(rd.dormId, f0);
        strcpy(rd.month, f1);
        rd.waterPrev = atof(f2);
        rd.waterCurr = atof(f3);
        rd.elecPrev = atof(f4);
        rd.elecCurr = atof(f5);
        strcpy(rd.date, f6);
        strcpy(rd.photoPath, f7);
        strcpy(rd.operator, f8[0] ? f8 : g_currentUser.name);
        if (idx == 0) {
            rc = svcPrevReading(f0, f1, &rd);
            if (rc == SVC_OK) {
                char tmp[32];
                snprintf(tmp, sizeof(tmp), "%.2f", rd.waterPrev); setField(2, tmp);
                snprintf(tmp, sizeof(tmp), "%.2f", rd.elecPrev); setField(4, tmp);
                snprintf(tmp, sizeof(tmp), "%.2f", rd.waterCurr); setField(3, tmp);
                snprintf(tmp, sizeof(tmp), "%.2f", rd.elecCurr); setField(5, tmp);
                strcpy(msg, "已带出上期水表/电表读数，请填写本期读数。");
            }
            showResult(rc, msg);
        } else if (idx == 1) {
            int wc = 0, ec = 0;
            rc = svcEstimateReading(&rd, &wc, &ec);
            if (rc == SVC_OK) {
                char w[32], e[32], t[32];
                moneyText(wc, w, sizeof(w));
                moneyText(ec, e, sizeof(e));
                moneyText(wc + ec, t, sizeof(t));
                snprintf(msg, sizeof(msg),
                         "试算结果：用水量 %.2f 吨，用电量 %.2f 度\n水费 %s 元，电费 %s 元，合计 %s 元。",
                         rd.waterCurr - rd.waterPrev, rd.elecCurr - rd.elecPrev, w, e, t);
                setMemo(msg);
                rc = SVC_OK;
            }
            showResult(rc, msg);
        } else if (idx == 2) {
            rc = svcAddReading(&rd, msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(2);
        }
        break;

    /* ===== 功能 3：单价配置 ===== */
    case 3:
        if (idx == 0) { refreshFunc(3); return; }
        if (idx == 1) {
            rc = svcSetPrice(f0, priceToCents(atof(f1)), priceToCents(atof(f2)), msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(3);
        } else if (idx == 2) {
            rc = svcDeletePrice(f0, msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(3);
        }
        break;

    /* ===== 功能 4：分摊与确认 ===== */
    case 4:
        if (idx == 0) {
            rc = svcGetOrCreateBill(f0, f1, msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(4);
        } else if (idx == 1) {
            rc = svcSetShareMode(f0, f1, (ShareMode)getFieldInt(2), msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(4);
        } else if (idx == 2) {
            rc = svcAddAppliance(f0, f1, f3, f4, atoi(f5), atof(f6), msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(4);
        } else if (idx == 3) {
            b = findBill(f0, f1);
            if (b == NULL) showWarn("本期账单尚未初始化，请先点【初始化账单】。");
            else {
                rc = svcCalcBill(b, msg, sizeof(msg));
                showResult(rc, msg);
                refreshFunc(4);
            }
        } else if (idx == 4) {
            b = findBill(f0, f1);
            if (b == NULL) showWarn("未找到本期账单。");
            else {
                BillItem *it;
                char when[64], out[8192];
                int total = 0, ok = 0;
                formatDeadline(b->confirmDeadline, when, sizeof(when));
                snprintf(out, sizeof(out),
                         "账单 %s 确认进度（模式：%s，截止：%s，超时自动确认：%s）\n----------------------------------------\n",
                         b->billId, modeName(b->mode), when,
                         b->autoConfirmed ? "是" : "否");
                for (it = b->items; it; it = it->next) {
                    if (!it->active) continue;
                    total++;
                    if (it->confirmed) ok++;
                    else {
                        char extra[128];
                        snprintf(extra, sizeof(extra), "未确认：%s（%s）\n", it->name, it->stuId);
                        strncat(out, extra, sizeof(out) - strlen(out) - 1);
                    }
                }
                snprintf(line, sizeof(line), "----------------------------------------\n已确认 %d/%d 人，%s\n",
                         ok, total, ok >= total && total > 0 ? "全员已通过，可核算账单" : "尚有成员未确认");
                strncat(out, line, sizeof(out) - strlen(out) - 1);
                setMemo(out);
                showInfo("未确认名单已显示在下方文本框。");
            }
        } else if (idx == 5) {
            rc = svcSetDeadline(f0, f1, atoi(f7), msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(4);
        } else if (idx == 6) {
            refreshFunc(4);
        } else if (idx == 7) {
            rc = svcUrgeUnconfirmed(f0, f1, msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(4);
        }
        break;

    /* ===== 功能 5：账单查询与确认 ===== */
    case 5:
        if (idx == 0) { refreshFunc(5); return; }
        b = findBillById(f2[0] ? f2 : g_selBillId);
        if (b == NULL) { showWarn("请先选择或填写账单编号。"); return; }
        if (idx == 1) {
            rc = svcExportBill(b->billId, buf, sizeof(buf), msg, sizeof(msg));
            if (rc == SVC_OK) setMemo(buf);
            showResult(rc, msg);
        } else if (idx == 2) {
            rc = svcConfirmBill(b->billId, f3, msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(5);
        } else if (idx == 3) {
            rc = svcExportBill(b->billId, buf, sizeof(buf), msg, sizeof(msg));
            if (rc == SVC_OK) {
                char fname[64];
                snprintf(fname, sizeof(fname), "账单_%s.txt", b->billId);
                rc = svcWriteTextFile(fname, buf);
                if (rc == SVC_OK) snprintf(msg, sizeof(msg), "账单已导出到 %s", fname);
            }
            showResult(rc, msg);
        }
        break;

    /* ===== 功能 6：缴费状态 ===== */
    case 6:
        if (idx == 0) { refreshFunc(6); return; }
        b = findBillById(f0[0] ? f0 : g_selBillId);
        if (b == NULL) { showWarn("请先选择或填写账单编号。"); return; }
        if (idx == 3) {
            BillItem *it;
            char pay[32], out[8192];
            out[0] = '\0';
            snprintf(line, sizeof(line), "账单 %s（%s，账期 %s）缴费明细\n", b->billId, b->dormId, b->period);
            strcat(out, line);
            for (it = b->items; it; it = it->next) {
                if (!it->active) continue;
                moneyText(it->payCents, pay, sizeof(pay));
                snprintf(line, sizeof(line), "%s | %s | 应付 %s 元 | %s | %s | %s\n",
                         it->stuId, it->name, pay, it->paid ? "已缴" : "未缴",
                         it->payMethod[0] ? it->payMethod : "-",
                         it->remark[0] ? it->remark : "-");
                strncat(out, line, sizeof(out) - strlen(out) - 1);
            }
            setMemo(out);
            return;
        }
        if (idx == 4) {
            rc = svcUrgeUnpaid(b->dormId, msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(6);
            break;
        }
        rc = svcSetPaid(b->billId, f1, idx == 1 ? 1 : 0, f2, f3, msg, sizeof(msg));
        showResult(rc, msg);
        refreshFunc(6);
        break;

    /* ===== 功能 7：导出与对账 ===== */
    case 7:
        if (idx == 0) { refreshFunc(7); return; }
        b = findBillById(f0[0] ? f0 : g_selBillId);
        if (b == NULL) { showWarn("请先选择或填写账单编号。"); return; }
        rc = svcExportBill(b->billId, buf, sizeof(buf), msg, sizeof(msg));
        if (rc != SVC_OK) { showWarn(msg); return; }
        setMemo(buf);
        if (idx == 1) showInfo(msg);
        else if (idx == 2) {
            char fname[64];
            snprintf(fname, sizeof(fname), "账单_%s.txt", b->billId);
            rc = svcWriteTextFile(fname, buf);
            showResult(rc, rc == SVC_OK ? "对账单文本已保存，可直接打开查看或发到宿舍群。" : msg);
        } else if (idx == 3) {
            if (copyUtf8ToClipboard(buf)) showInfo("对账单已复制到剪贴板，直接到宿舍群粘贴发送即可。");
            else showWarn("复制失败，请手动选中下方文本框内容复制。");
        }
        break;

    /* ===== 功能 8：欠费提醒 ===== */
    case 8: {
        int count = 0;
        rc = svcBuildReminder(f0, buf, sizeof(buf), &count);
        if (rc != SVC_OK) { showWarn("无权查询该宿舍欠费信息。"); return; }
        setMemo(buf);
        refreshFunc(8);
        if (idx == 0) {
            char m2[160];
            snprintf(m2, sizeof(m2), "已生成欠费提醒，共 %d 笔未缴，并显示在下方的文本框。", count);
            showInfo(m2);
        } else if (idx == 1) {
            showInfo("已保存 reminder.txt（与程序同目录）。");
        } else if (idx == 2) {
            if (copyUtf8ToClipboard(buf)) showInfo("欠费提醒已复制到剪贴板。");
            else showWarn("复制失败，请手动选中文本框内容复制。");
        } else if (idx == 3) {
            rc = svcUrgeUnpaid(f0, msg, sizeof(msg));
            showResult(rc, msg);
            refreshFunc(8);
        }
        break;
    }

    /* ===== 功能 9：趋势统计 ===== */
    case 9:
        svcBuildTrend(buf, sizeof(buf), csv, sizeof(csv));
        if (idx == 0) {
            refreshFunc(9);
            showInfo("月度趋势与柱状图已刷新。");
        } else if (idx == 1) {
            rc = svcWriteTextFile("trend.csv", csv);
            showResult(rc, rc == SVC_OK ? "趋势数据已保存为 trend.csv，可用 Excel 直接打开画图。" : "保存失败。");
        } else if (idx == 2) {
            rc = svcWriteTextFile("trend.txt", buf);
            showResult(rc, rc == SVC_OK ? "趋势统计文本已保存为 trend.txt。" : "保存失败。");
        }
        break;

    /* ===== 功能 10：消息中心与催促通知 ===== */
    case 10:
        if (idx == 0) { refreshFunc(10); return; }
        if (idx == 1) rc = svcSendNotice(f0, f4, msg, sizeof(msg));
        else if (idx == 2) rc = svcUrgeUnconfirmed(f2, f3, msg, sizeof(msg));
        else if (idx == 3) rc = svcUrgeUnpaid(f2, msg, sizeof(msg));
        else if (idx == 4) rc = svcMarkAllRead(g_currentUser.stuId, msg, sizeof(msg));
        else if (idx == 5) rc = svcClearReadMessages(g_currentUser.stuId, msg, sizeof(msg));
        else return;
        showResult(rc, msg);
        refreshFunc(10);
        break;
    default:
        break;
    }
}

/* ---------------- 网页式自适应布局 ---------------- */

static void layoutPaneControls(void)
{
    const FuncDef *d = &g_defs[g_activeFunc];
    int i, r, c, x, y, maxField = 0, fieldRows, btnCount = 0;
    int pad = PANE_PAD, colGap = UI_SCALE(24), labelW = UI_SCALE(92);
    int colW, ctrlW, formBottom, qrEnd = 0, btnY, btnH = UI_SCALE(34), btnGap = UI_SCALE(10), btnW;
    int listY, listH, remain, memoH, memoLabelY, memoY;
    int memoLabelH = UI_SCALE(22), memoGap = UI_SCALE(6), rowH = UI_SCALE(38);
    int totalBase = 0, usable;
    UINT flags = SWP_NOZORDER | SWP_NOACTIVATE;

    for (i = 0; i < MAX_FIELDS; i++)
        if (d->f[i].type != FLD_NONE && d->f[i].label != NULL) maxField = i;
    fieldRows = (maxField + 2) / 2;
    if (fieldRows < 1) fieldRows = 1;
    for (i = 0; i < MAX_BTNS; i++)
        if (d->btn[i] != NULL) btnCount++;

    colW = (g_paneW - pad * 2 - colGap) / 2;
    ctrlW = colW - labelW - UI_SCALE(10);
    if (ctrlW < UI_SCALE(120)) ctrlW = UI_SCALE(120);

    /* 字段标签 + 输入框/下拉框：两列自适应 */
    for (i = 0; i < MAX_FIELDS; i++) {
        if (d->f[i].type == FLD_NONE || d->f[i].label == NULL) continue;
        r = i / 2;
        c = i % 2;
        x = pad + c * (colW + colGap);
        y = UI_SCALE(40) + r * rowH;
        if (g_hLabels[i])
            SetWindowPos(g_hLabels[i], NULL, x, y + UI_SCALE(5), labelW, UI_SCALE(24), flags);
        if (g_hFields[i]) {
            int h = UI_SCALE(d->f[i].type == FLD_COMBO ? 200 : 28);
            SetWindowPos(g_hFields[i], NULL, x + labelW, y, ctrlW, h, flags);
        }
    }

    formBottom = UI_SCALE(40) + fieldRows * rowH;
    if (g_activeFunc == 6) {
        g_qrSize = UI_SCALE(168);
        g_qrX = pad + UI_SCALE(96);
        g_qrY = formBottom + UI_SCALE(6);
        qrEnd = g_qrY + g_qrSize + UI_SCALE(10);
    }
    btnY = (g_activeFunc == 6) ? qrEnd : formBottom + UI_SCALE(12);
    btnW = (g_paneW - pad * 2 - btnGap * (btnCount - 1)) / (btnCount > 0 ? btnCount : 1);
    if (btnW > UI_SCALE(148)) btnW = UI_SCALE(148);
    if (btnW < UI_SCALE(80)) btnW = UI_SCALE(80);
    for (i = 0; i < MAX_BTNS; i++) {
        if (g_hBtns[i])
            SetWindowPos(g_hBtns[i], NULL, pad + i * (btnW + btnGap), btnY, btnW, btnH, flags);
    }

    listY = btnY + btnH + UI_SCALE(14);
    remain = g_paneH - listY - UI_SCALE(14);
    if (remain < UI_SCALE(180)) remain = UI_SCALE(180);
    if (g_activeFunc == 9) {
        /* 柱状图为主视觉：数据表压缩，图表占约七成高度 */
        listH = remain * 26 / 100;
        if (listH < UI_SCALE(90)) listH = UI_SCALE(90);
        if (listH > UI_SCALE(190)) listH = UI_SCALE(190);
        g_chartX = pad;
        g_chartY = listY + listH + UI_SCALE(12);
        g_chartW = g_paneW - pad * 2;
        g_chartH = g_paneH - g_chartY - UI_SCALE(14);
        if (g_chartH < UI_SCALE(240)) g_chartH = UI_SCALE(240);
    } else {
        memoH = remain * 32 / 100;
        if (memoH < UI_SCALE(100)) memoH = UI_SCALE(100);
        listH = remain - memoH - memoLabelH - memoGap;
        if (listH < UI_SCALE(100)) {
            listH = UI_SCALE(100);
            memoH = remain - listH - memoLabelH - memoGap;
            if (memoH < UI_SCALE(70)) memoH = UI_SCALE(70);
        }
        memoLabelY = listY + listH + UI_SCALE(8);
        memoY = memoLabelY + memoLabelH;
        if (g_hMemoLabel)
            SetWindowPos(g_hMemoLabel, NULL, pad, memoLabelY, g_paneW - pad * 2, memoLabelH, flags);
        if (g_hMemo)
            SetWindowPos(g_hMemo, NULL, pad, memoY, g_paneW - pad * 2, memoH, flags);
    }
    if (g_hList != NULL) {
        SetWindowPos(g_hList, NULL, pad, listY, g_paneW - pad * 2, listH, flags);
        usable = g_paneW - pad * 2 - UI_SCALE(18);
        for (i = 0; i < d->colCount; i++) totalBase += d->colW[i];
        for (i = 0; i < g_colCount; i++) {
            int w = UI_SCALE(d->colW[i]);
            if (totalBase > 0 && usable > UI_SCALE(totalBase))
                w = (int)((double)UI_SCALE(d->colW[i]) * usable / UI_SCALE(totalBase) + 0.5);
            ListView_SetColumnWidth(g_hList, i, w);
        }
    }
}

static void layoutMainControls(void)
{
    int i, navBtnH = UI_SCALE(46), navGap = UI_SCALE(8), navY = BANNER_H + UI_SCALE(20);
    int logoutY, minLogoutY, sidePad = UI_SCALE(14);
    HWND hTitle, hLogout;
    UINT flags = SWP_NOZORDER | SWP_NOACTIVATE;

    g_paneW = g_cw - NAV_W;
    g_paneH = g_ch - BANNER_H;
    if (g_paneW < UI_SCALE(400)) g_paneW = UI_SCALE(400);
    if (g_paneH < UI_SCALE(300)) g_paneH = UI_SCALE(300);

    for (i = 1; i <= 10; i++) {
        if (g_hNav[i])
            SetWindowPos(g_hNav[i], NULL, sidePad, navY + (i - 1) * (navBtnH + navGap),
                         NAV_W - sidePad * 2, navBtnH, flags);
    }
    minLogoutY = navY + 10 * (navBtnH + navGap) + UI_SCALE(10);
    logoutY = BANNER_H + g_paneH - UI_SCALE(64);
    if (logoutY < minLogoutY) logoutY = minLogoutY;
    hLogout = GetDlgItem(g_hMain, ID_LOGOUT);
    if (hLogout)
        SetWindowPos(hLogout, NULL, sidePad, logoutY, NAV_W - sidePad * 2, UI_SCALE(44), flags);

    if (g_hPane != NULL) {
        SetWindowPos(g_hPane, NULL, NAV_W, BANNER_H, g_paneW, g_paneH, flags);
        hTitle = GetDlgItem(g_hPane, 999);
        if (hTitle)
            SetWindowPos(hTitle, NULL, PANE_PAD, UI_SCALE(10),
                         g_paneW - PANE_PAD * 2, UI_SCALE(28), flags);
        layoutPaneControls();
    }
    if (g_hMain != NULL)
        RedrawWindow(g_hMain, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    if (g_hPane != NULL)
        RedrawWindow(g_hPane, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

/* ---------------- 功能面板构建 ---------------- */

static void destroyPaneControls(void)
{
    int i;
    for (i = 0; i < MAX_FIELDS; i++) {
        if (g_hFields[i]) { DestroyWindow(g_hFields[i]); g_hFields[i] = NULL; }
        if (g_hLabels[i]) { DestroyWindow(g_hLabels[i]); g_hLabels[i] = NULL; }
    }
    for (i = 0; i < MAX_BTNS; i++) {
        if (g_hBtns[i]) { DestroyWindow(g_hBtns[i]); g_hBtns[i] = NULL; }
    }
    if (g_hList) { DestroyWindow(g_hList); g_hList = NULL; }
    if (g_hMemo) { DestroyWindow(g_hMemo); g_hMemo = NULL; }
    if (g_hMemoLabel) { DestroyWindow(g_hMemoLabel); g_hMemoLabel = NULL; }
    g_colCount = 0;
}

/* 自绘 ListView 表头：深青底 + 环保绿列标题，替代系统白色表头 */
static LRESULT CALLBACK HeaderWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        int count, i;
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, (HBRUSH)g_hHeaderBrush);
        count = (int)SendMessageW(hwnd, HDM_GETITEMCOUNT, 0, 0);
        for (i = 0; i < count; i++) {
            HDITEMW hdi;
            wchar_t w[128];
            RECT ic;
            memset(&hdi, 0, sizeof(hdi));
            hdi.mask = HDI_TEXT;
            hdi.pszText = w;
            hdi.cchTextMax = (int)(sizeof(w) / sizeof(w[0]));
            if (SendMessageW(hwnd, HDM_GETITEMW, (WPARAM)i, (LPARAM)&hdi) &&
                SendMessageW(hwnd, HDM_GETITEMRECT, (WPARAM)i, (LPARAM)&ic)) {
                RECT tr = ic;
                HPEN pen, oldPen;
                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, THEME_GREEN);
                SelectObject(hdc, g_hFont);
                DrawTextW(hdc, w, -1, &tr,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                pen = CreatePen(PS_SOLID, 1, THEME_LINE);
                oldPen = (HPEN)SelectObject(hdc, pen);
                MoveToEx(hdc, ic.right - 1, ic.top, NULL);
                LineTo(hdc, ic.right - 1, ic.bottom);
                SelectObject(hdc, oldPen);
                DeleteObject(pen);
            }
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    return CallWindowProcW(g_oldHeaderProc, hwnd, msg, wParam, lParam);
}

static void buildFuncPane(int funcId)
{
    const FuncDef *d = &g_defs[funcId];
    int i;
    char curMonth[16];
    wchar_t w[256];
    HWND hTitle;

    saveFieldCache();
    destroyPaneControls();
    g_activeFunc = funcId;
    g_activeNav = funcId;
    if (funcId == 9) g_chartStart = g_tick;
    {
        int k;
        for (k = 1; k <= 10; k++)
            if (g_hNav[k])
                RedrawWindow(g_hNav[k], NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
    }
    g_selStuId[0] = '\0';
    g_selBillId[0] = '\0';
    hTitle = GetDlgItem(g_hPane, 999);
    if (hTitle != NULL) {
        utf8ToWide(d->title, w, (int)(sizeof(w) / sizeof(w[0])));
        SetWindowTextW(hTitle, w);
        applyFont(hTitle, g_hFontBold);
    }

    /* 控件先创建，坐标统一由 layoutPaneControls() 按当前窗口尺寸排布 */
    for (i = 0; i < MAX_FIELDS; i++) {
        if (d->f[i].type == FLD_NONE || d->f[i].label == NULL) continue;
        g_hLabels[i] = addCtrl(g_hPane, "Static", d->f[i].label, WS_CHILD | WS_VISIBLE | SS_LEFT,
                               0, 0, 10, 22, ID_FIELD_BASE + 50 + i, 0);
        if (d->f[i].type == FLD_EDIT) {
            g_hFields[i] = addCtrl(g_hPane, "Edit", "",
                                   WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL,
                                   0, 0, 10, 24, ID_FIELD_BASE + i, WS_EX_CLIENTEDGE);
        } else {
            int k;
            g_hFields[i] = addCtrl(g_hPane, "ComboBox", "",
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                                   0, 0, 10, 180, ID_FIELD_BASE + i, 0);
            for (k = 0; k < 6 && d->f[i].opt[k] != NULL; k++) {
                utf8ToWide(d->f[i].opt[k], w, (int)(sizeof(w) / sizeof(w[0])));
                SendMessageW(g_hFields[i], CB_ADDSTRING, 0, (LPARAM)w);
            }
            SendMessageW(g_hFields[i], CB_SETCURSEL, 0, 0);
        }
    }

    for (i = 0; i < MAX_BTNS; i++) {
        if (d->btn[i] == NULL) continue;
        g_hBtns[i] = addCtrl(g_hPane, "Button", d->btn[i],
                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                             0, 0, 10, 30, ID_BTN_BASE + i, 0);
    }
    /* 普通学生只能查看消息与提醒，不能发送通知或催促 */
    if (g_currentUser.role == ROLE_MEMBER) {
        if ((funcId == 6 || funcId == 8) && g_hBtns[funcId == 6 ? 4 : 3])
            EnableWindow(g_hBtns[funcId == 6 ? 4 : 3], FALSE);
        if (funcId == 10) {
            for (i = 1; i <= 3; i++)
                if (g_hBtns[i]) EnableWindow(g_hBtns[i], FALSE);
        }
    }
    g_hList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                              WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_NOSORTHEADER,
                              0, 0, 10, 10, g_hPane, (HMENU)(INT_PTR)ID_LIST,
                              g_hInst, NULL);
    applyFont(g_hList, g_hFont);
    ListView_SetExtendedListViewStyle(g_hList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    ListView_SetBkColor(g_hList, THEME_BG_TOP);
    ListView_SetTextBkColor(g_hList, THEME_BG_TOP);
    ListView_SetTextColor(g_hList, THEME_TEXT);
    g_hHeader = ListView_GetHeader(g_hList);
    if (g_hHeader != NULL)
        g_oldHeaderProc = (WNDPROC)SetWindowLongPtrW(g_hHeader, GWLP_WNDPROC,
                                                     (LONG_PTR)HeaderWndProc);
    lvInsertCols(d);

    if (funcId != 9) {
        g_hMemoLabel = addCtrl(g_hPane, "Static", "说明 / 明细输出：",
                               WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 10, 18,
                               ID_MEMO_LABEL, 0);
        g_hMemo = addCtrl(g_hPane, "Edit", "",
                          WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | WS_HSCROLL |
                          ES_MULTILINE | ES_READONLY | ES_AUTOHSCROLL | ES_AUTOVSCROLL,
                          0, 0, 10, 10, ID_MEMO, WS_EX_CLIENTEDGE);
    }

    /* 常用默认值 */
    {
        time_t now = time(NULL);
        struct tm *lt = localtime(&now);
        if (lt != NULL) strftime(curMonth, sizeof(curMonth), "%Y%m", lt);
        else strcpy(curMonth, "202612");
    }
    if (g_fieldCacheValid[funcId]) {
        /* 恢复该功能的输入缓存（含下拉框选中项） */
        for (i = 0; i < MAX_FIELDS; i++) {
            if (d->f[i].type == FLD_NONE || d->f[i].label == NULL) continue;
            if (g_fieldCache[funcId][i][0]) setField(i, g_fieldCache[funcId][i]);
        }
    } else {
        /* 首次进入该功能的常用默认值 */
        if (funcId == 1 || funcId == 2 || funcId == 4) {
            if (g_currentUser.role != ROLE_ADMIN) setField(0, g_currentUser.dormId);
            else if (g_dorms) setField(0, g_dorms->dormId);
        }
        if (funcId == 2 || funcId == 3 || funcId == 4) setField(1, curMonth);
        if (funcId == 3) setField(0, curMonth);
        if (funcId == 4) setFieldInt(2, 1); /* 默认能耗加权 */
        if ((funcId == 5 || funcId == 8) && g_currentUser.role != ROLE_ADMIN)
            setField(0, g_currentUser.dormId);
        if (funcId == 10) { setField(2, g_currentUser.dormId); setField(3, curMonth); }
        if (funcId == 2) setField(8, g_currentUser.name);
        if (funcId == 4) setField(7, "24");
        saveFieldCache();
    }
    layoutPaneControls();
    if (funcId == 6) refreshPayQr();

    refreshFunc(funcId);
    dhResize(g_paneW, g_paneH);
    dhOnFuncChange(funcId);
    InvalidateRect(g_hPane, NULL, FALSE);
    UpdateWindow(g_hPane);
}

static void updateBanner(void)
{
    snprintf(g_bannerText, sizeof(g_bannerText),
             "河北环境工程学院  ·  C6 宿舍水电费平摊与账单系统 v4.0    |    %s：%s（%s）    |    宿舍：%s",
             roleName(g_currentUser.role), g_currentUser.name,
             g_currentUser.stuId, g_currentUser.dormId);
    if (g_hMain != NULL) {
        RECT r;
        r.left = 0; r.top = 0; r.right = g_cw; r.bottom = BANNER_H;
        InvalidateRect(g_hMain, &r, FALSE);
    }
}

/* ---------------- 功能 6：缴费方式对应支付二维码 ---------------- */

static void refreshPayQr(void)
{
    char ch[64];
    RECT rc;

    getField(2, ch, sizeof(ch));
    if (ch[0] == '\0') strcpy(ch, PAY_WECHAT);
    strncpy(g_qrChannel, ch, sizeof(g_qrChannel) - 1);
    g_qrChannel[sizeof(g_qrChannel) - 1] = '\0';
    strncpy(g_qrContent, qrPayContent(ch), sizeof(g_qrContent) - 1);
    g_qrContent[sizeof(g_qrContent) - 1] = '\0';
    g_qrReady = (qrGenerate(g_qrContent, &g_qr) == 0);
    if (g_hPane != NULL) {
        rc.left = g_qrX - UI_SCALE(8);
        rc.top = g_qrY - UI_SCALE(4);
        rc.right = g_qrX + g_qrSize + UI_SCALE(360);
        rc.bottom = g_qrY + g_qrSize + UI_SCALE(4);
        InvalidateRect(g_hPane, &rc, FALSE);
    }
}

static void drawPayQr(HDC hdc)
{
    char text[160];
    wchar_t w[256];
    RECT rc;
    int quiet = 2, total, cell, ox, oy, r, c;
    HBRUSH hBlack = (HBRUSH)GetStockObject(BLACK_BRUSH);
    HBRUSH hWhite = (HBRUSH)GetStockObject(WHITE_BRUSH);
    HPEN hBorder = CreatePen(PS_SOLID, UI_SCALE(2),
                             pulseColor(THEME_GREEN_DIM, THEME_GREEN, 60));
    HPEN hOldPen = (HPEN)SelectObject(hdc, hBorder);
    HFONT hOldFont = (HFONT)SelectObject(hdc, g_hFont);
    RECT info;

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, THEME_TEXT);

    /* 右侧说明卡片 */
    info.left = g_qrX + g_qrSize + UI_SCALE(12);
    info.top = g_qrY - UI_SCALE(6);
    info.right = g_qrX + g_qrSize + UI_SCALE(360);
    info.bottom = g_qrY + g_qrSize + UI_SCALE(6);
    fillVertGradient(hdc, &info, THEME_CARD_TOP, THEME_CARD_BOTTOM);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, info.left, info.top, info.right, info.bottom);
    drawCornerTicks(hdc, &info, UI_SCALE(14));
    drawFlowLine(hdc, info.left + UI_SCALE(12), info.right - UI_SCALE(12),
                 info.top, 65);

    /* 白底黑码（保证扫码率）+ 环保绿发光外框 */
    rc.left = g_qrX - UI_SCALE(4);
    rc.top = g_qrY - UI_SCALE(4);
    rc.right = g_qrX + g_qrSize + UI_SCALE(4);
    rc.bottom = g_qrY + g_qrSize + UI_SCALE(4);
    FillRect(hdc, &rc, hWhite);
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    /* 外框跑马灯：光点沿边框运行，不覆盖二维码本体 */
    {
        int w = rc.right - rc.left, h = rc.bottom - rc.top;
        int per = 2 * (w + h), pos = (g_tick * 6) % per;
        int dx, dy;
        RECT o;
        HBRUSH orb;
        if (pos < w) { dx = rc.left + pos; dy = rc.top; }
        else if (pos < w + h) { dx = rc.right; dy = rc.top + pos - w; }
        else if (pos < 2 * w + h) { dx = rc.right - (pos - w - h); dy = rc.bottom; }
        else { dx = rc.left; dy = rc.bottom - (pos - 2 * w - h); }
        o.left = dx - UI_SCALE(3); o.top = dy - UI_SCALE(3);
        o.right = dx + UI_SCALE(4); o.bottom = dy + UI_SCALE(4);
        orb = CreateSolidBrush(THEME_CYAN);
        FillRect(hdc, &o, orb);
        DeleteObject(orb);
    }

    if (g_qrReady) {
        total = g_qr.size + quiet * 2;
        cell = g_qrSize / total;
        ox = g_qrX + (g_qrSize - cell * total) / 2;
        oy = g_qrY + (g_qrSize - cell * total) / 2;
        for (r = 0; r < g_qr.size; r++) {
            for (c = 0; c < g_qr.size; c++) {
                if (!g_qr.modules[r][c]) continue;
                rc.left = ox + (c + quiet) * cell;
                rc.top = oy + (r + quiet) * cell;
                rc.right = rc.left + cell;
                rc.bottom = rc.top + cell;
                FillRect(hdc, &rc, hBlack);
            }
        }
    } else {
        strcpy(text, "二维码生成失败");
        utf8ToWide(text, w, (int)(sizeof(w) / sizeof(w[0])));
        SetTextColor(hdc, RGB(180, 60, 60));
        TextOutW(hdc, g_qrX + UI_SCALE(24), g_qrY + UI_SCALE(76), w, (int)wcslen(w));
    }
    /* 二维码右侧说明 */
    snprintf(text, sizeof(text), "%s支付二维码", g_qrChannel[0] ? g_qrChannel : PAY_WECHAT);
    utf8ToWide(text, w, (int)(sizeof(w) / sizeof(w[0])));
    SetTextColor(hdc, THEME_GREEN);
    TextOutW(hdc, g_qrX + g_qrSize + UI_SCALE(24), g_qrY + UI_SCALE(18), w, (int)wcslen(w));
    strcpy(text, "扫码付款后，请在右侧备注填写转账单号");
    utf8ToWide(text, w, (int)(sizeof(w) / sizeof(w[0])));
    SetTextColor(hdc, THEME_TEXT);
    TextOutW(hdc, g_qrX + g_qrSize + UI_SCALE(24), g_qrY + UI_SCALE(54), w, (int)wcslen(w));
    strcpy(text, "收款链接可在 paycodes.txt 中改成真实收款码");
    utf8ToWide(text, w, (int)(sizeof(w) / sizeof(w[0])));
    SetTextColor(hdc, THEME_TEXT_DIM);
    TextOutW(hdc, g_qrX + g_qrSize + UI_SCALE(24), g_qrY + UI_SCALE(84), w, (int)wcslen(w));

    SelectObject(hdc, hOldFont);
    SelectObject(hdc, hOldPen);
    DeleteObject(hBorder);
}

/* ---------------- 功能面板容器（功能 9 自绘柱状图，功能 6 自绘二维码） ---------------- */

static LRESULT CALLBACK PaneWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    /* 面板内按钮/列表的通知发给面板自身，需转发给主窗口统一分发 */
    if (msg == WM_COMMAND || msg == WM_NOTIFY || msg == WM_DRAWITEM)
        return SendMessageW(GetParent(hwnd), msg, wParam, lParam);
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_CTLCOLORSTATIC) {
        HDC hdc = (HDC)wParam;
        int id = GetDlgCtrlID((HWND)lParam);
        if (id == ID_MEMO) {
            SetBkColor(hdc, THEME_CARD_BOTTOM);
            SetTextColor(hdc, THEME_TEXT_DIM);
            return (LRESULT)g_hEditBrush;
        }
        /* 静态控件用不透明底色，避免功能切换时旧文字残影 */
        SetBkColor(hdc, THEME_BG_TOP);
        SetTextColor(hdc, (id == 999) ? THEME_GREEN : THEME_TEXT);
        return (LRESULT)g_hBgBrush;
    }
    if (msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX) {
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, THEME_BG_TOP);
        SetTextColor(hdc, THEME_TEXT);
        return (LRESULT)g_hEditBrush;
    }
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc, card, cr;
        HPEN pen, oldPen;
        PaintBuf pb;
        GetClientRect(hwnd, &cr);
        paintBegin(hdc, &cr, THEME_BG_TOP, &pb);
        hdc = pb.mem;
        rc = cr;
        fillVertGradient(hdc, &rc, THEME_BG_TOP, THEME_BG_BOTTOM);
        drawTechGrid(hdc, &rc, UI_SCALE(40), THEME_GRID, 0);

        /* 表单/列表/说明区外框卡片，增强网页卡片层次 */
        card.left = PANE_PAD - UI_SCALE(6);
        card.top = UI_SCALE(28);
        card.right = g_paneW - PANE_PAD + UI_SCALE(6);
        card.bottom = g_paneH - UI_SCALE(8);
        pen = CreatePen(PS_SOLID, 1, THEME_LINE);
        oldPen = (HPEN)SelectObject(hdc, pen);
        SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, card.left, card.top, card.right, card.bottom);
        SelectObject(hdc, oldPen);
        DeleteObject(pen);

        if (g_activeFunc == 9) drawChart(hdc);
        else if (g_activeFunc == 6) drawPayQr(hdc);
        paintEndClip(&pb, &ps.rcPaint);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void centerWindow(HWND hwnd, int w, int h)
{
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    SetWindowPos(hwnd, NULL, x, y, w, h, SWP_NOZORDER);
}

/* 按当前显示器工作区计算网页式大窗口的客户区尺寸 */
static void getMainClientSize(int *cw, int *ch)
{
    RECT work;
    int sw, sh;
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0)) {
        work.left = 0;
        work.top = 0;
        work.right = GetSystemMetrics(SM_CXSCREEN);
        work.bottom = GetSystemMetrics(SM_CYSCREEN);
    }
    sw = work.right - work.left;
    sh = work.bottom - work.top;
    *cw = sw * 92 / 100;
    *ch = sh * 92 / 100;
    if (*cw < MAIN_MIN_W) *cw = MAIN_MIN_W;
    if (*ch < MAIN_MIN_H) *ch = MAIN_MIN_H;
    if (*cw > sw - 20) *cw = sw - 20;
    if (*ch > sh - 20) *ch = sh - 20;
}

#define LOGIN_STYLE (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN)
#define MAIN_STYLE  (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | \
                     WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_THICKFRAME | WS_CLIPCHILDREN)

/* 动画局部重绘：仅刷新顶部光带所在区域，左侧导航、表单与列表完全静止，
   配合 WS_CLIPCHILDREN 与脏区上屏，消除整屏与局部闪动 */
static void invalidateAnim(HWND hwnd, int topH)
{
    RECT cr, r;
    GetClientRect(hwnd, &cr);
    r.left = 0; r.top = 0; r.right = cr.right; r.bottom = topH;
    if (r.bottom > cr.bottom) r.bottom = cr.bottom;
    InvalidateRect(hwnd, &r, FALSE);
}

/* 鼠标悬停高亮跟踪（仅按钮） */
static void updateHover(HWND hwnd, POINT pt)
{
    HWND h = WindowFromPoint(pt);
    HWND old = g_hover;
    if (h != hwnd && GetParent(h) != hwnd) h = NULL;
    if (h != NULL) {
        wchar_t cls[64];
        GetClassNameW(h, cls, (int)(sizeof(cls) / sizeof(cls[0])));
        if (wcscmp(cls, L"Button") != 0 || !IsWindowEnabled(h)) h = NULL;
    }
    if (h != old) {
        g_hover = h;
        if (old != NULL && IsWindow(old)) InvalidateRect(old, NULL, FALSE);
        if (h != NULL) InvalidateRect(h, NULL, FALSE);
    }
}

/* ---------------- 主窗口 ---------------- */

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE: {
        int i;
        RECT rc;
        INITCOMMONCONTROLSEX ic;
        ic.dwSize = sizeof(ic);
        ic.dwICC = ICC_LISTVIEW_CLASSES;
        InitCommonControlsEx(&ic);

        GetClientRect(hwnd, &rc);
        g_cw = rc.right;
        g_ch = rc.bottom;
        g_paneW = g_cw - NAV_W;
        g_paneH = g_ch - BANNER_H;

        updateBanner();

        for (i = 1; i <= 10; i++) {
            char label[96];
            snprintf(label, sizeof(label), "%d. %s", i, funcName(i));
            g_hNav[i] = addCtrl(hwnd, "Button", label,
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                0, 0, 10, 10, ID_NAV_BASE + i, 0);
            if (!canAccess(g_currentUser.role, i))
                EnableWindow(g_hNav[i], FALSE);
        }
        addCtrl(hwnd, "Button", "切换账号 / 退出登录",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                0, 0, 10, 10, ID_LOGOUT, 0);

        g_hPane = CreateWindowExW(0, L"C6DormPane", L"",
                                  WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                                  NAV_W, BANNER_H, g_paneW, g_paneH,
                                  hwnd, NULL, g_hInst, NULL);
        addCtrl(g_hPane, "Static", "", WS_CHILD | WS_VISIBLE | SS_LEFT,
                PANE_PAD, 10, g_paneW - PANE_PAD * 2, 28, 999, 0);
        layoutMainControls();

        /* 默认进入该身份有权限的第一个功能 */
        for (i = 1; i <= 10; i++) {
            if (canAccess(g_currentUser.role, i)) {
                buildFuncPane(i);
                break;
            }
        }
        /* 数字人虚拟助手：主窗口右下角常驻，置于功能控件之上 */
        {
            DhStyle ds;
            memset(&ds, 0, sizeof(ds));
            ds.inst = g_hInst;
            ds.font = g_hFont;
            ds.fontBold = g_hFontBold;
            ds.scale = g_scale;
            ds.bgTop = THEME_BG_TOP;
            ds.cardTop = THEME_CARD_TOP;
            ds.cardBottom = THEME_CARD_BOTTOM;
            ds.green = THEME_GREEN;
            ds.cyan = THEME_CYAN;
            ds.greenDim = THEME_GREEN_DIM;
            ds.line = THEME_LINE;
            ds.text = THEME_TEXT;
            ds.textDim = THEME_TEXT_DIM;
            ds.alert = THEME_ALERT;
            ds.alertHi = THEME_ALERT_HI;
            dhCreate(g_hPane, &ds);
            dhResize(g_paneW, g_paneH);
            dhOnLogin(g_currentUser.name);
        }
        SetTimer(hwnd, ID_ANIM_TIMER, 100, NULL);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEMOVE: {
        POINT pt;
        pt.x = (short)LOWORD(lParam);
        pt.y = (short)HIWORD(lParam);
        ClientToScreen(hwnd, &pt);
        dhOnMouseMove(pt.x, pt.y);
        updateHover(hwnd, pt);
        return 0;
    }
    case WM_TIMER: {
        RECT r;
        if (wParam != ID_ANIM_TIMER) return 0;
        g_tick += 2;
        if (IsIconic(hwnd)) return 0;
        dhTick();
        invalidateAnim(hwnd, BANNER_H);
        /* 功能 6/9 仅刷新二维码/图表局部区域，不动表单、列表与左侧导航 */
        if (g_hPane != NULL) {
            if (g_activeFunc == 6) {
                r.left = g_qrX - UI_SCALE(12);
                r.top = g_qrY - UI_SCALE(12);
                r.right = g_qrX + g_qrSize + UI_SCALE(372);
                r.bottom = g_qrY + g_qrSize + UI_SCALE(12);
                InvalidateRect(g_hPane, &r, FALSE);
            } else if (g_activeFunc == 9) {
                r.left = g_chartX; r.top = g_chartY;
                r.right = g_chartX + g_chartW; r.bottom = g_chartY + g_chartH;
                InvalidateRect(g_hPane, &r, FALSE);
            }
        }
        return 0;
    }
    case WM_SIZE: {
        RECT rc;
        if (wParam == SIZE_MINIMIZED) return 0;
        GetClientRect(hwnd, &rc);
        g_cw = rc.right;
        g_ch = rc.bottom;
        layoutMainControls();
        dhResize(g_paneW, g_paneH);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lParam;
        RECT rc;
        rc.left = 0; rc.top = 0; rc.right = MAIN_MIN_W; rc.bottom = MAIN_MIN_H;
        AdjustWindowRectEx(&rc, MAIN_STYLE, FALSE, 0);
        mm->ptMinTrackSize.x = rc.right - rc.left;
        mm->ptMinTrackSize.y = rc.bottom - rc.top;
        return 0;
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, THEME_BG_TOP);
        SetTextColor(hdc, THEME_TEXT);
        return (LRESULT)g_hEditBrush;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *di = (DRAWITEMSTRUCT *)lParam;
        wchar_t w[256];
        int id = di->CtlID;
        int kind = 0;
        GetWindowTextW(di->hwndItem, w, (int)(sizeof(w) / sizeof(w[0])));
        if (id >= ID_NAV_BASE + 1 && id <= ID_NAV_BASE + 10)
            kind = (id - ID_NAV_BASE == g_activeNav) ? 1 : 0;
        else if (id == ID_LOGOUT)
            kind = 3;
        drawThemedButton(di->hDC, &di->rcItem, w, di->itemState, kind,
                         di->hwndItem == g_hover);
        return TRUE;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc, cr;
        HPEN pen, oldPen;
        HFONT oldFont;
        PaintBuf pb;
        wchar_t w[512];

        GetClientRect(hwnd, &cr);
        paintBegin(hdc, &cr, THEME_HEAD_MID, &pb);
        hdc = pb.mem;

        /* 顶栏深绿科技底 + 流动扫描光带 + 发光边，左侧自绘环保翼徽章 */
        rc.left = 0; rc.top = 0; rc.right = g_cw; rc.bottom = BANNER_H;
        fillVertGradient(hdc, &rc, THEME_HEAD_TOP, THEME_HEAD_BOTTOM);
        drawTechGrid(hdc, &rc, UI_SCALE(36), RGB(16, 82, 80), 1);
        drawScanBeam(hdc, &rc, THEME_HEAD_MID, 90);
        pen = CreatePen(PS_SOLID, UI_SCALE(2), THEME_GREEN);
        oldPen = (HPEN)SelectObject(hdc, pen);
        MoveToEx(hdc, 0, BANNER_H - 1, NULL);
        LineTo(hdc, g_cw, BANNER_H - 1);
        drawEcoBadge(hdc, UI_SCALE(38), BANNER_H / 2, UI_SCALE(44));
        drawFlowLine(hdc, UI_SCALE(80), g_cw - UI_SCALE(20), BANNER_H - 1, 70);

        /* 顶栏标题直接自绘，避免 Static 控件遮挡流光并引发整条重刷 */
        utf8ToWide(g_bannerText, w, (int)(sizeof(w) / sizeof(w[0])));
        oldFont = (HFONT)SelectObject(hdc, g_hFontBanner);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, THEME_TEXT);
        {
            RECT tr;
            tr.left = UI_SCALE(76); tr.top = 0;
            tr.right = g_cw - UI_SCALE(60); tr.bottom = BANNER_H;
            DrawTextW(hdc, w, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        SelectObject(hdc, oldFont);

        /* 顶栏右侧呼吸状态灯（运行遥测指示） */
        {
            int i;
            for (i = 0; i < 3; i++) {
                RECT d;
                HBRUSH br = CreateSolidBrush(pulseColor(THEME_GREEN_DIM, THEME_CYAN, 40 + i * 10));
                int x = g_cw - UI_SCALE(28) + i * UI_SCALE(8);
                d.left = x; d.top = BANNER_H / 2 - UI_SCALE(3);
                d.right = x + UI_SCALE(4); d.bottom = BANNER_H / 2 + UI_SCALE(2);
                FillRect(hdc, &d, br);
                DeleteObject(br);
            }
        }

        /* 左侧导航深色科技底 + 静止网格 + 发光竖向分隔线（不逐帧抖动） */
        rc.top = BANNER_H; rc.right = NAV_W; rc.bottom = g_ch;
        fillVertGradient(hdc, &rc, THEME_NAV_TOP, THEME_NAV_BOTTOM);
        drawTechGrid(hdc, &rc, UI_SCALE(36), THEME_GRID, 0);
        MoveToEx(hdc, NAV_W - 1, BANNER_H, NULL);
        LineTo(hdc, NAV_W - 1, g_ch);
        SelectObject(hdc, oldPen);
        DeleteObject(pen);
        paintEndClip(&pb, &ps.rcPaint);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id >= ID_NAV_BASE + 1 && id <= ID_NAV_BASE + 10) {
            buildFuncPane(id - ID_NAV_BASE);
            return 0;
        }
        if (id == ID_LOGOUT) {
            char msg[SVC_MSG_SIZE];
            svcCheckAllTimeouts(msg, sizeof(msg));
            saveAll();
            clearFieldCache();
            dhOnLogout();
            g_loggedIn = 0;
            memset(&g_currentUser, 0, sizeof(g_currentUser));
            g_hMain = NULL;
            DestroyWindow(hwnd);
            refreshQuickLoginPane(g_hLogin);
            ShowWindow(g_hLogin, SW_SHOW);
            SetFocus(GetDlgItem(g_hLogin, ID_LOGIN_NAME));
            return 0;
        }
        if (g_activeFunc == 6 && id == ID_FIELD_BASE + 2 && HIWORD(wParam) == CBN_SELCHANGE) {
            refreshPayQr();
            return 0;
        }
        if (id >= ID_BTN_BASE && id < ID_BTN_BASE + MAX_BTNS) {
            onAction(id - ID_BTN_BASE);
            return 0;
        }
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR *hdr = (NMHDR *)lParam;
        if (hdr->code == NM_CUSTOMDRAW && g_hList != NULL && hdr->hwndFrom == g_hList) {
            NMLVCUSTOMDRAW *cd = (NMLVCUSTOMDRAW *)lParam;
            if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                int row = (int)cd->nmcd.dwItemSpec;
                int sel = (cd->nmcd.uItemState & CDIS_SELECTED) ? 1 : 0;
                cd->clrTextBk = sel ? THEME_SELECT : (row % 2 ? THEME_ROW_B : THEME_ROW_A);
                cd->clrText = sel ? THEME_TEXT : THEME_TEXT_DIM;
                return CDRF_NEWFONT;
            }
            return CDRF_DODEFAULT;
        }
        if (hdr->idFrom == ID_LIST && hdr->code == LVN_ITEMCHANGED) {
            NMLISTVIEW *n = (NMLISTVIEW *)lParam;
            if ((n->uNewState & LVIS_SELECTED) && n->iItem >= 0)
                onRowSelect(n->iItem);
        }
        return 0;
    }
    case WM_CLOSE:
        KillTimer(hwnd, ID_ANIM_TIMER);
        saveAll();
        freeAll();
        g_uiRunning = 0;
        DestroyWindow(g_hLogin);
        DestroyWindow(hwnd);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

/* ---------------- 成员登录后催促弹框 ---------------- */

#define URGE_DLG_W UI_SCALE(820)
#define URGE_DLG_H UI_SCALE(480)
#define ID_URGE_TIMER   9002

static char g_urgeText[4096];
static int g_urgeCount = 0;
static int g_urgeJumpFunc = 0;
static int g_urgePulse = 0;
static HBRUSH g_hAlertEditBrush = NULL;

static RECT urgeLampRect(void)
{
    RECT r;
    r.left = URGE_DLG_W - UI_SCALE(56);
    r.top = UI_SCALE(24);
    r.right = r.left + UI_SCALE(20);
    r.bottom = r.top + UI_SCALE(20);
    return r;
}

static void drawAlertTriangle(HDC hdc, int x, int y, int size)
{
    POINT pt[3];
    HBRUSH br = CreateSolidBrush(THEME_ALERT);
    HPEN pen = CreatePen(PS_SOLID, 1, THEME_ALERT_HI), oldPen;
    HBRUSH oldBr;
    HPEN exPen = CreatePen(PS_SOLID, UI_SCALE(3), RGB(255, 245, 245));
    HPEN oldEx;

    pt[0].x = x + size / 2;      pt[0].y = y;
    pt[1].x = x;                 pt[1].y = y + size;
    pt[2].x = x + size;          pt[2].y = y + size;
    oldPen = (HPEN)SelectObject(hdc, pen);
    oldBr = (HBRUSH)SelectObject(hdc, br);
    Polygon(hdc, pt, 3);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(br);
    DeleteObject(pen);

    oldEx = (HPEN)SelectObject(hdc, exPen);
    MoveToEx(hdc, x + size / 2, y + size / 4, NULL);
    LineTo(hdc, x + size / 2, y + size * 2 / 3);
    SelectObject(hdc, oldEx);
    DeleteObject(exPen);
    {
        RECT dot;
        HBRUSH db = CreateSolidBrush(RGB(255, 245, 245));
        dot.left = x + size / 2 - UI_SCALE(2);
        dot.top = y + size * 3 / 4;
        dot.right = dot.left + UI_SCALE(4);
        dot.bottom = dot.top + UI_SCALE(4);
        FillRect(hdc, &dot, db);
        DeleteObject(db);
    }
}

static LRESULT CALLBACK UrgeWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE: {
        int pad = UI_SCALE(24);
        int btnY = URGE_DLG_H - UI_SCALE(66);
        int btnW = UI_SCALE(154), btnH = UI_SCALE(42);
        wchar_t w[256];
        HWND h;

        utf8ToWide("紧急催促 · 请立即处理", w, (int)(sizeof(w) / sizeof(w[0])));
        h = addCtrl(hwnd, "Static", "", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                    pad + UI_SCALE(54), UI_SCALE(20), URGE_DLG_W - pad * 2 - UI_SCALE(90),
                    UI_SCALE(44), 700, 0);
        applyFont(h, g_hFontLoginTitle);
        SetWindowTextW(h, w);

        h = addCtrl(hwnd, "Edit", "",
                    WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL |
                    ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
                    pad, UI_SCALE(136), URGE_DLG_W - pad * 2, btnY - UI_SCALE(154),
                    ID_URGE_TEXT, WS_EX_CLIENTEDGE);
        applyFont(h, g_hFont);
        setTextUtf8(h, g_urgeText);

        addCtrl(hwnd, "Button", "我知道了",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                URGE_DLG_W - pad - btnW * 2 - UI_SCALE(14), btnY, btnW, btnH,
                ID_URGE_OK, 0);
        addCtrl(hwnd, "Button", "立即处理",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                URGE_DLG_W - pad - btnW, btnY, btnW, btnH,
                ID_URGE_GO, 0);
        g_hAlertEditBrush = CreateSolidBrush(THEME_ALERT_CARD);
        SetTimer(hwnd, ID_URGE_TIMER, 200, NULL);
        return 0;
    }
    case WM_TIMER: {
        RECT lamp;
        if (wParam != ID_URGE_TIMER) return 0;
        g_urgePulse = (g_urgePulse + 1) % 10;
        lamp = urgeLampRect();
        InvalidateRect(hwnd, &lamp, FALSE);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        if (GetDlgCtrlID((HWND)lParam) == ID_URGE_TEXT) {
            SetBkMode(hdc, OPAQUE);
            SetBkColor(hdc, THEME_ALERT_CARD);
            SetTextColor(hdc, RGB(255, 232, 236));
            return (LRESULT)g_hAlertEditBrush;
        }
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, THEME_ALERT_HI);
        return (LRESULT)GetStockObject(NULL_BRUSH);
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wParam;
        SetBkMode(hdc, OPAQUE);
        SetBkColor(hdc, THEME_ALERT_CARD);
        SetTextColor(hdc, RGB(255, 232, 236));
        return (LRESULT)g_hAlertEditBrush;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *di = (DRAWITEMSTRUCT *)lParam;
        wchar_t w[128];
        GetWindowTextW(di->hwndItem, w, (int)(sizeof(w) / sizeof(w[0])));
        drawThemedButton(di->hDC, &di->rcItem, w, di->itemState,
                         di->CtlID == ID_URGE_GO ? 4 : 3,
                         di->hwndItem == g_hover);
        return TRUE;
    }
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) { g_urgeJumpFunc = 0; DestroyWindow(hwnd); return 0; }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == ID_URGE_OK) g_urgeJumpFunc = 0;
        if (id == ID_URGE_GO) g_urgeJumpFunc = g_urgeJumpFunc ? g_urgeJumpFunc : 10;
        if (id == ID_URGE_OK || id == ID_URGE_GO) {
            DestroyWindow(hwnd);
            return 0;
        }
        return 0;
    }
    case WM_CLOSE:
        g_urgeJumpFunc = 0;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, ID_URGE_TIMER);
        if (g_hAlertEditBrush != NULL) {
            DeleteObject(g_hAlertEditBrush);
            g_hAlertEditBrush = NULL;
        }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT cr, bar, lamp;
        HPEN pen, oldPen;
        PaintBuf pb;
        wchar_t w[256];
        char cap[128];
        int partial = (ps.rcPaint.right - ps.rcPaint.left <= UI_SCALE(32)) &&
                      (ps.rcPaint.bottom - ps.rcPaint.top <= UI_SCALE(32));

        GetClientRect(hwnd, &cr);
        lamp = urgeLampRect();
        if (partial) {
            /* 仅重绘右上角警示脉冲灯，双缓冲局部上屏，不闪 */
            paintBegin(hdc, &lamp, THEME_ALERT_BG, &pb);
            hdc = pb.mem;
            {
                HBRUSH br;
                COLORREF c = (g_urgePulse < 5) ? THEME_ALERT : THEME_ALERT_DIM;
                RECT inner = lamp;
                inner.left += UI_SCALE(2); inner.top += UI_SCALE(2);
                inner.right -= UI_SCALE(2); inner.bottom -= UI_SCALE(2);
                br = CreateSolidBrush(c);
                Ellipse(hdc, inner.left, inner.top, inner.right, inner.bottom);
                DeleteObject(br);
            }
            paintEnd(&pb);
            EndPaint(hwnd, &ps);
            return 0;
        }

        paintBegin(hdc, &cr, THEME_ALERT_BG, &pb);
        hdc = pb.mem;
        fillVertGradient(hdc, &cr, RGB(64, 14, 30), THEME_ALERT_BG);
        /* 顶部科技红警示斜纹条 */
        bar = cr;
        bar.bottom = UI_SCALE(14);
        {
            HBRUSH br = CreateSolidBrush(THEME_ALERT);
            int x;
            FillRect(hdc, &bar, br);
            DeleteObject(br);
            br = CreateSolidBrush(THEME_ALERT_DIM);
            for (x = -UI_SCALE(20); x < cr.right; x += UI_SCALE(28)) {
                POINT sl[4];
                sl[0].x = x; sl[0].y = bar.bottom;
                sl[1].x = x + UI_SCALE(12); sl[1].y = bar.bottom;
                sl[2].x = x + UI_SCALE(22); sl[2].y = 0;
                sl[3].x = x + UI_SCALE(10); sl[3].y = 0;
                Polygon(hdc, sl, 4);
            }
            DeleteObject(br);
        }
        pen = CreatePen(PS_SOLID, UI_SCALE(2), THEME_ALERT);
        oldPen = (HPEN)SelectObject(hdc, pen);
        Rectangle(hdc, 0, 0, cr.right, cr.bottom);
        SelectObject(hdc, oldPen);
        DeleteObject(pen);
        drawCornerTicks(hdc, &cr, UI_SCALE(18));
        drawAlertTriangle(hdc, UI_SCALE(24), UI_SCALE(22), UI_SCALE(40));
        {
            HBRUSH br = CreateSolidBrush(THEME_ALERT_DIM);
            Ellipse(hdc, lamp.left, lamp.top, lamp.right, lamp.bottom);
            DeleteObject(br);
        }

        snprintf(cap, sizeof(cap), "您有 %d 条未读催促 / 提醒，请尽快处理", g_urgeCount);
        utf8ToWide(cap, w, (int)(sizeof(w) / sizeof(w[0])));
        {
            RECT tr;
            tr.left = UI_SCALE(24); tr.top = UI_SCALE(70);
            tr.right = cr.right - UI_SCALE(24); tr.bottom = UI_SCALE(94);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, THEME_ALERT_HI);
            SelectObject(hdc, g_hFontBold);
            DrawTextW(hdc, w, -1, &tr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }
        /* 中部红色警示提示条 */
        bar.left = UI_SCALE(24); bar.top = UI_SCALE(100);
        bar.right = cr.right - UI_SCALE(24); bar.bottom = UI_SCALE(128);
        {
            HBRUSH br = CreateSolidBrush(RGB(74, 18, 34));
            FillRect(hdc, &bar, br);
            DeleteObject(br);
            br = CreateSolidBrush(THEME_ALERT);
            RECT edge = bar; edge.right = bar.left + UI_SCALE(4);
            FillRect(hdc, &edge, br);
            DeleteObject(br);
        }
        utf8ToWide("以下消息尚未处理：请进入功能 5 确认账单，或在功能 6 完成缴费",
                   w, (int)(sizeof(w) / sizeof(w[0])));
        {
            RECT tr = bar;
            tr.left += UI_SCALE(14);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(255, 224, 230));
            SelectObject(hdc, g_hFont);
            DrawTextW(hdc, w, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        paintEnd(&pb);
        EndPaint(hwnd, &ps);
        return 0;
    }
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

static void showUrgePopup(HWND owner)
{
    WNDCLASSW wc;
    MSG msg;
    HWND dlg;
    Message *p;
    int hasPay = 0, hasConfirm = 0;

    g_urgeCount = svcCollectUnreadUrges(g_currentUser.stuId, g_urgeText,
                                        sizeof(g_urgeText), NULL);
    if (g_urgeCount <= 0) return;
    dhOnUrge(g_urgeCount);
    for (p = g_messages; p; p = p->next) {
        if (strcmp(p->toStuId, g_currentUser.stuId) != 0 || p->read) continue;
        if (p->type == MSG_URGE_PAY) hasPay = 1;
        else if (p->type == MSG_URGE_CONFIRM) hasConfirm = 1;
    }
    g_urgeJumpFunc = hasPay ? 6 : (hasConfirm ? 5 : 10);
    g_urgePulse = 0;

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = UrgeWndProc;
    wc.hInstance = g_hInst;
    wc.lpszClassName = L"C6DormUrge";
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassW(&wc);

    if (owner != NULL) {
        KillTimer(owner, ID_ANIM_TIMER);
        EnableWindow(owner, FALSE);
    }
    dlg = CreateWindowExW(WS_EX_TOPMOST | WS_EX_DLGMODALFRAME, L"C6DormUrge", L"",
                          WS_POPUP | WS_CLIPCHILDREN,
                          0, 0, URGE_DLG_W, URGE_DLG_H,
                          owner, NULL, g_hInst, NULL);
    if (dlg != NULL) {
        centerWindow(dlg, URGE_DLG_W, URGE_DLG_H);
        SetWindowPos(dlg, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        ShowWindow(dlg, SW_SHOW);
        UpdateWindow(dlg);
        SetForegroundWindow(dlg);
        while (g_uiRunning && IsWindow(dlg)) {
            if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            } else {
                WaitMessage();
            }
        }
    }
    if (owner != NULL) {
        EnableWindow(owner, TRUE);
        SetTimer(owner, ID_ANIM_TIMER, 100, NULL);
        SetForegroundWindow(owner);
    }
    svcMarkUrgeRead(g_currentUser.stuId, NULL, 0);
    if (dlg != NULL && (g_urgeJumpFunc == 5 || g_urgeJumpFunc == 6 ||
                        g_urgeJumpFunc == 10))
        buildFuncPane(g_urgeJumpFunc);
}

/* ---------------- 登录窗口 ---------------- */

/* 手动登录与快捷登录共用同一套成功流程 */
static void doLogin(HWND hwnd, const char *name, const char *stuId)
{
    char msg[SVC_MSG_SIZE];
    int rc = svcLogin(name, stuId, msg, sizeof(msg));
    if (rc != SVC_OK) {
        showWarn(msg);
        SetFocus(GetDlgItem(hwnd, ID_LOGIN_NAME));
        return;
    }
    svcCheckAllTimeouts(msg, sizeof(msg));
    clearFieldCache();
    refreshQuickLoginPane(hwnd);
    UpdateWindow(hwnd);
    {
        RECT rcWin;
        int mw, mh;
        getMainClientSize(&mw, &mh);
        rcWin.left = 0; rcWin.top = 0; rcWin.right = mw; rcWin.bottom = mh;
        AdjustWindowRectEx(&rcWin, MAIN_STYLE, FALSE, 0);
        g_hMain = CreateWindowExW(0, L"C6DormMain", L"C6 宿舍水电费平摊与账单系统",
                                  MAIN_STYLE,
                                  0, 0, rcWin.right - rcWin.left, rcWin.bottom - rcWin.top,
                                  NULL, NULL, g_hInst, NULL);
        centerWindow(g_hMain, rcWin.right - rcWin.left, rcWin.bottom - rcWin.top);
    }
    if (g_hMain == NULL) {
        showWarn("主窗口创建失败。");
        return;
    }
    ShowWindow(g_hMain, SW_SHOW);
    UpdateWindow(g_hMain);
    ShowWindow(hwnd, SW_HIDE);
    showUrgePopup(g_hMain);
}

static LRESULT CALLBACK LoginWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE: {
#define LC(x, y, w, h) UI_SCALE(x), UI_SCALE(y), UI_SCALE(w), UI_SCALE(h)
        HWND h;
        int i;
        /* 顶部品牌横幅：左侧自绘环保翼徽章，右侧学校与系统标题 */
        h = addCtrl(hwnd, "Static", "C6 宿舍水电费平摊与账单系统",
                    WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                    LC(150, 28, 1050, 46), ID_LOGIN_TITLE, 0);
        applyFont(h, g_hFontLoginTitle);
        h = addCtrl(hwnd, "Static", "河北环境工程学院  ·  物联网工程课程设计  ·  绿色低碳 / 智慧能耗",
                    WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                    LC(150, 86, 1050, 30), ID_LOGIN_SUB, 0);
        applyFont(h, g_hFontLoginSub);

        /* 左侧：手动登录卡片 */
        h = addCtrl(hwnd, "Static", "账号登录   /   SIGN IN",
                    WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                    LC(90, 210, 480, 34), ID_LOGIN_CARD, 0);
        applyFont(h, g_hFontLoginCard);
        addCtrl(hwnd, "Static", "姓名：", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                LC(105, 284, 90, 32), 600, 0);
        addCtrl(hwnd, "Edit", "", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL,
                LC(200, 280, 350, 36), ID_LOGIN_NAME, WS_EX_CLIENTEDGE);
        addCtrl(hwnd, "Static", "学号：", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                LC(105, 334, 90, 32), 601, 0);
        addCtrl(hwnd, "Edit", "", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL,
                LC(200, 330, 350, 36), ID_LOGIN_ID, WS_EX_CLIENTEDGE);
        addCtrl(hwnd, "Button", "登 录", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                LC(200, 390, 160, 44), ID_LOGIN_OK, 0);
        addCtrl(hwnd, "Button", "退 出", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                LC(380, 390, 160, 44), ID_LOGIN_CANCEL, 0);

        /* 右侧：快捷登录卡片（最近登录过的账号一键进入） */
        h = addCtrl(hwnd, "Static", "快捷登录   /   QUICK SIGN IN",
                    WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                    LC(670, 210, 480, 34), ID_LOGIN_QUICK_TITLE, 0);
        applyFont(h, g_hFontLoginCard);
        addCtrl(hwnd, "Static", "登录过的账号自动记录，点击即可一键进入：",
                WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                LC(670, 264, 480, 26), ID_LOGIN_QUICK_TIP, 0);
        for (i = 0; i < MAX_LOGIN_CACHE; i++) {
            g_hQuickBtn[i] = addCtrl(hwnd, "Button", "",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                     LC(670, 300 + i * 44, 400, 36),
                                     ID_LOGIN_QUICK_BASE + i, 0);
            g_hQuickDel[i] = addCtrl(hwnd, "Button", "×",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                     LC(1080, 300 + i * 44, 60, 36),
                                     ID_LOGIN_DEL_BASE + i, 0);
        }
        g_hQuickClear = addCtrl(hwnd, "Button", "清空快捷记录",
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                LC(670, 444, 160, 34), ID_LOGIN_CLEAR_QUICK, 0);
        g_hQuickEmpty = addCtrl(hwnd, "Static", "暂无快捷账号，手动登录一次后自动保存。",
                                WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                                LC(670, 320, 480, 40), ID_LOGIN_EMPTY, 0);
        refreshQuickLoginPane(hwnd);

        /* 底部测试账号与办学特色标语 */
        addCtrl(hwnd, "Static",
                "测试账号：小李/12345（管理员） · 小郭/123456（宿舍长） · 小商/1234567（学生） · 小陈/12345678（学生）",
                WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                LC(40, 538, 1160, 26), ID_LOGIN_FOOT1, 0);
        addCtrl(hwnd, "Static",
                "校训：团结 · 严谨 · 求实 · 创新    |    绿色低碳 · 节约用水用电 · 共建智慧宿舍",
                WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                LC(40, 570, 1160, 26), ID_LOGIN_FOOT2, 0);
#undef LC
        SetTimer(hwnd, ID_ANIM_TIMER, 100, NULL);
        SetFocus(GetDlgItem(hwnd, ID_LOGIN_NAME));
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEMOVE: {
        POINT pt;
        pt.x = (short)LOWORD(lParam);
        pt.y = (short)HIWORD(lParam);
        ClientToScreen(hwnd, &pt);
        updateHover(hwnd, pt);
        return 0;
    }
    case WM_TIMER: {
        if (wParam != ID_ANIM_TIMER) return 0;
        g_tick += 2;
        if (IsIconic(hwnd)) return 0;
        invalidateAnim(hwnd, UI_SCALE(150));
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        int id = GetDlgCtrlID((HWND)lParam);
        SetBkMode(hdc, TRANSPARENT);
        if (id == ID_LOGIN_TITLE || id == ID_LOGIN_SUB) {
            SetBkColor(hdc, THEME_HEAD_MID);
            if (id == ID_LOGIN_TITLE)
                SetTextColor(hdc, THEME_TEXT);
            else
                SetTextColor(hdc, THEME_CYAN);
            return (LRESULT)g_hBannerBrush;
        }
        if (id == ID_LOGIN_CARD || id == ID_LOGIN_QUICK_TITLE || id == 600 || id == 601) {
            SetBkColor(hdc, THEME_CARD_TOP);
            SetTextColor(hdc, (id == ID_LOGIN_CARD || id == ID_LOGIN_QUICK_TITLE)
                              ? THEME_GREEN : THEME_TEXT);
            return (LRESULT)g_hCardBrush;
        }
        if (id == ID_LOGIN_QUICK_TIP || id == ID_LOGIN_EMPTY) {
            SetBkColor(hdc, THEME_CARD_TOP);
            SetTextColor(hdc, THEME_TEXT_DIM);
            return (LRESULT)g_hCardBrush;
        }
        if (id == ID_LOGIN_FOOT1 || id == ID_LOGIN_FOOT2) {
            SetBkColor(hdc, THEME_NAV_TOP);
            SetTextColor(hdc, (id == ID_LOGIN_FOOT1) ? THEME_TEXT_DIM
                                                    : blendColor(THEME_GREEN, THEME_TEXT_DIM, 45));
            return (LRESULT)g_hFootBrush;
        }
        SetBkColor(hdc, THEME_BG_TOP);
        SetTextColor(hdc, THEME_TEXT);
        return (LRESULT)g_hBgBrush;
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, THEME_BG_TOP);
        SetTextColor(hdc, THEME_TEXT);
        return (LRESULT)g_hEditBrush;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *di = (DRAWITEMSTRUCT *)lParam;
        wchar_t w[128];
        GetWindowTextW(di->hwndItem, w, (int)(sizeof(w) / sizeof(w[0])));
        {
            int kind = 3;
            if (di->CtlID == ID_LOGIN_OK) kind = 2;
            else if (di->CtlID >= ID_LOGIN_QUICK_BASE &&
                     di->CtlID < ID_LOGIN_QUICK_BASE + MAX_LOGIN_CACHE) kind = 1;
            drawThemedButton(di->hDC, &di->rcItem, w, di->itemState,
                             kind, di->hwndItem == g_hover);
        }
        return TRUE;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc, card, cr;
        HPEN pen, oldPen;
        PaintBuf pb;
        int i;

        GetClientRect(hwnd, &cr);
        paintBegin(hdc, &cr, THEME_BG_TOP, &pb);
        hdc = pb.mem;

        /* 深空墨绿渐变底 + 静止科技细网格（避免背景逐帧抖动） */
        rc.left = 0; rc.top = 0; rc.right = LOGIN_W; rc.bottom = LOGIN_H;
        fillVertGradient(hdc, &rc, THEME_BG_TOP, THEME_BG_BOTTOM);
        drawTechGrid(hdc, &rc, UI_SCALE(36), THEME_GRID, 0);

        /* 顶部品牌横幅：绿青渐变 + 流动扫描光带 + 发光底边 + HJ 环保翼徽章 */
        rc.bottom = UI_SCALE(150);
        fillVertGradient(hdc, &rc, THEME_HEAD_TOP, THEME_HEAD_BOTTOM);
        drawTechGrid(hdc, &rc, UI_SCALE(36), RGB(16, 82, 80), 1);
        drawScanBeam(hdc, &rc, THEME_HEAD_MID, 80);
        pen = CreatePen(PS_SOLID, UI_SCALE(2), THEME_GREEN);
        oldPen = (HPEN)SelectObject(hdc, pen);
        MoveToEx(hdc, 0, UI_SCALE(150), NULL);
        LineTo(hdc, LOGIN_W, UI_SCALE(150));
        drawFlowLine(hdc, 0, LOGIN_W, UI_SCALE(150), 60);
        drawEcoBadge(hdc, UI_SCALE(36) + UI_SCALE(47),
                     UI_SCALE(28) + UI_SCALE(47), UI_SCALE(94));

        /* 左右双玻璃质感卡片：手动登录 + 快捷登录 */
        pen = CreatePen(PS_SOLID, 1, THEME_LINE);
        SelectObject(hdc, pen);
        for (i = 0; i < 2; i++) {
            card.left = UI_SCALE(i == 0 ? 60 : 640);
            card.right = UI_SCALE(i == 0 ? 600 : 1180);
            card.top = UI_SCALE(186);
            card.bottom = UI_SCALE(496);
            fillVertGradient(hdc, &card, THEME_CARD_TOP, THEME_CARD_BOTTOM);
            SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, card.left, card.top, card.right, card.bottom);
            {
                RECT bar = card;
                HBRUSH br = CreateSolidBrush(pulseColor(THEME_GREEN_DIM, THEME_GREEN, 70));
                bar.bottom = card.top + UI_SCALE(4);
                FillRect(hdc, &bar, br);
                DeleteObject(br);
                drawFlowLine(hdc, card.left + UI_SCALE(4), card.right - UI_SCALE(4),
                             card.top + UI_SCALE(2), 55);
            }
            drawCornerTicks(hdc, &card, UI_SCALE(20));
            MoveToEx(hdc, card.left + UI_SCALE(30), UI_SCALE(254), NULL);
            LineTo(hdc, card.right - UI_SCALE(30), UI_SCALE(254));
        }

        /* 底部说明区 */
        rc.top = UI_SCALE(520); rc.bottom = LOGIN_H;
        fillVertGradient(hdc, &rc, THEME_NAV_TOP, THEME_NAV_BOTTOM);
        SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, 0, UI_SCALE(520), LOGIN_W, LOGIN_H);
        SelectObject(hdc, oldPen);
        DeleteObject(pen);
        paintEndClip(&pb, &ps.rcPaint);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == ID_LOGIN_CANCEL) {
            saveAll();
            freeAll();
            g_uiRunning = 0;
            DestroyWindow(hwnd);
            PostQuitMessage(0);
            return 0;
        }
        if (id == ID_LOGIN_OK) {
            char name[MAX_NAME], stuId[MAX_ID];
            getTextUtf8(GetDlgItem(hwnd, ID_LOGIN_NAME), name, sizeof(name));
            getTextUtf8(GetDlgItem(hwnd, ID_LOGIN_ID), stuId, sizeof(stuId));
            doLogin(hwnd, name, stuId);
            return 0;
        }
        if (id >= ID_LOGIN_QUICK_BASE && id < ID_LOGIN_QUICK_BASE + MAX_LOGIN_CACHE) {
            int idx = id - ID_LOGIN_QUICK_BASE;
            if (idx < g_loginCacheCount) {
                if (findMemberByStuId(g_loginCache[idx].stuId) == NULL) {
                    showWarn("该快捷账号已不在成员名单中，已自动移除。");
                    svcForgetLogin(g_loginCache[idx].stuId);
                    refreshQuickLoginPane(hwnd);
                } else {
                    doLogin(hwnd, g_loginCache[idx].name, g_loginCache[idx].stuId);
                }
            }
            return 0;
        }
        if (id >= ID_LOGIN_DEL_BASE && id < ID_LOGIN_DEL_BASE + MAX_LOGIN_CACHE) {
            int idx = id - ID_LOGIN_DEL_BASE;
            if (idx < g_loginCacheCount) {
                svcForgetLogin(g_loginCache[idx].stuId);
                refreshQuickLoginPane(hwnd);
            }
            return 0;
        }
        if (id == ID_LOGIN_CLEAR_QUICK) {
            if (msgBoxUtf8(hwnd, "确定清空全部快捷登录记录吗？", "快捷登录",
                           MB_YESNO | MB_ICONQUESTION) == IDYES) {
                svcClearLoginCache();
                refreshQuickLoginPane(hwnd);
            }
            return 0;
        }
        return 0;
    }
    case WM_CLOSE:
        KillTimer(hwnd, ID_ANIM_TIMER);
        saveAll();
        freeAll();
        g_uiRunning = 0;
        DestroyWindow(hwnd);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

/* ---------------- 入口 ---------------- */

typedef BOOL (WINAPI *SetDpiAwareFn)(void);

static void enableDpiAware(void)
{
    HMODULE h = LoadLibraryW(L"user32.dll");
    if (h != NULL) {
        SetDpiAwareFn fn = (SetDpiAwareFn)(void *)GetProcAddress(h, "SetProcessDPIAware");
        if (fn != NULL) fn();
        FreeLibrary(h);
    }
}

int uiRun(void)
{
    WNDCLASSW wc;
    MSG msg;
    RECT rc;

    enableDpiAware();
    {
        HDC hdc = GetDC(NULL);
        int dpi = (hdc != NULL) ? GetDeviceCaps(hdc, LOGPIXELSX) : 96;
        if (hdc != NULL) ReleaseDC(NULL, hdc);
        g_scale = (double)dpi / 96.0;
        if (g_scale < 1.0) g_scale = 1.0;
        if (g_scale > 2.0) g_scale = 2.0;
    }

    INITCOMMONCONTROLSEX ic;
    ic.dwSize = sizeof(ic);
    ic.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&ic);

    g_hInst = GetModuleHandle(NULL);
    g_hFont = CreateFontW(-UI_SCALE(16), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                          OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                          DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
    g_hFontBold = CreateFontW(-UI_SCALE(17), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
    g_hFontBanner = CreateFontW(-UI_SCALE(18), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
                                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
    g_hFontLoginTitle = CreateFontW(-UI_SCALE(28), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
                                    OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                    DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
    g_hFontLoginSub = CreateFontW(-UI_SCALE(14), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
    g_hFontLoginCard = CreateFontW(-UI_SCALE(20), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                   DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
    g_hBannerBrush = CreateSolidBrush(THEME_HEAD_MID);
    g_hNavBrush = CreateSolidBrush(THEME_NAV_BOTTOM);
    g_hAccentBrush = CreateSolidBrush(THEME_GREEN);
    g_hEditBrush = CreateSolidBrush(THEME_BG_TOP);
    g_hBgBrush = CreateSolidBrush(THEME_BG_TOP);
    g_hHeaderBrush = CreateSolidBrush(RGB(12, 52, 58));
    g_hCardBrush = CreateSolidBrush(THEME_CARD_TOP);
    g_hFootBrush = CreateSolidBrush(THEME_NAV_TOP);

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = LoginWndProc;
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = g_hBgBrush;
    wc.lpszClassName = L"C6DormLogin";
    RegisterClassW(&wc);

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = g_hBgBrush;
    wc.lpszClassName = L"C6DormMain";
    RegisterClassW(&wc);

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = PaneWndProc;
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = g_hBgBrush;
    wc.lpszClassName = L"C6DormPane";
    RegisterClassW(&wc);

    initDefs();

    rc.left = 0; rc.top = 0; rc.right = LOGIN_W; rc.bottom = LOGIN_H;
    AdjustWindowRectEx(&rc, LOGIN_STYLE, FALSE, 0);
    g_hLogin = CreateWindowExW(0, L"C6DormLogin", L"登录 - C6 宿舍水电费系统",
                               LOGIN_STYLE,
                               0, 0, rc.right - rc.left, rc.bottom - rc.top,
                               NULL, NULL, g_hInst, NULL);
    centerWindow(g_hLogin, rc.right - rc.left, rc.bottom - rc.top);
    ShowWindow(g_hLogin, SW_SHOW);
    UpdateWindow(g_hLogin);

    while (g_uiRunning && GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    DeleteObject(g_hFont);
    DeleteObject(g_hFontBold);
    DeleteObject(g_hFontBanner);
    DeleteObject(g_hFontLoginTitle);
    DeleteObject(g_hFontLoginSub);
    DeleteObject(g_hFontLoginCard);
    DeleteObject(g_hBannerBrush);
    DeleteObject(g_hNavBrush);
    DeleteObject(g_hAccentBrush);
    DeleteObject(g_hEditBrush);
    DeleteObject(g_hBgBrush);
    DeleteObject(g_hHeaderBrush);
    DeleteObject(g_hCardBrush);
    DeleteObject(g_hFootBrush);
    return 0;
}
