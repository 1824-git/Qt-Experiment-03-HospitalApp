#ifndef ENTITYLISTPAGE_H
#define ENTITYLISTPAGE_H

#include "model/generictablemodel.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableView;

// 医生 / 科室这类“简单档案表”共用的列表管理页：
// 列表 + 关键字查询 + 新增 + 修改 + 删除，具体表结构由 EntitySpec 描述。
struct EntitySpec {
    QString title;                  // 页面标题，如“医生信息”
    QString subtitle;               // 副标题 / 提示
    QString table;                  // 表名
    QString idField = QStringLiteral("ID");
    QString idPrefix;               // D / DEP
    int idWidth = 3;
    QString searchPlaceholder;
    QStringList searchFields;       // 参与模糊查询的字段
    QVector<GenericTableModel::ColumnSpec> columns;

    struct FormField {
        QString field;
        QString label;
        GenericTableModel::ColumnKind kind = GenericTableModel::ColumnKind::Text;
        bool required = false;
        QString placeholder;
        int maxLength = 0;
        QString pattern;
        QString patternHint;
        QString autoPrefix;         // 新增时按此前缀自动生成（如 EMP001）
        int autoWidth = 3;
    };
    QVector<FormField> formFields;
};

class EntityListPage : public QWidget
{
    Q_OBJECT

public:
    explicit EntityListPage(EntitySpec spec, QWidget *parent = nullptr);

    // 医生 / 科室两套固定配置
    static EntitySpec doctorSpec();
    static EntitySpec departmentSpec();

    void activate();
    void refreshData();
    void searchBy(const QString &keyword);
    void clearSearch();
    void selectRowById(const QString &id);
    void triggerAdd();
    void triggerEdit();
    void triggerDelete();

    GenericTableModel *model() const { return m_model; }
    QTableView *tableView() const { return m_view; }
    QString countText() const;
    QString hintText() const;

    // 供对话框 / 自动化测试复用的数据写入入口
    bool saveRecord(const QString &id, const QVariantMap &values, bool isNew, QString *message);
    bool removeRecord(const QString &id, QString *message);

signals:
    void statusMessage(const QString &message);
    void dataChanged();

private:
    void buildUi();
    void configureModel();
    void addRecord();
    void editSelectedRecord();
    void deleteSelectedRecord();
    void updateState();
    QString selectedId() const;
    QString displayNameFor(const QString &id) const;
    QString recordSummary(const QString &id) const;

    EntitySpec m_spec;
    GenericTableModel *m_model = nullptr;
    QTableView *m_view = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QLabel *m_countLabel = nullptr;
    QLabel *m_hintLabel = nullptr;
    QLabel *m_emptyLabel = nullptr;
    QPushButton *m_editButton = nullptr;
    QPushButton *m_deleteButton = nullptr;
};

#endif // ENTITYLISTPAGE_H
