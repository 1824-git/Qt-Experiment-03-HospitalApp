#include "delegate/departmentdelegate.h"

#include <QComboBox>

DepartmentDelegate::DepartmentDelegate(Provider provider, QObject *parent)
    : QStyledItemDelegate(parent)
    , m_provider(std::move(provider))
{
}

QWidget *DepartmentDelegate::createEditor(QWidget *parent,
                                          const QStyleOptionViewItem &option,
                                          const QModelIndex &index) const
{
    Q_UNUSED(option)
    Q_UNUSED(index)

    auto *editor = new QComboBox(parent);
    editor->setFrame(false);
    editor->setCursor(Qt::PointingHandCursor);
    if (m_provider) {
        const auto departments = m_provider();
        for (const auto &item : departments)
            editor->addItem(item.second, item.first);
    }
    return editor;
}

void DepartmentDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    auto *combo = qobject_cast<QComboBox *>(editor);
    if (!combo)
        return;

    // 显示角色是科室名称，这里按名称反查编号，保证选中项正确
    const QString name = index.model()->data(index, Qt::DisplayRole).toString();
    const int pos = combo->findText(name);
    if (pos >= 0)
        combo->setCurrentIndex(pos);
}

void DepartmentDelegate::setModelData(QWidget *editor,
                                      QAbstractItemModel *model,
                                      const QModelIndex &index) const
{
    auto *combo = qobject_cast<QComboBox *>(editor);
    if (!combo || combo->currentIndex() < 0)
        return;
    model->setData(index, combo->currentData().toString(), Qt::EditRole);
}

void DepartmentDelegate::updateEditorGeometry(QWidget *editor,
                                              const QStyleOptionViewItem &option,
                                              const QModelIndex &index) const
{
    Q_UNUSED(index)
    editor->setGeometry(option.rect);
}
