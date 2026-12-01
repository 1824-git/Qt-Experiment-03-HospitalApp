#ifndef ENTITYDAO_H
#define ENTITYDAO_H

#include <QString>
#include <QVariantMap>

// 通用表数据访问：用于医生、科室这类结构简单的表。
// 表名与字段名全部来自程序内的常量（不接受用户输入），字段值一律用参数绑定，
// 因此不存在 SQL 注入问题。
class EntityDao
{
public:
    static bool insert(const QString &table, const QVariantMap &values, QString *message);
    static bool update(const QString &table,
                       const QString &keyField,
                       const QVariant &keyValue,
                       const QVariantMap &values,
                       QString *message);
    static bool remove(const QString &table,
                       const QString &keyField,
                       const QVariant &keyValue,
                       QString *message);

    // 某字段是否已存在相同值（用于唯一性预检查，excludeValue 用于修改场景排除自身）
    static bool valueExists(const QString &table,
                            const QString &field,
                            const QVariant &value,
                            const QVariant &excludeValue = QVariant(),
                            const QString &excludeField = QString());

    static int count(const QString &table);

    // 生成形如 DEP01 / D001 / EMP001 的下一个编号
    static QString nextId(const QString &table,
                          const QString &field,
                          const QString &prefix,
                          int width);

    // 把数据库错误翻译成用户能看懂的提示
    static QString friendlyError(const QString &raw, const QString &table);
};

#endif // ENTITYDAO_H
