#include "dorm.h"

int login(void)
{
    char name[MAX_NAME];
    char stuId[MAX_ID];
    char ans[16];
    char msg[SVC_MSG_SIZE];
    int tries = 0;

    while (tries < 3) {
        colorPrint(CLR_PROMPT, "\n请输入姓名（输入 # 退出登录）：");
        readLine(name, sizeof(name));
        if (strcmp(name, "#") == 0) return 0;
        if (name[0] == '\0') {
            colorPrint(CLR_WARN, "姓名不能为空，请重新输入。\n");
            continue;
        }

        colorPrint(CLR_PROMPT, "请输入学号（输入 # 返回修改姓名）：");
        readLine(stuId, sizeof(stuId));
        if (strcmp(stuId, "#") == 0) continue;
        if (stuId[0] == '\0') {
            colorPrint(CLR_WARN, "学号不能为空，请重新输入。\n");
            continue;
        }

        colorPrint(CLR_LABEL, "\n请核对登录信息：");
        colorPrint(CLR_VALUE, "姓名【%s】 学号【%s】\n", name, stuId);
        colorPrint(CLR_WARN, "是否正确？(Y 提交 / N 重新填写 / Q 退出)：");
        readLine(ans, sizeof(ans));
        if (ans[0] == 'Q' || ans[0] == 'q') return 0;
        if (ans[0] != 'Y' && ans[0] != 'y') continue;

        if (svcLogin(name, stuId, msg, sizeof(msg)) == SVC_OK)
            return 1;
        tries++;
        colorPrint(CLR_ERR, "姓名与学号不匹配，登录失败（还可尝试 %d 次）\n", 3 - tries);
    }
    return 0;
}

int canAccess(Role r, int funcId)
{
    static const int perm[3][11] = {
        {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
        {0, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1},
        {0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1}
    };
    if ((int)r < 0 || (int)r > 2 || funcId < 1 || funcId > 10) return 0;
    return perm[(int)r][funcId];
}

int inScope(const Member *u, const char *dormId)
{
    if (u == NULL) return 0;
    if (u->role == ROLE_ADMIN) return 1;
    return strcmp(u->dormId, dormId) == 0;
}

const char *funcName(int funcId)
{
    switch (funcId) {
    case 1:  return "宿舍成员信息管理";
    case 2:  return "水电表读数录入";
    case 3:  return "水电单价配置";
    case 4:  return "分摊规则与全员确认";
    case 5:  return "账单记录与历史查询";
    case 6:  return "缴费状态管理";
    case 7:  return "账单导出与对账展示";
    case 8:  return "欠费提醒";
    case 9:  return "每月水电趋势统计";
    case 10: return "消息中心与催促通知";
    default: return "";
    }
}
