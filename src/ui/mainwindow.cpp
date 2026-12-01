#include "ui/mainwindow.h"

#include "appinfo.h"
#include "db/databasemanager.h"
#include "ui/dialogservice.h"
#include "ui/entitylistpage.h"
#include "ui/historypage.h"
#include "ui/homepage.h"
#include "ui/loginpage.h"
#include "ui/patientpage.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>

MainWindow::MainWindow(const QString &databasePath, QWidget *parent)
    : QMainWindow(parent)
    , m_databasePath(databasePath)
{
    setWindowTitle(QStringLiteral("%1 v%2").arg(AppInfo::appFullName(), AppInfo::appVersion()));
    resize(1340, 820);
    setMinimumSize(1080, 700);
    buildUi();
    buildToolbar();
}

void MainWindow::buildUi()
{
    m_stack = new QStackedWidget(this);
    setCentralWidget(m_stack);

    m_loginPage = new LoginPage(&m_auth, this);
    m_homePage = new HomePage(this);
    m_patientPage = new PatientPage(this);
    m_doctorPage = new EntityListPage(EntityListPage::doctorSpec(), this);
    m_departmentPage = new EntityListPage(EntityListPage::departmentSpec(), this);
    m_historyPage = new HistoryPage(this);

    m_stack->addWidget(m_loginPage);
    m_stack->addWidget(m_homePage);
    m_stack->addWidget(m_patientPage);
    m_stack->addWidget(m_doctorPage);
    m_stack->addWidget(m_departmentPage);
    m_stack->addWidget(m_historyPage);

    connect(m_loginPage, &LoginPage::loggedIn, this, &MainWindow::handleLoginSuccess);
    connect(m_loginPage, &LoginPage::exitRequested, this, &QWidget::close);
    connect(m_homePage, &HomePage::navigateTo, this, &MainWindow::navigateTo);

    connect(m_patientPage, &PatientPage::statusMessage, this,
            [this](const QString &message) { setStatusMessage(message); });
    connect(m_patientPage, &PatientPage::dataChanged, this, &MainWindow::updateCounts);
    connect(m_doctorPage, &EntityListPage::statusMessage, this,
            [this](const QString &message) { setStatusMessage(message); });
    connect(m_doctorPage, &EntityListPage::dataChanged, this, &MainWindow::updateCounts);
    connect(m_departmentPage, &EntityListPage::statusMessage, this,
            [this](const QString &message) { setStatusMessage(message); });
    connect(m_departmentPage, &EntityListPage::dataChanged, this, &MainWindow::updateCounts);
    connect(m_historyPage, &HistoryPage::statusMessage, this,
            [this](const QString &message) { setStatusMessage(message); });

    m_countLabel = new QLabel(this);
    m_countLabel->setObjectName(QStringLiteral("CountLabel"));
    statusBar()->addPermanentWidget(m_countLabel);
    statusBar()->showMessage(QStringLiteral("就绪"));
}

void MainWindow::buildToolbar()
{
    m_toolBar = new QToolBar(QStringLiteral("主工具栏"), this);
    m_toolBar->setObjectName(QStringLiteral("mainToolBar"));
    m_toolBar->setMovable(false);
    m_toolBar->setFloatable(false);
    m_toolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    addToolBar(Qt::TopToolBarArea, m_toolBar);

    auto addNavButton = [this](const QString &text, AppPage page) {
        auto *button = new QPushButton(text, m_toolBar);
        button->setObjectName(QStringLiteral("ToolButton"));
        button->setCursor(Qt::PointingHandCursor);
        button->setFlat(true);
        m_toolBar->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, page] { navigateTo(page); });
        return button;
    };

    addNavButton(QStringLiteral("首页"), AppPage::Home);
    addNavButton(QStringLiteral("患者信息"), AppPage::Patients);
    addNavButton(QStringLiteral("医生信息"), AppPage::Doctors);
    addNavButton(QStringLiteral("科室信息"), AppPage::Departments);
    addNavButton(QStringLiteral("操作记录"), AppPage::History);

    m_toolBar->addSeparator();

    // 代码化添加的输入控件：工具栏上的快速查询框
    m_quickSearch = new QLineEdit(m_toolBar);
    m_quickSearch->setObjectName(QStringLiteral("quickSearchEdit"));
    m_quickSearch->setPlaceholderText(QStringLiteral("快速查询患者（姓名 / 编号）"));
    m_quickSearch->setClearButtonEnabled(true);
    m_quickSearch->setFixedWidth(240);
    m_quickSearch->setStyleSheet(QStringLiteral(
        "QLineEdit { background:#FFFFFF; border:1px solid #D6E2F0; border-radius:6px;"
        " padding:5px 8px; color:#2C3E50; }"));
    m_toolBar->addWidget(m_quickSearch);
    connect(m_quickSearch, &QLineEdit::returnPressed, this, [this] {
        const QString keyword = m_quickSearch->text().trimmed();
        navigateTo(AppPage::Patients);
        m_patientPage->setSearchText(keyword);
        m_patientPage->triggerSearch();
        setStatusMessage(keyword.isEmpty()
                             ? QStringLiteral("已打开患者信息页")
                             : QStringLiteral("已按关键字“%1”查询患者").arg(keyword));
    });

    auto *spacer = new QWidget(m_toolBar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_toolBar->addWidget(spacer);

    m_userLabel = new QLabel(QStringLiteral("未登录"), m_toolBar);
    m_userLabel->setObjectName(QStringLiteral("StudentTag"));
    m_toolBar->addWidget(m_userLabel);

    m_studentLabel = new QLabel(QStringLiteral("开发者：%1").arg(AppInfo::studentTag()), m_toolBar);
    m_studentLabel->setObjectName(QStringLiteral("StudentTag"));
    m_studentLabel->setToolTip(QStringLiteral("%1 · %2").arg(AppInfo::className(), AppInfo::instructor()));
    m_toolBar->addWidget(m_studentLabel);

    auto *aboutButton = new QPushButton(QStringLiteral("关于"), m_toolBar);
    aboutButton->setObjectName(QStringLiteral("ToolButton"));
    aboutButton->setCursor(Qt::PointingHandCursor);
    aboutButton->setFlat(true);
    m_toolBar->addWidget(aboutButton);
    connect(aboutButton, &QPushButton::clicked, this, &MainWindow::showAbout);

    auto *logoutButton = new QPushButton(QStringLiteral("退出登录"), m_toolBar);
    logoutButton->setObjectName(QStringLiteral("ToolButton"));
    logoutButton->setCursor(Qt::PointingHandCursor);
    logoutButton->setFlat(true);
    m_toolBar->addWidget(logoutButton);
    connect(logoutButton, &QPushButton::clicked, this, &MainWindow::logout);

    m_toolBar->setVisible(false);
}

bool MainWindow::openDatabase(QString *error)
{
    DatabaseManager &db = DatabaseManager::instance();
    QString message;
    const bool ok = db.open(m_databasePath, &message);

    if (!ok) {
        if (error)
            *error = message;
        m_loginPage->setEnabled(false);
        statusBar()->showMessage(QStringLiteral("数据库未连接"));
        emit databaseOpened(false);
        return false;
    }

    m_loginPage->setEnabled(true);

    // 页面是在数据库连接之前构造的，这里让各页模型重新绑定连接并刷新数据
    m_patientPage->refreshData();
    m_doctorPage->refreshData();
    m_departmentPage->refreshData();
    m_historyPage->refreshData();
    m_homePage->refreshStats();

    updateCounts();
    setStatusMessage(QStringLiteral("数据库已连接：%1").arg(m_databasePath), 8000);
    emit databaseOpened(true);
    return true;
}

void MainWindow::showLogin()
{
    m_stack->setCurrentIndex(pageIndex(AppPage::Login));
    m_toolBar->setVisible(false);
    statusBar()->hide();
    m_loginPage->resetForm();
    m_loginPage->focusFirstField();
    setWindowTitle(QStringLiteral("%1 v%2").arg(AppInfo::appFullName(), AppInfo::appVersion()));
}

void MainWindow::navigateTo(AppPage page)
{
    if (page == AppPage::Login) {
        showLogin();
        return;
    }

    if (m_userId.isEmpty() && !m_loginPage->isEnabled()) {
        setStatusMessage(QStringLiteral("数据库未连接，无法进入功能页面"));
        return;
    }

    switch (page) {
    case AppPage::Home:
        m_homePage->refreshStats();
        break;
    case AppPage::Patients:
        m_patientPage->activate();
        break;
    case AppPage::Doctors:
        m_doctorPage->activate();
        break;
    case AppPage::Departments:
        m_departmentPage->activate();
        break;
    case AppPage::History:
        m_historyPage->activate();
        break;
    default:
        break;
    }

    m_stack->setCurrentIndex(pageIndex(page));
    updateCounts();
}

void MainWindow::handleLoginSuccess(const QString &userId, const QString &userName,
                                    const QString &fullName, const QString &role)
{
    m_userId = userId;
    m_userName = userName;
    m_userFullName = fullName;
    m_userRole = role;

    m_homePage->setUserInfo(fullName, userName, role);
    m_userLabel->setText(QStringLiteral("当前用户：%1").arg(fullName));
    m_toolBar->setVisible(true);
    statusBar()->show();
    DatabaseManager::instance().setCurrentUser(userId, userName);
    m_stack->setCurrentIndex(pageIndex(AppPage::Home));
    m_homePage->refreshStats();

    setWindowTitle(QStringLiteral("%1 v%2 — %3（%4）")
                       .arg(AppInfo::appFullName(), AppInfo::appVersion(),
                            fullName, userName));
    setStatusMessage(QStringLiteral("登录成功：%1（%2）").arg(fullName, userName), 8000);
    updateCounts();
}

void MainWindow::logout()
{
    if (m_userId.isEmpty())
        return;

    m_auth.logout(m_userId, m_userName);
    const QString name = m_userFullName;
    m_userId.clear();
    m_userName.clear();
    m_userFullName.clear();
    m_userRole.clear();
    DatabaseManager::instance().setCurrentUser(QString(), QString());

    m_userLabel->setText(QStringLiteral("未登录"));
    m_toolBar->setVisible(false);
    showLogin();
    setStatusMessage(QStringLiteral("%1 已退出登录").arg(name));
}

void MainWindow::updateCounts()
{
    DatabaseManager &db = DatabaseManager::instance();
    const int patients = db.rowCount(QStringLiteral("Patient"));
    const int doctors = db.rowCount(QStringLiteral("Doctor"));
    const int departments = db.rowCount(QStringLiteral("Department"));
    const int history = db.rowCount(QStringLiteral("History"));

    m_countLabel->setText(QStringLiteral("患者 %1　医生 %2　科室 %3　操作记录 %4")
                              .arg(patients).arg(doctors).arg(departments).arg(history));
    if (m_homePage)
        m_homePage->refreshStats();
}

void MainWindow::showAbout()
{
    DialogService::info(
        this, QStringLiteral("关于 %1").arg(AppInfo::appName()),
        QStringLiteral("<h3>%1</h3>"
                       "<p>版本 %2　·　基于 Qt %3 与 Qt SQL（SQLite）构建</p>"
                       "<p><b>开发者：</b>%4　<b>学号：</b>%5　<b>班级：</b>%6</p>"
                       "<p><b>指导教师：</b>%7</p>"
                       "<p>功能：用户登录检测、患者信息增删改查与条件查询、"
                       "医生与科室信息管理、操作记录持久化；"
                       "采用 MVC 结构，列表基于 QSqlTableModel，"
                       "性别 / 科室 / 出生日期列使用自定义代理编辑。</p>")
            .arg(AppInfo::appName(), AppInfo::appVersion(),
                 QString::fromLatin1(qVersion()), AppInfo::studentName(),
                 AppInfo::studentId(), AppInfo::className(), AppInfo::instructor()));
}

void MainWindow::setStatusMessage(const QString &message, int timeout)
{
    statusBar()->showMessage(message, timeout);
}

QString MainWindow::statusText() const
{
    return statusBar()->currentMessage();
}

AppPage MainWindow::currentPage() const
{
    return static_cast<AppPage>(m_stack->currentIndex());
}
