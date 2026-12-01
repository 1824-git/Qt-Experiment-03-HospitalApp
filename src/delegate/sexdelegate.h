#ifndef SEXDELEGATE_H
#define SEXDELEGATE_H

#include <QStyledItemDelegate>

// 自定义代理：性别列的下拉框编辑器（男 / 女）。
// 视图只负责请求编辑器，具体控件由代理创建，从而把“怎么编辑”从模型/视图中解耦。
class SexDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit SexDelegate(QObject *parent = nullptr);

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
};

#endif // SEXDELEGATE_H
