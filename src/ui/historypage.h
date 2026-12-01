#ifndef HISTORYPAGE_H
#define HISTORYPAGE_H

#include "model/generictablemodel.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QTableView;

// 操作记录页：展示 History 表中登录、增删改等操作，可按事件类型与关键字筛选。
class HistoryPage : public QWidget
{
    Q_OBJECT

public:
    explicit HistoryPage(QWidget *parent = nullptr);

    void activate();
    void refreshData();
    void searchBy(const QString &keyword);
    void selectEventType(const QString &event);

    GenericTableModel *model() const { return m_model; }
    QTableView *tableView() const { return m_view; }
    QString countText() const;

signals:
    void statusMessage(const QString &message);
    void dataChanged();

private:
    void buildUi();
    void configureModel();
    void applyFilter();

    GenericTableModel *m_model = nullptr;
    QTableView *m_view = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QComboBox *m_eventCombo = nullptr;
    QLabel *m_countLabel = nullptr;
    QLabel *m_hintLabel = nullptr;
};

#endif // HISTORYPAGE_H
