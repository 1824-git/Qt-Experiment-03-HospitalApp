#ifndef HOMEPAGE_H
#define HOMEPAGE_H

#include "ui/apppage.h"

#include <QWidget>

class QLabel;
class QPushButton;

// 首页 / 功能导航页：登录成功后进入，按模块切换右侧页面。
class HomePage : public QWidget
{
    Q_OBJECT

public:
    explicit HomePage(QWidget *parent = nullptr);

    void setUserInfo(const QString &fullName, const QString &userName, const QString &role);
    void refreshStats();                       // 刷新患者/医生/科室数量与数据库路径
    void setStatusText(const QString &text);

signals:
    void navigateTo(AppPage page);

private:
    QPushButton *makeNavCard(const QString &title, const QString &detail, AppPage page);

    QLabel *m_welcomeLabel = nullptr;
    QLabel *m_userLabel = nullptr;
    QLabel *m_statsLabel = nullptr;
    QLabel *m_dbLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
};

#endif // HOMEPAGE_H
