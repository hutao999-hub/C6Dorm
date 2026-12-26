#include "dorm.h"

/* ========== 功能 1：宿舍成员信息管理（控制台交互层） ==========
   纯业务校验、权限与数据隔离集中在 svc.c，本文件仅负责
   提示、回显、Y/N 确认与结果展示。
   ============================================================ */

static void todayDate(char *buf, int size)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (t == NULL || size < 9) {
        if (size > 0) buf[0] = '\0';
        return;
    }
    sprintf(buf, "%04d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
}

static void printMember(const Member *m)
{
    colorPrint(CLR_NORMAL, "  %s | %s | %s | %s | %s | 入住 %d | 退宿 %d(",
               m->dormId, m->stuId, m->name, m->phone,
               roleName(m->role), m->checkInDate, m->checkOutDate);
    if (isMemberActive(m, NULL))
        colorPrint(CLR_OK, "在住");
    else
        colorPrint(CLR_ERR, "已退宿");
    colorPrint(CLR_NORMAL, ")\n");
}

static void printMemberHeader(void)
{
    colorPrint(CLR_LABEL, "  宿舍 | 学号 | 姓名 | 电话 | 角色 | 入住日期 | 退宿日期(状态)\n");
    colorPrint(CLR_DIM, "  --------------------------------------------------------------------\n");
}

static void printSvcResult(int rc, const char *msg)
{
    if (rc == SVC_OK)
        colorPrint(CLR_OK, "%s\n", msg);
    else
        colorPrint(CLR_ERR, "%s\n", msg);
}

static void listMembers(void)
{
    char dormId[MAX_DORM];
    Member *m;
    int count = 0;

    colorPrint(CLR_PROMPT, "请输入宿舍号（留空查看全楼）：");
    readLine(dormId, sizeof(dormId));
    if (dormId[0] != '\0' && !inScope(&g_currentUser, dormId)) {
        colorPrint(CLR_ERR, "无权查看该宿舍数据！\n");
        return;
    }
    colorPrint(CLR_TITLE, "\n----- 成员列表%s%s -----\n",
               dormId[0] ? "（宿舍 " : "", dormId[0] ? dormId : "");
    if (dormId[0]) colorPrint(CLR_TITLE, "）\n");
    printMemberHeader();
    for (m = g_members; m; m = m->next) {
        if (dormId[0] != '\0' && strcmp(m->dormId, dormId) != 0) continue;
        if (!inScope(&g_currentUser, m->dormId)) continue;
        printMember(m);
        count++;
    }
    colorPrint(CLR_DIM, "  共 %d 条记录。\n", count);
}

static void searchMembers(void)
{
    char key[64];
    Member *m;
    int count = 0;

    colorPrint(CLR_PROMPT, "请输入学号或姓名关键字：");
    readLine(key, sizeof(key));
    if (key[0] == '\0') {
        colorPrint(CLR_ERR, "关键字不能为空。\n");
        return;
    }
    colorPrint(CLR_TITLE, "\n----- 查找结果（关键字：%s）-----\n", key);
    printMemberHeader();
    for (m = g_members; m; m = m->next) {
        if (!inScope(&g_currentUser, m->dormId)) continue;
        if (strstr(m->stuId, key) == NULL && strstr(m->name, key) == NULL) continue;
        printMember(m);
        count++;
    }
    colorPrint(CLR_DIM, "  共匹配 %d 条记录。\n", count);
}

static int readRoleValue(const char *prompt, Role *out)
{
    char buf[16];
    int v;
    colorPrint(CLR_PROMPT, "%s", prompt);
    fflush(stdout);
    readLine(buf, sizeof(buf));
    if (buf[0] == '\0') return 0;
    if (strlen(buf) != 1 || buf[0] < '0' || buf[0] > '2') return -1;
    v = atoi(buf);
    *out = (Role)v;
    return 1;
}

static void addMember(void)
{
    Member m;
    char ans[16];
    char inDate[16];
    char outDate[16];
    char msg[SVC_MSG_SIZE];
    int r, rc;

    for (;;) {
        memset(&m, 0, sizeof(m));
        colorPrint(CLR_MENU, "\n--- 新增成员（填完回显后确认）---\n");
        colorPrint(CLR_PROMPT, "宿舍号：");
        readLine(m.dormId, sizeof(m.dormId));
        if (m.dormId[0] == '\0' || strchr(m.dormId, '|') != NULL) {
            colorPrint(CLR_ERR, "宿舍号不能为空或包含 |。\n");
            continue;
        }
        colorPrint(CLR_PROMPT, "学号：");
        readLine(m.stuId, sizeof(m.stuId));
        if (m.stuId[0] == '\0' || strchr(m.stuId, '|') != NULL) {
            colorPrint(CLR_ERR, "学号不能为空或包含 |。\n");
            continue;
        }
        colorPrint(CLR_PROMPT, "姓名：");
        readLine(m.name, sizeof(m.name));
        if (m.name[0] == '\0' || strchr(m.name, '|') != NULL) {
            colorPrint(CLR_ERR, "姓名不能为空或包含 |。\n");
            continue;
        }
        colorPrint(CLR_PROMPT, "电话：");
        readLine(m.phone, sizeof(m.phone));
        if (strchr(m.phone, '|') != NULL) {
            colorPrint(CLR_ERR, "电话不能包含 |。\n");
            continue;
        }
        r = readRoleValue("角色（0管理员 / 1宿舍长 / 2学生）：", &m.role);
        if (r <= 0) {
            colorPrint(CLR_ERR, "角色输入无效。\n");
            continue;
        }
        todayDate(inDate, sizeof(inDate));
        colorPrint(CLR_PROMPT, "入住日期 YYYYMMDD（留空默认今天 %s）：", inDate);
        readLine(outDate, sizeof(outDate));
        if (outDate[0] == '\0') strcpy(outDate, inDate);
        if (!isValidDate(outDate)) {
            colorPrint(CLR_ERR, "入住日期格式应为 YYYYMMDD。\n");
            continue;
        }
        m.checkInDate = atoi(outDate);
        colorPrint(CLR_PROMPT, "退宿日期 YYYYMMDD（0 表示在住，留空默认 0）：");
        readLine(outDate, sizeof(outDate));
        if (outDate[0] == '\0') strcpy(outDate, "0");
        if (strcmp(outDate, "0") != 0 && !isValidDate(outDate)) {
            colorPrint(CLR_ERR, "退宿日期应为 YYYYMMDD 或 0。\n");
            continue;
        }
        m.checkOutDate = atoi(outDate);
        if (m.checkOutDate != 0 && m.checkOutDate < m.checkInDate) {
            colorPrint(CLR_ERR, "退宿日期不能早于入住日期。\n");
            continue;
        }

        colorPrint(CLR_LABEL, "\n请核对成员信息：\n");
        printMemberHeader();
        printMember(&m);
        colorPrint(CLR_WARN, "是否正确？(Y 保存 / N 重填 / Q 取消)：");
        readLine(ans, sizeof(ans));
        if (ans[0] == 'Q' || ans[0] == 'q') return;
        if (ans[0] != 'Y' && ans[0] != 'y') continue;

        rc = svcAddMember(&m, msg, sizeof(msg));
        printSvcResult(rc, msg);
        if (rc == SVC_OK || rc == SVC_ERR_MEM || rc == SVC_ERR_PERM || rc == SVC_ERR_IO)
            return;
    }
}

static void editMember(void)
{
    char stuId[MAX_ID];
    char buf[64];
    char ans[16];
    char msg[SVC_MSG_SIZE];
    Member *target;
    Member cand;
    int r, rc;

    colorPrint(CLR_PROMPT, "请输入要修改成员的学号：");
    readLine(stuId, sizeof(stuId));
    target = findMemberByStuId(stuId);
    if (target == NULL) {
        colorPrint(CLR_ERR, "未找到学号为 %s 的成员。\n", stuId);
        return;
    }
    if (!inScope(&g_currentUser, target->dormId)) {
        colorPrint(CLR_ERR, "无权修改该宿舍成员！\n");
        return;
    }

    colorPrint(CLR_LABEL, "\n当前信息：\n");
    printMemberHeader();
    printMember(target);

    for (;;) {
        cand = *target;
        cand.next = NULL;
        colorPrint(CLR_MENU, "\n--- 修改成员（留空表示保持原值）---\n");
        colorPrint(CLR_PROMPT, "宿舍号 [%s]：", target->dormId);
        readLine(buf, sizeof(buf));
        if (buf[0] != '\0') {
            if (strchr(buf, '|') != NULL) { colorPrint(CLR_ERR, "宿舍号不能包含 |。\n"); continue; }
            strcpy(cand.dormId, buf);
        }
        colorPrint(CLR_PROMPT, "学号 [%s]：", target->stuId);
        readLine(buf, sizeof(buf));
        if (buf[0] != '\0') {
            if (strchr(buf, '|') != NULL) { colorPrint(CLR_ERR, "学号不能包含 |。\n"); continue; }
            strcpy(cand.stuId, buf);
        }
        colorPrint(CLR_PROMPT, "姓名 [%s]：", target->name);
        readLine(buf, sizeof(buf));
        if (buf[0] != '\0') {
            if (strchr(buf, '|') != NULL) { colorPrint(CLR_ERR, "姓名不能包含 |。\n"); continue; }
            strcpy(cand.name, buf);
        }
        colorPrint(CLR_PROMPT, "电话 [%s]：", target->phone);
        readLine(buf, sizeof(buf));
        if (buf[0] != '\0') {
            if (strchr(buf, '|') != NULL) { colorPrint(CLR_ERR, "电话不能包含 |。\n"); continue; }
            strcpy(cand.phone, buf);
        }
        colorPrint(CLR_PROMPT, "角色 [%s]（0管理员 / 1宿舍长 / 2学生）：", roleName(target->role));
        r = readRoleValue("", &cand.role);
        if (r < 0) { colorPrint(CLR_ERR, "角色输入无效。\n"); continue; }
        if (r == 0) cand.role = target->role;

        sprintf(buf, "%d", target->checkInDate);
        colorPrint(CLR_PROMPT, "入住日期 [%s]：", buf);
        readLine(buf, sizeof(buf));
        if (buf[0] != '\0') {
            if (!isValidDate(buf)) { colorPrint(CLR_ERR, "入住日期格式应为 YYYYMMDD。\n"); continue; }
            cand.checkInDate = atoi(buf);
        }
        sprintf(buf, "%d", target->checkOutDate);
        colorPrint(CLR_PROMPT, "退宿日期 [%s]（0 表示在住）：", buf);
        readLine(buf, sizeof(buf));
        if (buf[0] != '\0') {
            if (strcmp(buf, "0") != 0 && !isValidDate(buf)) {
                colorPrint(CLR_ERR, "退宿日期应为 YYYYMMDD 或 0。\n");
                continue;
            }
            cand.checkOutDate = atoi(buf);
        }
        if (cand.checkOutDate != 0 && cand.checkOutDate < cand.checkInDate) {
            colorPrint(CLR_ERR, "退宿日期不能早于入住日期。\n");
            continue;
        }

        colorPrint(CLR_LABEL, "\n请核对修改后的成员信息：\n");
        printMemberHeader();
        printMember(&cand);
        colorPrint(CLR_WARN, "是否正确？(Y 保存 / N 重填 / Q 取消)：");
        readLine(ans, sizeof(ans));
        if (ans[0] == 'Q' || ans[0] == 'q') return;
        if (ans[0] != 'Y' && ans[0] != 'y') continue;

        rc = svcUpdateMember(stuId, &cand, msg, sizeof(msg));
        printSvcResult(rc, msg);
        if (rc == SVC_OK || rc == SVC_ERR_MEM || rc == SVC_ERR_PERM || rc == SVC_ERR_IO)
            return;
    }
}

static void checkOutMember(void)
{
    char stuId[MAX_ID];
    char buf[32];
    char ans[16];
    char msg[SVC_MSG_SIZE];
    Member *m;
    int newDate = 0;
    int rc;

    colorPrint(CLR_PROMPT, "请输入要办理退宿/复住的学号：");
    readLine(stuId, sizeof(stuId));
    m = findMemberByStuId(stuId);
    if (m == NULL) {
        colorPrint(CLR_ERR, "未找到该成员。\n");
        return;
    }
    colorPrint(CLR_LABEL, "当前状态：%s %s（%s），当前退宿日期 %d\n",
           m->dormId, m->name, isMemberActive(m, NULL) ? "在住" : "已退宿", m->checkOutDate);

    for (;;) {
        todayDate(buf, sizeof(buf));
        colorPrint(CLR_PROMPT, "退宿日期 YYYYMMDD（0=恢复在住，留空默认今天 %s）：", buf);
        readLine(buf, sizeof(buf));
        if (buf[0] == '\0') {
            todayDate(buf, sizeof(buf));
        }
        if (strcmp(buf, "0") != 0 && !isValidDate(buf)) {
            colorPrint(CLR_ERR, "退宿日期应为 YYYYMMDD 或 0。\n");
            continue;
        }
        newDate = atoi(buf);
        if (newDate != 0 && newDate < m->checkInDate) {
            colorPrint(CLR_ERR, "退宿日期不能早于入住日期。\n");
            continue;
        }
        colorPrint(CLR_LABEL, "\n请核对：%s（学号 %s，宿舍 %s）退宿日期由 %d 改为 %d，状态：%s\n",
               m->name, m->stuId, m->dormId, m->checkOutDate, newDate,
               newDate == 0 ? "在住（参与分摊）" : "已退宿（停止参与后续分摊与确认）");
        colorPrint(CLR_WARN, "是否正确？(Y 保存 / N 重填 / Q 取消)：");
        readLine(ans, sizeof(ans));
        if (ans[0] == 'Q' || ans[0] == 'q') return;
        if (ans[0] != 'Y' && ans[0] != 'y') continue;

        rc = svcSetCheckOut(stuId, newDate, msg, sizeof(msg));
        printSvcResult(rc, msg);
        return;
    }
}

static void assignLeader(void)
{
    char dormId[MAX_DORM];
    char stuId[MAX_ID];
    char ans[16];
    char msg[SVC_MSG_SIZE];
    char leaderName[MAX_NAME];
    Dorm *d;
    Member *m;
    int count = 0;
    int rc;

    colorPrint(CLR_PROMPT, "请输入宿舍号：");
    readLine(dormId, sizeof(dormId));
    d = findDormById(dormId);
    if (d == NULL) {
        colorPrint(CLR_WARN, "宿舍 %s 不存在，请先新增宿舍。\n", dormId);
        return;
    }
    if (!inScope(&g_currentUser, dormId)) {
        colorPrint(CLR_ERR, "无权操作该宿舍！\n");
        return;
    }
    colorPrint(CLR_LABEL, "宿舍 %s 当前宿舍长学号：【%s】\n", dormId,
           d->leaderStuId[0] ? d->leaderStuId : "（空）");
    colorPrint(CLR_LABEL, "在住成员：\n");
    printMemberHeader();
    for (m = g_members; m; m = m->next) {
        if (strcmp(m->dormId, dormId) != 0 || !isMemberActive(m, NULL)) continue;
        printMember(m);
        count++;
    }
    if (count == 0) {
        colorPrint(CLR_WARN, "该宿舍暂无在住成员。\n");
        return;
    }

    for (;;) {
        leaderName[0] = '\0';
        colorPrint(CLR_PROMPT, "请输入新宿舍长学号（留空则取消宿舍长）：");
        readLine(stuId, sizeof(stuId));
        if (stuId[0] != '\0') {
            m = findMemberByStuId(stuId);
            if (m == NULL || strcmp(m->dormId, dormId) != 0) {
                colorPrint(CLR_ERR, "该学号不是宿舍 %s 的成员。\n", dormId);
                continue;
            }
            if (m->role == ROLE_ADMIN || !isMemberActive(m, NULL)) {
                colorPrint(CLR_ERR, "管理员或已退宿成员不能担任宿舍长。\n");
                continue;
            }
            strcpy(leaderName, m->name);
        }
        colorPrint(CLR_LABEL, "\n请核对：宿舍 %s 的宿舍长设为【%s】%s\n",
               dormId, stuId,
               stuId[0] ? leaderName : "（清空）");
        colorPrint(CLR_WARN, "是否正确？(Y 保存 / N 重填 / Q 取消)：");
        readLine(ans, sizeof(ans));
        if (ans[0] == 'Q' || ans[0] == 'q') return;
        if (ans[0] != 'Y' && ans[0] != 'y') continue;

        rc = svcAssignLeader(dormId, stuId[0] ? stuId : NULL, msg, sizeof(msg));
        printSvcResult(rc, msg);
        return;
    }
}

static void addDorm(void)
{
    char dormId[MAX_DORM];
    char ans[16];
    char msg[SVC_MSG_SIZE];
    int rc;

    for (;;) {
        colorPrint(CLR_MENU, "\n--- 新增宿舍（填完回显后确认）---\n");
        colorPrint(CLR_PROMPT, "宿舍号：");
        readLine(dormId, sizeof(dormId));
        if (dormId[0] == '\0' || strchr(dormId, '|') != NULL) {
            colorPrint(CLR_ERR, "宿舍号不能为空或包含 |。\n");
            continue;
        }
        if (findDormById(dormId) != NULL) {
            colorPrint(CLR_WARN, "宿舍 %s 已存在。\n", dormId);
            continue;
        }
        colorPrint(CLR_LABEL, "\n请核对新增宿舍：宿舍号【%s】，宿舍长（暂空）\n", dormId);
        colorPrint(CLR_WARN, "是否正确？(Y 保存 / N 重填 / Q 取消)：");
        readLine(ans, sizeof(ans));
        if (ans[0] == 'Q' || ans[0] == 'q') return;
        if (ans[0] != 'Y' && ans[0] != 'y') continue;

        rc = svcAddDorm(dormId, msg, sizeof(msg));
        printSvcResult(rc, msg);
        if (rc == SVC_OK || rc == SVC_ERR_MEM || rc == SVC_ERR_PERM || rc == SVC_ERR_IO)
            return;
    }
}

static void deleteMember(void)
{
    char stuId[MAX_ID];
    char ans[16];
    char msg[SVC_MSG_SIZE];
    Member *m;
    int rc;

    colorPrint(CLR_PROMPT, "请输入要删除成员的学号：");
    readLine(stuId, sizeof(stuId));
    m = findMemberByStuId(stuId);
    if (m == NULL) {
        colorPrint(CLR_ERR, "未找到该成员。\n");
        return;
    }
    if (!inScope(&g_currentUser, m->dormId)) {
        colorPrint(CLR_ERR, "无权删除该宿舍成员！\n");
        return;
    }
    if (strcmp(m->stuId, g_currentUser.stuId) == 0) {
        colorPrint(CLR_ERR, "不能删除当前登录账号本人。\n");
        return;
    }
    colorPrint(CLR_LABEL, "\n待删除成员：\n");
    printMemberHeader();
    printMember(m);
    colorPrint(CLR_WARN, "是否正确？(Y 保存删除 / N 取消 / Q 取消)：");
    readLine(ans, sizeof(ans));
    if (ans[0] != 'Y' && ans[0] != 'y') return;

    rc = svcDeleteMember(stuId, msg, sizeof(msg));
    printSvcResult(rc, msg);
}

void memberManage(void)
{
    int choice;

    if (!canAccess(g_currentUser.role, 1)) {
        colorPrint(CLR_ERR, "权限不足，您无权使用成员信息管理！\n");
        return;
    }
    for (;;) {
        colorPrint(CLR_TITLE, "\n======== 宿舍成员信息管理（管理员）========\n");
        colorPrint(CLR_ACCENT, "  1. 查看成员列表        2. 按学号/姓名查找\n");
        colorPrint(CLR_ACCENT, "  3. 新增成员            4. 修改成员信息\n");
        colorPrint(CLR_ACCENT, "  5. 办理退宿/恢复在住   6. 指定宿舍长\n");
        colorPrint(CLR_ACCENT, "  7. 新增宿舍            8. 删除成员\n");
        colorPrint(CLR_DIM, "  0. 返回上级菜单\n");
        choice = readInt("请选择子功能：");
        switch (choice) {
        case 1:  listMembers(); break;
        case 2:  searchMembers(); break;
        case 3:  addMember(); break;
        case 4:  editMember(); break;
        case 5:  checkOutMember(); break;
        case 6:  assignLeader(); break;
        case 7:  addDorm(); break;
        case 8:  deleteMember(); break;
        case 0:  return;
        default: colorPrint(CLR_ERR, "无效选择，请重新输入。\n"); break;
        }
    }
}
