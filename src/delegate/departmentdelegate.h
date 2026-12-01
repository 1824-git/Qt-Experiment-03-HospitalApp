#ifndef DEPARTMENTDELEGATE_H
#define DEPARTMENTDELEGATE_H

#include <QStyledItemDelegate>
#include <functional>

// 自定义代理：科室列的下拉框编辑器。
// 科室列表由外部通过 Provider 注入（来自 Department 表），这样代理本身不依赖具体数据源。
class DepartmentDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    using Provider = std::function<QVector<QPair<QString, QString>>()>; // (编号, 名称)

    explicit DepartmentDelegate(Provider provider, QObject *parent = nullptr);

    QWidget *createEditor(QWidget *parent,
                          const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor,
                      QAbstractItemModel *model,
                      const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor,
                              const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;

private:
    Provider m_provider;
};

#endif // DEPARTMENTDELEGATE_H
