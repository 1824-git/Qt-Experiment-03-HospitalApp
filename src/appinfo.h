#ifndef APPINFO_H
#define APPINFO_H

#include <QString>

// 应用与开发者信息集中定义，界面标题、状态栏、关于对话框都从这里取值。
namespace AppInfo {

inline QString appName()      { return QStringLiteral("医院诊疗系统"); }
inline QString appFullName()  { return QStringLiteral("医院诊疗系统 · 用户信息管理"); }
inline QString appVersion()   { return QStringLiteral("1.0"); }
inline QString orgName()      { return QStringLiteral("东莞理工学院计算机科学与技术学院"); }

// 开发者的学号与姓名（实验要求：界面中需展示）
inline QString studentId()    { return QStringLiteral("2021414120103"); }
inline QString studentName()  { return QStringLiteral("程英翔"); }
inline QString className()    { return QStringLiteral("23软件1班"); }
inline QString instructor()   { return QStringLiteral("刘文果"); }

inline QString studentTag()   { return studentName() + QStringLiteral("  ") + studentId(); }

// 数据库文件名（与可执行文件同级目录）
inline QString databaseFileName() { return QStringLiteral("hospital.db"); }

} // namespace AppInfo

#endif // APPINFO_H
