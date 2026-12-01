#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "db/authservice.h"
#include "ui/apppage.h"

#include <QMainWindow>

class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QToolBar;

class LoginPage;
class HomePage;
class PatientPage;
class EntityListPage;
class HistoryPage;

// 主窗口：QStackedWidget 承载登录页 / 首页 / 患者 / 医生 / 科室 / 操作记录，
// 工具栏（纯代码创建）负责模块切换与退出登录，状态栏显示操作结果与记录数。
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(const QString &databasePath, QWidget *parent = nullptr);

    bool openDatabase(QString *error = nullptr);

    void showLogin();
    void navigateTo(AppPage page);
    void logout();
    void updateCounts();
    void showAbout();
    void setStatusMessage(const QString &message, int timeout = 6000);

    // 供自动化测试 / 截图脚本使用
    LoginPage *loginPage() const { return m_loginPage; }
    HomePage *homePage() const { return m_homePage; }
    PatientPage *patientPage() const { return m_patientPage; }
    EntityListPage *doctorPage() const { return m_doctorPage; }
    EntityListPage *departmentPage() const { return m_departmentPage; }
    HistoryPage *historyPage() const { return m_historyPage; }
    QStackedWidget *stack() const { return m_stack; }
    QLineEdit *quickSearchEdit() const { return m_quickSearch; }
    AppPage currentPage() const;
    QString currentUserName() const { return m_userName; }
    QString currentUserFullName() const { return m_userFullName; }
    QString statusText() const;

signals:
    void databaseOpened(bool ok);

private:
    void buildUi();
    void buildToolbar();
    void handleLoginSuccess(const QString &userId, const QString &userName,
                            const QString &fullName, const QString &role);

    QString m_databasePath;
    AuthService m_auth;
    QString m_userId;
    QString m_userName;
    QString m_userFullName;
    QString m_userRole;

    QStackedWidget *m_stack = nullptr;
    QToolBar *m_toolBar = nullptr;
    QLineEdit *m_quickSearch = nullptr;
    QLabel *m_userLabel = nullptr;
    QLabel *m_studentLabel = nullptr;
    QLabel *m_countLabel = nullptr;

    LoginPage *m_loginPage = nullptr;
    HomePage *m_homePage = nullptr;
    PatientPage *m_patientPage = nullptr;
    EntityListPage *m_doctorPage = nullptr;
    EntityListPage *m_departmentPage = nullptr;
    HistoryPage *m_historyPage = nullptr;
};

#endif // MAINWINDOW_H
