#include "ui/homepage.h"

#include "appinfo.h"
#include "db/databasemanager.h"

#include <QDir>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

HomePage::HomePage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("PageRoot"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(16);

    // ---- 顶部欢迎栏 ----
    auto *header = new QFrame(this);
    header->setObjectName(QStringLiteral("HeaderBar"));
    header->setFixedHeight(86);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(24, 12, 24, 12);

    auto *headerTexts = new QVBoxLayout;
    headerTexts->setSpacing(4);
    m_welcomeLabel = new QLabel(QStringLiteral("欢迎使用医院诊疗系统"), header);
    m_welcomeLabel->setObjectName(QStringLiteral("WhiteTitle"));
    m_userLabel = new QLabel(QStringLiteral("当前用户：未登录"), header);
    m_userLabel->setObjectName(QStringLiteral("WhiteSub"));
    headerTexts->addWidget(m_welcomeLabel);
    headerTexts->addWidget(m_userLabel);
    headerLayout->addLayout(headerTexts);
    headerLayout->addStretch(1);

    auto *studentLabel = new QLabel(QStringLiteral("开发者：%1\n%2 · %3")
                                        .arg(AppInfo::studentTag(), AppInfo::className(),
                                             AppInfo::orgName()),
                                    header);
    studentLabel->setObjectName(QStringLiteral("StudentTag"));
    studentLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    headerLayout->addWidget(studentLabel);
    root->addWidget(header);

    // ---- 功能导航 ----
    auto *navTitle = new QLabel(QStringLiteral("功能导航"), this);
    navTitle->setObjectName(QStringLiteral("SectionTitle"));
    root->addWidget(navTitle);

    auto *navGrid = new QGridLayout;
    navGrid->setSpacing(14);
    navGrid->addWidget(makeNavCard(QStringLiteral("患者信息"),
                                   QStringLiteral("患者档案的列表显示、条件查询、新增、修改与删除"),
                                   AppPage::Patients), 0, 0);
    navGrid->addWidget(makeNavCard(QStringLiteral("医生信息"),
                                   QStringLiteral("医生档案维护：工号、姓名、所属科室与职称"),
                                   AppPage::Doctors), 0, 1);
    navGrid->addWidget(makeNavCard(QStringLiteral("科室信息"),
                                   QStringLiteral("科室档案维护：名称、位置与联系电话"),
                                   AppPage::Departments), 1, 0);
    navGrid->addWidget(makeNavCard(QStringLiteral("操作记录"),
                                   QStringLiteral("登录、增删改等操作的持久化记录与查询"),
                                   AppPage::History), 1, 1);
    navGrid->setColumnStretch(0, 1);
    navGrid->setColumnStretch(1, 1);
    root->addLayout(navGrid);

    // ---- 系统信息 + 实验要点 ----
    auto *infoCard = new QFrame(this);
    infoCard->setObjectName(QStringLiteral("Card"));
    auto *infoLayout = new QVBoxLayout(infoCard);
    infoLayout->setContentsMargins(20, 16, 20, 16);
    infoLayout->setSpacing(6);

    auto *infoTitle = new QLabel(QStringLiteral("系统信息"), infoCard);
    infoTitle->setObjectName(QStringLiteral("CardTitle"));
    infoLayout->addWidget(infoTitle);

    m_statsLabel = new QLabel(infoCard);
    m_statsLabel->setObjectName(QStringLiteral("CardText"));
    infoLayout->addWidget(m_statsLabel);

    m_dbLabel = new QLabel(infoCard);
    m_dbLabel->setObjectName(QStringLiteral("CardText"));
    m_dbLabel->setWordWrap(true);
    infoLayout->addWidget(m_dbLabel);

    m_statusLabel = new QLabel(QStringLiteral("提示：在患者列表中双击某一行可直接打开修改对话框；"
                                              "表格中的性别、科室、出生日期列使用自定义代理编辑。"),
                               infoCard);
    m_statusLabel->setObjectName(QStringLiteral("HintText"));
    m_statusLabel->setWordWrap(true);
    infoLayout->addWidget(m_statusLabel);

    auto *tipsCard = new QFrame(this);
    tipsCard->setObjectName(QStringLiteral("Card"));
    auto *tipsLayout = new QVBoxLayout(tipsCard);
    tipsLayout->setContentsMargins(20, 16, 20, 16);
    tipsLayout->setSpacing(6);
    auto *tipsTitle = new QLabel(QStringLiteral("实验要点"), tipsCard);
    tipsTitle->setObjectName(QStringLiteral("CardTitle"));
    tipsLayout->addWidget(tipsTitle);
    auto *tips = new QLabel(
        QStringLiteral("· MVC：界面 / 模型 / DAO 分层，SQL 集中在数据层\n"
                       "· QStackedWidget 管理登录页与各功能页\n"
                       "· QSqlTableModel 驱动 TableView，代理负责编辑\n"
                       "· 参数化查询 + 事务，保证数据一致性\n"
                       "· 操作记录持久化到 History 表"),
        tipsCard);
    tips->setObjectName(QStringLiteral("CardText"));
    tips->setWordWrap(true);
    tipsLayout->addWidget(tips);
    tipsLayout->addStretch(1);

    auto *bottomRow = new QHBoxLayout;
    bottomRow->setSpacing(14);
    bottomRow->addWidget(infoCard, 3);
    bottomRow->addWidget(tipsCard, 2);
    root->addLayout(bottomRow);
    root->addStretch(1);
}

QPushButton *HomePage::makeNavCard(const QString &title, const QString &detail, AppPage page)
{
    auto *button = new QPushButton(QStringLiteral("%1\n%2").arg(title, detail), this);
    button->setObjectName(QStringLiteral("NavCard"));
    button->setCursor(Qt::PointingHandCursor);
    button->setMinimumHeight(86);
    button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(button, &QPushButton::clicked, this, [this, page] { emit navigateTo(page); });
    return button;
}

void HomePage::setUserInfo(const QString &fullName, const QString &userName, const QString &role)
{
    const QString roleText = role == QStringLiteral("admin") ? QStringLiteral("管理员")
                                                             : QStringLiteral("医生");
    m_userLabel->setText(QStringLiteral("当前用户：%1（%2 · %3）")
                             .arg(fullName, userName, roleText));
    m_welcomeLabel->setText(QStringLiteral("欢迎回来，%1").arg(fullName));
}

void HomePage::refreshStats()
{
    DatabaseManager &db = DatabaseManager::instance();
    m_statsLabel->setText(QStringLiteral("患者 %1 人　·　医生 %2 人　·　科室 %3 个　·　操作记录 %4 条")
                              .arg(db.rowCount(QStringLiteral("Patient")))
                              .arg(db.rowCount(QStringLiteral("Doctor")))
                              .arg(db.rowCount(QStringLiteral("Department")))
                              .arg(db.rowCount(QStringLiteral("History"))));
    m_dbLabel->setText(QStringLiteral("数据库：SQLite（QSQLITE 驱动）　%1")
                           .arg(QDir::toNativeSeparators(db.filePath())));
}

void HomePage::setStatusText(const QString &text)
{
    m_statusLabel->setText(text);
}
