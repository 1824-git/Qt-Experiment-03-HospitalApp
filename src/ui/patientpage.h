#ifndef PATIENTPAGE_H
#define PATIENTPAGE_H

#include "model/generictablemodel.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableView;
class PatientDialog;

// 患者信息管理页：列表显示、条件查询、新增、修改、删除。
// 数据全部通过 GenericTableModel（QSqlTableModel 派生）与 PatientDao 访问，
// 本类只处理界面状态与交互流程。
class PatientPage : public QWidget
{
    Q_OBJECT

public:
    explicit PatientPage(QWidget *parent = nullptr);

    void activate();                  // 页面显示时刷新
    void refreshData();               // 重新加载科室下拉框 + 数据 + 计数
    void selectPatientById(const QString &id);
    void focusSearch();

    // 供自动化测试 / 截图脚本使用
    GenericTableModel *model() const { return m_model; }
    QTableView *tableView() const { return m_view; }
    void setSearchText(const QString &text);
    void selectDepartment(const QString &departmentId);
    void triggerSearch();
    void triggerReset();
    void triggerRefresh();
    void triggerAddPatient();
    void triggerEditPatient();
    void triggerDeletePatient();
    QString countText() const;
    QString hintText() const;
    int visibleRows() const;

private:
    void buildUi();
    void configureModel();
    void applyFilter();
    void updateState();
    void addPatient();
    void editSelectedPatient();
    void deleteSelectedPatient();
    void reloadDepartmentFilter();
    QString selectedPatientId() const;
    QString patientIdAt(int row) const;

    GenericTableModel *m_model = nullptr;
    QTableView *m_view = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QComboBox *m_deptCombo = nullptr;
    QLabel *m_countLabel = nullptr;
    QLabel *m_emptyLabel = nullptr;
    QLabel *m_hintLabel = nullptr;
    QPushButton *m_editButton = nullptr;
    QPushButton *m_deleteButton = nullptr;
    QString m_lastHint;
    bool m_refreshing = false;

signals:
    void statusMessage(const QString &message);
    void dataChanged();
};

#endif // PATIENTPAGE_H
