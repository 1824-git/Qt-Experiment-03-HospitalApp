#include "ui/entitylistpage.h"

#include "db/databasemanager.h"
#include "db/entitydao.h"
#include "db/patientdao.h"
#include "delegate/departmentdelegate.h"
#include "ui/dialogservice.h"

#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSqlQuery>
#include <QTableView>
#include <QVBoxLayout>

namespace {

// 通用记录编辑对话框：字段由 EntitySpec::formFields 描述，
// 真正的写库动作通过 saver 回调交回页面（页面再调用 EntityDao）。
class EntityDialog : public QDialog
{
public:
    using Saver = std::function<QString(const QString &id, const QVariantMap &values)>;

    EntityDialog(QWidget *parent,
                 const EntitySpec &spec,
                 const QString &id,
                 const QVariantMap &initial,
                 bool isNew,
                 Saver saver)
        : QDialog(parent)
        , m_spec(spec)
        , m_id(id)
        , m_saver(std::move(saver))
        , m_isNew(isNew)
    {
        setWindowTitle(QStringLiteral("%1%2").arg(isNew ? QStringLiteral("新增") : QStringLiteral("修改"),
                                                 spec.title));
        setObjectName(QStringLiteral("entityDialog"));
        setModal(true);
        setMinimumWidth(430);

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(22, 18, 22, 16);
        root->setSpacing(12);

        auto *header = new QLabel(windowTitle(), this);
        header->setObjectName(QStringLiteral("SectionTitle"));
        root->addWidget(header);

        auto *card = new QFrame(this);
        card->setObjectName(QStringLiteral("Card"));
        root->addWidget(card);

        auto *form = new QFormLayout(card);
        form->setContentsMargins(18, 16, 18, 16);
        form->setHorizontalSpacing(14);
        form->setVerticalSpacing(10);
        form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

        for (const EntitySpec::FormField &field : m_spec.formFields) {
            const QVariant value = initial.value(field.field);
            if (field.field == spec.idField) {
                auto *edit = new QLineEdit(id, card);
                edit->setReadOnly(true);
                m_widgets.insert(field.field, edit);
                form->addRow(field.label, edit);
                continue;
            }

            switch (field.kind) {
            case GenericTableModel::ColumnKind::Department: {
                auto *combo = new QComboBox(card);
                const auto departments = PatientDao::departmentMap();
                QStringList ids = departments.keys();
                ids.sort();
                for (const QString &deptId : ids)
                    combo->addItem(departments.value(deptId), deptId);
                if (!value.toString().isEmpty())
                    combo->setCurrentIndex(qMax(0, combo->findData(value.toString())));
                m_widgets.insert(field.field, combo);
                form->addRow(field.label + (field.required ? QStringLiteral(" *") : QString()),
                             combo);
                break;
            }
            case GenericTableModel::ColumnKind::Sex: {
                auto *combo = new QComboBox(card);
                combo->addItem(QStringLiteral("男"), 1);
                combo->addItem(QStringLiteral("女"), 0);
                if (value.isValid())
                    combo->setCurrentIndex(qMax(0, combo->findData(value.toInt())));
                m_widgets.insert(field.field, combo);
                form->addRow(field.label, combo);
                break;
            }
            case GenericTableModel::ColumnKind::Date: {
                auto *edit = new QDateEdit(card);
                edit->setCalendarPopup(true);
                edit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
                edit->setDate(value.toDate().isValid() ? value.toDate() : QDate(1990, 1, 1));
                m_widgets.insert(field.field, edit);
                form->addRow(field.label, edit);
                break;
            }
            default: {
                auto *edit = new QLineEdit(card);
                edit->setText(value.toString());
                edit->setPlaceholderText(field.placeholder);
                if (field.maxLength > 0)
                    edit->setMaxLength(field.maxLength);
                m_widgets.insert(field.field, edit);
                form->addRow(field.label + (field.required ? QStringLiteral(" *") : QString()),
                             edit);
                break;
            }
            }
        }

        auto *hint = new QLabel(QStringLiteral("带 * 为必填项；修改后点击“保存”立即写入数据库。"), this);
        hint->setObjectName(QStringLiteral("HintText"));
        root->addWidget(hint);

        m_feedback = new QLabel(this);
        m_feedback->setObjectName(QStringLiteral("entityDialogFeedback"));
        m_feedback->setWordWrap(true);
        m_feedback->setMinimumHeight(32);
        root->addWidget(m_feedback);

        auto *buttons = new QHBoxLayout;
        buttons->addStretch(1);
        auto *cancel = new QPushButton(QStringLiteral("取消"), this);
        auto *save = new QPushButton(QStringLiteral("保 存"), this);
        save->setObjectName(QStringLiteral("Primary"));
        save->setDefault(true);
        save->setMinimumWidth(96);
        buttons->addWidget(cancel);
        buttons->addWidget(save);
        root->addLayout(buttons);

        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
        connect(save, &QPushButton::clicked, this, &EntityDialog::submit);

        if (isNew) {
            // 为工号这类业务编号预填下一个可用值
            for (const EntitySpec::FormField &field : m_spec.formFields) {
                if (field.autoPrefix.isEmpty())
                    continue;
                if (auto *edit = qobject_cast<QLineEdit *>(m_widgets.value(field.field)))
                    if (edit->text().isEmpty())
                        edit->setText(EntityDao::nextId(m_spec.table, field.field,
                                                        field.autoPrefix, field.autoWidth));
            }
        }
    }

    QString feedback() const { return m_feedback->text(); }
    void submit();

private:
    QVariantMap collect() const
    {
        QVariantMap values;
        for (const EntitySpec::FormField &field : m_spec.formFields) {
            QWidget *widget = m_widgets.value(field.field);
            if (!widget || field.field == m_spec.idField)
                continue;
            if (auto *combo = qobject_cast<QComboBox *>(widget))
                values.insert(field.field, combo->currentData());
            else if (auto *dateEdit = qobject_cast<QDateEdit *>(widget))
                values.insert(field.field, dateEdit->date().toString(Qt::ISODate));
            else if (auto *edit = qobject_cast<QLineEdit *>(widget))
                values.insert(field.field, edit->text().trimmed());
        }
        return values;
    }

    void showFeedback(const QString &text, bool error)
    {
        m_feedback->setText(text);
        m_feedback->setStyleSheet(error ? QStringLiteral("color:#D32F2F;")
                                        : QStringLiteral("color:#2E7D32;"));
    }

    void focusField(const QString &field)
    {
        if (QWidget *widget = m_widgets.value(field))
            widget->setFocus();
    }

    EntitySpec m_spec;
    QString m_id;
    Saver m_saver;
    bool m_isNew = false;
    QHash<QString, QWidget *> m_widgets;
    QLabel *m_feedback = nullptr;
};

void EntityDialog::submit()
{
    const QVariantMap values = collect();

    for (const EntitySpec::FormField &field : m_spec.formFields) {
        if (field.field == m_spec.idField)
            continue;
        const QVariant value = values.value(field.field);
        const QString text = value.toString().trimmed();

        if (field.required && text.isEmpty()) {
            showFeedback(QStringLiteral("“%1”不能为空。").arg(field.label), true);
            focusField(field.field);
            return;
        }
        if (!field.pattern.isEmpty() && !text.isEmpty()) {
            const QRegularExpression pattern(field.pattern);
            if (!pattern.match(text).hasMatch()) {
                showFeedback(field.patternHint.isEmpty()
                                 ? QStringLiteral("“%1”格式不正确。").arg(field.label)
                                 : field.patternHint,
                             true);
                focusField(field.field);
                return;
            }
        }
    }

    const QString error = m_saver(m_id, values);
    if (!error.isEmpty()) {
        showFeedback(error, true);
        return;
    }

    showFeedback(QStringLiteral("已保存。"), false);
    QDialog::accept();
}

} // namespace

EntitySpec EntityListPage::doctorSpec()
{
    EntitySpec spec;
    spec.title = QStringLiteral("医生信息");
    spec.subtitle = QStringLiteral("医生档案：工号、姓名、所属科室与职称");
    spec.table = QStringLiteral("Doctor");
    spec.idPrefix = QStringLiteral("D");
    spec.idWidth = 3;
    spec.searchPlaceholder = QStringLiteral("工号 / 姓名 / 职称");
    spec.searchFields = {QStringLiteral("ID"), QStringLiteral("EMPLOYEE_NO"),
                         QStringLiteral("NAME"), QStringLiteral("TITLE")};
    spec.columns = {
        {QStringLiteral("ID"), QStringLiteral("医生编号"), GenericTableModel::ColumnKind::ReadOnly, false, {}},
        {QStringLiteral("EMPLOYEE_NO"), QStringLiteral("工号"), GenericTableModel::ColumnKind::Text, true, {}},
        {QStringLiteral("NAME"), QStringLiteral("姓名"), GenericTableModel::ColumnKind::Text, true, {}},
        {QStringLiteral("DEPARTMENT_ID"), QStringLiteral("所属科室"), GenericTableModel::ColumnKind::Department, true, {}},
        {QStringLiteral("TITLE"), QStringLiteral("职称"), GenericTableModel::ColumnKind::Text, true, {}},
        {QStringLiteral("PHONE"), QStringLiteral("手机号"), GenericTableModel::ColumnKind::Text, true, {}},
        {QStringLiteral("CREATEDTIMESTAMP"), QStringLiteral("录入时间"), GenericTableModel::ColumnKind::ReadOnly, false, {}},
    };
    spec.formFields = {
        {QStringLiteral("ID"), QStringLiteral("医生编号"), GenericTableModel::ColumnKind::ReadOnly, false, {}, 0, {}, {}, {}, 3},
        {QStringLiteral("EMPLOYEE_NO"), QStringLiteral("工号"), GenericTableModel::ColumnKind::Text, true,
         QStringLiteral("如 EMP005"), 16, QStringLiteral("^[A-Za-z0-9]{2,16}$"),
         QStringLiteral("工号只能是 2–16 位字母或数字。"), QStringLiteral("EMP"), 3},
        {QStringLiteral("NAME"), QStringLiteral("姓名"), GenericTableModel::ColumnKind::Text, true,
         QStringLiteral("如 陈晓明"), 20, QString(), QString()},
        {QStringLiteral("DEPARTMENT_ID"), QStringLiteral("所属科室"), GenericTableModel::ColumnKind::Department, true},
        {QStringLiteral("TITLE"), QStringLiteral("职称"), GenericTableModel::ColumnKind::Text, false,
         QStringLiteral("如 主治医师"), 20, QString(), QString()},
        {QStringLiteral("PHONE"), QStringLiteral("手机号"), GenericTableModel::ColumnKind::Text, false,
         QStringLiteral("11 位手机号"), 11, QStringLiteral("^1[3-9]\\d{9}$"),
         QStringLiteral("手机号必须是 11 位数字且以 1 开头。")},
    };
    return spec;
}

EntitySpec EntityListPage::departmentSpec()
{
    EntitySpec spec;
    spec.title = QStringLiteral("科室信息");
    spec.subtitle = QStringLiteral("科室档案：名称、位置与联系电话");
    spec.table = QStringLiteral("Department");
    spec.idPrefix = QStringLiteral("DEP");
    spec.idWidth = 2;
    spec.searchPlaceholder = QStringLiteral("科室名称 / 位置");
    spec.searchFields = {QStringLiteral("ID"), QStringLiteral("NAME"), QStringLiteral("LOCATION")};
    spec.columns = {
        {QStringLiteral("ID"), QStringLiteral("科室编号"), GenericTableModel::ColumnKind::ReadOnly, false, {}},
        {QStringLiteral("NAME"), QStringLiteral("科室名称"), GenericTableModel::ColumnKind::Text, true, {}},
        {QStringLiteral("LOCATION"), QStringLiteral("所在位置"), GenericTableModel::ColumnKind::Text, true, {}},
        {QStringLiteral("PHONE"), QStringLiteral("联系电话"), GenericTableModel::ColumnKind::Text, true, {}},
    };
    spec.formFields = {
        {QStringLiteral("ID"), QStringLiteral("科室编号"), GenericTableModel::ColumnKind::ReadOnly, false, {}, 0, {}, {}, {}, 2},
        {QStringLiteral("NAME"), QStringLiteral("科室名称"), GenericTableModel::ColumnKind::Text, true,
         QStringLiteral("如 内科"), 20, QString(), QString()},
        {QStringLiteral("LOCATION"), QStringLiteral("所在位置"), GenericTableModel::ColumnKind::Text, false,
         QStringLiteral("如 门诊楼 2 层 201"), 40, QString(), QString()},
        {QStringLiteral("PHONE"), QStringLiteral("联系电话"), GenericTableModel::ColumnKind::Text, false,
         QStringLiteral("如 0769-22861001"), 20, QString(), QString()},
    };
    return spec;
}

EntityListPage::EntityListPage(EntitySpec spec, QWidget *parent)
    : QWidget(parent)
    , m_spec(std::move(spec))
{
    setObjectName(QStringLiteral("PageRoot"));
    buildUi();
    configureModel();
    refreshData();
}

void EntityListPage::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 14);
    root->setSpacing(10);

    auto *toolbarCard = new QFrame(this);
    toolbarCard->setObjectName(QStringLiteral("Card"));
    auto *toolbar = new QHBoxLayout(toolbarCard);
    toolbar->setContentsMargins(14, 10, 14, 10);
    toolbar->setSpacing(8);

    auto *title = new QLabel(m_spec.title, toolbarCard);
    title->setObjectName(QStringLiteral("SectionTitle"));
    toolbar->addWidget(title);
    toolbar->addSpacing(6);

    m_searchEdit = new QLineEdit(toolbarCard);
    m_searchEdit->setObjectName(QStringLiteral("entitySearchEdit"));
    m_searchEdit->setPlaceholderText(m_spec.searchPlaceholder);
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(220);
    toolbar->addWidget(m_searchEdit);

    auto *searchButton = new QPushButton(QStringLiteral("查询"), toolbarCard);
    searchButton->setObjectName(QStringLiteral("Primary"));
    auto *resetButton = new QPushButton(QStringLiteral("重置"), toolbarCard);
    toolbar->addWidget(searchButton);
    toolbar->addWidget(resetButton);

    toolbar->addStretch(1);

    auto *addButton = new QPushButton(QStringLiteral("新增"), toolbarCard);
    addButton->setObjectName(QStringLiteral("Primary"));
    m_editButton = new QPushButton(QStringLiteral("修改"), toolbarCard);
    m_deleteButton = new QPushButton(QStringLiteral("删除"), toolbarCard);
    m_deleteButton->setObjectName(QStringLiteral("Danger"));
    auto *refreshButton = new QPushButton(QStringLiteral("刷新"), toolbarCard);
    toolbar->addWidget(addButton);
    toolbar->addWidget(m_editButton);
    toolbar->addWidget(m_deleteButton);
    toolbar->addWidget(refreshButton);

    root->addWidget(toolbarCard);

    auto *subtitle = new QLabel(m_spec.subtitle, this);
    subtitle->setObjectName(QStringLiteral("HintText"));
    root->addWidget(subtitle);

    m_emptyLabel = new QLabel(QStringLiteral("没有符合条件的记录"), this);
    m_emptyLabel->setObjectName(QStringLiteral("EmptyState"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setMinimumHeight(28);
    m_emptyLabel->hide();
    root->addWidget(m_emptyLabel);

    m_view = new QTableView(this);
    m_view->setObjectName(QStringLiteral("entityTableView"));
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

    connect(m_searchEdit, &QLineEdit::returnPressed, this,
            [this] { searchBy(m_searchEdit->text()); });
    connect(searchButton, &QPushButton::clicked, this, [this] { searchBy(m_searchEdit->text()); });
    connect(resetButton, &QPushButton::clicked, this, &EntityListPage::clearSearch);
    connect(refreshButton, &QPushButton::clicked, this, [this] {
        refreshData();
        m_hintLabel->setText(QStringLiteral("列表已刷新"));
        emit statusMessage(QStringLiteral("%1列表已刷新").arg(m_spec.title));
    });
    connect(addButton, &QPushButton::clicked, this, &EntityListPage::addRecord);
    connect(m_editButton, &QPushButton::clicked, this, &EntityListPage::editSelectedRecord);
    connect(m_deleteButton, &QPushButton::clicked, this, &EntityListPage::deleteSelectedRecord);
    connect(m_view, &QTableView::doubleClicked, this, &EntityListPage::editSelectedRecord);
}

void EntityListPage::configureModel()
{
    m_model = new GenericTableModel(this);
    m_model->configure(m_spec.table, m_spec.columns);
    m_view->setModel(m_model);

    const int deptColumn = m_model->columnOf(QStringLiteral("DEPARTMENT_ID"));
    if (deptColumn >= 0) {
        m_view->setItemDelegateForColumn(
            deptColumn, new DepartmentDelegate([this] {
                m_model->reloadDepartments();
                return m_model->departments();
            }, this));
    }

    for (int i = 0; i < m_spec.columns.size(); ++i) {
        if (m_spec.columns.at(i).kind == GenericTableModel::ColumnKind::ReadOnly)
            m_view->setColumnWidth(i, 96);
        else if (m_spec.columns.at(i).kind == GenericTableModel::ColumnKind::Department)
            m_view->setColumnWidth(i, 110);
        else
            m_view->setColumnWidth(i, 150);
    }
    m_view->setColumnWidth(0, 96);

    connect(m_model, &GenericTableModel::editRejected, this, [this](const QString &message) {
        m_hintLabel->setText(message);
        m_hintLabel->setStyleSheet(QStringLiteral("color:#D32F2F;"));
        emit statusMessage(message);
    });
    connect(m_model, &GenericTableModel::submitFailed, this, [this](const QString &message) {
        m_hintLabel->setText(message);
        DialogService::warn(this, QStringLiteral("保存失败"), message);
        emit statusMessage(message);
    });
    connect(m_model, &GenericTableModel::modelRefreshed, this, [this] { updateState(); });
    connect(m_view->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            [this] { updateState(); });
    updateState();
}

void EntityListPage::activate()
{
    refreshData();
}

void EntityListPage::refreshData()
{
    m_model->reloadDepartments();
    m_model->refresh();
    updateState();
    emit dataChanged();
}

void EntityListPage::searchBy(const QString &keyword)
{
    const QString trimmed = keyword.trimmed();
    if (trimmed.isEmpty()) {
        m_model->setFilterSql(QString());
        m_hintLabel->clear();
    } else {
        QStringList clauses;
        for (const QString &field : m_spec.searchFields)
            clauses << GenericTableModel::likeClause(field, trimmed);
        m_model->setFilterSql(clauses.join(QStringLiteral(" OR ")));
        m_hintLabel->setText(QStringLiteral("查询条件：关键字“%1”　·　命中 %2 条")
                                 .arg(trimmed)
                                 .arg(m_model->rowCount()));
        m_hintLabel->setStyleSheet(QStringLiteral("color:#64748B;"));
    }
    m_model->refresh();
    updateState();
    emit statusMessage(QStringLiteral("查询完成：%1 条记录").arg(m_model->rowCount()));
}

void EntityListPage::clearSearch()
{
    m_searchEdit->clear();
    searchBy(QString());
    m_hintLabel->setText(QStringLiteral("已重置查询条件"));
}

void EntityListPage::selectRowById(const QString &id)
{
    const int idColumn = m_model->columnOf(m_spec.idField);
    for (int row = 0; row < m_model->rowCount(); ++row) {
        if (m_model->data(m_model->index(row, idColumn)).toString() == id) {
            m_view->selectRow(row);
            m_view->scrollTo(m_model->index(row, 0));
            return;
        }
    }
}

void EntityListPage::triggerAdd()
{
    addRecord();
}

void EntityListPage::triggerEdit()
{
    editSelectedRecord();
}

void EntityListPage::triggerDelete()
{
    deleteSelectedRecord();
}

QString EntityListPage::countText() const
{
    return m_countLabel->text();
}

QString EntityListPage::hintText() const
{
    return m_hintLabel->text();
}

void EntityListPage::updateState()
{
    const int rows = m_model->rowCount();
    m_countLabel->setText(QStringLiteral("共 %1 条记录").arg(rows));
    m_emptyLabel->setVisible(rows == 0);

    const bool hasSelection = m_view->selectionModel()
        && m_view->selectionModel()->hasSelection();
    m_editButton->setEnabled(hasSelection);
    m_deleteButton->setEnabled(hasSelection);
}

QString EntityListPage::selectedId() const
{
    if (!m_view->selectionModel())
        return QString();
    const QModelIndexList rows = m_view->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return QString();
    return m_model->data(m_model->index(rows.first().row(), m_model->columnOf(m_spec.idField)))
        .toString();
}

QString EntityListPage::displayNameFor(const QString &id) const
{
    const int column = m_model->columnOf(QStringLiteral("NAME"));
    if (column < 0)
        return id;
    for (int row = 0; row < m_model->rowCount(); ++row) {
        if (m_model->data(m_model->index(row, m_model->columnOf(m_spec.idField))).toString() == id)
            return m_model->data(m_model->index(row, column)).toString();
    }
    return id;
}

QString EntityListPage::recordSummary(const QString &id) const
{
    return QStringLiteral("%1（%2）").arg(displayNameFor(id), id);
}

bool EntityListPage::saveRecord(const QString &id, const QVariantMap &values, bool isNew,
                                QString *message)
{
    if (!DatabaseManager::instance().isOpen()) {
        if (message)
            *message = QStringLiteral("数据库未连接，无法保存。");
        return false;
    }

    // 唯一性预检查，给出比数据库约束更友好的提示
    for (const QString &field : {QStringLiteral("NAME"), QStringLiteral("EMPLOYEE_NO")}) {
        const int column = m_model->columnOf(field);
        if (column < 0 || !values.contains(field))
            continue;
        const QVariant value = values.value(field);
        const bool duplicate = isNew
            ? EntityDao::valueExists(m_spec.table, field, value)
            : EntityDao::valueExists(m_spec.table, field, value, QVariant(id), m_spec.idField);
        if (duplicate) {
            if (message)
                *message = QStringLiteral("“%1”已被使用，请更换。").arg(value.toString());
            return false;
        }
    }

    bool ok = false;
    QString detail;
    if (isNew) {
        QVariantMap all = values;
        all.insert(m_spec.idField, id);
        ok = EntityDao::insert(m_spec.table, all, &detail);
    } else {
        ok = EntityDao::update(m_spec.table, m_spec.idField, id, values, &detail);
    }

    if (!ok) {
        if (message)
            *message = detail;
        return false;
    }

    DatabaseManager::instance().logEvent(
        QString(), QString(),
        isNew ? QStringLiteral("INSERT") : QStringLiteral("UPDATE"),
        QStringLiteral("%1%2 %3")
            .arg(isNew ? QStringLiteral("新增") : QStringLiteral("修改"), m_spec.title,
                 recordSummary(id)));

    if (message)
        *message = isNew ? QStringLiteral("已新增%1记录 %2。").arg(m_spec.title, recordSummary(id))
                         : QStringLiteral("已保存%1记录 %2 的修改。").arg(m_spec.title, recordSummary(id));

    // 写库成功后立即刷新模型，保证 TableView 与数据库一致
    m_model->refresh();
    updateState();
    emit dataChanged();
    return true;
}

bool EntityListPage::removeRecord(const QString &id, QString *message)
{
    if (!DatabaseManager::instance().isOpen()) {
        if (message)
            *message = QStringLiteral("数据库未连接，无法删除。");
        return false;
    }
    const QString summary = recordSummary(id);
    QString detail;
    if (!EntityDao::remove(m_spec.table, m_spec.idField, id, &detail)) {
        if (message)
            *message = detail;
        return false;
    }
    DatabaseManager::instance().logEvent(QString(), QString(), QStringLiteral("DELETE"),
                                         QStringLiteral("删除%1 %2").arg(m_spec.title, summary));
    if (message)
        *message = QStringLiteral("已删除%1记录 %2。").arg(m_spec.title, summary);

    m_model->refresh();
    updateState();
    emit dataChanged();
    return true;
}

void EntityListPage::addRecord()
{
    const QString id = EntityDao::nextId(m_spec.table, m_spec.idField, m_spec.idPrefix, m_spec.idWidth);
    EntityDialog dialog(this, m_spec, id, QVariantMap(), true,
                        [this](const QString &recordId, const QVariantMap &values) -> QString {
                            QString message;
                            if (!saveRecord(recordId, values, true, &message))
                                return message;
                            return QString();
                        });

    if (dialog.exec() != QDialog::Accepted)
        return;

    refreshData();
    m_hintLabel->setText(QStringLiteral("已新增%1记录").arg(m_spec.title));
    m_hintLabel->setStyleSheet(QStringLiteral("color:#2E7D32;"));
    emit statusMessage(QStringLiteral("已新增%1记录，列表已刷新").arg(m_spec.title));
}

void EntityListPage::editSelectedRecord()
{
    const QString id = selectedId();
    if (id.isEmpty()) {
        DialogService::info(this, QStringLiteral("修改%1").arg(m_spec.title),
                            QStringLiteral("请先在列表中选择一条记录。"));
        return;
    }

    // 取当前行数据作为初始值
    QVariantMap initial;
    const QModelIndexList rows = m_view->selectionModel()->selectedRows();
    const int row = rows.first().row();
    for (const EntitySpec::FormField &field : m_spec.formFields) {
        const int column = m_model->columnOf(field.field);
        if (column >= 0)
            initial.insert(field.field,
                           m_model->data(m_model->index(row, column), Qt::EditRole));
    }
    initial.insert(m_spec.idField, id);

    EntityDialog dialog(this, m_spec, id, initial, false,
                        [this, id](const QString &recordId, const QVariantMap &values) -> QString {
                            QString message;
                            if (!saveRecord(recordId, values, false, &message))
                                return message;
                            return QString();
                        });

    if (dialog.exec() != QDialog::Accepted)
        return;

    refreshData();
    m_hintLabel->setText(QStringLiteral("已保存%1记录 %2 的修改，列表已刷新")
                             .arg(m_spec.title, recordSummary(id)));
    m_hintLabel->setStyleSheet(QStringLiteral("color:#2E7D32;"));
    emit statusMessage(m_hintLabel->text());
}

void EntityListPage::deleteSelectedRecord()
{
    const QString id = selectedId();
    if (id.isEmpty()) {
        DialogService::info(this, QStringLiteral("删除%1").arg(m_spec.title),
                            QStringLiteral("请先在列表中选择一条记录。"));
        return;
    }

    const QString summary = recordSummary(id);
    const bool confirmed = DialogService::confirm(
        this, QStringLiteral("删除确认"),
        QStringLiteral("确定要删除%1“%2”吗？\n\n若该记录被其他表引用（外键约束），"
                       "删除会被数据库拒绝并给出提示。").arg(m_spec.title, summary),
        QStringLiteral("删除"), QStringLiteral("取消"), true);
    if (!confirmed)
        return;

    QString message;
    if (!removeRecord(id, &message)) {
        m_hintLabel->setText(message);
        m_hintLabel->setStyleSheet(QStringLiteral("color:#D32F2F;"));
        DialogService::warn(this, QStringLiteral("删除失败"), message);
        emit statusMessage(message);
        refreshData();
        return;
    }

    refreshData();
    m_hintLabel->setText(message);
    m_hintLabel->setStyleSheet(QStringLiteral("color:#2E7D32;"));
    emit statusMessage(message);
}
