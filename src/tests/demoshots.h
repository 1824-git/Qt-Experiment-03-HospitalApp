#ifndef DEMOSHOTS_H
#define DEMOSHOTS_H

#include <QString>

// 按脚本驱动真实界面生成演示截图（登录、查询、增删改、代理编辑、异常提示等）。
// 返回 0 表示全部截图成功。
int runDemoShots(const QString &dbPath, const QString &outputDir);

#endif // DEMOSHOTS_H
