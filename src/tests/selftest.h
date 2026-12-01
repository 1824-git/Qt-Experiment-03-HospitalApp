#ifndef SELFTEST_H
#define SELFTEST_H

#include <QString>

// 运行自动化测试（不弹出人工交互），返回 0 表示全部通过。
int runSelfTest(const QString &dbPath);

#endif // SELFTEST_H
