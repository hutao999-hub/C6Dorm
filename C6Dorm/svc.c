#include "dorm.h"
#include <stdarg.h>

/* ============================================================
   svc.c —— 纯业务服务层
   不含任何控制台 I/O（printf/readLine/colorPrint），
   统一「错误码 + 错误信息字符串」，供控制台与后续 Win32 窗口共用。
   ============================================================ */

static void svcSetMsg(char *msg, int size, const char *fmt, ...)
{
    va_list ap;
    if (msg == NULL || size <= 0) return;
    msg[0] = '\0';
    va_start(ap, fmt);
    vsnprintf(msg, (size_t)size, fmt, ap);
    va_end(ap);
}

static int allDigits(const char *s, int len)
{
    int i;
    if (s == NULL || (int)strlen(s) != len) return 0;
    for (i = 0; i < len; i++) {
        if (s[i] < '0' || s[i] > '9') return 0;
    }
    return 1;
}

static int hasPipe(const char *s)
{
    return s != NULL && strchr(s, '|') != NULL;
}

int isValidMonth(const char *s)
{
    int m;
    if (!allDigits(s, 6)) return 0;
    m = (s[4] - '0') * 10 + (s[5] - '0');
    return m >= 1 && m <= 12;
}

int monthEndDay(int year, int month)
{
    static const int days[13] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 0;
    if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0))
        return 29;
    return days[month];
}

int isValidDate(const char *s)
{
    int year, month, day;
    if (!allDigits(s, 8)) return 0;
    year = (s[0] - '0') * 1000 + (s[1] - '0') * 100 + (s[2] - '0') * 10 + (s[3] - '0');
    month = (s[4] - '0') * 10 + (s[5] - '0');
    day = (s[6] - '0') * 10 + (s[7] - '0');
    if (month < 1 || month > 12) return 0;
    return day >= 1 && day <= monthEndDay(year, month);
}

Member *findMemberByStuId(const char *stuId)
{
    Member *p;
    if (stuId == NULL) return NULL;
    for (p = g_members; p; p = p->next) {
        if (strcmp(p->stuId, stuId) == 0) return p;
    }
    return NULL;
}

Dorm *findDormById(const char *dormId)
{
    Dorm *p;
    if (dormId == NULL) return NULL;
    for (p = g_dorms; p; p = p->next) {
        if (strcmp(p->dormId, dormId) == 0) return p;
    }
    return NULL;
}

/* month 为 YYYYMM；传 NULL 时只按 checkOutDate 是否为 0 判断在住状态 */
int isMemberActive(const Member *m, const char *month)
{
    int ym, coYm, endDay;
    if (m == NULL) return 0;
    if (m->checkOutDate == 0) return 1;
    if (month == NULL || month[0] == '\0') return 0;
    if (!isValidMonth(month)) return 0;
    ym = (month[0] - '0') * 100000 + (month[1] - '0') * 10000 +
         (month[2] - '0') * 1000 + (month[3] - '0') * 100 +
         (month[4] - '0') * 10 + (month[5] - '0');
    coYm = m->checkOutDate / 100;
    if (coYm > ym) return 1;
    if (coYm < ym) return 0;
    endDay = monthEndDay(ym / 100, ym % 100);
    return (m->checkOutDate % 100) > endDay;
}

/* 同步某宿舍的宿舍长标记：指定 stuId 则仅该成员为宿舍长，空串则清空 */
void syncDormLeader(const char *dormId, const char *leaderStuId)
{
    Dorm *d = findDormById(dormId);
    Member *m;
    if (d == NULL) return;
    for (m = g_members; m; m = m->next) {
        if (strcmp(m->dormId, dormId) != 0 || m->role == ROLE_ADMIN) continue;
        if (leaderStuId != NULL && leaderStuId[0] != '\0' &&
            strcmp(m->stuId, leaderStuId) == 0) {
            m->role = ROLE_LEADER;
        } else if (m->role == ROLE_LEADER) {
            m->role = ROLE_MEMBER;
        }
    }
    if (leaderStuId != NULL && leaderStuId[0] != '\0')
        strcpy(d->leaderStuId, leaderStuId);
    else
        d->leaderStuId[0] = '\0';
}

static Dorm *ensureDormExists(const char *dormId)
{
    Dorm *d = findDormById(dormId);
    Dorm *node;
    if (d != NULL) return d;
    node = (Dorm *)malloc(sizeof(Dorm));
    if (node == NULL) return NULL;
    memset(node, 0, sizeof(Dorm));
    strcpy(node->dormId, dormId);
    if (g_dorms == NULL) {
        g_dorms = node;
    } else {
        for (d = g_dorms; d->next; d = d->next) { }
        d->next = node;
    }
    return node;
}

static long long toHundredths(double v)
{
    return (long long)(v * 100.0 + 0.5);
}

static int checkMemberFields(const Member *m, char *msg, int msgSize)
{
    if (m == NULL) {
        svcSetMsg(msg, msgSize, "成员数据为空。");
        return SVC_ERR_PARAM;
    }
    if (m->dormId[0] == '\0' || hasPipe(m->dormId)) {
        svcSetMsg(msg, msgSize, "宿舍号不能为空或包含 |。");
        return SVC_ERR_PARAM;
    }
    if (m->stuId[0] == '\0' || hasPipe(m->stuId)) {
        svcSetMsg(msg, msgSize, "学号不能为空或包含 |。");
        return SVC_ERR_PARAM;
    }
    if (m->name[0] == '\0' || hasPipe(m->name)) {
        svcSetMsg(msg, msgSize, "姓名不能为空或包含 |。");
        return SVC_ERR_PARAM;
    }
    if (hasPipe(m->phone)) {
        svcSetMsg(msg, msgSize, "电话不能包含 |。");
        return SVC_ERR_PARAM;
    }
    if ((int)m->role < 0 || (int)m->role > 2) {
        svcSetMsg(msg, msgSize, "角色取值无效。");
        return SVC_ERR_PARAM;
    }
    {
        char buf[16];
        sprintf(buf, "%d", m->checkInDate);
        if (!isValidDate(buf)) {
            svcSetMsg(msg, msgSize, "入住日期格式应为 YYYYMMDD。");
            return SVC_ERR_PARAM;
        }
        if (m->checkOutDate != 0) {
            sprintf(buf, "%d", m->checkOutDate);
            if (!isValidDate(buf)) {
                svcSetMsg(msg, msgSize, "退宿日期应为 YYYYMMDD 或 0。");
                return SVC_ERR_PARAM;
            }
            if (m->checkOutDate < m->checkInDate) {
                svcSetMsg(msg, msgSize, "退宿日期不能早于入住日期。");
                return SVC_ERR_PARAM;
            }
        }
    }
    return SVC_OK;
}

/* ========== 登录 ========== */

int svcLogin(const char *name, const char *stuId, char *msg, int msgSize)
{
    Member *p;
    if (name == NULL || stuId == NULL || name[0] == '\0' || stuId[0] == '\0') {
        svcSetMsg(msg, msgSize, "姓名或学号不能为空。");
        return SVC_ERR_PARAM;
    }
    for (p = g_members; p; p = p->next) {
        if (strcmp(p->name, name) == 0 && strcmp(p->stuId, stuId) == 0) {
            g_currentUser = *p;
            g_currentUser.next = NULL;
            g_loggedIn = 1;
            svcRememberLogin(p->name, p->stuId);
            svcSetMsg(msg, msgSize, "登录成功。");
            return SVC_OK;
        }
    }
    svcSetMsg(msg, msgSize, "姓名与学号不匹配。");
    return SVC_ERR_NOT_FOUND;
}

/* ========== 功能 1：成员与宿舍 ========== */

int svcAddMember(const Member *m, char *msg, int msgSize)
{
    int rc;
    int created = 0;
    Member *node;
    Member *tail;

    if (!canAccess(g_currentUser.role, 1)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权使用成员信息管理！");
        return SVC_ERR_PERM;
    }
    rc = checkMemberFields(m, msg, msgSize);
    if (rc != SVC_OK) return rc;
    if (!inScope(&g_currentUser, m->dormId)) {
        svcSetMsg(msg, msgSize, "无权操作该宿舍数据！");
        return SVC_ERR_SCOPE;
    }
    if (findMemberByStuId(m->stuId) != NULL) {
        svcSetMsg(msg, msgSize, "学号 %s 已存在，不能重复添加，请重新填写。", m->stuId);
        return SVC_ERR_DUP;
    }
    if (findDormById(m->dormId) == NULL) {
        created = (ensureDormExists(m->dormId) != NULL);
        if (!created) {
            svcSetMsg(msg, msgSize, "内存不足，保存失败。");
            return SVC_ERR_MEM;
        }
    }
    node = (Member *)malloc(sizeof(Member));
    if (node == NULL) {
        svcSetMsg(msg, msgSize, "内存不足，保存失败。");
        return SVC_ERR_MEM;
    }
    *node = *m;
    node->next = NULL;
    if (g_members == NULL) {
        g_members = node;
    } else {
        for (tail = g_members; tail->next; tail = tail->next) { }
        tail->next = node;
    }
    if (m->role == ROLE_LEADER) syncDormLeader(m->dormId, m->stuId);
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 members.txt 失败！");
        return SVC_ERR_IO;
    }
    if (created)
        svcSetMsg(msg, msgSize, "宿舍 %s 原不存在，已自动建立（宿舍长暂空）。成员已保存。", m->dormId);
    else
        svcSetMsg(msg, msgSize, "成员已保存。");
    return SVC_OK;
}

int svcUpdateMember(const char *oldStuId, const Member *cand, char *msg, int msgSize)
{
    Member *target;
    int rc;
    char oldDorm[MAX_DORM];
    char oldStu[MAX_ID];
    Dorm *d;
    Member *oldNext;
    int wasLeader = 0;

    if (!canAccess(g_currentUser.role, 1)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权使用成员信息管理！");
        return SVC_ERR_PERM;
    }
    target = findMemberByStuId(oldStuId);
    if (target == NULL) {
        svcSetMsg(msg, msgSize, "未找到学号为 %s 的成员。", oldStuId ? oldStuId : "");
        return SVC_ERR_NOT_FOUND;
    }
    if (!inScope(&g_currentUser, target->dormId) || !inScope(&g_currentUser, cand->dormId)) {
        svcSetMsg(msg, msgSize, "无权修改该宿舍成员！");
        return SVC_ERR_SCOPE;
    }
    rc = checkMemberFields(cand, msg, msgSize);
    if (rc != SVC_OK) return rc;
    if (strcmp(cand->stuId, target->stuId) != 0 &&
        findMemberByStuId(cand->stuId) != NULL) {
        svcSetMsg(msg, msgSize, "学号 %s 已被其他成员使用，请重新填写。", cand->stuId);
        return SVC_ERR_DUP;
    }
    strcpy(oldDorm, target->dormId);
    strcpy(oldStu, target->stuId);
    d = findDormById(oldDorm);
    if (d != NULL && strcmp(d->leaderStuId, oldStu) == 0) wasLeader = 1;

    oldNext = target->next;
    *target = *cand;
    target->next = oldNext;
    if (wasLeader) syncDormLeader(oldDorm, NULL);
    if (findDormById(cand->dormId) == NULL) {
        if (ensureDormExists(cand->dormId) == NULL) {
            svcSetMsg(msg, msgSize, "内存不足，保存失败。");
            return SVC_ERR_MEM;
        }
    }
    if (cand->role == ROLE_LEADER) syncDormLeader(cand->dormId, cand->stuId);
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 members.txt 失败！");
        return SVC_ERR_IO;
    }
    svcSetMsg(msg, msgSize, "成员信息已保存。");
    return SVC_OK;
}

int svcDeleteMember(const char *stuId, char *msg, int msgSize)
{
    Member *prev = NULL;
    Member *m;
    Dorm *d;

    if (!canAccess(g_currentUser.role, 1)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权使用成员信息管理！");
        return SVC_ERR_PERM;
    }
    m = findMemberByStuId(stuId);
    if (m == NULL) {
        svcSetMsg(msg, msgSize, "未找到该成员。");
        return SVC_ERR_NOT_FOUND;
    }
    if (!inScope(&g_currentUser, m->dormId)) {
        svcSetMsg(msg, msgSize, "无权删除该宿舍成员！");
        return SVC_ERR_SCOPE;
    }
    if (strcmp(m->stuId, g_currentUser.stuId) == 0) {
        svcSetMsg(msg, msgSize, "不能删除当前登录账号本人。");
        return SVC_ERR_STATE;
    }
    d = findDormById(m->dormId);
    if (d != NULL && strcmp(d->leaderStuId, m->stuId) == 0)
        syncDormLeader(m->dormId, NULL);
    for (prev = NULL, m = g_members; m; prev = m, m = m->next) {
        if (strcmp(m->stuId, stuId) == 0) {
            if (prev == NULL) g_members = m->next;
            else prev->next = m->next;
            free(m);
            break;
        }
    }
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 members.txt 失败！");
        return SVC_ERR_IO;
    }
    svcSetMsg(msg, msgSize, "成员已删除并保存。");
    return SVC_OK;
}

int svcSetCheckOut(const char *stuId, int checkOutDate, char *msg, int msgSize)
{
    Member *m;
    Dorm *d;

    if (!canAccess(g_currentUser.role, 1)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权使用成员信息管理！");
        return SVC_ERR_PERM;
    }
    m = findMemberByStuId(stuId);
    if (m == NULL) {
        svcSetMsg(msg, msgSize, "未找到该成员。");
        return SVC_ERR_NOT_FOUND;
    }
    if (!inScope(&g_currentUser, m->dormId)) {
        svcSetMsg(msg, msgSize, "无权修改该宿舍成员！");
        return SVC_ERR_SCOPE;
    }
    if (checkOutDate != 0) {
        char buf[16];
        sprintf(buf, "%d", checkOutDate);
        if (!isValidDate(buf)) {
            svcSetMsg(msg, msgSize, "退宿日期应为 YYYYMMDD 或 0。");
            return SVC_ERR_PARAM;
        }
        if (checkOutDate < m->checkInDate) {
            svcSetMsg(msg, msgSize, "退宿日期不能早于入住日期。");
            return SVC_ERR_PARAM;
        }
    }
    m->checkOutDate = checkOutDate;
    if (checkOutDate != 0 && m->role == ROLE_LEADER) {
        d = findDormById(m->dormId);
        if (d != NULL && strcmp(d->leaderStuId, m->stuId) == 0)
            syncDormLeader(m->dormId, NULL);
    }
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 members.txt 失败！");
        return SVC_ERR_IO;
    }
    svcSetMsg(msg, msgSize, "退宿状态已保存。");
    return SVC_OK;
}

int svcAssignLeader(const char *dormId, const char *leaderStuId, char *msg, int msgSize)
{
    Member *m = NULL;
    if (!canAccess(g_currentUser.role, 1)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权使用成员信息管理！");
        return SVC_ERR_PERM;
    }
    if (findDormById(dormId) == NULL) {
        svcSetMsg(msg, msgSize, "宿舍 %s 不存在，请先新增宿舍。", dormId ? dormId : "");
        return SVC_ERR_NOT_FOUND;
    }
    if (!inScope(&g_currentUser, dormId)) {
        svcSetMsg(msg, msgSize, "无权操作该宿舍！");
        return SVC_ERR_SCOPE;
    }
    if (leaderStuId != NULL && leaderStuId[0] != '\0') {
        m = findMemberByStuId(leaderStuId);
        if (m == NULL || strcmp(m->dormId, dormId) != 0) {
            svcSetMsg(msg, msgSize, "该学号不是宿舍 %s 的成员。", dormId);
            return SVC_ERR_NOT_FOUND;
        }
        if (m->role == ROLE_ADMIN || !isMemberActive(m, NULL)) {
            svcSetMsg(msg, msgSize, "管理员或已退宿成员不能担任宿舍长。");
            return SVC_ERR_STATE;
        }
    }
    syncDormLeader(dormId, leaderStuId);
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 dorms.txt / members.txt 失败！");
        return SVC_ERR_IO;
    }
    svcSetMsg(msg, msgSize, "宿舍长标记已保存并同步。");
    return SVC_OK;
}

int svcAddDorm(const char *dormId, char *msg, int msgSize)
{
    Dorm *node;
    Dorm *tail;
    if (!canAccess(g_currentUser.role, 1)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权使用成员信息管理！");
        return SVC_ERR_PERM;
    }
    if (dormId == NULL || dormId[0] == '\0' || hasPipe(dormId)) {
        svcSetMsg(msg, msgSize, "宿舍号不能为空或包含 |。");
        return SVC_ERR_PARAM;
    }
    if (!inScope(&g_currentUser, dormId)) {
        svcSetMsg(msg, msgSize, "无权操作该宿舍！");
        return SVC_ERR_SCOPE;
    }
    if (findDormById(dormId) != NULL) {
        svcSetMsg(msg, msgSize, "宿舍 %s 已存在。", dormId);
        return SVC_ERR_DUP;
    }
    node = (Dorm *)malloc(sizeof(Dorm));
    if (node == NULL) {
        svcSetMsg(msg, msgSize, "内存不足，保存失败。");
        return SVC_ERR_MEM;
    }
    memset(node, 0, sizeof(Dorm));
    strcpy(node->dormId, dormId);
    if (g_dorms == NULL) {
        g_dorms = node;
    } else {
        for (tail = g_dorms; tail->next; tail = tail->next) { }
        tail->next = node;
    }
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 dorms.txt 失败！");
        return SVC_ERR_IO;
    }
    svcSetMsg(msg, msgSize, "宿舍已保存。");
    return SVC_OK;
}

/* ========== 功能 2：读数 ========== */

Reading *findReading(const char *dormId, const char *month)
{
    Reading *r;
    if (dormId == NULL || month == NULL) return NULL;
    for (r = g_readings; r; r = r->next) {
        if (strcmp(r->dormId, dormId) == 0 && strcmp(r->month, month) == 0)
            return r;
    }
    return NULL;
}

int svcPrevReading(const char *dormId, const char *month, Reading *out)
{
    Reading *best = NULL;
    Reading *r;
    if (dormId == NULL || month == NULL || out == NULL || !isValidMonth(month)) return 0;
    for (r = g_readings; r; r = r->next) {
        if (strcmp(r->dormId, dormId) != 0) continue;
        if (strcmp(r->month, month) >= 0) continue;
        if (best == NULL || strcmp(r->month, best->month) > 0) best = r;
    }
    if (best == NULL) return 0;
    *out = *best;
    out->next = NULL;
    return 1;
}

int svcEstimateReading(const Reading *rd, int *waterCents, int *elecCents)
{
    long long waterUse, elecUse;
    int wPriceCents, ePriceCents;
    if (rd == NULL || waterCents == NULL || elecCents == NULL) return SVC_ERR_PARAM;
    waterUse = toHundredths(rd->waterCurr) - toHundredths(rd->waterPrev);
    elecUse = toHundredths(rd->elecCurr) - toHundredths(rd->elecPrev);
    wPriceCents = priceWaterCents(rd->month);
    ePriceCents = priceElecCents(rd->month);
    *waterCents = (int)((waterUse * wPriceCents + 50) / 100);
    *elecCents = (int)((elecUse * ePriceCents + 50) / 100);
    return SVC_OK;
}

int svcAddReading(const Reading *rd, char *msg, int msgSize)
{
    Reading *node;
    Reading *tail;
    Reading tmp;

    if (!canAccess(g_currentUser.role, 2)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权使用水电表读数录入！");
        return SVC_ERR_PERM;
    }
    if (rd == NULL) {
        svcSetMsg(msg, msgSize, "读数数据为空。");
        return SVC_ERR_PARAM;
    }
    if (rd->dormId[0] == '\0' || strchr(rd->dormId, '|') != NULL) {
        svcSetMsg(msg, msgSize, "宿舍号不能为空或包含 |。");
        return SVC_ERR_PARAM;
    }
    if (!inScope(&g_currentUser, rd->dormId)) {
        svcSetMsg(msg, msgSize, "无权录入其他宿舍的读数！");
        return SVC_ERR_SCOPE;
    }
    if (findDormById(rd->dormId) == NULL) {
        svcSetMsg(msg, msgSize, "宿舍 %s 不存在。", rd->dormId);
        return SVC_ERR_NOT_FOUND;
    }
    if (!isValidMonth(rd->month)) {
        svcSetMsg(msg, msgSize, "月份格式应为 YYYYMM（如 202612）。");
        return SVC_ERR_PARAM;
    }
    if (findReading(rd->dormId, rd->month) != NULL) {
        svcSetMsg(msg, msgSize, "宿舍 %s 在 %s 已有读数记录，禁止重复录入！",
                  rd->dormId, rd->month);
        return SVC_ERR_DUP;
    }
    if (rd->waterCurr < rd->waterPrev || rd->elecCurr < rd->elecPrev) {
        svcSetMsg(msg, msgSize, "读数倒挂：本期读数不能小于上期读数，请重新填写！");
        return SVC_ERR_PARAM;
    }
    tmp = *rd;
    if (tmp.date[0] == '\0') {
        time_t now = time(NULL);
        struct tm *t = localtime(&now);
        if (t != NULL) sprintf(tmp.date, "%04d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
    }
    if (!isValidDate(tmp.date)) {
        svcSetMsg(msg, msgSize, "抄表日期格式应为 YYYYMMDD。");
        return SVC_ERR_PARAM;
    }
    if (strchr(tmp.photoPath, '|') != NULL) {
        svcSetMsg(msg, msgSize, "照片路径不能包含 |。");
        return SVC_ERR_PARAM;
    }
    snprintf(tmp.billId, sizeof(tmp.billId), "B-%s-%s", tmp.dormId, tmp.month);
    if (strlen(tmp.billId) >= sizeof(tmp.billId) - 1) {
        svcSetMsg(msg, msgSize, "宿舍号过长，无法生成账单编号。");
        return SVC_ERR_PARAM;
    }
    strcpy(tmp.operator, g_currentUser.name);
    if (tmp.photoPath[0] == '\0') strcpy(tmp.photoPath, "-");

    node = (Reading *)malloc(sizeof(Reading));
    if (node == NULL) {
        svcSetMsg(msg, msgSize, "内存不足，保存失败。");
        return SVC_ERR_MEM;
    }
    *node = tmp;
    node->next = NULL;
    if (g_readings == NULL) {
        g_readings = node;
    } else {
        for (tail = g_readings; tail->next; tail = tail->next) { }
        tail->next = node;
    }
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 readings.txt 失败！");
        return SVC_ERR_IO;
    }
    svcSetMsg(msg, msgSize, "读数已保存。");
    return SVC_OK;
}

/* ========== 功能 3：单价 ========== */

static PriceConfig *findPrice(const char *month)
{
    PriceConfig *p;
    for (p = g_prices; p; p = p->next) {
        if (strcmp(p->month, month) == 0) return p;
    }
    return NULL;
}

static PriceConfig *effectivePrice(const char *month)
{
    PriceConfig *best = NULL;
    PriceConfig *p;
    for (p = g_prices; p; p = p->next) {
        if (strcmp(p->month, month) > 0) continue;
        if (best == NULL || strcmp(p->month, best->month) > 0) best = p;
    }
    return best;
}

int priceToCents(double yuan)
{
    if (yuan <= 0.0) return 0;
    return (int)(yuan * 100.0 + 0.5);
}

int priceWaterCents(const char *month)
{
    PriceConfig *p = effectivePrice(month);
    return p == NULL ? 0 : priceToCents(p->waterPrice);
}

int priceElecCents(const char *month)
{
    PriceConfig *p = effectivePrice(month);
    return p == NULL ? 0 : priceToCents(p->elecPrice);
}

int svcSetPrice(const char *month, int waterCents, int elecCents, char *msg, int msgSize)
{
    PriceConfig *p;
    PriceConfig *tail;
    if (!canAccess(g_currentUser.role, 3)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权使用水电单价配置！");
        return SVC_ERR_PERM;
    }
    if (!isValidMonth(month)) {
        svcSetMsg(msg, msgSize, "月份格式应为 YYYYMM（如 202612）。");
        return SVC_ERR_PARAM;
    }
    if (waterCents < 0 || elecCents < 0 || waterCents > 100000 || elecCents > 100000) {
        svcSetMsg(msg, msgSize, "单价应为 0 ~ 1000 之间的数字。");
        return SVC_ERR_PARAM;
    }
    p = findPrice(month);
    if (p == NULL) {
        p = (PriceConfig *)malloc(sizeof(PriceConfig));
        if (p == NULL) {
            svcSetMsg(msg, msgSize, "内存不足，保存失败。");
            return SVC_ERR_MEM;
        }
        memset(p, 0, sizeof(PriceConfig));
        strcpy(p->month, month);
        if (g_prices == NULL) {
            g_prices = p;
        } else {
            for (tail = g_prices; tail->next; tail = tail->next) { }
            tail->next = p;
        }
    }
    p->waterPrice = waterCents / 100.0;
    p->elecPrice = elecCents / 100.0;
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 prices.txt 失败！");
        return SVC_ERR_IO;
    }
    svcSetMsg(msg, msgSize, "单价配置已保存。");
    return SVC_OK;
}

int svcDeletePrice(const char *month, char *msg, int msgSize)
{
    PriceConfig *prev = NULL;
    PriceConfig *p;
    if (!canAccess(g_currentUser.role, 3)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权使用水电单价配置！");
        return SVC_ERR_PERM;
    }
    if (!isValidMonth(month)) {
        svcSetMsg(msg, msgSize, "月份格式应为 YYYYMM。");
        return SVC_ERR_PARAM;
    }
    for (prev = NULL, p = g_prices; p; prev = p, p = p->next) {
        if (strcmp(p->month, month) == 0) {
            if (prev == NULL) g_prices = p->next;
            else prev->next = p->next;
            free(p);
            break;
        }
    }
    if (p == NULL) {
        svcSetMsg(msg, msgSize, "未找到 %s 的单价配置。", month);
        return SVC_ERR_NOT_FOUND;
    }
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 prices.txt 失败！");
        return SVC_ERR_IO;
    }
    svcSetMsg(msg, msgSize, "单价配置已删除。");
    return SVC_OK;
}

/* ========== 功能 4：分摊规则、电器明细与核算 ========== */

Bill *findBill(const char *dormId, const char *month)
{
    Bill *b;
    if (dormId == NULL || month == NULL) return NULL;
    for (b = g_bills; b; b = b->next) {
        if (strcmp(b->dormId, dormId) == 0 && strcmp(b->period, month) == 0)
            return b;
    }
    return NULL;
}

Bill *findBillById(const char *billId)
{
    Bill *b;
    if (billId == NULL) return NULL;
    for (b = g_bills; b; b = b->next) {
        if (strcmp(b->billId, billId) == 0) return b;
    }
    return NULL;
}

BillItem *findBillItem(Bill *b, const char *stuId)
{
    BillItem *it;
    if (b == NULL || stuId == NULL) return NULL;
    for (it = b->items; it; it = it->next) {
        if (strcmp(it->stuId, stuId) == 0) return it;
    }
    return NULL;
}

void freeAppliances(Appliance *a)
{
    Appliance *next;
    while (a) {
        next = a->next;
        free(a);
        a = next;
    }
}

const char *modeName(ShareMode m)
{
    switch (m) {
    case MODE_AVG:    return "均摊（按人数）";
    case MODE_POWER:  return "能耗加权（Σ功率×时长）";
    case MODE_CUSTOM: return "自定义权重";
    default:          return "未知模式";
    }
}

void formatDeadline(time_t t, char *buf, int size)
{
    struct tm *tmInfo;
    if (buf == NULL || size <= 0) return;
    buf[0] = '\0';
    if (t == 0) {
        snprintf(buf, (size_t)size, "未设定");
        return;
    }
    tmInfo = localtime(&t);
    if (tmInfo == NULL) {
        snprintf(buf, (size_t)size, "无效时间");
        return;
    }
    snprintf(buf, (size_t)size, "%04d-%02d-%02d %02d:%02d",
             tmInfo->tm_year + 1900, tmInfo->tm_mon + 1, tmInfo->tm_mday,
             tmInfo->tm_hour, tmInfo->tm_min);
}

static Bill *appendBillLocal(Bill *head, Bill *node);
static BillItem *appendBillItemLocal(BillItem *head, BillItem *node);
static Appliance *appendApplianceLocal(Appliance *head, Appliance *node);

/* 获取或创建某宿舍某月的待确认账单，成员按在宿状态初始化 */
static Bill *ensureBill(const char *dormId, const char *month, char *msg, int msgSize)
{
    Bill *b;
    Reading *rd;
    Member *m;
    BillItem *it;
    Bill *node;
    BillItem *itemNode;

    if (!canAccess(g_currentUser.role, 4)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权使用分摊规则与全员确认！");
        return NULL;
    }
    if (dormId == NULL || month == NULL || !isValidMonth(month)) {
        svcSetMsg(msg, msgSize, "宿舍号或账期月份格式无效。");
        return NULL;
    }
    if (!inScope(&g_currentUser, dormId)) {
        svcSetMsg(msg, msgSize, "无权操作该宿舍数据！");
        return NULL;
    }
    if (findDormById(dormId) == NULL) {
        svcSetMsg(msg, msgSize, "宿舍 %s 不存在。", dormId);
        return NULL;
    }
    b = findBill(dormId, month);
    if (b != NULL) return b;
    rd = findReading(dormId, month);
    if (rd == NULL) {
        svcSetMsg(msg, msgSize, "宿舍 %s 在 %s 尚无读数，请先在功能 2 录入读数。", dormId, month);
        return NULL;
    }
    node = (Bill *)malloc(sizeof(Bill));
    if (node == NULL) {
        svcSetMsg(msg, msgSize, "内存不足，创建账单失败。");
        return NULL;
    }
    memset(node, 0, sizeof(Bill));
    strcpy(node->billId, rd->billId);
    strcpy(node->dormId, dormId);
    strcpy(node->period, month);
    node->mode = MODE_POWER;
    node->allConfirmed = 0;
    node->autoConfirmed = 0;
    node->confirmDeadline = 0;

    for (m = g_members; m; m = m->next) {
        if (strcmp(m->dormId, dormId) != 0) continue;
        if (!isMemberActive(m, month)) continue;
        itemNode = (BillItem *)malloc(sizeof(BillItem));
        if (itemNode == NULL) {
            while (node->items) {
                it = node->items->next;
                freeAppliances(node->items->appliances);
                free(node->items);
                node->items = it;
            }
            free(node);
            svcSetMsg(msg, msgSize, "内存不足，创建账单成员失败。");
            return NULL;
        }
        memset(itemNode, 0, sizeof(BillItem));
        strcpy(itemNode->stuId, m->stuId);
        strcpy(itemNode->name, m->name);
        itemNode->active = 1;
        node->items = appendBillItemLocal(node->items, itemNode);
    }
    if (node->items == NULL) {
        free(node);
        svcSetMsg(msg, msgSize, "宿舍 %s 在 %s 无在宿成员，无法发起分摊。", dormId, month);
        return NULL;
    }
    g_bills = appendBillLocal(g_bills, node);
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 bills.txt 失败！");
        return NULL;
    }
    return node;
}

static Bill *appendBillLocal(Bill *head, Bill *node)
{
    Bill *p;
    node->next = NULL;
    if (head == NULL) return node;
    for (p = head; p->next; p = p->next) { }
    p->next = node;
    return head;
}

static BillItem *appendBillItemLocal(BillItem *head, BillItem *node)
{
    BillItem *p;
    node->next = NULL;
    if (head == NULL) return node;
    for (p = head; p->next; p = p->next) { }
    p->next = node;
    return head;
}

static Appliance *appendApplianceLocal(Appliance *head, Appliance *node)
{
    Appliance *p;
    node->next = NULL;
    if (head == NULL) return node;
    for (p = head; p->next; p = p->next) { }
    p->next = node;
    return head;
}

int svcCheckBillTimeout(Bill *b)
{
    BillItem *it;
    int changed = 0;
    if (b == NULL || b->allConfirmed || b->confirmDeadline == 0) return 0;
    if (time(NULL) < b->confirmDeadline) return 0;
    for (it = b->items; it; it = it->next) {
        if (it->active && !it->confirmed) {
            it->confirmed = 1;
            changed = 1;
        }
    }
    b->allConfirmed = 1;
    b->autoConfirmed = 1;
    if (changed) saveAll();
    return 1;
}

int svcCheckAllTimeouts(char *msg, int msgSize)
{
    Bill *b;
    int count = 0;
    for (b = g_bills; b; b = b->next) {
        if (svcCheckBillTimeout(b)) count++;
    }
    if (count > 0)
        svcSetMsg(msg, msgSize, "确认倒计时已到期：%d 期账单已自动全员确认（autoConfirmed 留痕）。", count);
    else
        svcSetMsg(msg, msgSize, "");
    return count;
}

static int countActiveItems(const Bill *b)
{
    BillItem *it;
    int n = 0;
    if (b == NULL) return 0;
    for (it = b->items; it; it = it->next)
        if (it->active) n++;
    return n;
}

int svcGetOrCreateBill(const char *dormId, const char *month, char *msg, int msgSize)
{
    Bill *b = ensureBill(dormId, month, msg, msgSize);
    if (b == NULL) return SVC_ERR_STATE;
    svcSetMsg(msg, msgSize, "本期账单 %s 已就绪（模式：%s，在宿成员 %d 人）。",
              b->billId, modeName(b->mode), countActiveItems(b));
    return SVC_OK;
}

int svcSetShareMode(const char *dormId, const char *month, ShareMode mode, char *msg, int msgSize)
{
    Bill *b;
    if ((int)mode < 0 || (int)mode > 2) {
        svcSetMsg(msg, msgSize, "分摊模式无效。");
        return SVC_ERR_PARAM;
    }
    b = ensureBill(dormId, month, msg, msgSize);
    if (b == NULL) return SVC_ERR_STATE;
    b->mode = mode;
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 bills.txt 失败！");
        return SVC_ERR_IO;
    }
    svcSetMsg(msg, msgSize, "分摊模式已保存为：%s。", modeName(mode));
    return SVC_OK;
}

int svcAddAppliance(const char *dormId, const char *month, const char *stuId,
                    const char *name, int powerW, double hours, char *msg, int msgSize)
{
    Bill *b;
    BillItem *it;
    Appliance *node;
    long long h100, wh100, wh;

    b = ensureBill(dormId, month, msg, msgSize);
    if (b == NULL) return SVC_ERR_STATE;
    it = findBillItem(b, stuId);
    if (it == NULL || !it->active) {
        svcSetMsg(msg, msgSize, "该学号不是本期在宿分摊成员。");
        return SVC_ERR_NOT_FOUND;
    }
    if (name == NULL || name[0] == '\0' || strchr(name, '|') != NULL) {
        svcSetMsg(msg, msgSize, "电器名称不能为空或包含 |。");
        return SVC_ERR_PARAM;
    }
    if (powerW <= 0 || powerW > 10000 || hours <= 0.0 || hours > 1000.0) {
        svcSetMsg(msg, msgSize, "功率应为 1~10000 W，使用时长应为 0~1000 小时。");
        return SVC_ERR_PARAM;
    }
    node = (Appliance *)malloc(sizeof(Appliance));
    if (node == NULL) {
        svcSetMsg(msg, msgSize, "内存不足，保存失败。");
        return SVC_ERR_MEM;
    }
    memset(node, 0, sizeof(Appliance));
    strcpy(node->name, name);
    node->powerW = powerW;
    node->hours = hours;
    it->appliances = appendApplianceLocal(it->appliances, node);

    h100 = (long long)(hours * 100.0 + 0.5);
    wh100 = (long long)powerW * h100;
    wh = (wh100 + 50) / 100;
    if ((long long)it->weight + wh > 2147483647LL) {
        svcSetMsg(msg, msgSize, "成员累计能耗权值过大，无法保存。");
        return SVC_ERR_PARAM;
    }
    it->weight += (long)wh;
    if (b->mode != MODE_POWER) b->mode = MODE_POWER;
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 details.txt / bills.txt 失败！");
        return SVC_ERR_IO;
    }
    if (powerW > 800)
        svcSetMsg(msg, msgSize, "电器明细已保存（权值 +%lld Wh）。违规用电提醒：电器【%s】功率 %dW 超过 800W 阈值，请提醒安全用电！",
                  wh, name, powerW);
    else
        svcSetMsg(msg, msgSize, "电器明细已保存（权值 +%lld Wh，当前累计 %ld Wh）。", wh, it->weight);
    return SVC_OK;
}

int svcSetCustomWeight(const char *dormId, const char *month, const char *stuId,
                       long weight, char *msg, int msgSize)
{
    Bill *b;
    BillItem *it;
    b = ensureBill(dormId, month, msg, msgSize);
    if (b == NULL) return SVC_ERR_STATE;
    it = findBillItem(b, stuId);
    if (it == NULL || !it->active) {
        svcSetMsg(msg, msgSize, "该学号不是本期在宿分摊成员。");
        return SVC_ERR_NOT_FOUND;
    }
    if (weight < 0 || weight > 2147483647L) {
        svcSetMsg(msg, msgSize, "自定义权重应为非负整数。");
        return SVC_ERR_PARAM;
    }
    it->weight = weight;
    b->mode = MODE_CUSTOM;
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 bills.txt 失败！");
        return SVC_ERR_IO;
    }
    svcSetMsg(msg, msgSize, "自定义权重已保存：%s 权值 %ld Wh（模式已切至自定义权重）。", it->name, weight);
    return SVC_OK;
}

int svcSetDeadline(const char *dormId, const char *month, int hours, char *msg, int msgSize)
{
    Bill *b;
    char when[64];
    if (hours < 0 || hours > 720) {
        svcSetMsg(msg, msgSize, "倒计时小时数应为 0 ~ 720。");
        return SVC_ERR_PARAM;
    }
    b = ensureBill(dormId, month, msg, msgSize);
    if (b == NULL) return SVC_ERR_STATE;
    b->confirmDeadline = time(NULL) + (time_t)hours * 3600;
    formatDeadline(b->confirmDeadline, when, sizeof(when));
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 bills.txt 失败！");
        return SVC_ERR_IO;
    }
    svcSetMsg(msg, msgSize, "确认倒计时已设定：%d 小时，截止时间 %s（绝对时间戳 %lld）。",
              hours, when, (long long)b->confirmDeadline);
    return SVC_OK;
}

/* 最大余数法核算：保证 ΣpayCents == totalCents，一分不差 */
int svcCalcBill(Bill *b, char *msg, int msgSize)
{
    Reading *rd;
    Member *m;
    BillItem *it;
    BillItem *arr[MAX_ITEMS];
    long long waterPart[MAX_ITEMS];
    long long elecBase[MAX_ITEMS];
    long long elecRem[MAX_ITEMS];
    long long sumW = 0, totalWater, totalElec, totalAll;
    long long waterUse, elecUse, sumPay = 0, sumElecBase = 0, r;
    int wPriceCents, ePriceCents;
    int n = 0, i, j;
    int unconfirmed = 0;
    char when[64];

    if (b == NULL) {
        svcSetMsg(msg, msgSize, "账单为空。");
        return SVC_ERR_PARAM;
    }
    if (!canAccess(g_currentUser.role, 4)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权核算账单！");
        return SVC_ERR_PERM;
    }
    if (!inScope(&g_currentUser, b->dormId)) {
        svcSetMsg(msg, msgSize, "无权操作该宿舍数据！");
        return SVC_ERR_SCOPE;
    }
    svcCheckBillTimeout(b);

    rd = findReading(b->dormId, b->period);
    if (rd == NULL) {
        svcSetMsg(msg, msgSize, "对应月份读数不存在，无法核算。");
        return SVC_ERR_STATE;
    }
    if (!b->allConfirmed) {
        for (it = b->items; it; it = it->next)
            if (it->active && !it->confirmed) unconfirmed++;
        svcSetMsg(msg, msgSize, "尚未全员确认（未确认 %d 人），请先完成舍友确认或等待倒计时到期。", unconfirmed);
        return SVC_ERR_STATE;
    }

    /* 同步最新在宿状态：退宿成员不参与分摊，新增在宿成员补入 */
    for (it = b->items; it; it = it->next) {
        m = findMemberByStuId(it->stuId);
        it->active = (m != NULL && isMemberActive(m, b->period)) ? 1 : 0;
        if (!it->active) it->payCents = 0;
    }
    for (m = g_members; m; m = m->next) {
        if (strcmp(m->dormId, b->dormId) != 0) continue;
        if (!isMemberActive(m, b->period)) continue;
        if (findBillItem(b, m->stuId) != NULL) continue;
        it = (BillItem *)malloc(sizeof(BillItem));
        if (it == NULL) {
            svcSetMsg(msg, msgSize, "内存不足，无法补入成员。");
            return SVC_ERR_MEM;
        }
        memset(it, 0, sizeof(BillItem));
        strcpy(it->stuId, m->stuId);
        strcpy(it->name, m->name);
        it->active = 1;
        b->items = appendBillItemLocal(b->items, it);
    }

    for (it = b->items; it; it = it->next) {
        if (!it->active) continue;
        if (n >= MAX_ITEMS) {
            svcSetMsg(msg, msgSize, "分摊成员数超过上限 %d。", MAX_ITEMS);
            return SVC_ERR_STATE;
        }
        arr[n++] = it;
    }
    if (n == 0) {
        svcSetMsg(msg, msgSize, "本期无在宿成员，无法核算。");
        return SVC_ERR_STATE;
    }

    /* 读数用量按 0.01 单位整数化，金额用「分」整数乘法 */
    waterUse = (long long)(rd->waterCurr * 100.0 + 0.5) - (long long)(rd->waterPrev * 100.0 + 0.5);
    elecUse = (long long)(rd->elecCurr * 100.0 + 0.5) - (long long)(rd->elecPrev * 100.0 + 0.5);
    wPriceCents = priceWaterCents(b->period);
    ePriceCents = priceElecCents(b->period);
    totalWater = (waterUse * wPriceCents + 50) / 100;
    totalElec = (elecUse * ePriceCents + 50) / 100;
    totalAll = totalWater + totalElec;

    /* 按学号升序排列，便于水费尾差补齐与稳定排序 */
    for (i = 1; i < n; i++) {
        for (j = i; j > 0 && strcmp(arr[j - 1]->stuId, arr[j]->stuId) > 0; j--) {
            BillItem *tmp = arr[j - 1];
            arr[j - 1] = arr[j];
            arr[j] = tmp;
        }
    }

    /* 水费按在宿人数均摊，尾差按学号升序补 */
    for (i = 0; i < n; i++) {
        waterPart[i] = totalWater / n + (i < totalWater % n ? 1 : 0);
        elecBase[i] = 0;
        elecRem[i] = 0;
    }

    /* 电费按模式分摊（最大余数法） */
    if (b->mode == MODE_AVG) {
        for (i = 0; i < n; i++)
            elecBase[i] = totalElec / n + (i < totalElec % n ? 1 : 0);
    } else {
        for (i = 0; i < n; i++) sumW += arr[i]->weight;
        if (sumW <= 0) {
            /* 无能耗数据时退回按人数均摊 */
            for (i = 0; i < n; i++)
                elecBase[i] = totalElec / n + (i < totalElec % n ? 1 : 0);
        } else {
            for (i = 0; i < n; i++) {
                long long prod = totalElec * arr[i]->weight;
                elecBase[i] = prod / sumW;
                elecRem[i] = prod % sumW;
                sumElecBase += elecBase[i];
            }
            r = totalElec - sumElecBase;
            /* 按 rem 降序、平手按学号升序，同步重排 arr / waterPart / elecBase */
            for (i = 1; i < n; i++) {
                long long keyRem = elecRem[i], keyBase = elecBase[i], keyWater = waterPart[i];
                BillItem *keyItem = arr[i];
                j = i - 1;
                while (j >= 0 && (elecRem[j] < keyRem ||
                       (elecRem[j] == keyRem && strcmp(arr[j]->stuId, keyItem->stuId) > 0))) {
                    arr[j + 1] = arr[j];
                    elecRem[j + 1] = elecRem[j];
                    elecBase[j + 1] = elecBase[j];
                    waterPart[j + 1] = waterPart[j];
                    j--;
                }
                arr[j + 1] = keyItem;
                elecRem[j + 1] = keyRem;
                elecBase[j + 1] = keyBase;
                waterPart[j + 1] = keyWater;
            }
            for (i = 0; i < r && i < n; i++) elecBase[i] += 1;
        }
    }

    sumPay = 0;
    for (i = 0; i < n; i++) {
        arr[i]->payCents = (int)(waterPart[i] + elecBase[i]);
        sumPay += arr[i]->payCents;
    }

    if (sumPay != totalAll) {
        svcSetMsg(msg, msgSize, "尾差校验失败：Σ应付 %lld 分 != 总额 %lld 分。", sumPay, totalAll);
        return SVC_ERR_STATE;
    }
    b->totalWaterCents = (int)totalWater;
    b->totalElecCents = (int)totalElec;
    b->totalCents = (int)totalAll;
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 bills.txt 失败！");
        return SVC_ERR_IO;
    }
    formatDeadline(b->confirmDeadline, when, sizeof(when));
    svcSetMsg(msg, msgSize,
              "账单 %s 核算完成：水费 %lld 分 + 电费 %lld 分 = 合计 %lld 分，Σ应付校验通过（最大余数法）；确认截止 %s%s。",
              b->billId, totalWater, totalElec, totalAll, when,
              b->autoConfirmed ? "（超时自动确认）" : "");
    return SVC_OK;
}

int svcConfirmBill(const char *billId, const char *stuId, char *msg, int msgSize)
{
    Bill *b;
    BillItem *it;
    int all = 1;

    if (!canAccess(g_currentUser.role, 5)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权确认账单！");
        return SVC_ERR_PERM;
    }
    b = findBillById(billId);
    if (b == NULL) {
        svcSetMsg(msg, msgSize, "未找到账单 %s。", billId ? billId : "");
        return SVC_ERR_NOT_FOUND;
    }
    if (!inScope(&g_currentUser, b->dormId)) {
        svcSetMsg(msg, msgSize, "无权操作该宿舍数据！");
        return SVC_ERR_SCOPE;
    }
    svcCheckBillTimeout(b);
    it = findBillItem(b, stuId);
    if (it == NULL || !it->active) {
        svcSetMsg(msg, msgSize, "该学号不是本期在宿分摊成员，无需确认。");
        return SVC_ERR_NOT_FOUND;
    }
    if (it->confirmed) {
        svcSetMsg(msg, msgSize, "您已确认本期账单，无需重复确认。");
        return SVC_OK;
    }
    it->confirmed = 1;
    for (it = b->items; it; it = it->next) {
        if (it->active && !it->confirmed) all = 0;
    }
    if (all) b->allConfirmed = 1;
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 bills.txt 失败！");
        return SVC_ERR_IO;
    }
    if (all)
        svcSetMsg(msg, msgSize, "本期账单已确认，且全员已确认，可通知宿舍长在功能 4 核算账单。");
    else
        svcSetMsg(msg, msgSize, "本期账单已确认，等待其余舍友确认。");
    return SVC_OK;
}

/* ========== 功能 5-9：缴费、导出、提醒与趋势 ========== */

static void svcAppendf(char *buf, int size, const char *fmt, ...)
{
    int len;
    va_list ap;
    if (buf == NULL || size <= 0) return;
    len = (int)strlen(buf);
    if (len >= size - 1) return;
    va_start(ap, fmt);
    vsnprintf(buf + len, (size_t)(size - len), fmt, ap);
    va_end(ap);
}

int svcWriteTextFile(const char *filename, const char *content)
{
    FILE *fp = fopen(svcDataFile(filename), "w");
    if (fp == NULL) return SVC_ERR_IO;
    if (content != NULL) fputs(content, fp);
    fclose(fp);
    return SVC_OK;
}

int svcIsValidPayMethod(const char *method)
{
    static const char *const channels[] = { PAY_CHANNEL_LIST };
    int i;
    if (method == NULL || method[0] == '\0') return 1;   /* 留空默认微信 */
    for (i = 0; i < (int)(sizeof(channels) / sizeof(channels[0])); i++) {
        if (strcmp(method, channels[i]) == 0) return 1;
    }
    return 0;
}

int svcSetPaid(const char *billId, const char *stuId, int paid,
               const char *payMethod, const char *remark, char *msg, int msgSize)
{
    Bill *b;
    BillItem *it;

    if (!canAccess(g_currentUser.role, 6)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权使用缴费状态管理！");
        return SVC_ERR_PERM;
    }
    b = findBillById(billId);
    if (b == NULL) {
        svcSetMsg(msg, msgSize, "未找到账单 %s。", billId ? billId : "");
        return SVC_ERR_NOT_FOUND;
    }
    if (!inScope(&g_currentUser, b->dormId)) {
        svcSetMsg(msg, msgSize, "无权操作该宿舍数据！");
        return SVC_ERR_SCOPE;
    }
    it = findBillItem(b, stuId);
    if (it == NULL || !it->active) {
        svcSetMsg(msg, msgSize, "该学号不是本期在宿分摊成员。");
        return SVC_ERR_NOT_FOUND;
    }
    if (paid && b->totalCents <= 0) {
        svcSetMsg(msg, msgSize, "本期账单尚未核算，不能标记缴费。");
        return SVC_ERR_STATE;
    }
    if (payMethod != NULL && strchr(payMethod, '|') != NULL) {
        svcSetMsg(msg, msgSize, "缴费方式不能包含 |。");
        return SVC_ERR_PARAM;
    }
    if (!svcIsValidPayMethod(payMethod)) {
        svcSetMsg(msg, msgSize, "缴费方式无效，请选择：微信/支付宝/银行。");
        return SVC_ERR_PARAM;
    }
    if (remark != NULL && strchr(remark, '|') != NULL) {
        svcSetMsg(msg, msgSize, "备注不能包含 |。");
        return SVC_ERR_PARAM;
    }
    it->paid = paid ? 1 : 0;
    if (paid) {
        strcpy(it->payMethod, (payMethod != NULL && payMethod[0]) ? payMethod : PAY_WECHAT);
        strcpy(it->remark, remark != NULL ? remark : "");
    } else {
        strcpy(it->payMethod, "-");
        strcpy(it->remark, "-");
    }
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 bills.txt 失败！");
        return SVC_ERR_IO;
    }
    if (paid)
        svcSetMsg(msg, msgSize, "%s（%s）账单 %s 已标记为已缴（%s）。",
                  it->name, it->stuId, b->billId, it->payMethod);
    else
        svcSetMsg(msg, msgSize, "%s（%s）账单 %s 已撤销缴费标记。",
                  it->name, it->stuId, b->billId);
    return SVC_OK;
}

int svcExportBill(const char *billId, char *buf, int bufSize, char *msg, int msgSize)
{
    Bill *b;
    BillItem *it;
    Reading *rd;
    char when[64];
    long long sumPay = 0;

    if (!canAccess(g_currentUser.role, 7)) {
        svcSetMsg(msg, msgSize, "权限不足，您无权使用账单导出与对账展示！");
        return SVC_ERR_PERM;
    }
    b = findBillById(billId);
    if (b == NULL) {
        svcSetMsg(msg, msgSize, "未找到账单 %s。", billId ? billId : "");
        return SVC_ERR_NOT_FOUND;
    }
    if (!inScope(&g_currentUser, b->dormId)) {
        svcSetMsg(msg, msgSize, "无权操作该宿舍数据！");
        return SVC_ERR_SCOPE;
    }
    if (buf == NULL || bufSize <= 0) {
        svcSetMsg(msg, msgSize, "导出缓冲区无效。");
        return SVC_ERR_PARAM;
    }
    buf[0] = '\0';
    formatDeadline(b->confirmDeadline, when, sizeof(when));
    svcAppendf(buf, bufSize, "========================================\n");
    svcAppendf(buf, bufSize, "C6 宿舍水电费账单（可发宿舍群对账）\n");
    svcAppendf(buf, bufSize, "========================================\n");
    svcAppendf(buf, bufSize, "账单编号：%s\n宿舍：%s\n账期：%s\n分摊模式：%s\n",
               b->billId, b->dormId, b->period, modeName(b->mode));
    svcAppendf(buf, bufSize, "全员确认：%s%s\n确认截止：%s\n",
               b->allConfirmed ? "是" : "否",
               b->autoConfirmed ? "（超时自动确认）" : "", when);
    rd = findReading(b->dormId, b->period);
    if (rd != NULL) {
        svcAppendf(buf, bufSize, "水表：%.2f -> %.2f（用量 %.2f 吨）\n",
                   rd->waterPrev, rd->waterCurr, rd->waterCurr - rd->waterPrev);
        svcAppendf(buf, bufSize, "电表：%.2f -> %.2f（用量 %.2f 度）\n",
                   rd->elecPrev, rd->elecCurr, rd->elecCurr - rd->elecPrev);
        svcAppendf(buf, bufSize, "抄表日期：%s  操作人：%s  凭证：%s\n",
                   rd->date, rd->operator, rd->photoPath);
    }
    if (b->totalCents > 0) {
        svcAppendf(buf, bufSize, "水费：%.2f 元  电费：%.2f 元  合计：%.2f 元\n",
                   b->totalWaterCents / 100.0, b->totalElecCents / 100.0,
                   b->totalCents / 100.0);
    } else {
        svcAppendf(buf, bufSize, "状态：尚未核算\n");
    }
    svcAppendf(buf, bufSize, "----------------------------------------\n");
    svcAppendf(buf, bufSize, "学号|姓名|权值Wh|应付(元)|确认|缴费|方式|备注\n");
    for (it = b->items; it; it = it->next) {
        if (!it->active) continue;
        sumPay += it->payCents;
        svcAppendf(buf, bufSize, "%s|%s|%ld|%.2f|%s|%s|%s|%s\n",
                   it->stuId, it->name, it->weight, it->payCents / 100.0,
                   it->confirmed ? "已确认" : "未确认",
                   it->paid ? "已缴" : "未缴",
                   it->payMethod[0] ? it->payMethod : "-",
                   it->remark[0] ? it->remark : "-");
    }
    svcAppendf(buf, bufSize, "----------------------------------------\n");
    svcAppendf(buf, bufSize, "Σ应付 = %.2f 元，账单总额 = %.2f 元，对账%s\n",
               sumPay / 100.0, b->totalCents / 100.0,
               sumPay == b->totalCents ? "一致（分毫不差）" : "不一致（请核查）");
    svcSetMsg(msg, msgSize, "账单 %s 导出文本已生成。", b->billId);
    return SVC_OK;
}

int svcBuildReminder(const char *dormId, char *buf, int bufSize, int *count)
{
    Bill *b;
    BillItem *it;
    int n = 0;

    if (buf == NULL || bufSize <= 0 || count == NULL) return SVC_ERR_PARAM;
    buf[0] = '\0';
    *count = 0;
    if (dormId != NULL && dormId[0] != '\0' && !inScope(&g_currentUser, dormId))
        return SVC_ERR_SCOPE;
    svcAppendf(buf, bufSize, "C6 宿舍欠费提醒清单\n========================================\n");
    for (b = g_bills; b; b = b->next) {
        if (!inScope(&g_currentUser, b->dormId)) continue;
        if (dormId != NULL && dormId[0] != '\0' && strcmp(b->dormId, dormId) != 0) continue;
        for (it = b->items; it; it = it->next) {
            if (!it->active || it->paid || b->totalCents <= 0) continue;
            svcAppendf(buf, bufSize, "%s | %s | %s | 账期 %s | 应付 %.2f 元 | 未缴\n",
                       b->dormId, it->stuId, it->name, b->period, it->payCents / 100.0);
            n++;
        }
    }
    if (n == 0) svcAppendf(buf, bufSize, "暂无欠费记录。\n");
    else svcAppendf(buf, bufSize, "----------------------------------------\n合计 %d 笔欠费，请及时缴纳。\n", n);
    *count = n;
    svcWriteTextFile("reminder.txt", buf);
    return SVC_OK;
}

int svcBuildTrend(char *buf, int bufSize, char *csvBuf, int csvSize)
{
    char months[64][8];
    long long waterUse[64], elecUse[64];
    int waterCents[64], elecCents[64];
    int n = 0, i, k, pos;
    long long maxCents = 0;
    Reading *r;
    Reading est;
    Bill *b;
    int wc, ec;

    if (buf == NULL || bufSize <= 0 || csvBuf == NULL || csvSize <= 0)
        return SVC_ERR_PARAM;
    buf[0] = '\0';
    csvBuf[0] = '\0';

    for (r = g_readings; r; r = r->next) {
        if (!inScope(&g_currentUser, r->dormId)) continue;
        pos = -1;
        for (i = 0; i < n; i++) {
            if (strcmp(months[i], r->month) == 0) { pos = i; break; }
        }
        if (pos < 0) {
            if (n >= 64) break;
            pos = n++;
            strcpy(months[pos], r->month);
            waterUse[pos] = 0;
            elecUse[pos] = 0;
            waterCents[pos] = 0;
            elecCents[pos] = 0;
        }
        est = *r;
        svcEstimateReading(&est, &wc, &ec);
        b = findBill(r->dormId, r->month);
        waterUse[pos] += toHundredths(r->waterCurr) - toHundredths(r->waterPrev);
        elecUse[pos] += toHundredths(r->elecCurr) - toHundredths(r->elecPrev);
        if (b != NULL && b->totalCents > 0) {
            waterCents[pos] += b->totalWaterCents;
            elecCents[pos] += b->totalElecCents;
        } else {
            waterCents[pos] += wc;
            elecCents[pos] += ec;
        }
    }
    /* 月份升序 */
    for (i = 1; i < n; i++) {
        char key[8];
        long long kw, ke;
        int kcw, kce;
        strcpy(key, months[i]);
        kw = waterUse[i]; ke = elecUse[i]; kcw = waterCents[i]; kce = elecCents[i];
        k = i - 1;
        while (k >= 0 && strcmp(months[k], key) > 0) {
            strcpy(months[k + 1], months[k]);
            waterUse[k + 1] = waterUse[k];
            elecUse[k + 1] = elecUse[k];
            waterCents[k + 1] = waterCents[k];
            elecCents[k + 1] = elecCents[k];
            k--;
        }
        strcpy(months[k + 1], key);
        waterUse[k + 1] = kw;
        elecUse[k + 1] = ke;
        waterCents[k + 1] = kcw;
        elecCents[k + 1] = kce;
    }
    for (i = 0; i < n; i++) {
        if ((long long)waterCents[i] + elecCents[i] > maxCents)
            maxCents = (long long)waterCents[i] + elecCents[i];
    }
    svcAppendf(buf, bufSize, "========================================\n");
    svcAppendf(buf, bufSize, "每月水电趋势统计（字符柱状图，最长 40 格）\n");
    svcAppendf(buf, bufSize, "========================================\n");
    svcAppendf(buf, bufSize, "月份  | 用水(吨) | 用电(度) | 水费(元) | 电费(元) | 合计(元) | 趋势\n");
    svcAppendf(csvBuf, csvSize, "月份,用水(吨),用电(度),水费(元),电费(元),合计(元)\n");
    for (i = 0; i < n; i++) {
        long long total = (long long)waterCents[i] + elecCents[i];
        int bars = (maxCents > 0) ? (int)(total * 40 / maxCents) : 0;
        int j;
        char bar[41];
        if (bars > 40) bars = 40;
        for (j = 0; j < bars; j++) bar[j] = '#';
        bar[bars] = '\0';
        svcAppendf(buf, bufSize, "%s | %8.2f | %8.2f | %8.2f | %8.2f | %8.2f | %s\n",
                   months[i], waterUse[i] / 100.0, elecUse[i] / 100.0,
                   waterCents[i] / 100.0, elecCents[i] / 100.0, total / 100.0, bar);
        svcAppendf(csvBuf, csvSize, "%s,%.2f,%.2f,%.2f,%.2f,%.2f\n",
                   months[i], waterUse[i] / 100.0, elecUse[i] / 100.0,
                   waterCents[i] / 100.0, elecCents[i] / 100.0, total / 100.0);
    }
    if (n == 0) {
        svcAppendf(buf, bufSize, "暂无读数记录。\n");
    }
    svcWriteTextFile("trend.csv", csvBuf);
    return n;
}

/* ============================================================
   功能 10：站内消息与催促提醒
   管理员 / 宿舍长可向成员发送通知、催促未确认与未缴费；
   成员登录后自动弹出未读催促提醒，消息全部落盘 messages.txt。
   ============================================================ */

const char *msgTypeName(MsgType t)
{
    switch (t) {
    case MSG_URGE_CONFIRM: return "催促确认";
    case MSG_URGE_PAY:     return "催促缴费";
    default:               return "普通通知";
    }
}

static void svcFormatTime(time_t t, char *buf, int size)
{
    struct tm *lt;
    if (t == 0) {
        snprintf(buf, (size_t)size, "未知时间");
        return;
    }
    lt = localtime(&t);
    if (lt == NULL) {
        snprintf(buf, (size_t)size, "未知时间");
        return;
    }
    strftime(buf, (size_t)size, "%Y-%m-%d %H:%M", lt);
}

static int svcCanSendMessage(char *msg, int msgSize)
{
    if (!g_loggedIn) {
        svcSetMsg(msg, msgSize, "尚未登录，无法发送消息。");
        return 0;
    }
    if (g_currentUser.role == ROLE_MEMBER) {
        svcSetMsg(msg, msgSize, "权限不足：仅管理员或宿舍长可以发送通知与催促消息。");
        return 0;
    }
    return 1;
}

static int svcPushMessage(const Member *to, MsgType type, const char *billId,
                          const char *content, char *msg, int msgSize)
{
    Message *node;
    int maxSeq = 0;
    Message *p;

    if (to == NULL) {
        svcSetMsg(msg, msgSize, "接收成员不存在。");
        return SVC_ERR_NOT_FOUND;
    }
    if (content == NULL || content[0] == '\0') {
        svcSetMsg(msg, msgSize, "消息内容不能为空。");
        return SVC_ERR_PARAM;
    }
    if (hasPipe(content) || strlen(content) >= MAX_MSG_TEXT) {
        svcSetMsg(msg, msgSize, "消息内容不能包含 | 且长度不超过 %d 字。", MAX_MSG_TEXT - 1);
        return SVC_ERR_PARAM;
    }
    if (strcmp(to->stuId, g_currentUser.stuId) == 0) {
        svcSetMsg(msg, msgSize, "不能给自己发送通知或催促消息。");
        return SVC_ERR_PARAM;
    }
    if (!inScope(&g_currentUser, to->dormId)) {
        svcSetMsg(msg, msgSize, "无权向宿舍 %s 的成员发送消息。", to->dormId);
        return SVC_ERR_SCOPE;
    }
    node = (Message *)malloc(sizeof(Message));
    if (node == NULL) {
        svcSetMsg(msg, msgSize, "内存不足，消息发送失败。");
        return SVC_ERR_MEM;
    }
    memset(node, 0, sizeof(Message));
    for (p = g_messages; p; p = p->next) {
        int v = atoi(p->msgId + 1);
        if (v > maxSeq) maxSeq = v;
    }
    snprintf(node->msgId, sizeof(node->msgId), "M%06d", maxSeq + 1);
    strcpy(node->fromStuId, g_currentUser.stuId);
    strcpy(node->fromName, g_currentUser.name);
    strcpy(node->toStuId, to->stuId);
    strcpy(node->toName, to->name);
    strcpy(node->dormId, to->dormId);
    node->type = type;
    if (billId != NULL && billId[0] != '\0') strcpy(node->billId, billId);
    else strcpy(node->billId, "-");
    strcpy(node->content, content);
    node->createdAt = time(NULL);
    node->read = 0;
    node->next = NULL;
    if (g_messages == NULL) g_messages = node;
    else {
        for (p = g_messages; p->next; p = p->next) { }
        p->next = node;
    }
    if (saveAll() != 0) {
        svcSetMsg(msg, msgSize, "写入 messages.txt 失败！");
        return SVC_ERR_IO;
    }
    svcSetMsg(msg, msgSize, "消息已发送给 %s（%s）。", to->name, to->stuId);
    return SVC_OK;
}

int svcSendNotice(const char *toStuId, const char *content, char *msg, int msgSize)
{
    Member *to;
    if (!svcCanSendMessage(msg, msgSize)) return SVC_ERR_PERM;
    to = findMemberByStuId(toStuId);
    if (to == NULL) {
        svcSetMsg(msg, msgSize, "未找到接收人学号：%s", toStuId ? toStuId : "");
        return SVC_ERR_NOT_FOUND;
    }
    return svcPushMessage(to, MSG_NOTICE, "", content, msg, msgSize);
}

int svcUrgeUnconfirmed(const char *dormId, const char *month, char *msg, int msgSize)
{
    Bill *b = NULL;
    BillItem *it;
    char when[64];
    int sent = 0;

    if (!svcCanSendMessage(msg, msgSize)) return SVC_ERR_PERM;
    if (dormId == NULL || dormId[0] == '\0') {
        svcSetMsg(msg, msgSize, "请先填写要催促的宿舍号。");
        return SVC_ERR_PARAM;
    }
    if (!inScope(&g_currentUser, dormId)) {
        svcSetMsg(msg, msgSize, "无权操作宿舍 %s 的账单。", dormId);
        return SVC_ERR_SCOPE;
    }
    if (month != NULL && month[0] != '\0') {
        b = findBill(dormId, month);
    } else {
        Bill *cur;
        for (cur = g_bills; cur; cur = cur->next) {
            if (strcmp(cur->dormId, dormId) != 0) continue;
            if (b == NULL || strcmp(cur->period, b->period) > 0) b = cur;
        }
    }
    if (b == NULL) {
        svcSetMsg(msg, msgSize, "宿舍 %s 在 %s 尚未生成账单，请先初始化账单。",
                  dormId, month && month[0] ? month : "本期");
        return SVC_ERR_NOT_FOUND;
    }
    formatDeadline(b->confirmDeadline, when, sizeof(when));
    for (it = b->items; it; it = it->next) {
        char content[MAX_MSG_TEXT], pay[32];
        Member *to;
        int rc;
        if (!it->active || it->confirmed) continue;
        to = findMemberByStuId(it->stuId);
        if (to == NULL) continue;
        snprintf(pay, sizeof(pay), "%.2f", it->payCents / 100.0);
        if (b->confirmDeadline > 0)
            snprintf(content, sizeof(content),
                     "【未确认催促】%s 账期%s 账单%s尚未确认（应付%s元，确认截止%s），请尽快登录系统进入功能 5 完成确认。",
                     b->dormId, b->period, b->billId, pay, when);
        else
            snprintf(content, sizeof(content),
                     "【未确认催促】%s 账期%s 账单%s尚未确认（应付%s元），请尽快登录系统进入功能 5 完成确认。",
                     b->dormId, b->period, b->billId, pay);
        rc = svcPushMessage(to, MSG_URGE_CONFIRM, b->billId, content, msg, msgSize);
        if (rc == SVC_OK) sent++;
    }
    if (sent == 0) {
        svcSetMsg(msg, msgSize, "账单 %s 没有待确认成员，无需发送催促。", b->billId);
        return SVC_ERR_STATE;
    }
    svcSetMsg(msg, msgSize, "已向 %d 名未确认成员发送催促消息，成员进入界面后将弹出提醒。", sent);
    return SVC_OK;
}

int svcUrgeUnpaid(const char *dormId, char *msg, int msgSize)
{
    Bill *b;
    BillItem *it;
    int sent = 0;

    if (!svcCanSendMessage(msg, msgSize)) return SVC_ERR_PERM;
    if (dormId != NULL && dormId[0] != '\0' && !inScope(&g_currentUser, dormId)) {
        svcSetMsg(msg, msgSize, "无权操作宿舍 %s 的欠费信息。", dormId);
        return SVC_ERR_SCOPE;
    }
    for (b = g_bills; b; b = b->next) {
        if (!inScope(&g_currentUser, b->dormId)) continue;
        if (dormId != NULL && dormId[0] != '\0' && strcmp(dormId, b->dormId) != 0) continue;
        if (b->totalCents <= 0) continue;
        for (it = b->items; it; it = it->next) {
            char content[MAX_MSG_TEXT], pay[32];
            Member *to;
            int rc;
            if (!it->active || it->paid) continue;
            to = findMemberByStuId(it->stuId);
            if (to == NULL) continue;
            snprintf(pay, sizeof(pay), "%.2f", it->payCents / 100.0);
            snprintf(content, sizeof(content),
                     "【欠费催促】%s 账期%s 应付%s元（账单%s）尚未缴费，请尽快登录系统进入功能 6，选择微信/支付宝/银行完成缴费。",
                     b->dormId, b->period, pay, b->billId);
            rc = svcPushMessage(to, MSG_URGE_PAY, b->billId, content, msg, msgSize);
            if (rc == SVC_OK) sent++;
        }
    }
    if (sent == 0) {
        svcSetMsg(msg, msgSize, "当前筛选范围内没有未缴费成员，无需发送催促。");
        return SVC_ERR_STATE;
    }
    svcSetMsg(msg, msgSize, "已向 %d 名未缴费成员发送催促消息，成员进入界面后将弹出提醒。", sent);
    return SVC_OK;
}

int svcMarkAllRead(const char *stuId, char *msg, int msgSize)
{
    Message *p;
    int n = 0;
    if (stuId == NULL || stuId[0] == '\0') {
        svcSetMsg(msg, msgSize, "未指定成员。");
        return SVC_ERR_PARAM;
    }
    for (p = g_messages; p; p = p->next) {
        if (strcmp(p->toStuId, stuId) == 0 && !p->read) {
            p->read = 1;
            n++;
        }
    }
    if (n > 0) saveAll();
    svcSetMsg(msg, msgSize, "已将 %d 条消息标记为已读。", n);
    return SVC_OK;
}

int svcMarkUrgeRead(const char *stuId, char *msg, int msgSize)
{
    Message *p;
    int n = 0;
    if (stuId == NULL || stuId[0] == '\0') {
        svcSetMsg(msg, msgSize, "未指定成员。");
        return SVC_ERR_PARAM;
    }
    for (p = g_messages; p; p = p->next) {
        if (strcmp(p->toStuId, stuId) == 0 && !p->read) {
            p->read = 1;
            n++;
        }
    }
    if (n > 0) saveAll();
    svcSetMsg(msg, msgSize, "已将 %d 条催促与提醒消息标记为已读。", n);
    return SVC_OK;
}

int svcClearReadMessages(const char *stuId, char *msg, int msgSize)
{
    Message *p, *prev = NULL, *next;
    int n = 0;
    if (stuId == NULL || stuId[0] == '\0') {
        svcSetMsg(msg, msgSize, "未指定成员。");
        return SVC_ERR_PARAM;
    }
    p = g_messages;
    while (p != NULL) {
        next = p->next;
        if (strcmp(p->toStuId, stuId) == 0 && p->read) {
            if (prev == NULL) g_messages = next;
            else prev->next = next;
            free(p);
            n++;
        } else {
            prev = p;
        }
        p = next;
    }
    if (n > 0) saveAll();
    svcSetMsg(msg, msgSize, "已清空 %d 条已读消息。", n);
    return SVC_OK;
}

int svcCountUnreadUrge(const char *stuId)
{
    Message *p;
    int n = 0;
    if (stuId == NULL || stuId[0] == '\0') return 0;
    for (p = g_messages; p; p = p->next)
        if (strcmp(p->toStuId, stuId) == 0 && !p->read) n++;
    return n;
}

int svcCollectUnreadUrges(const char *stuId, char *buf, int bufSize, int *count)
{
    Message *p;
    int n = 0;
    if (buf != NULL && bufSize > 0) buf[0] = '\0';
    if (count != NULL) *count = 0;
    if (stuId == NULL || stuId[0] == '\0') return 0;
    for (p = g_messages; p; p = p->next) {
        char when[64];
        if (strcmp(p->toStuId, stuId) != 0 || p->read) continue;
        svcFormatTime(p->createdAt, when, sizeof(when));
        if (buf != NULL && bufSize > 0)
            svcAppendf(buf, bufSize, "[%s] %s（%s）：%s\n",
                       msgTypeName(p->type), p->fromName, when, p->content);
        n++;
    }
    if (count != NULL) *count = n;
    return n;
}
