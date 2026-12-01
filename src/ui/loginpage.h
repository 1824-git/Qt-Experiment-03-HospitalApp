#ifndef LOGINPAGE_H
#define LOGINPAGE_H

#include "db/authservice.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QCheckBox;

// 登录页：QStackedWidget 的第 0 页。
// 只负责收集输入、调用 AuthService、显示结果；登录成功后通过 loggedIn 信号交给 MainWindow 切页。
class LoginPage : public QWidget
{
    Q_OBJECT

public:
    explicit LoginPage(AuthService *auth, QWidget *parent = nullptr);

    void focusFirstField();
    void resetForm();

    // 供自动化测试 / 截图脚本使用
    void setUserText(const QString &text);
    void setPasswordText(const QString &text);
    void setShowPassword(bool show);
    void triggerLogin();
    QString userText() const;
    QString passwordText() const;
    QString statusText() const;

signals:
    void loggedIn(const QString &userId, const QString &userName,
                  const QString &fullName, const QString &role);
    void exitRequested();

private:
    void buildUi();
    void handleLogin();
    void showStatus(const QString &text, bool error);

    AuthService *m_auth = nullptr;
    QLineEdit *m_userEdit = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QPushButton *m_loginButton = nullptr;
    QCheckBox *m_showPassword = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_attemptHint = nullptr;
};

#endif // LOGINPAGE_H
