#ifndef GUIDEDDEMO_H
#define GUIDEDDEMO_H

#include <QString>

// 以"人工操作"的节奏驱动界面：移动真实鼠标、逐字输入、按按钮、停留展示结果。
// 用于课程实验的录屏演示（与 --demo-shots 的快速截图模式分开，互不影响）。
int runGuidedDemo(const QString &dbPath);

#endif // GUIDEDDEMO_H
