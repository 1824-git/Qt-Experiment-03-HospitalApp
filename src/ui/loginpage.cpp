#include "ui/loginpage.h"

#include "appinfo.h"

#include <QCheckBox>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

LoginPage::LoginPage(AuthService *auth, QWidget *parent)
    : QWidget(parent)
    , m_auth(auth)
{
    setObjectName(QStringLiteral("PageRoot"));
    buildUi();
}

void LoginPage::buildUi()
{
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(40, 30, 40, 30);

    root->addStretch(1);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("Card"));
    card->setFixedWidth(430);
    root->addWidget(card, 0, Qt::AlignCenter);
    root->addStretch(1);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(34, 30, 34, 26);
    layout->setSpacing(10);

    auto *title = new QLabel(AppInfo::appName(), card);
    title->setObjectName(QStringLiteral("AppTitle"));
    title->setAlignment(Qt::AlignHCenter);
    layout->addWidget(title);

    auto *subtitle = new QLabel(QStringLiteral("用户信息管理 · 实验 3 · QtSQL + View/Model"), card);
    subtitle->setObjectName(QStringLiteral("AppSubtitle"));
    subtitle->setAlignment(Qt::AlignHCenter);
    layout->addWidget(subtitle);

    auto *line = new QFrame(card);
    line->setFrameShape(QFrame::HLine);
    line->setStyleSheet(QStringLiteral("color:#E2E8F0;"));
    layout->addSpacing(8);
    layout->addWidget(line);
    layout->addSpacing(6);

    auto *form = new QGridLayout;
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(12);

    auto *userLabel = new QLabel(QStringLiteral("用户名"), card);
    userLabel->setObjectName(QStringLiteral("FieldLabel"));
    m_userEdit = new QLineEdit(card);
    m_userEdit->setObjectName(QStringLiteral("loginUserEdit"));
    m_userEdit->setPlaceholderText(QStringLiteral("请输入用户名，如 admin"));
    m_userEdit->setClearButtonEnabled(true);

    auto *pwdLabel = new QLabel(QStringLiteral("密　码"), card);
    pwdLabel->setObjectName(QStringLiteral("FieldLabel"));
    m_passwordEdit = new QLineEdit(card);
    m_passwordEdit->setObjectName(QStringLiteral("loginPasswordEdit"));
    m_passwordEdit->setPlaceholderText(QStringLiteral("请输入密码"));
    m_passwordEdit->setEchoMode(QLineEdit::Password);

    form->addWidget(userLabel, 0, 0);
    form->addWidget(m_userEdit, 0, 1);
    form->addWidget(pwdLabel, 1, 0);
    form->addWidget(m_passwordEdit, 1, 1);
    layout->addLayout(form);

    m_showPassword = new QCheckBox(QStringLiteral("显示密码"), card);
    m_showPassword->setObjectName(QStringLiteral("loginShowPassword"));
    layout->addWidget(m_showPassword, 0, Qt::AlignLeft);

    m_status = new QLabel(card);
    m_status->setObjectName(QStringLiteral("loginStatusLabel"));
    m_status->setWordWrap(true);
    m_status->setMinimumHeight(34);
    layout->addWidget(m_status);

    m_loginButton = new QPushButton(QStringLiteral("登 录"), card);
    m_loginButton->setObjectName(QStringLiteral("Primary"));
    m_loginButton->setMinimumHeight(38);
    m_loginButton->setCursor(Qt::PointingHandCursor);

    auto *exitButton = new QPushButton(QStringLiteral("退出"), card);
    exitButton->setMinimumHeight(38);
    exitButton->setCursor(Qt::PointingHandCursor);

    auto *buttonRow = new QHBoxLayout;
    buttonRow->setSpacing(10);
    buttonRow->addWidget(m_loginButton, 2);
    buttonRow->addWidget(exitButton, 1);
    layout->addLayout(buttonRow);

    connect(exitButton, &QPushButton::clicked, this, &LoginPage::exitRequested);

    m_attemptHint = new QLabel(QStringLiteral("测试账号：admin / 123456　·　chenxm / 123456"),
                               card);
    m_attemptHint->setObjectName(QStringLiteral("HintText"));
    m_attemptHint->setAlignment(Qt::AlignHCenter);
    m_attemptHint->setWordWrap(true);
    layout->addWidget(m_attemptHint);

    layout->addStretch(1);

    auto *student = new QLabel(QStringLiteral("开发者：%1 · %2")
                                   .arg(AppInfo::studentTag(), AppInfo::className()),
                               card);
    student->setObjectName(QStringLiteral("HintText"));
    student->setAlignment(Qt::AlignHCenter);
    layout->addWidget(student);

    connect(m_loginButton, &QPushButton::clicked, this, &LoginPage::handleLogin);
    connect(m_userEdit, &QLineEdit::returnPressed, this, &LoginPage::handleLogin);
    connect(m_passwordEdit, &QLineEdit::returnPressed, this, &LoginPage::handleLogin);
    connect(m_showPassword, &QCheckBox::toggled, this, &LoginPage::setShowPassword);

    // 修改输入后清掉上一次的错误提示
    connect(m_userEdit, &QLineEdit::textEdited, this, [this] {
        if (!m_status->text().isEmpty())
            showStatus(QString(), false);
    });
    connect(m_passwordEdit, &QLineEdit::textEdited, this, [this] {
        if (!m_status->text().isEmpty())
            showStatus(QString(), false);
    });
}

void LoginPage::focusFirstField()
{
    m_userEdit->setFocus();
    m_userEdit->selectAll();
}

void LoginPage::resetForm()
{
    m_passwordEdit->clear();
    showStatus(QString(), false);
    m_loginButton->setEnabled(true);
}

void LoginPage::setUserText(const QString &text)
{
    m_userEdit->setText(text);
}

void LoginPage::setPasswordText(const QString &text)
{
    m_passwordEdit->setText(text);
}

void LoginPage::setShowPassword(bool show)
{
    m_passwordEdit->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
    if (m_showPassword->isChecked() != show)
        m_showPassword->setChecked(show);
}

void LoginPage::triggerLogin()
{
    handleLogin();
}

QString LoginPage::userText() const
{
    return m_userEdit->text();
}

QString LoginPage::passwordText() const
{
    return m_passwordEdit->text();
}

QString LoginPage::statusText() const
{
    return m_status->text();
}

void LoginPage::showStatus(const QString &text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(error ? QStringLiteral("color:#D32F2F;")
                                  : QStringLiteral("color:#2E7D32;"));
}

void LoginPage::handleLogin()
{
    if (!m_auth)
        return;

    m_loginButton->setEnabled(false);
    const AuthService::Outcome outcome = m_auth->login(m_userEdit->text(), m_passwordEdit->text());
    m_loginButton->setEnabled(true);

    if (outcome.result == AuthService::Result::Ok) {
        showStatus(QStringLiteral("登录成功，正在进入系统…"), false);
        m_passwordEdit->clear();
        emit loggedIn(outcome.userId, outcome.userName, outcome.fullName, outcome.role);
        return;
    }

    showStatus(outcome.message, true);
    if (outcome.result == AuthService::Result::WrongPassword
        || outcome.result == AuthService::Result::NoSuchUser) {
        m_attemptHint->setText(
            QStringLiteral("提示：连续 %1 次失败会锁定账号 %2 秒；当前还剩 %3 次机会。")
                .arg(AuthService::kMaxAttempts)
                .arg(AuthService::kLockSeconds)
                .arg(outcome.remainingAttempts));
    }
    m_passwordEdit->selectAll();
    m_passwordEdit->setFocus();
}
