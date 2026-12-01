#include "ui/patientpage.h"

#include "db/databasemanager.h"
#include "db/patientdao.h"
#include "delegate/datedelegate.h"
#include "delegate/departmentdelegate.h"
#include "delegate/sexdelegate.h"
#include "ui/dialogservice.h"
#include "ui/patientdialog.h"

#include <QComboBox>
#include <QDate>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSqlError>
#include <QSqlQuery>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>

namespace {

// 单元格级校验：返回空字符串表示通过
QString validateName(const QVariant &value)
{
    const QString name = value.toString().trimmed();
    if (name.isEmpty())
        return QStringLiteral("姓名不能为空，修改已取消。");
    if (name.size() < 2 || name.size() > 20)
        return QStringLiteral("姓名长度应为 2–20 个字符，修改已取消。");
    return QString();
}

QString validateIdCard(const QVariant &value)
{
    QString message;
    if (!PatientDao::parseIdCard(value.toString(), nullptr, nullptr, &message))
        return QStringLiteral("%1（修改已取消）").arg(message);
    return QString();
}

QString validatePhone(const QVariant &value)
{
    static const QRegularExpression pattern(QStringLiteral("^1[3-9]\\d{9}$"));
    if (!pattern.match(value.toString().trimmed()).hasMatch())
        return QStringLiteral("手机号必须是 11 位数字且以 1 开头，修改已取消。");
    return QString();
}

QString validateHeight(const QVariant &value)
{
    const double height = value.toDouble();
    if (height <= 0.0 || height > 250.0)
        return QStringLiteral("身高应在 0–250 cm 之间，修改已取消。");
    return QString();
}

QString validateWeight(const QVariant &value)
{
    const double weight = value.toDouble();
    if (weight <= 0.0 || weight > 300.0)
        return QStringLiteral("体重应在 0–300 kg 之间，修改已取消。");
    return QString();
}

} // namespace

PatientPage::PatientPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("PageRoot"));
    buildUi();
    configureModel();
    refreshData();
}

void PatientPage::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 14);
    root->setSpacing(10);

    // ---- 顶部操作栏 ----
    auto *toolbarCard = new QFrame(this);
    toolbarCard->setObjectName(QStringLiteral("Card"));
    auto *toolbar = new QHBoxLayout(toolbarCard);
    toolbar->setContentsMargins(14, 10, 14, 10);
    toolbar->setSpacing(8);

    auto *title = new QLabel(QStringLiteral("患者信息"), toolbarCard);
    title->setObjectName(QStringLiteral("SectionTitle"));
    toolbar->addWidget(title);
    toolbar->addSpacing(6);

    m_searchEdit = new QLineEdit(toolbarCard);
    m_searchEdit->setObjectName(QStringLiteral("patientSearchEdit"));
    m_searchEdit->setPlaceholderText(QStringLiteral("姓名 / 患者编号 / 身份证号 / 手机号"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(230);
    toolbar->addWidget(m_searchEdit);

    m_deptCombo = new QComboBox(toolbarCard);
    m_deptCombo->setObjectName(QStringLiteral("patientDeptFilter"));
    m_deptCombo->setMinimumWidth(110);
    toolbar->addWidget(m_deptCombo);

    auto *searchButton = new QPushButton(QStringLiteral("查询"), toolbarCard);
    searchButton->setObjectName(QStringLiteral("Primary"));
    searchButton->setCursor(Qt::PointingHandCursor);
    auto *resetButton = new QPushButton(QStringLiteral("重置"), toolbarCard);
    resetButton->setCursor(Qt::PointingHandCursor);
    toolbar->addWidget(searchButton);
    toolbar->addWidget(resetButton);

    toolbar->addStretch(1);

    auto *addButton = new QPushButton(QStringLiteral("新增"), toolbarCard);
    addButton->setObjectName(QStringLiteral("Primary"));
    addButton->setCursor(Qt::PointingHandCursor);
    m_editButton = new QPushButton(QStringLiteral("修改"), toolbarCard);
    m_editButton->setCursor(Qt::PointingHandCursor);
    m_deleteButton = new QPushButton(QStringLiteral("删除"), toolbarCard);
    m_deleteButton->setObjectName(QStringLiteral("Danger"));
    m_deleteButton->setCursor(Qt::PointingHandCursor);
    auto *refreshButton = new QPushButton(QStringLiteral("刷新"), toolbarCard);
    refreshButton->setCursor(Qt::PointingHandCursor);
    toolbar->addWidget(addButton);
    toolbar->addWidget(m_editButton);
    toolbar->addWidget(m_deleteButton);
    toolbar->addWidget(refreshButton);

    root->addWidget(toolbarCard);

    // ---- 空状态提示 ----
    m_emptyLabel = new QLabel(QStringLiteral("没有符合条件的患者记录"), this);
    m_emptyLabel->setObjectName(QStringLiteral("EmptyState"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setMinimumHeight(30);
    m_emptyLabel->hide();
    root->addWidget(m_emptyLabel);

    // ---- 表格 ----
    m_view = new QTableView(this);
    m_view->setObjectName(QStringLiteral("patientTableView"));
    m_view->setAlternatingRowColors(true);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::SelectedClicked);
    m_view->verticalHeader()->setVisible(false);
    m_view->verticalHeader()->setDefaultSectionSize(30);
    m_view->horizontalHeader()->setStretchLastSection(true);
    m_view->horizontalHeader()->setHighlightSections(false);
    m_view->setSortingEnabled(true);
    root->addWidget(m_view, 1);

    // ---- 底部状态 ----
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

    connect(searchButton, &QPushButton::clicked, this, &PatientPage::triggerSearch);
    connect(m_searchEdit, &QLineEdit::returnPressed, this, &PatientPage::triggerSearch);
    connect(m_searchEdit, &QLineEdit::textEdited, this, [this] {
        if (m_searchEdit->text().isEmpty())
            triggerSearch();
    });
    connect(m_deptCombo, &QComboBox::currentIndexChanged, this, [this] { applyFilter(); });
    connect(resetButton, &QPushButton::clicked, this, &PatientPage::triggerReset);
    connect(refreshButton, &QPushButton::clicked, this, &PatientPage::triggerRefresh);
    connect(addButton, &QPushButton::clicked, this, &PatientPage::addPatient);
    connect(m_editButton, &QPushButton::clicked, this, &PatientPage::editSelectedPatient);
    connect(m_deleteButton, &QPushButton::clicked, this, &PatientPage::deleteSelectedPatient);
    connect(m_view, &QTableView::doubleClicked, this, [this] { editSelectedPatient(); });
}

void PatientPage::configureModel()
{
    m_model = new GenericTableModel(this);

    QVector<GenericTableModel::ColumnSpec> specs = {
        {QStringLiteral("ID"), QStringLiteral("患者编号"), GenericTableModel::ColumnKind::ReadOnly, false, {}},
        {QStringLiteral("NAME"), QStringLiteral("姓名"), GenericTableModel::ColumnKind::Text, true, validateName},
        {QStringLiteral("ID_CARD"), QStringLiteral("身份证号"), GenericTableModel::ColumnKind::Text, true, validateIdCard},
        {QStringLiteral("SEX"), QStringLiteral("性别"), GenericTableModel::ColumnKind::Sex, true, {}},
        {QStringLiteral("DOB"), QStringLiteral("出生日期"), GenericTableModel::ColumnKind::Date, true, {}},
        {QStringLiteral("AGE"), QStringLiteral("年龄"), GenericTableModel::ColumnKind::ReadOnly, false, {}},
        {QStringLiteral("HEIGHT"), QStringLiteral("身高(cm)"), GenericTableModel::ColumnKind::Text, true, validateHeight},
        {QStringLiteral("WEIGHT"), QStringLiteral("体重(kg)"), GenericTableModel::ColumnKind::Text, true, validateWeight},
        {QStringLiteral("MOBILEPHONE"), QStringLiteral("手机号"), GenericTableModel::ColumnKind::Text, true, validatePhone},
        {QStringLiteral("DEPARTMENT_ID"), QStringLiteral("就诊科室"), GenericTableModel::ColumnKind::Department, true, {}},
        {QStringLiteral("CREATEDTIMESTAMP"), QStringLiteral("登记时间"), GenericTableModel::ColumnKind::ReadOnly, false, {}},
    };
    m_model->configure(QStringLiteral("Patient"), specs);
    m_view->setModel(m_model);

    // 自定义代理：性别 → 下拉框；出生日期 → 日历；就诊科室 → 下拉框（数据来自 Department 表）
    m_view->setItemDelegateForColumn(m_model->columnOf(QStringLiteral("SEX")), new SexDelegate(this));
    m_view->setItemDelegateForColumn(m_model->columnOf(QStringLiteral("DOB")), new DateDelegate(this));
    m_view->setItemDelegateForColumn(
        m_model->columnOf(QStringLiteral("DEPARTMENT_ID")),
        new DepartmentDelegate([this] {
            m_model->reloadDepartments();
            return m_model->departments();
        }, this));

    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("ID")), 96);
    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("NAME")), 84);
    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("ID_CARD")), 168);
    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("SEX")), 56);
    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("DOB")), 104);
    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("AGE")), 56);
    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("HEIGHT")), 76);
    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("WEIGHT")), 76);
    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("MOBILEPHONE")), 118);
    m_view->setColumnWidth(m_model->columnOf(QStringLiteral("DEPARTMENT_ID")), 96);

    // 单元格直接编辑出生日期后，同步重算年龄（AGE 是派生列）
    m_model->setCommitHook([this](const QString &field, const QVariant &value, const QString &primaryKey) {
        if (field != QStringLiteral("DOB"))
            return;
        const QDate dob = value.toDate();
        int age = 0;
        QString message;
        if (!PatientDao::ageFromDob(dob, &age, &message)) {
            emit statusMessage(message);
            return;
        }
        QSqlQuery query(DatabaseManager::instance().database());
        query.prepare(QStringLiteral("UPDATE Patient SET AGE = ? WHERE ID = ?"));
        query.addBindValue(age);
        query.addBindValue(primaryKey);
        if (!query.exec())
            emit statusMessage(QStringLiteral("重算年龄失败：%1").arg(query.lastError().text()));
        else
            emit statusMessage(QStringLiteral("已更新患者 %1 的出生日期，年龄自动重算为 %2 岁。")
                                   .arg(primaryKey).arg(age));
        QTimer::singleShot(0, this, [this] { refreshData(); });
    });

    connect(m_model, &GenericTableModel::editRejected, this, [this](const QString &message) {
        m_lastHint = message;
        m_hintLabel->setText(message);
        m_hintLabel->setStyleSheet(QStringLiteral("color:#D32F2F;"));
        emit statusMessage(message);
    });
    connect(m_model, &GenericTableModel::submitFailed, this, [this](const QString &message) {
        m_hintLabel->setText(message);
        m_hintLabel->setStyleSheet(QStringLiteral("color:#D32F2F;"));
        DialogService::warn(this, QStringLiteral("保存失败"), message);
        emit statusMessage(message);
    });
    connect(m_model, &GenericTableModel::modelRefreshed, this, [this] { updateState(); });

    connect(m_view->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            [this] { updateState(); });
    updateState();
}

void PatientPage::reloadDepartmentFilter()
{
    const QString current = m_deptCombo->currentData().toString();
    QSignalBlocker blocker(m_deptCombo);
    m_deptCombo->clear();
    m_deptCombo->addItem(QStringLiteral("全部科室"), QString());
    const auto departments = m_model->departments();
    for (const auto &item : departments)
        m_deptCombo->addItem(item.second, item.first);
    const int pos = m_deptCombo->findData(current);
    m_deptCombo->setCurrentIndex(pos >= 0 ? pos : 0);
}

void PatientPage::activate()
{
    refreshData();
}

void PatientPage::refreshData()
{
    if (m_refreshing)
        return;
    m_refreshing = true;

    m_model->reloadDepartments();
    reloadDepartmentFilter();
    m_model->refresh();
    updateState();

    m_refreshing = false;
    emit dataChanged();
}

void PatientPage::applyFilter()
{
    const QString keyword = m_searchEdit->text().trimmed();
    const QString departmentId = m_deptCombo->currentData().toString();

    QStringList clauses;
    if (!keyword.isEmpty()) {
        clauses << QStringLiteral("(%1 OR %2 OR %3 OR %4)")
                       .arg(GenericTableModel::likeClause(QStringLiteral("NAME"), keyword),
                            GenericTableModel::likeClause(QStringLiteral("ID"), keyword),
                            GenericTableModel::likeClause(QStringLiteral("ID_CARD"), keyword),
                            GenericTableModel::likeClause(QStringLiteral("MOBILEPHONE"), keyword));
    }
    if (!departmentId.isEmpty())
        clauses << QStringLiteral("DEPARTMENT_ID = %1").arg(GenericTableModel::quote(departmentId));

    m_model->setFilterSql(clauses.join(QStringLiteral(" AND ")));
    m_model->refresh();
    updateState();

    if (!keyword.isEmpty() || !departmentId.isEmpty()) {
        QStringList parts;
        if (!keyword.isEmpty())
            parts << QStringLiteral("关键字“%1”").arg(keyword);
        if (!departmentId.isEmpty())
            parts << QStringLiteral("科室“%1”").arg(m_deptCombo->currentText());
        m_lastHint = QStringLiteral("查询条件：%1　·　命中 %2 条")
                         .arg(parts.join(QStringLiteral(" + ")))
                         .arg(m_model->rowCount());
        m_hintLabel->setText(m_lastHint);
        m_hintLabel->setStyleSheet(QStringLiteral("color:#64748B;"));
    } else {
        m_lastHint = QString();
        m_hintLabel->clear();
    }
    emit statusMessage(QStringLiteral("查询完成：%1 条记录").arg(m_model->rowCount()));
    emit dataChanged();
}

void PatientPage::triggerSearch()
{
    applyFilter();
}

void PatientPage::triggerReset()
{
    m_searchEdit->clear();
    m_deptCombo->setCurrentIndex(0);
    applyFilter();
    m_hintLabel->setText(QStringLiteral("已重置查询条件"));
    m_hintLabel->setStyleSheet(QStringLiteral("color:#64748B;"));
    emit statusMessage(QStringLiteral("已重置查询条件，显示全部 %1 条记录").arg(m_model->rowCount()));
}

void PatientPage::triggerRefresh()
{
    refreshData();
    m_hintLabel->setText(QStringLiteral("列表已刷新"));
    m_hintLabel->setStyleSheet(QStringLiteral("color:#64748B;"));
    emit statusMessage(QStringLiteral("列表已刷新，共 %1 条记录").arg(m_model->rowCount()));
}

void PatientPage::triggerAddPatient()
{
    addPatient();
}

void PatientPage::triggerEditPatient()
{
    editSelectedPatient();
}

void PatientPage::triggerDeletePatient()
{
    deleteSelectedPatient();
}

void PatientPage::updateState()
{
    const int rows = m_model->rowCount();
    const bool hasSelection = m_view->selectionModel()
        && m_view->selectionModel()->hasSelection();

    m_countLabel->setText(QStringLiteral("共 %1 条记录").arg(rows));
    m_emptyLabel->setVisible(rows == 0);

    m_editButton->setEnabled(hasSelection);
    m_deleteButton->setEnabled(hasSelection);
}

void PatientPage::setSearchText(const QString &text)
{
    m_searchEdit->setText(text);
}

void PatientPage::selectDepartment(const QString &departmentId)
{
    const int pos = m_deptCombo->findData(departmentId);
    m_deptCombo->setCurrentIndex(pos >= 0 ? pos : 0);
}

QString PatientPage::countText() const
{
    return m_countLabel->text();
}

QString PatientPage::hintText() const
{
    return m_hintLabel->text();
}

int PatientPage::visibleRows() const
{
    return m_model ? m_model->rowCount() : 0;
}

QString PatientPage::patientIdAt(int row) const
{
    if (!m_model || row < 0 || row >= m_model->rowCount())
        return QString();
    return m_model->data(m_model->index(row, m_model->columnOf(QStringLiteral("ID")))).toString();
}

QString PatientPage::selectedPatientId() const
{
    if (!m_view->selectionModel())
        return QString();
    const QModelIndexList rows = m_view->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return QString();
    return patientIdAt(rows.first().row());
}

void PatientPage::selectPatientById(const QString &id)
{
    if (!m_model)
        return;
    const int column = m_model->columnOf(QStringLiteral("ID"));
    for (int row = 0; row < m_model->rowCount(); ++row) {
        if (m_model->data(m_model->index(row, column)).toString() == id) {
            m_view->selectRow(row);
            m_view->scrollTo(m_model->index(row, 0));
            return;
        }
    }
}

void PatientPage::addPatient()
{
    PatientDialog dialog(this, Patient(), true);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const Patient patient = dialog.patient();
    refreshData();
    selectPatientById(patient.id);

    m_lastHint = QStringLiteral("已新增患者 %1（%2），列表已刷新").arg(patient.name, patient.id);
    m_hintLabel->setText(m_lastHint);
    m_hintLabel->setStyleSheet(QStringLiteral("color:#2E7D32;"));
    emit statusMessage(m_lastHint);
    emit dataChanged();
}

void PatientPage::editSelectedPatient()
{
    const QString id = selectedPatientId();
    if (id.isEmpty()) {
        DialogService::info(this, QStringLiteral("修改患者"), QStringLiteral("请先在列表中选择一条患者记录。"));
        return;
    }

    Patient patient;
    QString message;
    if (!PatientDao::load(id, &patient, &message)) {
        DialogService::warn(this, QStringLiteral("读取失败"),
                            message.isEmpty() ? QStringLiteral("患者 %1 不存在，可能已被删除。").arg(id)
                                              : message);
        refreshData();
        return;
    }

    PatientDialog dialog(this, patient, false);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const Patient updated = dialog.patient();
    refreshData();
    selectPatientById(updated.id);

    m_lastHint = QStringLiteral("已保存患者 %1 的修改，列表已刷新").arg(updated.name);
    m_hintLabel->setText(m_lastHint);
    m_hintLabel->setStyleSheet(QStringLiteral("color:#2E7D32;"));
    emit statusMessage(m_lastHint);
    emit dataChanged();
}

void PatientPage::deleteSelectedPatient()
{
    const QString id = selectedPatientId();
    if (id.isEmpty()) {
        DialogService::info(this, QStringLiteral("删除患者"), QStringLiteral("请先在列表中选择一条患者记录。"));
        return;
    }

    const QString name = m_model->data(
        m_model->index(m_view->selectionModel()->selectedRows().first().row(),
                       m_model->columnOf(QStringLiteral("NAME")))).toString();

    const bool confirmed = DialogService::confirm(
        this, QStringLiteral("删除确认"),
        QStringLiteral("确定要删除患者“%1”（%2）吗？\n\n删除后该记录将从数据库中永久移除，"
                       "操作会写入操作记录。").arg(name, id),
        QStringLiteral("删除"), QStringLiteral("取消"), true);
    if (!confirmed)
        return;

    QString message;
    if (!PatientDao::remove(id, &message)) {
        DialogService::warn(this, QStringLiteral("删除失败"), message);
        refreshData();
        return;
    }

    refreshData();
    m_lastHint = message;
    m_hintLabel->setText(message);
    m_hintLabel->setStyleSheet(QStringLiteral("color:#2E7D32;"));
    emit statusMessage(message);
    emit dataChanged();
}
