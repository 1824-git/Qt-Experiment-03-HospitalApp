#ifndef PATIENTDIALOG_H
#define PATIENTDIALOG_H

#include "db/patientdao.h"

#include <QDialog>

class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;

// 患者新增 / 修改对话框。
// 负责收集表单、做字段校验（调用 PatientDao::validate）并把结果写入数据库；
// 校验失败时窗口不关闭，并在表单下方给出具体原因。
class PatientDialog : public QDialog
{
    Q_OBJECT

public:
    PatientDialog(QWidget *parent, const Patient &patient, bool isNew);

    Patient patient() const { return m_patient; }
    bool saved() const { return m_saved; }
    QString feedback() const;

    // 供自动化测试 / 截图脚本调用
    void setFields(const Patient &patient);
    void saveNow();                       // 等价于点击“保存”
    QString setFieldValue(const QString &key, const QVariant &value);  // 返回错误文本或空

    QLineEdit *nameEdit() const { return m_nameEdit; }
    QLineEdit *idCardEdit() const { return m_idCardEdit; }
    QLineEdit *phoneEdit() const { return m_phoneEdit; }
    QComboBox *sexCombo() const { return m_sexCombo; }
    QComboBox *departmentCombo() const { return m_departmentCombo; }
    QDateEdit *dobEdit() const { return m_dobEdit; }

private:
    void buildUi();
    void accept() override;               // 点击“保存”
    void applyIdCard(const QString &idCard, bool quiet);
    void updateAgeLabel();
    void showFeedback(const QString &text, bool error);
    void reloadDepartments();
    Patient collect() const;

    bool m_isNew = true;
    bool m_saved = false;
    Patient m_patient;

    QLineEdit *m_idEdit = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QLineEdit *m_idCardEdit = nullptr;
    QComboBox *m_sexCombo = nullptr;
    QDateEdit *m_dobEdit = nullptr;
    QLabel *m_ageLabel = nullptr;
    QDoubleSpinBox *m_heightSpin = nullptr;
    QDoubleSpinBox *m_weightSpin = nullptr;
    QLineEdit *m_phoneEdit = nullptr;
    QComboBox *m_departmentCombo = nullptr;
    QLabel *m_feedback = nullptr;
    QLabel *m_autoFillHint = nullptr;
};

#endif // PATIENTDIALOG_H
