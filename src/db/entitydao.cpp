#include "db/entitydao.h"

#include "db/databasemanager.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>

bool EntityDao::insert(const QString &table, const QVariantMap &values, QString *message)
{
    if (values.isEmpty()) {
        if (message)
            *message = QStringLiteral("没有需要写入的字段。");
        return false;
    }

    QStringList keys;
    QStringList placeholders;
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        keys << it.key();
        placeholders << QStringLiteral("?");
    }

    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(QStringLiteral("INSERT INTO %1 (%2) VALUES (%3)")
                      .arg(table, keys.join(QStringLiteral(", ")),
                           placeholders.join(QStringLiteral(", "))));
    for (auto it = values.constBegin(); it != values.constEnd(); ++it)
        query.addBindValue(it.value());

    if (!query.exec()) {
        if (message)
            *message = friendlyError(query.lastError().text(), table);
        return false;
    }
    if (message)
        *message = QStringLiteral("已新增记录。");
    return true;
}

bool EntityDao::update(const QString &table,
                       const QString &keyField,
                       const QVariant &keyValue,
                       const QVariantMap &values,
                       QString *message)
{
    if (values.isEmpty()) {
        if (message)
            *message = QStringLiteral("没有需要保存的字段。");
        return false;
    }

    QStringList assignments;
    for (auto it = values.constBegin(); it != values.constEnd(); ++it)
        assignments << QStringLiteral("%1 = ?").arg(it.key());

    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(QStringLiteral("UPDATE %1 SET %2 WHERE %3 = ?")
                      .arg(table, assignments.join(QStringLiteral(", ")), keyField));
    for (auto it = values.constBegin(); it != values.constEnd(); ++it)
        query.addBindValue(it.value());
    query.addBindValue(keyValue);

    if (!query.exec()) {
        if (message)
            *message = friendlyError(query.lastError().text(), table);
        return false;
    }
    if (query.numRowsAffected() == 0) {
        if (message)
            *message = QStringLiteral("没有找到要修改的记录（%1 = %2），可能已被删除。")
                           .arg(keyField, keyValue.toString());
        return false;
    }
    if (message)
        *message = QStringLiteral("已保存修改。");
    return true;
}

bool EntityDao::remove(const QString &table,
                       const QString &keyField,
                       const QVariant &keyValue,
                       QString *message)
{
    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(QStringLiteral("DELETE FROM %1 WHERE %2 = ?").arg(table, keyField));
    query.addBindValue(keyValue);
    if (!query.exec()) {
        if (message)
            *message = friendlyError(query.lastError().text(), table);
        return false;
    }
    if (query.numRowsAffected() == 0) {
        if (message)
            *message = QStringLiteral("没有找到要删除的记录（%1 = %2），可能已被删除。")
                           .arg(keyField, keyValue.toString());
        return false;
    }
    if (message)
        *message = QStringLiteral("已删除记录。");
    return true;
}

bool EntityDao::valueExists(const QString &table,
                            const QString &field,
                            const QVariant &value,
                            const QVariant &excludeValue,
                            const QString &excludeField)
{
    QString sql = QStringLiteral("SELECT COUNT(*) FROM %1 WHERE %2 = ?").arg(table, field);
    if (excludeValue.isValid() && !excludeField.isEmpty())
        sql += QStringLiteral(" AND %1 <> ?").arg(excludeField);

    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(sql);
    query.addBindValue(value);
    if (excludeValue.isValid() && !excludeField.isEmpty())
        query.addBindValue(excludeValue);
    if (!query.exec() || !query.next())
        return false;
    return query.value(0).toInt() > 0;
}

int EntityDao::count(const QString &table)
{
    return DatabaseManager::instance().rowCount(table);
}

QString EntityDao::nextId(const QString &table, const QString &field,
                          const QString &prefix, int width)
{
    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(QStringLiteral(
        "SELECT MAX(CAST(SUBSTR(%1, %2) AS INTEGER)) FROM %3 WHERE %1 LIKE ?")
                      .arg(field)
                      .arg(prefix.size() + 1)
                      .arg(table));
    query.addBindValue(prefix + QStringLiteral("%"));

    int maxSeq = 0;
    if (query.exec() && query.next() && !query.value(0).isNull())
        maxSeq = query.value(0).toInt();
    return prefix + QStringLiteral("%1").arg(maxSeq + 1, width, 10, QLatin1Char('0'));
}

QString EntityDao::friendlyError(const QString &raw, const QString &table)
{
    if (raw.contains(QStringLiteral("UNIQUE constraint failed"), Qt::CaseInsensitive)) {
        QString field = raw.section(QStringLiteral("failed:"), 1).trimmed();
        if (!field.isEmpty())
            field = field.section(QLatin1Char('.'), -1);
        return QStringLiteral("该值已存在（%1 的唯一约束冲突），请更换后重试。")
            .arg(field.isEmpty() ? table : field);
    }
    if (raw.contains(QStringLiteral("FOREIGN KEY constraint failed"), Qt::CaseInsensitive)) {
        return QStringLiteral("操作被外键约束拒绝：该记录仍被其他表引用，"
                              "请先处理关联数据（例如该科室下还有医生或患者）。");
    }
    if (raw.contains(QStringLiteral("NOT NULL constraint failed"), Qt::CaseInsensitive)) {
        return QStringLiteral("必填字段不能为空（%1）。")
            .arg(raw.section(QStringLiteral("failed:"), 1).trimmed());
    }
    return raw.trimmed().isEmpty() ? QStringLiteral("数据库操作失败，未返回原因。") : raw.trimmed();
}
