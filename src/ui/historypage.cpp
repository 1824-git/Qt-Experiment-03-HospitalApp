#include "ui/historypage.h"

#include "db/databasemanager.h"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSqlQuery>
#include <QTableView>
#include <QVBoxLayout>

HistoryPage::HistoryPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("PageRoot"));
    buildUi();
    configureModel();
    refreshData();
}

void HistoryPage::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 14);
    root->setSpacing(10);

    auto *toolbarCard = new QFrame(this);
    toolbarCard->setObjectName(QStringLiteral("Card"));
    auto *toolbar = new QHBoxLayout(toolbarCard);
    toolbar->setContentsMargins(14, 10, 14, 10);
    toolbar->setSpacing(8);

    auto *title = new QLabel(QStringLiteral("操作记录"), toolbarCard);
    title->setObjectName(QStringLiteral("SectionTitle"));
    toolbar->addWidget(title);
    toolbar->addSpacing(6);

    m_searchEdit = new QLineEdit(toolbarCard);
    m_searchEdit->setObjectName(QStringLiteral("historySearchEdit"));
    m_searchEdit->setPlaceholderText(QStringLiteral("用户名 / 操作详情"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(220);
    toolbar->addWidget(m_searchEdit);

    m_eventCombo = new QComboBox(toolbarCard);
    m_eventCombo->setObjectName(QStringLiteral("historyEventFilter"));
    m_eventCombo->addItem(QStringLiteral("全部事件"), QString());
    m_eventCombo->addItem(QStringLiteral("登录成功"), QStringLiteral("LOGIN"));
    m_eventCombo->addItem(QStringLiteral("登录失败"), QStringLiteral("LOGIN_FAIL"));
    m_eventCombo->addItem(QStringLiteral("退出登录"), QStringLiteral("LOGOUT"));
    m_eventCombo->addItem(QStringLiteral("新增"), QStringLiteral("INSERT"));
    m_eventCombo->addItem(QStringLiteral("修改"), QStringLiteral("UPDATE"));
    m_eventCombo->addItem(QStringLiteral("删除"), QStringLiteral("DELETE"));
    toolbar->addWidget(m_eventCombo);

    auto *searchButton = new QPushButton(QStringLiteral("查询"), toolbarCard);
    searchButton->setObjectName(QStringLiteral("Primary"));
    auto *resetButton = new QPushButton(QStringLiteral("重置"), toolbarCard);
    auto *refreshButton = new QPushButton(QStringLiteral("刷新"), toolbarCard);
    toolbar->addWidget(searchButton);
    toolbar->addWidget(resetButton);
    toolbar->addStretch(1);
    toolbar->addWidget(refreshButton);

    root->addWidget(toolbarCard);

    auto *subtitle = new QLabel(
        QStringLiteral("所有登录、新增、修改、删除操作都会写入 History 表，关闭程序后依然保留。"), this);
    subtitle->setObjectName(QStringLiteral("HintText"));
    root->addWidget(subtitle);

    m_view = new QTableView(this);
    m_view->setObjectName(QStringLiteral("historyTableView"));
    m_view->setAlternatingRowColors(true);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->verticalHeader()->setVisible(false);
    m_view->verticalHeader()->setDefaultSectionSize(28);
    m_view->horizontalHeader()->setStretchLastSection(true);
    m_view->horizontalHeader()->setHighlightSections(false);
    m_view->setSortingEnabled(true);
    root->addWidget(m_view, 1);

    auto *footer = new QHBoxLayout;
    footer->setContentsMargins(4, 0, 4, 0);
    m_countLabel = new QLabel(this);
    m_countLabel->setObjectName(QStringLiteral("CountLabel"));
    m_hintLabel = new QLabel(this);
    m_hintLabel->setObjectName(QStringLiteral("HintText"));
    footer->addWidget(m_countLabel);
    footer->addStretch(1);
    footer->addWidget(m_hintLabel);
    root->addLayout(footer);

    connect(searchButton, &QPushButton::clicked, this, [this] { searchBy(m_searchEdit->text()); });
    connect(m_searchEdit, &QLineEdit::returnPressed, this, [this] { searchBy(m_searchEdit->text()); });
    connect(m_eventCombo, &QComboBox::currentIndexChanged, this, [this] { applyFilter(); });
    connect(resetButton, &QPushButton::clicked, this, [this] {
        m_searchEdit->clear();
        m_eventCombo->setCurrentIndex(0);
        applyFilter();
        m_hintLabel->setText(QStringLiteral("已重置查询条件"));
        emit statusMessage(QStringLiteral("已重置查询条件"));
    });
    connect(refreshButton, &QPushButton::clicked, this, [this] {
        refreshData();
        emit statusMessage(QStringLiteral("操作记录已刷新"));
    });
}

void HistoryPage::configureModel()
{
    m_model = new GenericTableModel(this);
    m_model->configure(
        QStringLiteral("History"),
        {{QStringLiteral("ID"), QStringLiteral("序号"), GenericTableModel::ColumnKind::ReadOnly, false, {}},
         {QStringLiteral("USER_ID"), QStringLiteral("用户编号"), GenericTableModel::ColumnKind::ReadOnly, false, {}},
         {QStringLiteral("USERNAME"), QStringLiteral("用户名"), GenericTableModel::ColumnKind::ReadOnly, false, {}},
         {QStringLiteral("EVENT"), QStringLiteral("事件"), GenericTableModel::ColumnKind::ReadOnly, false, {}},
         {QStringLiteral("DETAIL"), QStringLiteral("操作详情"), GenericTableModel::ColumnKind::ReadOnly, false, {}},
         {QStringLiteral("TIMESTAMP"), QStringLiteral("时间"), GenericTableModel::ColumnKind::ReadOnly, false, {}}});
    m_view->setModel(m_model);

    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("ID")), 60);
    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("USERNAME")), 100);
    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("EVENT")), 100);
    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("DETAIL")), 420);

    connect(m_model, &GenericTableModel::modelRefreshed, this, [this] {
        m_countLabel->setText(QStringLiteral("共 %1 条记录").arg(m_model->rowCount()));
    });
}

void HistoryPage::refreshData()
{
    m_model->setSort(m_model->columnOf(QStringLiteral("ID")), Qt::DescendingOrder);
    m_model->refresh();
    m_countLabel->setText(QStringLiteral("共 %1 条记录").arg(m_model->rowCount()));
    emit dataChanged();
}

void HistoryPage::activate()
{
    refreshData();
}

void HistoryPage::searchBy(const QString &keyword)
{
    m_searchEdit->setText(keyword);
    applyFilter();
}

void HistoryPage::selectEventType(const QString &event)
{
    const int pos = m_eventCombo->findData(event);
    m_eventCombo->setCurrentIndex(pos >= 0 ? pos : 0);
}

void HistoryPage::applyFilter()
{
    const QString keyword = m_searchEdit->text().trimmed();
    const QString event = m_eventCombo->currentData().toString();

    QStringList clauses;
    if (!keyword.isEmpty()) {
        clauses << QStringLiteral("(%1 OR %2)")
                       .arg(GenericTableModel::likeClause(QStringLiteral("USERNAME"), keyword),
                            GenericTableModel::likeClause(QStringLiteral("DETAIL"), keyword));
    }
    if (!event.isEmpty())
        clauses << QStringLiteral("EVENT = %1").arg(GenericTableModel::quote(event));

    m_model->setFilterSql(clauses.join(QStringLiteral(" AND ")));
    refreshData();

    if (clauses.isEmpty())
        m_hintLabel->clear();
    else
        m_hintLabel->setText(QStringLiteral("命中 %1 条记录").arg(m_model->rowCount()));
    emit statusMessage(QStringLiteral("操作记录查询完成：%1 条").arg(m_model->rowCount()));
}

QString HistoryPage::countText() const
{
    return m_countLabel->text();
}
