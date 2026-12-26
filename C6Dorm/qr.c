/* ============================================================
   C6 宿舍水电费平摊与账单系统 —— 纯 C QR Code 编码器
   依据 ISO/IEC 18004：字节模式、纠错级别 M、版本 1-6（21~41 模块）
   包含 GF(256) Reed-Solomon 纠错、交织、功能图案、8 种掩码与罚分选优
   零第三方库，C99 兼容 Dev-C++ 6.3 / TDM-GCC
   ============================================================ */
#include "dorm.h"
#include "qr.h"

/* 版本 1-6、纠错级别 M 的容量参数（ISO/IEC 18004 Table 9） */
static const int QR_DATA_CW[7]   = {0, 16, 28, 44, 64, 86, 108};
static const int QR_EC_PER_BLK[7]= {0, 10, 16, 26, 18, 24, 16};
static const int QR_NUM_BLKS[7]  = {0,  1,  1,  1,  2,  2,  4};
static const int QR_ALIGN_POS[7][6] = {
    {0}, {0}, {6, 18}, {6, 22}, {6, 26}, {6, 30}, {6, 34}
};
static const int QR_ALIGN_CNT[7] = {0, 0, 2, 2, 2, 2, 2};

static unsigned char gfExp[512], gfLog[256];
static int g_gfReady = 0;

static void initGf(void)
{
    int x = 1, i;
    if (g_gfReady) return;
    memset(gfLog, 0, sizeof(gfLog));
    for (i = 0; i < 255; i++) {
        gfExp[i] = (unsigned char)x;
        gfLog[x] = (unsigned char)i;
        x <<= 1;
        if (x & 0x100) x ^= 0x11D;   /* 本原多项式 x^8+x^4+x^3+x^2+1 */
    }
    for (i = 255; i < 512; i++) gfExp[i] = gfExp[i - 255];
    g_gfReady = 1;
}

static unsigned char gfMul(int a, int b)
{
    if (a == 0 || b == 0) return 0;
    return gfExp[gfLog[a] + gfLog[b]];
}

/* 生成 RS 纠错生成多项式（长度为 degree，省略最高次项 1） */
static void rsDivisor(int degree, unsigned char *div)
{
    int i, j, root = 1;
    memset(div, 0, (size_t)degree);
    div[degree - 1] = 1;
    for (i = 0; i < degree; i++) {
        for (j = 0; j < degree; j++) {
            div[j] = gfMul(div[j], root);
            if (j + 1 < degree) div[j] ^= div[j + 1];
        }
        root = gfMul(root, 2);
    }
}

/* 计算一个数据块的 RS 纠错码字 */
static void rsRemainder(const unsigned char *data, int len,
                        const unsigned char *div, int degree, unsigned char *rem)
{
    int i, j, factor;
    memset(rem, 0, (size_t)degree);
    for (i = 0; i < len; i++) {
        factor = data[i] ^ rem[0];
        memmove(rem, rem + 1, (size_t)(degree - 1));
        rem[degree - 1] = 0;
        for (j = 0; j < degree; j++)
            rem[j] ^= gfMul(div[j], factor);
    }
}

static void setFunc(unsigned char mod[QR_MAX_SIZE][QR_MAX_SIZE],
                    unsigned char isf[QR_MAX_SIZE][QR_MAX_SIZE],
                    int y, int x, int dark)
{
    if (y < 0 || y >= QR_MAX_SIZE || x < 0 || x >= QR_MAX_SIZE) return;
    mod[y][x] = (unsigned char)(dark ? 1 : 0);
    isf[y][x] = 1;
}

static void drawFinder(unsigned char mod[QR_MAX_SIZE][QR_MAX_SIZE],
                       unsigned char isf[QR_MAX_SIZE][QR_MAX_SIZE],
                       int size, int cy, int cx)
{
    int dy, dx, dist;
    for (dy = -4; dy <= 4; dy++) {
        for (dx = -4; dx <= 4; dx++) {
            int y = cy + dy, x = cx + dx;
            if (y < 0 || y >= size || x < 0 || x >= size) continue;
            dist = (dy < 0 ? -dy : dy) > (dx < 0 ? -dx : dx)
                   ? (dy < 0 ? -dy : dy) : (dx < 0 ? -dx : dx);
            setFunc(mod, isf, y, x, dist != 2 && dist != 4);
        }
    }
}

static void drawAlignment(unsigned char mod[QR_MAX_SIZE][QR_MAX_SIZE],
                          unsigned char isf[QR_MAX_SIZE][QR_MAX_SIZE],
                          int cy, int cx)
{
    int dy, dx, dist;
    for (dy = -2; dy <= 2; dy++) {
        for (dx = -2; dx <= 2; dx++) {
            dist = (dy < 0 ? -dy : dy) > (dx < 0 ? -dx : dx)
                   ? (dy < 0 ? -dy : dy) : (dx < 0 ? -dx : dx);
            setFunc(mod, isf, cy + dy, cx + dx, dist != 1);
        }
    }
}

/* 格式信息：EC 级别 M = 00，BCH(15,5) 生成多项式 0x537，掩码 0x5412 */
static void drawFormatBits(unsigned char mod[QR_MAX_SIZE][QR_MAX_SIZE],
                           unsigned char isf[QR_MAX_SIZE][QR_MAX_SIZE],
                           int size, int mask)
{
    int data = (0 << 3) | mask;   /* M 级 = 00 */
    int rem = data, bits, i;
    for (i = 0; i < 10; i++)
        rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    bits = ((data << 10) | rem) ^ 0x5412;

    /* 格式信息位 0..14 按 ISO/IEC 18004 图 25 放置（两份冗余） */
    for (i = 0; i < 15; i++) {
        int row = (i < 6) ? i : (i < 8 ? i + 1 : size - 15 + i);
        setFunc(mod, isf, row, 8, (bits >> i) & 1);
    }
    for (i = 0; i < 15; i++) {
        int col = (i < 8) ? size - i - 1 : (i == 8 ? 7 : 15 - i - 1);
        setFunc(mod, isf, 8, col, (bits >> i) & 1);
    }
    setFunc(mod, isf, size - 8, 8, 1);   /* 固定黑模块 */
}

static int maskBit(int mask, int y, int x)
{
    switch (mask) {
    case 0: return (y + x) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (y + x) % 3 == 0;
    case 4: return (y / 2 + x / 3) % 2 == 0;
    case 5: return (y * x) % 2 + (y * x) % 3 == 0;
    case 6: return ((y * x) % 2 + (y * x) % 3) % 2 == 0;
    case 7: return ((y + x) % 2 + (y * x) % 3) % 2 == 0;
    }
    return 0;
}

static int penaltyScore(const unsigned char mod[QR_MAX_SIZE][QR_MAX_SIZE], int size)
{
    static const int pat[11] = {1, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0};
    int score = 0, y, x, i, dark = 0, k;

    /* 规则 1：同色连续 >= 5 模块 */
    for (y = 0; y < size; y++) {
        int color = -1, run = 0;
        for (x = 0; x < size; x++) {
            if (mod[y][x] == color) {
                run++;
                if (run == 5) score += 3;
                else if (run > 5) score += 1;
            } else { color = mod[y][x]; run = 1; }
        }
    }
    for (x = 0; x < size; x++) {
        int color = -1, run = 0;
        for (y = 0; y < size; y++) {
            if (mod[y][x] == color) {
                run++;
                if (run == 5) score += 3;
                else if (run > 5) score += 1;
            } else { color = mod[y][x]; run = 1; }
        }
    }
    /* 规则 2：2x2 同色块 */
    for (y = 0; y < size - 1; y++) {
        for (x = 0; x < size - 1; x++) {
            int c = mod[y][x];
            if (c == mod[y][x + 1] && c == mod[y + 1][x] && c == mod[y + 1][x + 1])
                score += 3;
        }
    }
    /* 规则 3：类似定位图形 10111010000 */
    for (y = 0; y < size; y++) {
        for (x = 0; x <= size - 11; x++) {
            int f1 = 1, f2 = 1;
            for (i = 0; i < 11; i++) {
                if (mod[y][x + i] != pat[i]) f1 = 0;
                if (mod[y][x + i] != pat[10 - i]) f2 = 0;
            }
            if (f1 || f2) score += 40;
        }
    }
    for (x = 0; x < size; x++) {
        for (y = 0; y <= size - 11; y++) {
            int f1 = 1, f2 = 1;
            for (i = 0; i < 11; i++) {
                if (mod[y + i][x] != pat[i]) f1 = 0;
                if (mod[y + i][x] != pat[10 - i]) f2 = 0;
            }
            if (f1 || f2) score += 40;
        }
    }
    /* 规则 4：黑白比例偏离 50% */
    for (y = 0; y < size; y++)
        for (x = 0; x < size; x++)
            if (mod[y][x]) dark++;
    k = (abs(dark * 20 - size * size * 10) + size * size - 1) / (size * size) - 1;
    if (k < 0) k = 0;
    score += k * 10;
    return score;
}

int qrGenerate(const char *text, QrMatrix *out)
{
    unsigned char mod[QR_MAX_SIZE][QR_MAX_SIZE];
    unsigned char isf[QR_MAX_SIZE][QR_MAX_SIZE];
    unsigned char best[QR_MAX_SIZE][QR_MAX_SIZE];
    unsigned char dataCw[128], allCw[256];
    unsigned char blocksData[8][32], blocksEc[8][32];
    unsigned char div[32];
    int len, ver = 0, size, dataCap, ecLen, numBlk, totalCw;
    int bits[1024], bitLen, i, j, k, x, y, pos, mask, bestMask, bestScore;

    if (text == NULL || out == NULL) return -1;
    len = (int)strlen(text);
    if (len <= 0 || len > 106) return -2;      /* 超出 V6-M 字节容量 */

    initGf();
    for (ver = 1; ver <= QR_MAX_VER; ver++) {
        /* 字节模式：4 位模式 + 8 位长度 + 8*len 位数据 + 4 位终止符 */
        if (4 + 8 + len * 8 + 4 <= QR_DATA_CW[ver] * 8) break;
    }
    if (ver > QR_MAX_VER) return -2;

    size = 17 + 4 * ver;
    dataCap = QR_DATA_CW[ver];
    ecLen = QR_EC_PER_BLK[ver];
    numBlk = QR_NUM_BLKS[ver];
    totalCw = dataCap + ecLen * numBlk;

    /* 1. 组装比特流 */
    bitLen = 0;
    for (i = 0; i < 4; i++) bits[bitLen++] = (0x4 >> (3 - i)) & 1;   /* 0100 字节模式 */
    for (i = 0; i < 8; i++) bits[bitLen++] = (len >> (7 - i)) & 1;
    for (i = 0; i < len; i++)
        for (j = 0; j < 8; j++)
            bits[bitLen++] = ((unsigned char)text[i] >> (7 - j)) & 1;
    for (i = 0; i < 4 && bitLen < dataCap * 8; i++) bits[bitLen++] = 0;
    while (bitLen % 8 != 0) bits[bitLen++] = 0;
    for (i = 0; i < dataCap; i++) {
        int v = 0;
        for (j = 0; j < 8; j++) v = (v << 1) | bits[i * 8 + j];
        dataCw[i] = (unsigned char)v;
    }
    /* 填充码字 0xEC / 0x11 交替 */
    for (i = bitLen / 8; i < dataCap; i++)
        dataCw[i] = ((i - bitLen / 8) % 2 == 0) ? 0xEC : 0x11;

    /* 2. 分块 + Reed-Solomon 纠错 */
    rsDivisor(ecLen, div);
    pos = 0;
    for (i = 0; i < numBlk; i++) {
        int blen = dataCap / numBlk + (i < dataCap % numBlk ? 1 : 0);
        memcpy(blocksData[i], dataCw + pos, (size_t)blen);
        rsRemainder(blocksData[i], blen, div, ecLen, blocksEc[i]);
        pos += blen;
    }
    /* 3. 交织数据码字与纠错码字 */
    pos = 0;
    for (i = 0; i < dataCap / numBlk + (dataCap % numBlk ? 1 : 0); i++) {
        for (j = 0; j < numBlk; j++) {
            int blen = dataCap / numBlk + (j < dataCap % numBlk ? 1 : 0);
            if (i < blen) allCw[pos++] = blocksData[j][i];
        }
    }
    for (i = 0; i < ecLen; i++)
        for (j = 0; j < numBlk; j++)
            allCw[pos++] = blocksEc[j][i];

    /* 4. 绘制功能图案 */
    memset(mod, 0, sizeof(mod));
    memset(isf, 0, sizeof(isf));
    drawFinder(mod, isf, size, 3, 3);
    drawFinder(mod, isf, size, 3, size - 4);
    drawFinder(mod, isf, size, size - 4, 3);
    for (i = 8; i < size - 8; i++) {
        setFunc(mod, isf, 6, i, i % 2 == 0);
        setFunc(mod, isf, i, 6, i % 2 == 0);
    }
    for (i = 0; i < QR_ALIGN_CNT[ver]; i++) {
        for (j = 0; j < QR_ALIGN_CNT[ver]; j++) {
            int cy = QR_ALIGN_POS[ver][i], cx = QR_ALIGN_POS[ver][j];
            if ((i == 0 && j == 0) ||
                (i == 0 && j == QR_ALIGN_CNT[ver] - 1) ||
                (i == QR_ALIGN_CNT[ver] - 1 && j == 0)) continue;
            drawAlignment(mod, isf, cy, cx);
        }
    }
    setFunc(mod, isf, 4 * ver + 9, 8, 1);   /* 固定黑模块 */
    drawFormatBits(mod, isf, size, 0);      /* 预占格式信息区 */

#ifdef QR_DEBUG
    printf("ISF:\n");
    for (y = 0; y < size; y++) {
        for (x = 0; x < size; x++) putchar(isf[y][x] ? '1' : '0');
        putchar('\n');
    }
#endif
    /* 5. 之字形放置数据位 */
    pos = 0;
    for (k = size - 1; k >= 1; k -= 2) {
        int right = (k <= 6) ? (k - 1) : k;
        int upward = ((right + 1) & 2) == 0;
        for (i = 0; i < size; i++) {
            for (j = 0; j < 2; j++) {
                int x = right - j;
                int y = upward ? size - 1 - i : i;
                if (isf[y][x]) continue;
                if (pos < totalCw * 8) {
                    mod[y][x] = (allCw[pos >> 3] >> (7 - (pos & 7))) & 1;
                    pos++;
                }
            }
        }
    }

    /* 6. 遍历 8 种掩码，按罚分选最优 */
    bestMask = 0;
    bestScore = 0x7FFFFFFF;
    for (mask = 0; mask < 8; mask++) {
        int score;
        memcpy(best, mod, sizeof(mod));
        for (y = 0; y < size; y++) {
            for (x = 0; x < size; x++) {
                if (!isf[y][x] && maskBit(mask, y, x))
                    best[y][x] ^= 1;
            }
        }
        /* 在副本上写格式信息后再评分 */
        {
            unsigned char tmp[QR_MAX_SIZE][QR_MAX_SIZE];
            memcpy(tmp, isf, sizeof(tmp));
            drawFormatBits(best, tmp, size, mask);
        }
        score = penaltyScore(best, size);
        if (score < bestScore) { bestScore = score; bestMask = mask; }
    }

    /* 7. 生成最优结果 */
    memcpy(out->modules, mod, sizeof(mod));
    for (j = 0; j < size; j++) {
        for (i = 0; i < size; i++) {
            if (!isf[j][i] && maskBit(bestMask, j, i))
                out->modules[j][i] ^= 1;
        }
    }
    drawFormatBits(out->modules, isf, size, bestMask);
    out->size = size;
    out->version = ver;
    return 0;
}

/* ---------------- 收款码内容配置 ---------------- */

#define PAYCODE_FILE "paycodes.txt"

typedef struct {
    char channel[24];
    char content[256];
} PayCode;

static const PayCode g_defaultPayCodes[3] = {
    {"微信",   "https://pay.weixin.qq.com/c6dorm301-wechat"},
    {"支付宝", "https://qr.alipay.com/c6dorm301-alipay"},
    {"银行",   "bank://C6-301-6222020200123456789"}
};

static PayCode g_payCodes[3];
static int g_payCodesLoaded = 0;

static void loadPayCodes(void)
{
    FILE *fp;
    char line[512];
    int i;

    if (g_payCodesLoaded) return;
    for (i = 0; i < 3; i++) g_payCodes[i] = g_defaultPayCodes[i];
    fp = fopen(PAYCODE_FILE, "r");
    if (fp != NULL) {
        while (fgets(line, sizeof(line), fp) != NULL) {
            char *sep = strchr(line, '|');
            char *nl;
            if (sep == NULL) continue;
            *sep = '\0';
            nl = strchr(sep + 1, '\n');
            if (nl != NULL) *nl = '\0';
            nl = strchr(sep + 1, '\r');
            if (nl != NULL) *nl = '\0';
            for (i = 0; i < 3; i++) {
                if (strcmp(line, g_payCodes[i].channel) == 0 && sep[1] != '\0') {
                    strncpy(g_payCodes[i].content, sep + 1, sizeof(g_payCodes[i].content) - 1);
                    g_payCodes[i].content[sizeof(g_payCodes[i].content) - 1] = '\0';
                }
            }
        }
        fclose(fp);
    }
    g_payCodesLoaded = 1;
}

const char *qrPayContent(const char *channel)
{
    int i;
    loadPayCodes();
    if (channel == NULL) return g_defaultPayCodes[0].content;
    for (i = 0; i < 3; i++) {
        if (strcmp(channel, g_payCodes[i].channel) == 0)
            return g_payCodes[i].content;
    }
    return g_defaultPayCodes[0].content;
}
