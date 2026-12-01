#ifndef DIALOGSERVICE_H
#define DIALOGSERVICE_H

#include <QMessageBox>
#include <QString>
#include <functional>

// 统一的提示框入口。
// 正常运行时等价于 QMessageBox 的静态函数；在自动化测试 / 截图模式下可以替换成
// 预先编排好的响应（甚至抓取对话框图像），从而不需要人工点击。
namespace DialogService {

using Handler = std::function<int(QMessageBox &box)>;   // 返回被“点击”的 StandardButton

void setHandler(Handler handler);
void clearHandler();
bool hasHandler();

// 确认框：destructive = true 时默认按钮为“取消”，避免误删
bool confirm(QWidget *parent,
             const QString &title,
             const QString &text,
             const QString &acceptText = QString(),
             const QString &rejectText = QString(),
             bool destructive = false);

void info(QWidget *parent, const QString &title, const QString &text);
void warn(QWidget *parent, const QString &title, const QString &text);
void critical(QWidget *parent, const QString &title, const QString &text);

// 弹出提示框并抓图（仅截图模式使用）
QImage grabBox(QWidget *parent, const QString &title, const QString &text,
               QMessageBox::Icon icon, QMessageBox::StandardButtons buttons,
               QMessageBox::StandardButton defaultButton);

} // namespace DialogService

#endif // DIALOGSERVICE_H
