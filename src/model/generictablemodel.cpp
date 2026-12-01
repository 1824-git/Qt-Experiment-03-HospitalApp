#include "model/generictablemodel.h"

#include "db/databasemanager.h"
#include "db/patientdao.h"

#include <QDate>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QTimer>

#include <algorithm>

GenericTableModel::GenericTableModel(QObject *parent)
    : QSqlTableModel(parent, DatabaseManager::instance().connection())
{
    setEditStrategy(QSqlTableModel::OnManualSubmit);
}

void GenericTableModel::configure(const QString &tableName, const QVector<ColumnSpec> &specs)
{
    setTable(tableName);

    // QSqlTableModel::select() 的列顺序由数据库表结构决定，
    // 因此这里按字段名把调用方给的 spec 重排成“数据库列顺序”，避免表头/代理错位。
    const QSqlRecord rec = record();
    QVector<ColumnSpec> ordered;
    ordered.reserve(rec.count());
    for (int i = 0; i < rec.count(); ++i) {
        const QString field = rec.fieldName(i);
        bool found = false;
        for (const ColumnSpec &spec : specs) {
            if (spec.field.compare(field, Qt::CaseInsensitive) == 0) {
                ordered.append(spec);
                found = true;
                break;
            }
        }
        if (!found) {
            ColumnSpec fallback;
            fallback.field = field;
            fallback.header = field;
            fallback.kind = ColumnKind::ReadOnly;
            fallback.editable = false;
            ordered.append(fallback);
        }
    }
    m_specs = ordered;

    for (int i = 0; i < m_specs.size(); ++i) {
        setHeaderData(i, Qt::Horizontal, m_specs.at(i).header);
    }
    reloadDepartments();
    select();
}

void GenericTableModel::reloadDepartments()
{
    m_departmentNames = PatientDao::departmentMap();
}

QString GenericTableModel::departmentName(const QString &departmentId) const
{
    if (departmentId.isEmpty())
        return QStringLiteral("未分配");
    return m_departmentNames.value(departmentId, departmentId);
}

QVector<QPair<QString, QString>> GenericTableModel::departments() const
{
    QVector<QPair<QString, QString>> list;
    for (auto it = m_departmentNames.constBegin(); it != m_departmentNames.constEnd(); ++it)
        list.append({it.key(), it.value()});
    std::sort(list.begin(), list.end(),
              [](const QPair<QString, QString> &a, const QPair<QString, QString> &b) {
                  return a.second < b.second;
              });
    return list;
}

void GenericTableModel::setFilterSql(const QString &whereClause)
{
    setFilter(whereClause);
}

void GenericTableModel::refresh()
{
    select();
    emit modelRefreshed(rowCount());
}

int GenericTableModel::columnOf(const QString &field) const
{
    const QSqlRecord rec = record();
    for (int i = 0; i < rec.count(); ++i) {
        if (rec.fieldName(i).compare(field, Qt::CaseInsensitive) == 0)
            return i;
    }
    return -1;
}

QString GenericTableModel::columnField(int column) const
{
    return record().fieldName(column);
}

QVariant GenericTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.column() >= m_specs.size())
        return QSqlTableModel::data(index, role);

    const ColumnSpec &spec = m_specs.at(index.column());
    const QVariant raw = QSqlTableModel::data(index, Qt::DisplayRole);

    switch (role) {
    case Qt::DisplayRole:
        switch (spec.kind) {
        case ColumnKind::Sex:
            return raw.toInt() == 1 ? QStringLiteral("男") : QStringLiteral("女");
        case ColumnKind::Date:
            return raw.toDate().isValid() ? raw.toDate().toString(QStringLiteral("yyyy-MM-dd"))
                                          : raw.toString();
        case ColumnKind::Department:
            return departmentName(raw.toString());
        default:
            return raw;
        }
    case Qt::TextAlignmentRole:
        switch (spec.kind) {
        case ColumnKind::Sex:
        case ColumnKind::Date:
            return int(Qt::AlignCenter);
        case ColumnKind::Department:
            return int(Qt::AlignLeft | Qt::AlignVCenter);
        default:
            break;
        }
        break;
    case Qt::ToolTipRole:
        if (spec.kind == ColumnKind::Department)
            return QStringLiteral("科室编号：%1").arg(raw.toString());
        break;
    default:
        break;
    }

    return QSqlTableModel::data(index, role);
}

bool GenericTableModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (role != Qt::EditRole || !index.isValid() || index.column() >= m_specs.size())
        return QSqlTableModel::setData(index, value, role);

    const ColumnSpec &spec = m_specs.at(index.column());
    if (!spec.editable)
        return false;

    if (spec.validator) {
        const QString message = spec.validator(value);
        if (!message.isEmpty()) {
            emit editRejected(message);
            return false;
        }
    }

    QVariant stored = value;
    switch (spec.kind) {
    case ColumnKind::Sex:
        stored = (value.toString() == QStringLiteral("男") || value.toInt() == 1) ? 1 : 0;
        break;
    case ColumnKind::Date:
        if (value.canConvert<QDate>())
            stored = value.toDate().toString(Qt::ISODate);
        break;
    case ColumnKind::Department:
        stored = value.toString();
        break;
    default:
        break;
    }

    if (!QSqlTableModel::setData(index, stored, role))
        return false;

    if (!submitAll()) {
        const QString detail = lastError().text().trimmed();
        revertAll();
        emit submitFailed(QStringLiteral("保存修改失败：%1")
                              .arg(detail.isEmpty() ? QStringLiteral("数据库拒绝了该值") : detail));
        return false;
    }

    // 提交后再查一次，保证 AGE、外键等派生/关联信息与数据库一致
    if (m_commitHook) {
        const QString primaryKey =
            QSqlTableModel::data(index.sibling(index.row(), 0), Qt::DisplayRole).toString();
        m_commitHook(spec.field, stored, primaryKey);
    }
    QTimer::singleShot(0, this, &GenericTableModel::refresh);
    return true;
}

Qt::ItemFlags GenericTableModel::flags(const QModelIndex &index) const
{
    Qt::ItemFlags result = QSqlTableModel::flags(index);
    if (!index.isValid() || index.column() >= m_specs.size())
        return result;

    const ColumnSpec &spec = m_specs.at(index.column());
    if (!spec.editable || spec.kind == ColumnKind::ReadOnly)
        result &= ~Qt::ItemIsEditable;
    return result;
}

QString GenericTableModel::quote(const QString &value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\''), QStringLiteral("''"));
    return QStringLiteral("'%1'").arg(escaped);
}

QString GenericTableModel::likeClause(const QString &field, const QString &keyword)
{
    return QStringLiteral("%1 LIKE %2").arg(field, quote(QStringLiteral("%") + keyword + QStringLiteral("%")));
}
