#include "ui/patientdialog.h"

#include "appinfo.h"
#include "db/databasemanager.h"

#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSqlQuery>
#include <QVBoxLayout>

PatientDialog::PatientDialog(QWidget *parent, const Patient &patient, bool isNew)
    : QDialog(parent)
    , m_isNew(isNew)
    , m_patient(patient)
{
    setWindowTitle(isNew ? QStringLiteral("新增患者信息") : QStringLiteral("修改患者信息"));
    setObjectName(QStringLiteral("patientDialog"));
    setModal(true);
    setMinimumWidth(470);
    buildUi();
    reloadDepartments();

    if (!isNew) {
        setFields(patient);
    } else {
        Patient fresh;
        fresh.id = PatientDao::nextId();
        fresh.sex = 1;
        fresh.dob = QDate(1990, 1, 1);
        fresh.height = 170.0;
        fresh.weight = 60.0;
        fresh.departmentId = m_departmentCombo->currentData().toString();
        setFields(fresh);
    }
    showFeedback(QString(), false);
}

void PatientDialog::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 18, 22, 16);
    root->setSpacing(12);

    auto *header = new QLabel(m_isNew ? QStringLiteral("新增患者信息")
                                      : QStringLiteral("修改患者信息"), this);
    header->setObjectName(QStringLiteral("SectionTitle"));
    root->addWidget(header);

    auto *tip = new QLabel(QStringLiteral("带 * 为必填项；身份证号 18 位，其中第 7–14 位为出生日期。"), this);
    tip->setObjectName(QStringLiteral("HintText"));
    tip->setWordWrap(true);
    root->addWidget(tip);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("Card"));
    root->addWidget(card);

    auto *form = new QFormLayout(card);
    form->setContentsMargins(18, 16, 18, 16);
    form->setHorizontalSpacing(14);
    form->setVerticalSpacing(10);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_idEdit = new QLineEdit(card);
    m_idEdit->setReadOnly(true);
    m_idEdit->setToolTip(QStringLiteral("患者编号由系统自动生成"));
    form->addRow(QStringLiteral("患者编号"), m_idEdit);

    m_nameEdit = new QLineEdit(card);
    m_nameEdit->setObjectName(QStringLiteral("patientNameEdit"));
    m_nameEdit->setPlaceholderText(QStringLiteral("如：张伟"));
    form->addRow(QStringLiteral("姓名 *"), m_nameEdit);

    m_idCardEdit = new QLineEdit(card);
    m_idCardEdit->setObjectName(QStringLiteral("patientIdCardEdit"));
    m_idCardEdit->setPlaceholderText(QStringLiteral("18 位身份证号"));
    m_idCardEdit->setMaxLength(18);
    form->addRow(QStringLiteral("身份证号 *"), m_idCardEdit);

    m_sexCombo = new QComboBox(card);
    m_sexCombo->setObjectName(QStringLiteral("patientSexCombo"));
    m_sexCombo->addItem(QStringLiteral("男"), 1);
    m_sexCombo->addItem(QStringLiteral("女"), 0);
    form->addRow(QStringLiteral("性别 *"), m_sexCombo);

    m_dobEdit = new QDateEdit(card);
    m_dobEdit->setObjectName(QStringLiteral("patientDobEdit"));
    m_dobEdit->setCalendarPopup(true);
    m_dobEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_dobEdit->setDateRange(QDate(1900, 1, 1), QDate::currentDate());
    form->addRow(QStringLiteral("出生日期 *"), m_dobEdit);

    m_ageLabel = new QLabel(card);
    m_ageLabel->setObjectName(QStringLiteral("HintText"));
    form->addRow(QStringLiteral("年龄"), m_ageLabel);

    auto *bodyRow = new QHBoxLayout;
    bodyRow->setSpacing(8);
    m_heightSpin = new QDoubleSpinBox(card);
    m_heightSpin->setObjectName(QStringLiteral("patientHeightSpin"));
    m_heightSpin->setRange(30.0, 250.0);
    m_heightSpin->setDecimals(1);
    m_heightSpin->setSuffix(QStringLiteral(" cm"));
    m_weightSpin = new QDoubleSpinBox(card);
    m_weightSpin->setObjectName(QStringLiteral("patientWeightSpin"));
    m_weightSpin->setRange(2.0, 300.0);
    m_weightSpin->setDecimals(1);
    m_weightSpin->setSuffix(QStringLiteral(" kg"));
    bodyRow->addWidget(m_heightSpin);
    bodyRow->addWidget(m_weightSpin);
    form->addRow(QStringLiteral("身高 / 体重 *"), bodyRow);

    m_phoneEdit = new QLineEdit(card);
    m_phoneEdit->setObjectName(QStringLiteral("patientPhoneEdit"));
    m_phoneEdit->setPlaceholderText(QStringLiteral("11 位手机号"));
    m_phoneEdit->setMaxLength(11);
    form->addRow(QStringLiteral("手机号 *"), m_phoneEdit);

    m_departmentCombo = new QComboBox(card);
    m_departmentCombo->setObjectName(QStringLiteral("patientDeptCombo"));
    form->addRow(QStringLiteral("就诊科室 *"), m_departmentCombo);

    m_autoFillHint = new QLabel(card);
    m_autoFillHint->setObjectName(QStringLiteral("HintText"));
    m_autoFillHint->setWordWrap(true);
    form->addRow(QString(), m_autoFillHint);

    m_feedback = new QLabel(this);
    m_feedback->setObjectName(QStringLiteral("patientDialogFeedback"));
    m_feedback->setWordWrap(true);
    m_feedback->setMinimumHeight(34);
    root->addWidget(m_feedback);

    auto *buttons = new QHBoxLayout;
    buttons->addStretch(1);
    auto *cancel = new QPushButton(QStringLiteral("取消"), this);
    auto *save = new QPushButton(QStringLiteral("保 存"), this);
    save->setObjectName(QStringLiteral("Primary"));
    save->setDefault(true);
    save->setMinimumWidth(96);
    cancel->setMinimumWidth(86);
    buttons->addWidget(cancel);
    buttons->addWidget(save);
    root->addLayout(buttons);

    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(save, &QPushButton::clicked, this, &PatientDialog::accept);

    connect(m_idCardEdit, &QLineEdit::editingFinished, this, [this] {
        if (m_idCardEdit->text().trimmed().size() == 18)
            applyIdCard(m_idCardEdit->text(), false);
    });
    connect(m_dobEdit, &QDateEdit::dateChanged, this, [this] { updateAgeLabel(); });
    connect(m_nameEdit, &QLineEdit::returnPressed, this, &PatientDialog::accept);
    connect(m_phoneEdit, &QLineEdit::returnPressed, this, &PatientDialog::accept);
}

void PatientDialog::reloadDepartments()
{
    const QString current = m_departmentCombo->currentData().toString();
    m_departmentCombo->clear();
    const auto departments = PatientDao::departmentMap();
    QStringList ids = departments.keys();
    ids.sort();
    for (const QString &id : ids)
        m_departmentCombo->addItem(departments.value(id), id);
    const int pos = m_departmentCombo->findData(current);
    if (pos >= 0)
        m_departmentCombo->setCurrentIndex(pos);
}

void PatientDialog::applyIdCard(const QString &idCard, bool quiet)
{
    QDate dob;
    int sex = 1;
    QString message;
    if (!PatientDao::parseIdCard(idCard, &dob, &sex, &message)) {
        if (!quiet) {
            m_autoFillHint->setText(message);
            m_autoFillHint->setStyleSheet(QStringLiteral("color:#D32F2F;"));
        }
        return;
    }

    m_dobEdit->setDate(dob);
    m_sexCombo->setCurrentIndex(m_sexCombo->findData(sex));
    updateAgeLabel();
    if (!quiet) {
        m_autoFillHint->setText(QStringLiteral("已根据身份证号自动填充出生日期 %1 与性别“%2”，可手动修改。")
                                    .arg(dob.toString(QStringLiteral("yyyy-MM-dd")),
                                         sex == 1 ? QStringLiteral("男") : QStringLiteral("女")));
        m_autoFillHint->setStyleSheet(QStringLiteral("color:#2E7D32;"));
    }
}

void PatientDialog::updateAgeLabel()
{
    int age = 0;
    QString message;
    if (PatientDao::ageFromDob(m_dobEdit->date(), &age, &message))
        m_ageLabel->setText(QStringLiteral("%1 岁（按出生日期自动计算）").arg(age));
    else
        m_ageLabel->setText(message);
}

void PatientDialog::setFields(const Patient &patient)
{
    m_idEdit->setText(patient.id);
    m_nameEdit->setText(patient.name);
    m_idCardEdit->setText(patient.idCard);
    const int sexPos = m_sexCombo->findData(patient.sex);
    m_sexCombo->setCurrentIndex(sexPos >= 0 ? sexPos : 0);
    if (patient.dob.isValid())
        m_dobEdit->setDate(patient.dob);
    m_heightSpin->setValue(patient.height > 0 ? patient.height : 170.0);
    m_weightSpin->setValue(patient.weight > 0 ? patient.weight : 60.0);
    m_phoneEdit->setText(patient.mobilePhone);
    m_departmentCombo->setCurrentIndex(
        qMax(0, m_departmentCombo->findData(patient.departmentId)));
    updateAgeLabel();
}

QString PatientDialog::setFieldValue(const QString &key, const QVariant &value)
{
    if (key == QStringLiteral("name"))
        m_nameEdit->setText(value.toString());
    else if (key == QStringLiteral("idCard"))
        m_idCardEdit->setText(value.toString());
    else if (key == QStringLiteral("phone"))
        m_phoneEdit->setText(value.toString());
    else if (key == QStringLiteral("sex"))
        m_sexCombo->setCurrentIndex(m_sexCombo->findData(value.toInt()));
    else if (key == QStringLiteral("dob"))
        m_dobEdit->setDate(value.toDate());
    else if (key == QStringLiteral("height"))
        m_heightSpin->setValue(value.toDouble());
    else if (key == QStringLiteral("weight"))
        m_weightSpin->setValue(value.toDouble());
    else if (key == QStringLiteral("department")) {
        const int pos = m_departmentCombo->findData(value.toString());
        if (pos < 0)
            return QStringLiteral("科室下拉框中没有编号 %1，请先维护科室信息。").arg(value.toString());
        m_departmentCombo->setCurrentIndex(pos);
    } else {
        return QStringLiteral("未知字段 %1").arg(key);
    }
    return QString();
}

Patient PatientDialog::collect() const
{
    Patient p;
    p.id = m_idEdit->text().trimmed();
    p.name = m_nameEdit->text();
    p.idCard = m_idCardEdit->text();
    p.sex = m_sexCombo->currentData().toInt();
    p.dob = m_dobEdit->date();
    p.height = m_heightSpin->value();
    p.weight = m_weightSpin->value();
    p.mobilePhone = m_phoneEdit->text();
    p.departmentId = m_departmentCombo->currentData().toString();
    return p;
}

void PatientDialog::saveNow()
{
    accept();
}

void PatientDialog::accept()
{
    Patient candidate = collect();

    QString message;
    if (!PatientDao::validate(candidate, &message)) {
        showFeedback(message, true);
        if (candidate.name.trimmed().isEmpty())
            m_nameEdit->setFocus();
        else if (!candidate.idCard.trimmed().isEmpty())
            m_phoneEdit->setFocus();
        return;
    }

    const PatientDao::SaveResult result = PatientDao::save(candidate, m_isNew, &message);
    if (result != PatientDao::SaveResult::Ok) {
        showFeedback(message, true);
        return;
    }

    // save() 会回填自动生成的编号与计算出的年龄
    m_patient = candidate;
    m_idEdit->setText(candidate.id);
    m_saved = true;
    showFeedback(message, false);
    QDialog::accept();
}

void PatientDialog::showFeedback(const QString &text, bool error)
{
    m_feedback->setText(text);
    m_feedback->setStyleSheet(error ? QStringLiteral("color:#D32F2F;")
                                    : QStringLiteral("color:#2E7D32;"));
}

QString PatientDialog::feedback() const
{
    return m_feedback->text();
}
