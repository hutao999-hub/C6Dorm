#ifndef DORM_H
#define DORM_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>

#define MAX_ID      20
#define MAX_NAME    24
#define MAX_PHONE   16
#define MAX_DORM    16
#define MAX_PHOTO   128
#define MAX_ITEMS   64
#define MAX_MSG_TEXT 256

/* 缴费渠道（每个渠道都有对应支付二维码，界面与业务共用一份口径） */
#define PAY_WECHAT   "微信"
#define PAY_ALIPAY   "支付宝"
#define PAY_BANK     "银行"
#define PAY_CHANNEL_LIST PAY_WECHAT, PAY_ALIPAY, PAY_BANK

#define FILE_DORMS   "dorms.txt"
#define FILE_MEMBERS "members.txt"
#define FILE_PRICES  "prices.txt"
#define FILE_READINGS "readings.txt"
#define FILE_DETAILS "details.txt"
#define FILE_BILLS   "bills.txt"
#define FILE_MESSAGES "messages.txt"
#define FILE_LOGIN_CACHE "login_cache.txt"

/* 快捷登录缓存：最多记录最近 MAX_LOGIN_CACHE 个成功登录过的账号 */
#define MAX_LOGIN_CACHE 4

typedef struct {
    char name[MAX_NAME];
    char stuId[MAX_ID];
    char dormId[MAX_DORM];
    int role;
    time_t lastLogin;
} LoginCache;

extern LoginCache g_loginCache[MAX_LOGIN_CACHE];
extern int g_loginCacheCount;

typedef enum { ROLE_ADMIN = 0, ROLE_LEADER = 1, ROLE_MEMBER = 2 } Role;
typedef enum { MODE_AVG = 0, MODE_POWER = 1, MODE_CUSTOM = 2 } ShareMode;

typedef struct Appliance {
    char name[32];
    int powerW;
    double hours;
    struct Appliance *next;
} Appliance;

typedef struct Member {
    char dormId[MAX_DORM];
    char stuId[MAX_ID];
    char name[MAX_NAME];
    char phone[MAX_PHONE];
    Role role;
    int checkInDate;
    int checkOutDate;
    struct Member *next;
} Member;

typedef struct Dorm {
    char dormId[MAX_DORM];
    char leaderStuId[MAX_ID];
    struct Dorm *next;
} Dorm;

typedef struct PriceConfig {
    char month[8];
    double waterPrice;
    double elecPrice;
    struct PriceConfig *next;
} PriceConfig;

typedef struct Reading {
    char billId[24];
    char dormId[MAX_DORM];
    char month[8];
    char date[12];
    double waterPrev, waterCurr;
    double elecPrev, elecCurr;
    char operator[MAX_NAME];
    char photoPath[MAX_PHOTO];
    struct Reading *next;
} Reading;

typedef struct BillItem {
    char stuId[MAX_ID];
    char name[MAX_NAME];
    int active;
    long weight;
    int payCents;
    int confirmed;
    int paid;
    char payMethod[24];
    char remark[64];
    Appliance *appliances;
    struct BillItem *next;
} BillItem;

typedef struct Bill {
    char billId[24];
    char dormId[MAX_DORM];
    char period[32];
    int totalWaterCents;
    int totalElecCents;
    int totalCents;
    ShareMode mode;
    int allConfirmed;
    int autoConfirmed;
    time_t confirmDeadline;
    BillItem *items;
    struct Bill *next;
} Bill;

extern Member *g_members;
extern Dorm *g_dorms;
extern PriceConfig *g_prices;
extern Reading *g_readings;
extern Bill *g_bills;

/* 站内消息 / 催促通知（纯文本持久化，成员进入界面时弹框提醒） */
typedef enum {
    MSG_NOTICE = 0,       /* 管理员 / 宿舍长发送的普通通知 */
    MSG_URGE_CONFIRM = 1, /* 催促未确认账单 */
    MSG_URGE_PAY = 2      /* 催促未缴费 */
} MsgType;

typedef struct Message {
    char msgId[24];
    char fromStuId[MAX_ID];
    char fromName[MAX_NAME];
    char toStuId[MAX_ID];
    char toName[MAX_NAME];
    char dormId[MAX_DORM];
    MsgType type;
    char billId[24];
    char content[MAX_MSG_TEXT];
    time_t createdAt;
    int read;             /* 0 未读 / 1 已读 */
    struct Message *next;
} Message;

extern Message *g_messages;
extern Member g_currentUser;
extern int g_loggedIn;

typedef enum {
    CLR_NORMAL = 0,
    CLR_TITLE,
    CLR_MENU,
    CLR_LABEL,
    CLR_VALUE,
    CLR_PROMPT,
    CLR_OK,
    CLR_WARN,
    CLR_ERR,
    CLR_DIM,
    CLR_ACCENT
} ConsoleColor;

void initConsole(void);
void setColor(ConsoleColor c);
void resetColor(void);
void colorPrint(ConsoleColor c, const char *fmt, ...);
void pauseScreen(void);
void readLine(char *buf, int size);
int readInt(const char *prompt);
double readDouble(const char *prompt);
void printMoney(int cents);
int confirmYesNo(const char *prompt);
char *trim(char *s);
char *roleName(Role r);

int loadAll(void);
int saveAll(void);
void freeAll(void);

/* 快捷登录缓存（纯文本持久化，与业务数据同目录） */
int loadLoginCache(void);
int saveLoginCache(void);
int svcRememberLogin(const char *name, const char *stuId);
int svcForgetLogin(const char *stuId);
int svcClearLoginCache(void);

int login(void);
int canAccess(Role r, int funcId);
int inScope(const Member *u, const char *dormId);
const char *funcName(int funcId);

/* member.c：功能 1 及公共数据查询辅助 */
void memberManage(void);
Member *findMemberByStuId(const char *stuId);
Dorm *findDormById(const char *dormId);
int isValidMonth(const char *s);
int isValidDate(const char *s);
int monthEndDay(int year, int month);
int isMemberActive(const Member *m, const char *month);
void syncDormLeader(const char *dormId, const char *leaderStuId);

/* reading.c：功能 2 */
void readingManage(void);
Reading *findReading(const char *dormId, const char *month);

/* price.c：功能 3 及按分计价的单价换算 */
void priceManage(void);
int priceToCents(double yuan);
int priceWaterCents(const char *month);
int priceElecCents(const char *month);

/* ========== svc.c：纯业务服务层（控制台与 Win32 窗口共用） ========== */
typedef enum {
    SVC_OK = 0,
    SVC_ERR_PERM,
    SVC_ERR_SCOPE,
    SVC_ERR_PARAM,
    SVC_ERR_NOT_FOUND,
    SVC_ERR_DUP,
    SVC_ERR_IO,
    SVC_ERR_MEM,
    SVC_ERR_STATE
} SvcResult;

#define SVC_MSG_SIZE 160

int svcLogin(const char *name, const char *stuId, char *msg, int msgSize);

int svcAddMember(const Member *m, char *msg, int msgSize);
int svcUpdateMember(const char *oldStuId, const Member *cand, char *msg, int msgSize);
int svcDeleteMember(const char *stuId, char *msg, int msgSize);
int svcSetCheckOut(const char *stuId, int checkOutDate, char *msg, int msgSize);
int svcAssignLeader(const char *dormId, const char *leaderStuId, char *msg, int msgSize);
int svcAddDorm(const char *dormId, char *msg, int msgSize);

int svcPrevReading(const char *dormId, const char *month, Reading *out);
int svcEstimateReading(const Reading *rd, int *waterCents, int *elecCents);
int svcAddReading(const Reading *rd, char *msg, int msgSize);

int svcSetPrice(const char *month, int waterCents, int elecCents, char *msg, int msgSize);
int svcDeletePrice(const char *month, char *msg, int msgSize);

/* ========== svc.c：功能 4 分摊与确认 ========== */
Bill *findBill(const char *dormId, const char *month);
Bill *findBillById(const char *billId);
BillItem *findBillItem(Bill *b, const char *stuId);
void freeAppliances(Appliance *a);
const char *modeName(ShareMode m);
void formatDeadline(time_t t, char *buf, int size);

int svcCheckBillTimeout(Bill *b);
int svcCheckAllTimeouts(char *msg, int msgSize);
int svcGetOrCreateBill(const char *dormId, const char *month, char *msg, int msgSize);
int svcSetShareMode(const char *dormId, const char *month, ShareMode mode, char *msg, int msgSize);
int svcAddAppliance(const char *dormId, const char *month, const char *stuId,
                    const char *name, int powerW, double hours, char *msg, int msgSize);
int svcSetCustomWeight(const char *dormId, const char *month, const char *stuId,
                       long weight, char *msg, int msgSize);
int svcSetDeadline(const char *dormId, const char *month, int hours, char *msg, int msgSize);
int svcCalcBill(Bill *b, char *msg, int msgSize);
int svcConfirmBill(const char *billId, const char *stuId, char *msg, int msgSize);

/* bill.c：功能 4 控制台交互与账单展示（供 report.c 复用） */
void billManage(void);
void printBillHeader(const Bill *b);
void printBillItems(const Bill *b);

/* ========== svc.c：功能 5-9 缴费、导出、提醒与趋势 ========== */
const char *svcDataFile(const char *name);
int svcWriteTextFile(const char *filename, const char *content);
int svcIsValidPayMethod(const char *method);
int svcSetPaid(const char *billId, const char *stuId, int paid,
               const char *payMethod, const char *remark, char *msg, int msgSize);
int svcExportBill(const char *billId, char *buf, int bufSize, char *msg, int msgSize);
int svcBuildReminder(const char *dormId, char *buf, int bufSize, int *count);
int svcBuildTrend(char *buf, int bufSize, char *csvBuf, int csvSize);

/* report.c：功能 5-9 控制台交互 */
void reportManage(int funcId);

/* ========== svc.c：功能 10 站内消息与催促提醒 ========== */
const char *msgTypeName(MsgType t);
int svcSendNotice(const char *toStuId, const char *content, char *msg, int msgSize);
int svcUrgeUnconfirmed(const char *dormId, const char *month, char *msg, int msgSize);
int svcUrgeUnpaid(const char *dormId, char *msg, int msgSize);
int svcMarkAllRead(const char *stuId, char *msg, int msgSize);
int svcMarkUrgeRead(const char *stuId, char *msg, int msgSize);
int svcClearReadMessages(const char *stuId, char *msg, int msgSize);
int svcCountUnreadUrge(const char *stuId);
int svcCollectUnreadUrges(const char *stuId, char *buf, int bufSize, int *count);

/* message.c：功能 10 控制台交互 */
void messageManage(void);

#endif
