#include "db/patientdao.h"

#include "db/databasemanager.h"

#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {

QString describe(const Patient &p)
{
    return QStringLiteral("%1（%2）").arg(p.name, p.id);
}

bool departmentExists(const QString &departmentId)
{
    if (departmentId.isEmpty())
        return true;
    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM Department WHERE ID = ?"));
    query.addBindValue(departmentId);
    if (!query.exec() || !query.next())
        return false;
    return query.value(0).toInt() > 0;
}

} // namespace

bool PatientDao::parseIdCard(const QString &idCard, QDate *birth, int *sex, QString *message)
{
    const QString value = idCard.trimmed().toUpper();
    static const QRegularExpression pattern(QStringLiteral("^\\d{17}[0-9X]$"));
    if (!pattern.match(value).hasMatch()) {
        if (message)
            *message = QStringLiteral("身份证号必须是 18 位：前 17 位为数字，最后一位为数字或 X。");
        return false;
    }

    const QDate dob = QDate::fromString(value.mid(6, 8), QStringLiteral("yyyyMMdd"));
    if (!dob.isValid() || dob.year() < 1900 || dob > QDate::currentDate()) {
        if (message)
            *message = QStringLiteral("身份证号中的出生日期（第 7–14 位）不是有效日期。");
        return false;
    }

    const int digit = value.mid(16, 1).toInt();  // 第 17 位：奇数为男，偶数为女
    if (birth)
        *birth = dob;
    if (sex)
        *sex = (digit % 2 == 0) ? 0 : 1;
    return true;
}

bool PatientDao::ageFromDob(const QDate &dob, int *age, QString *message)
{
    if (!dob.isValid()) {
        if (message)
            *message = QStringLiteral("请填写有效的出生日期。");
        return false;
    }
    if (dob > QDate::currentDate()) {
        if (message)
            *message = QStringLiteral("出生日期不能晚于今天。");
        return false;
    }

    int years = QDate::currentDate().year() - dob.year();
    if (QDate::currentDate() < dob.addYears(years))
        --years;
    if (years < 0 || years > 150) {
        if (message)
            *message = QStringLiteral("按出生日期推算的年龄为 %1 岁，超出合理范围（0–150）。").arg(years);
        return false;
    }
    if (age)
        *age = years;
    return true;
}

bool PatientDao::validate(const Patient &patient, QString *message)
{
    const QString name = patient.name.trimmed();
    if (name.isEmpty()) {
        if (message)
            *message = QStringLiteral("姓名不能为空。");
        return false;
    }
    if (name.size() < 2 || name.size() > 20) {
        if (message)
            *message = QStringLiteral("姓名长度应为 2–20 个字符，当前为 %1。").arg(name.size());
        return false;
    }

    if (patient.idCard.trimmed().isEmpty()) {
        if (message)
            *message = QStringLiteral("身份证号不能为空。");
        return false;
    }
    if (!parseIdCard(patient.idCard, nullptr, nullptr, message))
        return false;

    int age = 0;
    if (!ageFromDob(patient.dob, &age, message))
        return false;

    if (patient.sex != 0 && patient.sex != 1) {
        if (message)
            *message = QStringLiteral("性别取值无效。");
        return false;
    }

    if (patient.height <= 0.0 || patient.height > 250.0) {
        if (message)
            *message = QStringLiteral("身高应在 0–250 cm 之间，当前为 %1 cm。").arg(patient.height);
        return false;
    }
    if (patient.weight <= 0.0 || patient.weight > 300.0) {
        if (message)
            *message = QStringLiteral("体重应在 0–300 kg 之间，当前为 %1 kg。").arg(patient.weight);
        return false;
    }

    const QString phone = patient.mobilePhone.trimmed();
    static const QRegularExpression phonePattern(QStringLiteral("^1[3-9]\\d{9}$"));
    if (phone.isEmpty()) {
        if (message)
            *message = QStringLiteral("手机号不能为空。");
        return false;
    }
    if (!phonePattern.match(phone).hasMatch()) {
        if (message)
            *message = QStringLiteral("手机号必须是 11 位数字且以 1 开头，当前为“%1”。").arg(phone);
        return false;
    }

    if (patient.departmentId.isEmpty()) {
        if (message)
            *message = QStringLiteral("请选择就诊科室。");
        return false;
    }
    if (!departmentExists(patient.departmentId)) {
        if (message)
            *message = QStringLiteral("所选科室不存在（编号 %1）。").arg(patient.departmentId);
        return false;
    }
    return true;
}

PatientDao::SaveResult PatientDao::save(Patient &patient, bool isNew, QString *message)
{
    if (!DatabaseManager::instance().isOpen()) {
        if (message)
            *message = QStringLiteral("数据库未连接，无法保存。");
        return SaveResult::DbError;
    }

    patient.name = patient.name.trimmed();
    patient.idCard = patient.idCard.trimmed().toUpper();
    patient.mobilePhone = patient.mobilePhone.trimmed();

    int age = 0;
    if (!ageFromDob(patient.dob, &age, message))
        return SaveResult::InvalidData;
    patient.age = age;

    if (!validate(patient, message))
        return SaveResult::InvalidData;

    // 修改前先确认记录仍存在（可能已被别处删除）
    if (!isNew && !exists(patient.id)) {
        if (message)
            *message = QStringLiteral("要修改的患者 %1 已不存在，可能已被删除，请刷新列表。")
                           .arg(patient.id);
        return SaveResult::NotFound;
    }

    QSqlDatabase db = DatabaseManager::instance().database();
    QSqlQuery query(db);

    // 身份证号唯一性（表上也有 UNIQUE 约束，这里先查是为了给出更友好的提示）
    query.prepare(QStringLiteral("SELECT ID FROM Patient WHERE ID_CARD = ?"));
    query.addBindValue(patient.idCard);
    if (!query.exec()) {
        if (message)
            *message = QStringLiteral("校验身份证号失败：%1").arg(query.lastError().text());
        return SaveResult::DbError;
    }
    if (query.next() && (isNew || query.value(0).toString() != patient.id)) {
        if (message)
            *message = QStringLiteral("身份证号 %1 已被患者 %2 使用，不能重复登记。")
                           .arg(patient.idCard, query.value(0).toString());
        return SaveResult::DuplicateIdCard;
    }

    if (isNew) {
        if (patient.id.isEmpty())
            patient.id = nextId();

        query.prepare(QStringLiteral("SELECT COUNT(*) FROM Patient WHERE ID = ?"));
        query.addBindValue(patient.id);
        if (query.exec() && query.next() && query.value(0).toInt() > 0) {
            if (message)
                *message = QStringLiteral("患者编号 %1 已存在。").arg(patient.id);
            return SaveResult::DuplicateId;
        }
    }

    if (!DatabaseManager::instance().beginTransaction()) {
        if (message)
            *message = QStringLiteral("无法开启事务：%1").arg(db.lastError().text());
        return SaveResult::DbError;
    }

    bool ok = false;
    if (isNew) {
        query.prepare(QStringLiteral(
            "INSERT INTO Patient (ID, ID_CARD, NAME, SEX, DOB, AGE, HEIGHT, WEIGHT, "
            "MOBILEPHONE, DEPARTMENT_ID) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
        query.addBindValue(patient.id);
        query.addBindValue(patient.idCard);
        query.addBindValue(patient.name);
        query.addBindValue(patient.sex);
        query.addBindValue(patient.dob.toString(Qt::ISODate));
        query.addBindValue(patient.age);
        query.addBindValue(patient.height);
        query.addBindValue(patient.weight);
        query.addBindValue(patient.mobilePhone);
        query.addBindValue(patient.departmentId);
        ok = query.exec();
    } else {
        query.prepare(QStringLiteral(
            "UPDATE Patient SET ID_CARD = ?, NAME = ?, SEX = ?, DOB = ?, AGE = ?, HEIGHT = ?, "
            "WEIGHT = ?, MOBILEPHONE = ?, DEPARTMENT_ID = ? WHERE ID = ?"));
        query.addBindValue(patient.idCard);
        query.addBindValue(patient.name);
        query.addBindValue(patient.sex);
        query.addBindValue(patient.dob.toString(Qt::ISODate));
        query.addBindValue(patient.age);
        query.addBindValue(patient.height);
        query.addBindValue(patient.weight);
        query.addBindValue(patient.mobilePhone);
        query.addBindValue(patient.departmentId);
        query.addBindValue(patient.id);
        ok = query.exec();
    }

    if (!ok) {
        const QString detail = query.lastError().text();
        DatabaseManager::instance().rollback();
        if (message)
            *message = QStringLiteral("写入数据库失败：%1").arg(detail);
        return SaveResult::DbError;
    }

    DatabaseManager::instance().logEvent(
        QString(), QString(),
        isNew ? QStringLiteral("INSERT") : QStringLiteral("UPDATE"),
        QStringLiteral("%1患者 %2").arg(isNew ? QStringLiteral("新增") : QStringLiteral("修改"),
                                        describe(patient)));

    if (!DatabaseManager::instance().commit()) {
        const QString detail = db.lastError().text();
        DatabaseManager::instance().rollback();
        if (message)
            *message = QStringLiteral("提交事务失败：%1").arg(detail);
        return SaveResult::DbError;
    }

    if (message)
        *message = isNew ? QStringLiteral("已新增患者 %1。").arg(describe(patient))
                         : QStringLiteral("已保存患者 %1 的修改。").arg(describe(patient));
    return SaveResult::Ok;
}

bool PatientDao::remove(const QString &id, QString *message)
{
    if (!DatabaseManager::instance().isOpen()) {
        if (message)
            *message = QStringLiteral("数据库未连接，无法删除。");
        return false;
    }
    if (!exists(id)) {
        if (message)
            *message = QStringLiteral("患者 %1 已不存在，可能已被删除，请刷新列表。").arg(id);
        return false;
    }

    Patient patient;
    load(id, &patient);

    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(QStringLiteral("DELETE FROM Patient WHERE ID = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        if (message)
            *message = QStringLiteral("删除失败：%1").arg(query.lastError().text());
        return false;
    }

    DatabaseManager::instance().logEvent(QString(), QString(),
                                         QStringLiteral("DELETE"),
                                         QStringLiteral("删除患者 %1").arg(describe(patient)));
    if (message)
        *message = QStringLiteral("已删除患者 %1。").arg(describe(patient));
    return true;
}

bool PatientDao::load(const QString &id, Patient *patient, QString *message)
{
    if (!DatabaseManager::instance().isOpen()) {
        if (message)
            *message = QStringLiteral("数据库未连接。");
        return false;
    }

    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(QStringLiteral(
        "SELECT ID, ID_CARD, NAME, SEX, DOB, AGE, HEIGHT, WEIGHT, MOBILEPHONE, "
        "DEPARTMENT_ID, CREATEDTIMESTAMP FROM Patient WHERE ID = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        if (message)
            *message = QStringLiteral("查询患者失败：%1").arg(query.lastError().text());
        return false;
    }
    if (!query.next())
        return false;

    Patient p;
    p.id = query.value(0).toString();
    p.idCard = query.value(1).toString();
    p.name = query.value(2).toString();
    p.sex = query.value(3).toInt();
    p.dob = QDate::fromString(query.value(4).toString(), Qt::ISODate);
    p.age = query.value(5).toInt();
    p.height = query.value(6).toDouble();
    p.weight = query.value(7).toDouble();
    p.mobilePhone = query.value(8).toString();
    p.departmentId = query.value(9).toString();
    p.createdTimestamp = query.value(10).toString();
    if (patient)
        *patient = p;
    return true;
}

bool PatientDao::exists(const QString &id)
{
    if (!DatabaseManager::instance().isOpen())
        return false;
    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM Patient WHERE ID = ?"));
    query.addBindValue(id);
    if (!query.exec() || !query.next())
        return false;
    return query.value(0).toInt() > 0;
}

QString PatientDao::nextId()
{
    const QString prefix = QStringLiteral("P%1").arg(QDate::currentDate().year());
    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(QStringLiteral(
        "SELECT MAX(CAST(SUBSTR(ID, 6) AS INTEGER)) FROM Patient WHERE ID LIKE ?"));
    query.addBindValue(prefix + QStringLiteral("%"));
    int maxSeq = 0;
    if (query.exec() && query.next() && !query.value(0).isNull())
        maxSeq = query.value(0).toInt();

    int seq = maxSeq + 1;
    while (true) {
        const QString candidate = prefix + QStringLiteral("%1").arg(seq, 3, 10, QLatin1Char('0'));
        QSqlQuery check(DatabaseManager::instance().database());
        check.prepare(QStringLiteral("SELECT COUNT(*) FROM Patient WHERE ID = ?"));
        check.addBindValue(candidate);
        if (check.exec() && check.next() && check.value(0).toInt() == 0)
            return candidate;
        ++seq;
    }
}

int PatientDao::totalCount()
{
    if (!DatabaseManager::instance().isOpen())
        return 0;
    QSqlQuery query(DatabaseManager::instance().database());
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM Patient")) || !query.next())
        return 0;
    return query.value(0).toInt();
}

int PatientDao::countByFilter(const QString &keyword, const QString &departmentId)
{
    if (!DatabaseManager::instance().isOpen())
        return 0;

    QString sql = QStringLiteral("SELECT COUNT(*) FROM Patient WHERE 1 = 1");
    if (!keyword.trimmed().isEmpty())
        sql += QStringLiteral(" AND (NAME LIKE ? OR ID LIKE ? OR ID_CARD LIKE ? OR MOBILEPHONE LIKE ?)");
    if (!departmentId.isEmpty())
        sql += QStringLiteral(" AND DEPARTMENT_ID = ?");

    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(sql);
    if (!keyword.trimmed().isEmpty()) {
        const QString like = QStringLiteral("%%%1%%").arg(keyword.trimmed());
        query.addBindValue(like);
        query.addBindValue(like);
        query.addBindValue(like);
        query.addBindValue(like);
    }
    if (!departmentId.isEmpty())
        query.addBindValue(departmentId);
    if (!query.exec() || !query.next())
        return 0;
    return query.value(0).toInt();
}

QHash<QString, QString> PatientDao::departmentMap()
{
    QHash<QString, QString> map;
    if (!DatabaseManager::instance().isOpen())
        return map;
    QSqlQuery query(DatabaseManager::instance().database());
    if (!query.exec(QStringLiteral("SELECT ID, NAME FROM Department ORDER BY NAME")))
        return map;
    while (query.next())
        map.insert(query.value(0).toString(), query.value(1).toString());
    return map;
}

QStringList PatientDao::departmentNames()
{
    QStringList names;
    const QHash<QString, QString> map = departmentMap();
    for (auto it = map.constBegin(); it != map.constEnd(); ++it)
        names << it.value();
    names.sort();
    return names;
}

QString PatientDao::departmentName(const QString &departmentId)
{
    if (departmentId.isEmpty())
        return QString();
    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(QStringLiteral("SELECT NAME FROM Department WHERE ID = ?"));
    query.addBindValue(departmentId);
    if (query.exec() && query.next())
        return query.value(0).toString();
    return departmentId;  // 找不到时退回显示编号，便于排查
}
