#ifndef GENERICTABLEMODEL_H
#define GENERICTABLEMODEL_H

#include <QSqlTableModel>
#include <QStringList>
#include <QVariant>
#include <QVector>
#include <functional>

// 通用表格模型：在 QSqlTableModel 的基础上补充
//   * 中文表头与列的显示转换（性别 0/1 → 女/男，科室编号 → 科室名称）
//   * 单元格级校验（validator 返回错误文本即拒绝写入）
//   * 立即提交（OnManualSubmit + submitAll），提交失败自动 revert 并通过信号报告
//   * 支持按 SQL 条件过滤（查询功能）
class GenericTableModel : public QSqlTableModel
{
    Q_OBJECT

public:
    enum class ColumnKind { Text, Sex, Date, Department, ReadOnly };

    struct ColumnSpec {
        QString field;
        QString header;
        ColumnKind kind = ColumnKind::Text;
        bool editable = true;
        // 返回空字符串表示通过，否则为错误提示（用于单元格编辑校验）
        std::function<QString(const QVariant &)> validator;
    };

    explicit GenericTableModel(QObject *parent = nullptr);

    void configure(const QString &tableName, const QVector<ColumnSpec> &specs);
    void reloadDepartments();

    QString departmentName(const QString &departmentId) const;
    QVector<QPair<QString, QString>> departments() const;   // (编号, 名称)

    // 过滤：把 where 子句直接交给 QSqlTableModel（字段名来自代码，值请用 quote() 转义）
    void setFilterSql(const QString &whereClause);
    void refresh();                                        // select() 并发出 modelRefreshed

    int columnOf(const QString &field) const;
    QString columnField(int column) const;

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    // 成功提交某个单元格后的回调（field, 值, 主键），用于处理派生列（如按出生日期重算年龄）
    using CommitHook = std::function<void(const QString &field, const QVariant &value,
                                          const QString &primaryKey)>;
    void setCommitHook(CommitHook hook) { m_commitHook = std::move(hook); }

    // SQL 字符串字面量转义：把单引号加倍
    static QString quote(const QString &value);
    // LIKE '%kw%' 条件（已包含转义后的 %）
    static QString likeClause(const QString &field, const QString &keyword);

signals:
    void editRejected(const QString &message);
    void submitFailed(const QString &message);
    void modelRefreshed(int rowCount);

private:
    QVector<ColumnSpec> m_specs;
    QHash<QString, QString> m_departmentNames;
    CommitHook m_commitHook;
};

#endif // GENERICTABLEMODEL_H
