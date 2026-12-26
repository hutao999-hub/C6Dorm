#include "dorm.h"

Member *g_members = NULL;
Dorm *g_dorms = NULL;
PriceConfig *g_prices = NULL;
Reading *g_readings = NULL;
Bill *g_bills = NULL;
Message *g_messages = NULL;
Member g_currentUser;
int g_loggedIn = 0;
LoginCache g_loginCache[MAX_LOGIN_CACHE];
int g_loginCacheCount = 0;

/* Dev-C++ 从项目根目录启动时，数据文件在 C6Dorm\ 子目录中 */
static char g_dataPrefix[32] = "";
static char g_dataPath[320];

static void initDataPrefix(void)
{
    FILE *fp = fopen(FILE_MEMBERS, "r");
    if (fp) {
        fclose(fp);
        return;
    }
    fp = fopen("C6Dorm\\" FILE_MEMBERS, "r");
    if (fp) {
        fclose(fp);
        strcpy(g_dataPrefix, "C6Dorm\\");
    }
}

static const char *dataFile(const char *name)
{
    sprintf(g_dataPath, "%s%s", g_dataPrefix, name);
    return g_dataPath;
}

const char *svcDataFile(const char *name)
{
    return dataFile(name);
}

static Member *appendMember(Member *head, Member *node)
{
    Member *p;
    node->next = NULL;
    if (head == NULL) return node;
    for (p = head; p->next; p = p->next) { }
    p->next = node;
    return head;
}

static Dorm *appendDorm(Dorm *head, Dorm *node)
{
    Dorm *p;
    node->next = NULL;
    if (head == NULL) return node;
    for (p = head; p->next; p = p->next) { }
    p->next = node;
    return head;
}

static PriceConfig *appendPrice(PriceConfig *head, PriceConfig *node)
{
    PriceConfig *p;
    node->next = NULL;
    if (head == NULL) return node;
    for (p = head; p->next; p = p->next) { }
    p->next = node;
    return head;
}

static Reading *appendReading(Reading *head, Reading *node)
{
    Reading *p;
    node->next = NULL;
    if (head == NULL) return node;
    for (p = head; p->next; p = p->next) { }
    p->next = node;
    return head;
}

static Bill *appendBill(Bill *head, Bill *node)
{
    Bill *p;
    node->next = NULL;
    if (head == NULL) return node;
    for (p = head; p->next; p = p->next) { }
    p->next = node;
    return head;
}

static BillItem *appendBillItem(BillItem *head, BillItem *node)
{
    BillItem *p;
    node->next = NULL;
    if (head == NULL) return node;
    for (p = head; p->next; p = p->next) { }
    p->next = node;
    return head;
}

static Appliance *appendAppliance(Appliance *head, Appliance *node)
{
    Appliance *p;
    node->next = NULL;
    if (head == NULL) return node;
    for (p = head; p->next; p = p->next) { }
    p->next = node;
    return head;
}

static Message *appendMessage(Message *head, Message *node)
{
    Message *p;
    node->next = NULL;
    if (head == NULL) return node;
    for (p = head; p->next; p = p->next) { }
    p->next = node;
    return head;
}

int loadAll(void)
{
    FILE *fp;
    char line[512];
    Dorm d;
    Member m;
    PriceConfig pc;
    Reading rd;
    Bill b;
    BillItem bi;
    Appliance ap;
    Message msg;
    int role, checkIn, checkOut, n;
    int msgType, msgRead;
    long long deadlineLL, msgTime;

    initDataPrefix();
    fp = fopen(dataFile(FILE_DORMS), "r");
    if (fp) {
        while (fgets(line, sizeof(line), fp) != NULL) {
            memset(&d, 0, sizeof(d));
            n = sscanf(line, "%15[^|\r\n]|%19[^|\r\n]", d.dormId, d.leaderStuId);
            if (n < 1) continue;
            {
                Dorm *node = (Dorm *)malloc(sizeof(Dorm));
                if (!node) { fclose(fp); return -1; }
                *node = d;
                g_dorms = appendDorm(g_dorms, node);
            }
        }
        fclose(fp);
    }

    fp = fopen(dataFile(FILE_MEMBERS), "r");
    if (fp) {
        while (fgets(line, sizeof(line), fp) != NULL) {
            memset(&m, 0, sizeof(m));
            if (sscanf(line, "%15[^|\r\n]|%19[^|\r\n]|%23[^|\r\n]|%15[^|\r\n]|%d|%d|%d",
                       m.dormId, m.stuId, m.name, m.phone, &role, &checkIn, &checkOut) == 7) {
                Member *node = (Member *)malloc(sizeof(Member));
                if (!node) { fclose(fp); return -1; }
                memset(node, 0, sizeof(Member));
                strcpy(node->dormId, m.dormId);
                strcpy(node->stuId, m.stuId);
                strcpy(node->name, m.name);
                strcpy(node->phone, m.phone);
                node->role = (Role)role;
                node->checkInDate = checkIn;
                node->checkOutDate = checkOut;
                g_members = appendMember(g_members, node);
            }
        }
        fclose(fp);
    }

    fp = fopen(dataFile(FILE_PRICES), "r");
    if (fp) {
        while (fgets(line, sizeof(line), fp) != NULL) {
            memset(&pc, 0, sizeof(pc));
            if (sscanf(line, "%7[^|\r\n]|%lf|%lf", pc.month, &pc.waterPrice, &pc.elecPrice) == 3) {
                PriceConfig *node = (PriceConfig *)malloc(sizeof(PriceConfig));
                if (!node) { fclose(fp); return -1; }
                *node = pc;
                g_prices = appendPrice(g_prices, node);
            }
        }
        fclose(fp);
    }

    fp = fopen(dataFile(FILE_READINGS), "r");
    if (fp) {
        while (fgets(line, sizeof(line), fp) != NULL) {
            memset(&rd, 0, sizeof(rd));
            n = sscanf(line, "%23[^|\r\n]|%15[^|\r\n]|%7[^|\r\n]|%11[^|\r\n]|%lf|%lf|%lf|%lf|%23[^|\r\n]|%127[^|\r\n]",
                       rd.billId, rd.dormId, rd.month, rd.date,
                       &rd.waterPrev, &rd.waterCurr, &rd.elecPrev, &rd.elecCurr,
                       rd.operator, rd.photoPath);
            if (n == 10 || n == 9) {
                Reading *node = (Reading *)malloc(sizeof(Reading));
                if (!node) { fclose(fp); return -1; }
                if (n == 9) rd.photoPath[0] = '\0';
                *node = rd;
                g_readings = appendReading(g_readings, node);
            }
        }
        fclose(fp);
    }

    fp = fopen(dataFile(FILE_BILLS), "r");
    if (fp) {
        while (fgets(line, sizeof(line), fp) != NULL) {
            memset(&b, 0, sizeof(b));
            if (line[0] == 'B' &&
                sscanf(line, "B|%23[^|\r\n]|%15[^|\r\n]|%31[^|\r\n]|%d|%d|%d|%d|%d|%d|%lld",
                       b.billId, b.dormId, b.period,
                       &b.totalWaterCents, &b.totalElecCents, &b.totalCents,
                       &n, &b.allConfirmed, &b.autoConfirmed, &deadlineLL) == 10) {
                Bill *node;
                b.mode = (ShareMode)n;
                b.confirmDeadline = (time_t)deadlineLL;
                node = (Bill *)malloc(sizeof(Bill));
                if (!node) { fclose(fp); return -1; }
                memset(node, 0, sizeof(Bill));
                *node = b;
                g_bills = appendBill(g_bills, node);
            } else if (line[0] == 'I') {
                memset(&bi, 0, sizeof(bi));
                if (sscanf(line, "I|%23[^|\r\n]|%19[^|\r\n]|%23[^|\r\n]|%d|%ld|%d|%d|%d|%23[^|\r\n]|%63[^|\r\n]",
                           b.billId, bi.stuId, bi.name,
                           &bi.active, &bi.weight, &bi.payCents, &bi.confirmed, &bi.paid,
                           bi.payMethod, bi.remark) == 10) {
                    Bill *owner = findBillById(b.billId);
                    BillItem *node;
                    if (!owner) continue;
                    node = (BillItem *)malloc(sizeof(BillItem));
                    if (!node) { fclose(fp); return -1; }
                    memset(node, 0, sizeof(BillItem));
                    *node = bi;
                    owner->items = appendBillItem(owner->items, node);
                }
            }
        }
        fclose(fp);
    }

    fp = fopen(dataFile(FILE_DETAILS), "r");
    if (fp) {
        while (fgets(line, sizeof(line), fp) != NULL) {
            memset(&ap, 0, sizeof(ap));
            if (line[0] == 'A' &&
                sscanf(line, "A|%23[^|\r\n]|%19[^|\r\n]|%31[^|\r\n]|%d|%lf",
                       b.billId, bi.stuId, ap.name, &ap.powerW, &ap.hours) == 5) {
                BillItem *item = findBillItem(findBillById(b.billId), bi.stuId);
                Appliance *node;
                if (!item) continue;
                node = (Appliance *)malloc(sizeof(Appliance));
                if (!node) { fclose(fp); return -1; }
                memset(node, 0, sizeof(Appliance));
                *node = ap;
                item->appliances = appendAppliance(item->appliances, node);
            }
        }
        fclose(fp);
    }

    fp = fopen(dataFile(FILE_MESSAGES), "r");
    if (fp) {
        while (fgets(line, sizeof(line), fp) != NULL) {
            memset(&msg, 0, sizeof(msg));
            if (line[0] == 'M' &&
                sscanf(line, "M|%23[^|\r\n]|%19[^|\r\n]|%23[^|\r\n]|%19[^|\r\n]|%23[^|\r\n]|%15[^|\r\n]|%d|%23[^|\r\n]|%lld|%d|%255[^\r\n]",
                       msg.msgId, msg.fromStuId, msg.fromName, msg.toStuId, msg.toName,
                       msg.dormId, &msgType, msg.billId, &msgTime, &msgRead,
                       msg.content) == 11) {
                Message *node = (Message *)malloc(sizeof(Message));
                if (!node) { fclose(fp); return -1; }
                memset(node, 0, sizeof(Message));
                *node = msg;
                node->type = (MsgType)msgType;
                node->createdAt = (time_t)msgTime;
                node->read = msgRead;
                if (strcmp(node->billId, "-") == 0) node->billId[0] = '\0';
                g_messages = appendMessage(g_messages, node);
            }
        }
        fclose(fp);
    }
    loadLoginCache();
    return 0;
}

/* ========== 快捷登录缓存：最近登录账号置顶、按学号去重 ========== */
int loadLoginCache(void)
{
    FILE *fp;
    char line[256];
    LoginCache c;
    int role, count = 0;
    long long ts;

    g_loginCacheCount = 0;
    memset(g_loginCache, 0, sizeof(g_loginCache));
    initDataPrefix();
    fp = fopen(dataFile(FILE_LOGIN_CACHE), "r");
    if (!fp) return 0;
    while (fgets(line, sizeof(line), fp) != NULL && count < MAX_LOGIN_CACHE) {
        memset(&c, 0, sizeof(c));
        if (sscanf(line, "%23[^|\r\n]|%19[^|\r\n]|%15[^|\r\n]|%d|%lld",
                   c.name, c.stuId, c.dormId, &role, &ts) == 5) {
            c.role = role;
            c.lastLogin = (time_t)ts;
            g_loginCache[count++] = c;
        }
    }
    fclose(fp);
    g_loginCacheCount = count;
    return 0;
}

int saveLoginCache(void)
{
    FILE *fp;
    int i;
    initDataPrefix();
    fp = fopen(dataFile(FILE_LOGIN_CACHE), "w");
    if (!fp) return -1;
    for (i = 0; i < g_loginCacheCount && i < MAX_LOGIN_CACHE; i++) {
        fprintf(fp, "%s|%s|%s|%d|%lld\n",
                g_loginCache[i].name, g_loginCache[i].stuId,
                g_loginCache[i].dormId[0] ? g_loginCache[i].dormId : "-",
                g_loginCache[i].role, (long long)g_loginCache[i].lastLogin);
    }
    fclose(fp);
    return 0;
}

int svcRememberLogin(const char *name, const char *stuId)
{
    Member *m;
    int i, count = 0;
    LoginCache tmp[MAX_LOGIN_CACHE];

    if (name == NULL || stuId == NULL || name[0] == '\0' || stuId[0] == '\0')
        return -1;
    m = findMemberByStuId(stuId);
    if (m == NULL || strcmp(m->name, name) != 0) return -1;

    memset(tmp, 0, sizeof(tmp));
    /* 先放入本次登录账号（置顶），再按原有顺序追加其余账号 */
    memset(&tmp[count], 0, sizeof(LoginCache));
    strcpy(tmp[count].name, m->name);
    strcpy(tmp[count].stuId, m->stuId);
    strcpy(tmp[count].dormId, m->dormId);
    tmp[count].role = (int)m->role;
    tmp[count].lastLogin = time(NULL);
    count++;
    for (i = 0; i < g_loginCacheCount && i < MAX_LOGIN_CACHE; i++) {
        if (strcmp(g_loginCache[i].stuId, stuId) == 0) continue;
        if (count >= MAX_LOGIN_CACHE) break;
        tmp[count++] = g_loginCache[i];
    }
    for (i = 0; i < MAX_LOGIN_CACHE; i++) g_loginCache[i] = tmp[i];
    g_loginCacheCount = count;
    saveLoginCache();
    return 0;
}

int svcForgetLogin(const char *stuId)
{
    int i, count = 0;
    LoginCache tmp[MAX_LOGIN_CACHE];
    if (stuId == NULL) return -1;
    memset(tmp, 0, sizeof(tmp));
    for (i = 0; i < g_loginCacheCount && i < MAX_LOGIN_CACHE; i++) {
        if (strcmp(g_loginCache[i].stuId, stuId) == 0) continue;
        tmp[count++] = g_loginCache[i];
    }
    for (i = 0; i < MAX_LOGIN_CACHE; i++) g_loginCache[i] = tmp[i];
    g_loginCacheCount = count;
    saveLoginCache();
    return 0;
}

int svcClearLoginCache(void)
{
    memset(g_loginCache, 0, sizeof(g_loginCache));
    g_loginCacheCount = 0;
    saveLoginCache();
    return 0;
}

int saveAll(void)
{
    FILE *fp;
    Member *m;
    Dorm *d;
    PriceConfig *p;
    Reading *r;
    Bill *b;
    BillItem *bi;
    Appliance *ap;
    Message *msg;

    initDataPrefix();
    fp = fopen(dataFile(FILE_DORMS), "w");
    if (!fp) return -1;
    for (d = g_dorms; d; d = d->next)
        fprintf(fp, "%s|%s\n", d->dormId, d->leaderStuId);
    fclose(fp);

    fp = fopen(dataFile(FILE_MEMBERS), "w");
    if (!fp) return -1;
    for (m = g_members; m; m = m->next)
        fprintf(fp, "%s|%s|%s|%s|%d|%d|%d\n",
                m->dormId, m->stuId, m->name, m->phone,
                (int)m->role, m->checkInDate, m->checkOutDate);
    fclose(fp);

    fp = fopen(dataFile(FILE_PRICES), "w");
    if (!fp) return -1;
    for (p = g_prices; p; p = p->next)
        fprintf(fp, "%s|%.2f|%.2f\n", p->month, p->waterPrice, p->elecPrice);
    fclose(fp);

    fp = fopen(dataFile(FILE_READINGS), "w");
    if (!fp) return -1;
    for (r = g_readings; r; r = r->next)
        fprintf(fp, "%s|%s|%s|%s|%.2f|%.2f|%.2f|%.2f|%s|%s\n",
                r->billId, r->dormId, r->month, r->date,
                r->waterPrev, r->waterCurr, r->elecPrev, r->elecCurr,
                r->operator, r->photoPath[0] ? r->photoPath : "-");
    fclose(fp);

    fp = fopen(dataFile(FILE_BILLS), "w");
    if (!fp) return -1;
    for (b = g_bills; b; b = b->next) {
        fprintf(fp, "B|%s|%s|%s|%d|%d|%d|%d|%d|%d|%lld\n",
                b->billId, b->dormId, b->period,
                b->totalWaterCents, b->totalElecCents, b->totalCents,
                (int)b->mode, b->allConfirmed, b->autoConfirmed,
                (long long)b->confirmDeadline);
        for (bi = b->items; bi; bi = bi->next)
            fprintf(fp, "I|%s|%s|%s|%d|%ld|%d|%d|%d|%s|%s\n",
                    b->billId, bi->stuId, bi->name, bi->active, bi->weight,
                    bi->payCents, bi->confirmed, bi->paid,
                    bi->payMethod[0] ? bi->payMethod : "-",
                    bi->remark[0] ? bi->remark : "-");
    }
    fclose(fp);

    fp = fopen(dataFile(FILE_DETAILS), "w");
    if (!fp) return -1;
    for (b = g_bills; b; b = b->next) {
        for (bi = b->items; bi; bi = bi->next) {
            for (ap = bi->appliances; ap; ap = ap->next)
                fprintf(fp, "A|%s|%s|%s|%d|%.2f\n",
                        b->billId, bi->stuId, ap->name, ap->powerW, ap->hours);
        }
    }
    fclose(fp);

    fp = fopen(dataFile(FILE_MESSAGES), "w");
    if (!fp) return -1;
    for (msg = g_messages; msg; msg = msg->next)
        fprintf(fp, "M|%s|%s|%s|%s|%s|%s|%d|%s|%lld|%d|%s\n",
                msg->msgId, msg->fromStuId, msg->fromName, msg->toStuId, msg->toName,
                msg->dormId, (int)msg->type, msg->billId,
                (long long)msg->createdAt, msg->read, msg->content);
    fclose(fp);
    saveLoginCache();
    return 0;
}

void freeAll(void)
{
    Member *m, *mn;
    Dorm *d, *dn;
    PriceConfig *p, *pn;
    Reading *r, *rn;
    Bill *b, *bn;
    BillItem *bi, *bin;
    Appliance *ap, *apn;
    Message *msg, *msgn;

    for (m = g_members; m; m = mn) { mn = m->next; free(m); }
    for (d = g_dorms; d; d = dn) { dn = d->next; free(d); }
    for (p = g_prices; p; p = pn) { pn = p->next; free(p); }
    for (r = g_readings; r; r = rn) { rn = r->next; free(r); }
    for (b = g_bills; b; b = bn) {
        bn = b->next;
        for (bi = b->items; bi; bi = bin) {
            bin = bi->next;
            for (ap = bi->appliances; ap; ap = apn) { apn = ap->next; free(ap); }
            free(bi);
        }
        free(b);
    }
    for (msg = g_messages; msg; msg = msgn) { msgn = msg->next; free(msg); }
    g_members = NULL;
    g_dorms = NULL;
    g_prices = NULL;
    g_readings = NULL;
    g_bills = NULL;
    g_messages = NULL;
}
