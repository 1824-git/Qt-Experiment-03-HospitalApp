#include "delegate/datedelegate.h"

#include <QDate>
#include <QDateEdit>

DateDelegate::DateDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QWidget *DateDelegate::createEditor(QWidget *parent,
                                    const QStyleOptionViewItem &option,
                                    const QModelIndex &index) const
{
    Q_UNUSED(option)
    Q_UNUSED(index)

    auto *editor = new QDateEdit(parent);
    editor->setCalendarPopup(true);
    editor->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    editor->setDateRange(QDate(1900, 1, 1), QDate::currentDate());
    editor->setFrame(false);
    return editor;
}

void DateDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    auto *dateEdit = qobject_cast<QDateEdit *>(editor);
    if (!dateEdit)
        return;

    const QString text = index.model()->data(index, Qt::DisplayRole).toString();
    const QDate date = QDate::fromString(text, QStringLiteral("yyyy-MM-dd"));
    if (date.isValid())
        dateEdit->setDate(date);
}

void DateDelegate::setModelData(QWidget *editor,
                                QAbstractItemModel *model,
                                const QModelIndex &index) const
{
    auto *dateEdit = qobject_cast<QDateEdit *>(editor);
    if (!dateEdit)
        return;
    model->setData(index, dateEdit->date(), Qt::EditRole);
}

void DateDelegate::updateEditorGeometry(QWidget *editor,
                                        const QStyleOptionViewItem &option,
                                        const QModelIndex &index) const
{
    Q_UNUSED(index)
    editor->setGeometry(option.rect);
}
