#ifndef PATIENTDAO_H
#define PATIENTDAO_H

#include <QDate>
#include <QHash>
#include <QString>
#include <QStringList>

// 患者记录（与 Patient 表一一对应）
struct Patient {
    QString id;
    QString idCard;
    QString name;
    int sex = 1;              // 1 男 / 0 女
    QDate dob;
    int age = 0;
    double height = 0.0;      // cm
    double weight = 0.0;      // kg
    QString mobilePhone;
    QString departmentId;
    QString createdTimestamp;
};

// 患者数据访问对象（DAO）：所有针对 Patient 表的 SQL 都集中在这里，
// 界面层不直接拼 SQL，从而做到“数据处理与界面功能分离”。
class PatientDao
{
public:
    enum class SaveResult {
        Ok,
        InvalidData,
        DuplicateIdCard,
        DuplicateId,
        NotFound,
        DbError
    };

    // 字段校验（返回 true 表示通过；message 为第一条错误提示）
    static bool validate(const Patient &patient, QString *message);
    static bool parseIdCard(const QString &idCard, QDate *birth, int *sex, QString *message);

    // isNew = true 表示新增，false 表示修改。
    // patient 为输入输出参数：新增时会回填自动生成的编号与计算出的年龄。
    static SaveResult save(Patient &patient, bool isNew, QString *message);
    static bool remove(const QString &id, QString *message);
    static bool load(const QString &id, Patient *patient, QString *message = nullptr);
    static bool exists(const QString &id);

    static QString nextId();
    static int totalCount();
    static int countByFilter(const QString &keyword, const QString &departmentId = QString());

    static QHash<QString, QString> departmentMap();          // 科室编号 → 名称
    static QStringList departmentNames();                    // 下拉框用
    static QString departmentName(const QString &departmentId);
    static bool ageFromDob(const QDate &dob, int *age, QString *message = nullptr);
};

#endif // PATIENTDAO_H
