#include "tests/selftest.h"

#include "appinfo.h"
#include "db/authservice.h"
#include "db/databasemanager.h"
#include "db/entitydao.h"
#include "db/patientdao.h"
#include "ui/dialogservice.h"
#include "ui/entitylistpage.h"
#include "ui/historypage.h"
#include "ui/patientdialog.h"
#include "ui/patientpage.h"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlQuery>
#include <QStringList>
#include <QTextStream>
#include <QTimer>

namespace {

QStringList g_log;
bool g_allPassed = true;
int g_passCount = 0;
int g_failCount = 0;

void log(const QString &line)
{
    g_log << line;
    QTextStream(stdout) << line << Qt::endl;
}

void section(const QString &title)
{
    log(QString());
    log(QStringLiteral("== %1 ==").arg(title));
}

void check(bool condition, const QString &name, const QString &detail = QString())
{
    if (condition) {
        ++g_passCount;
        log(QStringLiteral("  [PASS] %1").arg(name));
    } else {
        ++g_failCount;
        g_allPassed = false;
        log(QStringLiteral("  [FAIL] %1%2")
                .arg(name, detail.isEmpty() ? QString() : QStringLiteral("  → ") + detail));
    }
}

Patient makePatient(const QString &name, const QString &idCard, const QString &phone,
                    const QDate &dob, const QString &departmentId)
{
    Patient p;
    p.name = name;
    p.idCard = idCard;
    p.mobilePhone = phone;
    p.dob = dob;
    p.sex = 1;
    p.height = 172.0;
    p.weight = 66.0;
    p.departmentId = departmentId;
    return p;
}

int queryInt(const QString &sql)
{
    QSqlQuery query(DatabaseManager::instance().database());
    if (!query.exec(sql) || !query.next())
        return -1;
    return query.value(0).toInt();
}

QString queryString(const QString &sql)
{
    QSqlQuery query(DatabaseManager::instance().database());
    if (!query.exec(sql) || !query.next())
        return QString();
    return query.value(0).toString();
}

void pumpEvents(int rounds = 3)
{
    for (int i = 0; i < rounds; ++i)
        QCoreApplication::processEvents();
}

} // namespace

int runSelfTest(const QString &dbPath)
{
    const QString path = dbPath;
    QFile::remove(path);
    QFile::remove(path + QStringLiteral("-journal"));

    log(QStringLiteral("医院诊疗系统 · 自动化测试（实验 3）"));
    log(QStringLiteral("Qt 版本：%1").arg(QString::fromLatin1(qVersion())));
    log(QStringLiteral("数据库文件：%1").arg(QDir::toNativeSeparators(path)));

    // 测试期间所有确认框自动选择“确定”，避免阻塞
    DialogService::setHandler([](QMessageBox &) { return int(QMessageBox::Yes); });

    DatabaseManager &db = DatabaseManager::instance();
    AuthService auth;
    auth.resetAttempts();

    // ---------------------------------------------------------------- 建库
    section(QStringLiteral("1. 数据库连接与建库"));
    QString error;
    const bool opened = db.open(path, &error);
    check(opened, QStringLiteral("首次运行自动建库并连接成功"), error);
    if (!opened) {
        log(QStringLiteral("无法继续测试。"));
        return 1;
    }
    check(db.rowCount(QStringLiteral("Patient")) == 12, QStringLiteral("Patient 初始 12 条记录"),
          QString::number(db.rowCount(QStringLiteral("Patient"))));
    check(db.rowCount(QStringLiteral("Doctor")) == 4, QStringLiteral("Doctor 初始 4 条记录"));
    check(db.rowCount(QStringLiteral("Department")) == 5, QStringLiteral("Department 初始 5 条记录"));
    check(db.rowCount(QStringLiteral("User")) == 2, QStringLiteral("User 初始 2 个账号"));
    check(queryInt(QStringLiteral("PRAGMA foreign_keys")) == 1, QStringLiteral("外键约束已开启"));
    check(queryString(QStringLiteral("SELECT NAME FROM Department WHERE ID = 'DEP01'"))
              == QStringLiteral("内科"),
          QStringLiteral("可读到科室名称，中文无乱码"));

    // ---------------------------------------------------------------- 登录
    section(QStringLiteral("2. 登录检测（正确 / 错误凭据 / 锁定）"));
    auto outcome = auth.login(QString(), QString());
    check(outcome.result == AuthService::Result::EmptyInput, QStringLiteral("空用户名/密码被拦截"),
          outcome.message);

    outcome = auth.login(QStringLiteral("nobody"), QStringLiteral("123456"));
    check(outcome.result == AuthService::Result::NoSuchUser, QStringLiteral("不存在的用户被区分"),
          outcome.message);

    outcome = auth.login(QStringLiteral("admin"), QStringLiteral("000000"));
    check(outcome.result == AuthService::Result::WrongPassword, QStringLiteral("密码错误被区分"),
          outcome.message);
    check(outcome.remainingAttempts == 4, QStringLiteral("失败后剩余尝试次数递减"),
          QString::number(outcome.remainingAttempts));

    outcome = auth.login(QStringLiteral("admin"), QStringLiteral("123456"));
    check(outcome.result == AuthService::Result::Ok, QStringLiteral("正确凭据登录成功"), outcome.message);
    check(outcome.fullName == QStringLiteral("系统管理员"), QStringLiteral("返回用户姓名"),
          outcome.fullName);
    check(outcome.role == QStringLiteral("admin"), QStringLiteral("返回用户角色"));

    auth.resetAttempts();
    AuthService::Outcome last;
    for (int i = 1; i <= AuthService::kMaxAttempts; ++i)
        last = auth.login(QStringLiteral("admin"), QStringLiteral("bad-pass"));
    check(last.result == AuthService::Result::Locked, QStringLiteral("连续 5 次失败后账号锁定"),
          last.message);

    outcome = auth.login(QStringLiteral("admin"), QStringLiteral("123456"));
    check(outcome.result == AuthService::Result::Locked,
          QStringLiteral("锁定期间即使密码正确也拒绝登录"), outcome.message);

    auth.resetAttempts();
    outcome = auth.login(QStringLiteral("chenxm"), QStringLiteral("123456"));
    check(outcome.result == AuthService::Result::Ok, QStringLiteral("重置后医生账号可登录"));
    check(queryInt(QStringLiteral("SELECT COUNT(*) FROM History WHERE EVENT = 'LOGIN'")) >= 2,
          QStringLiteral("登录成功写入 History 记录"));

    // ---------------------------------------------------------------- 字段校验
    section(QStringLiteral("3. 患者字段校验"));
    const Patient valid = makePatient(QStringLiteral("测试患者"), QStringLiteral("441901199001011234"),
                                      QStringLiteral("13800138000"), QDate(1990, 1, 1),
                                      QStringLiteral("DEP01"));
    QString message;
    check(PatientDao::validate(valid, &message), QStringLiteral("合法记录通过校验"), message);

    Patient broken = valid;
    broken.name = QString();
    check(!PatientDao::validate(broken, &message), QStringLiteral("空姓名被拒绝"), message);

    broken = valid;
    broken.idCard = QStringLiteral("44190119900101123");
    check(!PatientDao::validate(broken, &message), QStringLiteral("17 位身份证号被拒绝"), message);

    broken = valid;
    broken.dob = QDate::currentDate().addDays(1);
    check(!PatientDao::validate(broken, &message), QStringLiteral("未来出生日期被拒绝"), message);

    broken = valid;
    broken.mobilePhone = QStringLiteral("2380013800");
    check(!PatientDao::validate(broken, &message), QStringLiteral("非法手机号被拒绝"), message);

    broken = valid;
    broken.height = 999.0;
    check(!PatientDao::validate(broken, &message), QStringLiteral("异常身高被拒绝"), message);

    broken = valid;
    broken.departmentId = QStringLiteral("DEP99");
    check(!PatientDao::validate(broken, &message), QStringLiteral("不存在的科室被拒绝"), message);

    // ---------------------------------------------------------------- DAO 增删改
    section(QStringLiteral("4. 患者增 / 改 / 删与数据一致性"));
    const int baseCount = PatientDao::totalCount();
    Patient created = valid;
    if (created.id.isEmpty())
        created.id = PatientDao::nextId();
    check(created.id.startsWith(QStringLiteral("P")), QStringLiteral("自动生成患者编号"), created.id);

    PatientDao::SaveResult saveResult = PatientDao::save(created, true, &message);
    check(saveResult == PatientDao::SaveResult::Ok, QStringLiteral("新增患者成功"), message);
    check(PatientDao::totalCount() == baseCount + 1, QStringLiteral("数据库记录数 +1"));
    check(PatientDao::exists(created.id), QStringLiteral("新记录可按编号查到"));

    Patient loaded;
    check(PatientDao::load(created.id, &loaded), QStringLiteral("load() 读回新记录"));
    check(loaded.name == created.name, QStringLiteral("姓名回读一致"), loaded.name);
    int expectedAge = 0;
    PatientDao::ageFromDob(created.dob, &expectedAge);
    check(loaded.age == expectedAge, QStringLiteral("年龄按出生日期计算并入库"),
          QStringLiteral("数据库中 %1 岁，期望 %2 岁").arg(loaded.age).arg(expectedAge));

    Patient duplicate = valid;
    duplicate.id = QString();
    duplicate.name = QStringLiteral("重复身份证");
    saveResult = PatientDao::save(duplicate, true, &message);
    check(saveResult == PatientDao::SaveResult::DuplicateIdCard,
          QStringLiteral("重复身份证号被拒绝"), message);

    Patient duplicateId = makePatient(QStringLiteral("重复编号"),
                                      QStringLiteral("441901199002021236"),
                                      QStringLiteral("13800138002"), QDate(1990, 2, 2),
                                      QStringLiteral("DEP02"));
    duplicateId.id = created.id;
    saveResult = PatientDao::save(duplicateId, true, &message);
    check(saveResult == PatientDao::SaveResult::DuplicateId, QStringLiteral("重复患者编号被拒绝"),
          message);

    Patient edited = loaded;
    edited.mobilePhone = QStringLiteral("13900139999");
    edited.weight = 68.5;
    saveResult = PatientDao::save(edited, false, &message);
    check(saveResult == PatientDao::SaveResult::Ok, QStringLiteral("修改患者成功"), message);
    Patient reloaded;
    PatientDao::load(created.id, &reloaded);
    check(reloaded.mobilePhone == QStringLiteral("13900139999"), QStringLiteral("修改后的手机号已写入数据库"));
    check(qFuzzyCompare(reloaded.weight, 68.5), QStringLiteral("修改后的体重已写入数据库"));

    Patient ghost = loaded;
    ghost.id = QStringLiteral("P9999999");
    saveResult = PatientDao::save(ghost, false, &message);
    check(saveResult == PatientDao::SaveResult::NotFound, QStringLiteral("修改不存在的记录被识别"), message);

    check(PatientDao::remove(created.id, &message), QStringLiteral("删除患者成功"), message);
    check(PatientDao::totalCount() == baseCount, QStringLiteral("删除后记录数恢复"));
    check(!PatientDao::remove(created.id, &message), QStringLiteral("重复删除被拒绝并给出提示"), message);

    // ---------------------------------------------------------------- 模型与视图
    section(QStringLiteral("5. View/Model：列表、查询、代理编辑"));
    PatientPage page;
    page.refreshData();
    check(page.visibleRows() == 12, QStringLiteral("列表默认显示 12 条记录"),
          QString::number(page.visibleRows()));

    page.setSearchText(QStringLiteral("张"));
    page.triggerSearch();
    check(page.visibleRows() == 1, QStringLiteral("按姓名模糊查询命中 1 条"),
          QString::number(page.visibleRows()));
    check(page.hintText().contains(QStringLiteral("查询条件")), QStringLiteral("查询条件显示在界面状态里"),
          page.hintText());

    page.setSearchText(QStringLiteral("不存在的患者XYZ"));
    page.triggerSearch();
    check(page.visibleRows() == 0, QStringLiteral("查询无结果时列表为空"),
          QString::number(page.visibleRows()));
    check(page.countText().contains(QStringLiteral("0")), QStringLiteral("空结果时计数显示 0"),
          page.countText());

    page.triggerReset();
    check(page.visibleRows() == 12, QStringLiteral("重置后恢复全部 12 条"));

    page.selectDepartment(QStringLiteral("DEP03"));
    page.triggerSearch();
    check(page.visibleRows() == 3, QStringLiteral("按科室筛选（儿科 3 人）"),
          QString::number(page.visibleRows()));

    page.triggerReset();

    GenericTableModel *model = page.model();
    const int nameColumn = model->columnOf(QStringLiteral("NAME"));
    const int sexColumn = model->columnOf(QStringLiteral("SEX"));
    const int dobColumn = model->columnOf(QStringLiteral("DOB"));
    const int ageColumn = model->columnOf(QStringLiteral("AGE"));
    const QString firstId = model->data(model->index(0, model->columnOf(QStringLiteral("ID")))).toString();
    const QString firstName = model->data(model->index(0, nameColumn)).toString();

    bool rejected = false;
    QObject::connect(model, &GenericTableModel::editRejected, [&rejected](const QString &) {
        rejected = true;
    });
    const bool emptyNameAccepted = model->setData(model->index(0, nameColumn), QString(), Qt::EditRole);
    check(!emptyNameAccepted && rejected, QStringLiteral("表格内直接把姓名改空会被校验拒绝"));
    check(model->data(model->index(0, nameColumn)).toString() == firstName,
          QStringLiteral("被拒绝的修改不会污染界面数据"));

    const bool sexEdited = model->setData(model->index(0, sexColumn), 0, Qt::EditRole);
    check(sexEdited, QStringLiteral("代理编辑性别成功"));
    check(queryInt(QStringLiteral("SELECT SEX FROM Patient WHERE ID = '%1'").arg(firstId)) == 0,
          QStringLiteral("性别修改已提交到数据库"));

    const QDate newDob(1992, 5, 20);
    const bool dobEdited = model->setData(model->index(0, dobColumn), newDob, Qt::EditRole);
    pumpEvents(4);
    check(dobEdited, QStringLiteral("代理编辑出生日期成功"));
    int recalculated = 0;
    PatientDao::ageFromDob(newDob, &recalculated);
    check(queryInt(QStringLiteral("SELECT AGE FROM Patient WHERE ID = '%1'").arg(firstId)) == recalculated,
          QStringLiteral("出生日期改动后年龄自动重算并入库"),
          QStringLiteral("库中年龄 %1，期望 %2")
              .arg(queryInt(QStringLiteral("SELECT AGE FROM Patient WHERE ID = '%1'").arg(firstId)))
              .arg(recalculated));
    pumpEvents(4);
    check(model->data(model->index(0, ageColumn)).toInt() == recalculated,
          QStringLiteral("界面年龄列同步刷新"));
    check(model->rowCount() == PatientDao::totalCount(),
          QStringLiteral("模型行数与数据库记录数一致"),
          QStringLiteral("模型 %1，数据库 %2").arg(model->rowCount()).arg(PatientDao::totalCount()));

    // ---------------------------------------------------------------- 对话框
    section(QStringLiteral("6. 新增 / 修改对话框"));
    const int beforeDialog = PatientDao::totalCount();
    {
        PatientDialog dialog(nullptr, Patient(), true);
        dialog.setFieldValue(QStringLiteral("name"), QString());
        dialog.saveNow();
        check(!dialog.saved(), QStringLiteral("姓名缺失时保存被拦截"));
        check(!dialog.feedback().isEmpty(), QStringLiteral("对话框给出具体错误提示"), dialog.feedback());
        check(PatientDao::totalCount() == beforeDialog, QStringLiteral("校验失败时数据库未被写入"));

        dialog.setFieldValue(QStringLiteral("name"), QStringLiteral("对话框患者"));
        dialog.setFieldValue(QStringLiteral("idCard"), QStringLiteral("441901199505051238"));
        dialog.setFieldValue(QStringLiteral("phone"), QStringLiteral("13700137000"));
        dialog.setFieldValue(QStringLiteral("dob"), QDate(1995, 5, 5));
        dialog.setFieldValue(QStringLiteral("sex"), 1);
        dialog.setFieldValue(QStringLiteral("height"), 173.0);
        dialog.setFieldValue(QStringLiteral("weight"), 64.0);
        dialog.setFieldValue(QStringLiteral("department"), QStringLiteral("DEP04"));
        dialog.saveNow();
        check(dialog.saved(), QStringLiteral("补齐必填项后保存成功"), dialog.feedback());
        check(PatientDao::totalCount() == beforeDialog + 1, QStringLiteral("对话框保存后数据库 +1"));
        check(!dialog.patient().id.isEmpty(), QStringLiteral("返回新记录编号"), dialog.patient().id);
        QString ignored;
        PatientDao::remove(dialog.patient().id, &ignored);
    }

    // ---------------------------------------------------------------- 医生 / 科室
    section(QStringLiteral("7. 医生与科室管理（选做）"));
    EntityListPage doctorPage(EntityListPage::doctorSpec());
    doctorPage.refreshData();
    check(doctorPage.model()->rowCount() == 4, QStringLiteral("医生列表 4 条"),
          QString::number(doctorPage.model()->rowCount()));

    QVariantMap doctor;
    doctor.insert(QStringLiteral("EMPLOYEE_NO"), QStringLiteral("EMP005"));
    doctor.insert(QStringLiteral("NAME"), QStringLiteral("测试医生"));
    doctor.insert(QStringLiteral("DEPARTMENT_ID"), QStringLiteral("DEP02"));
    doctor.insert(QStringLiteral("TITLE"), QStringLiteral("住院医师"));
    doctor.insert(QStringLiteral("PHONE"), QStringLiteral("13500135000"));
    check(doctorPage.saveRecord(QStringLiteral("D005"), doctor, true, &message),
          QStringLiteral("新增医生成功"), message);
    check(doctorPage.model()->rowCount() == 5, QStringLiteral("医生列表刷新为 5 条"),
          QString::number(doctorPage.model()->rowCount()));

    QVariantMap duplicateDoctor = doctor;
    duplicateDoctor.insert(QStringLiteral("NAME"), QStringLiteral("重复工号医生"));
    check(!doctorPage.saveRecord(QStringLiteral("D006"), duplicateDoctor, true, &message),
          QStringLiteral("重复工号被拒绝"), message);

    check(doctorPage.removeRecord(QStringLiteral("D005"), &message), QStringLiteral("删除医生成功"),
          message);

    EntityListPage departmentPage(EntityListPage::departmentSpec());
    departmentPage.refreshData();
    check(departmentPage.model()->rowCount() == 5, QStringLiteral("科室列表 5 条"));

    check(!departmentPage.removeRecord(QStringLiteral("DEP01"), &message),
          QStringLiteral("删除仍被引用的科室被外键拒绝"), message);
    check(message.contains(QStringLiteral("外键")), QStringLiteral("外键错误给出中文提示"), message);

    QVariantMap department;
    department.insert(QStringLiteral("NAME"), QStringLiteral("康复科"));
    department.insert(QStringLiteral("LOCATION"), QStringLiteral("住院楼 2 层"));
    department.insert(QStringLiteral("PHONE"), QStringLiteral("0769-22861099"));
    check(departmentPage.saveRecord(QStringLiteral("DEP99"), department, true, &message),
          QStringLiteral("新增科室成功"), message);
    check(departmentPage.removeRecord(QStringLiteral("DEP99"), &message),
          QStringLiteral("删除未被引用的科室成功"), message);

    // ---------------------------------------------------------------- 操作记录
    section(QStringLiteral("8. 操作记录"));
    check(queryInt(QStringLiteral("SELECT COUNT(*) FROM History")) > 0,
          QStringLiteral("History 表有记录"));
    check(queryInt(QStringLiteral(
              "SELECT COUNT(*) FROM History WHERE EVENT = 'INSERT'")) > 0,
          QStringLiteral("新增操作被记录"));
    check(queryInt(QStringLiteral(
              "SELECT COUNT(*) FROM History WHERE EVENT = 'DELETE'")) > 0,
          QStringLiteral("删除操作被记录"));
    check(queryInt(QStringLiteral(
              "SELECT COUNT(*) FROM History WHERE EVENT = 'UPDATE'")) > 0,
          QStringLiteral("修改操作被记录"));

    HistoryPage historyPage;
    historyPage.refreshData();
    check(historyPage.model()->rowCount() > 0, QStringLiteral("操作记录页可显示记录"),
          QString::number(historyPage.model()->rowCount()));
    historyPage.selectEventType(QStringLiteral("DELETE"));
    check(historyPage.model()->rowCount() > 0, QStringLiteral("按事件类型筛选操作记录"),
          QString::number(historyPage.model()->rowCount()));

    // ---------------------------------------------------------------- 事务与异常
    section(QStringLiteral("9. 事务与数据库异常"));
    const int beforeTx = PatientDao::totalCount();
    Patient txPatient = makePatient(QStringLiteral("事务回滚测试"),
                                    QStringLiteral("441901199707071234"),
                                    QStringLiteral("13600136000"), QDate(1997, 7, 7),
                                    QStringLiteral("DEP01"));
    txPatient.id = PatientDao::nextId();
    check(db.beginTransaction(), QStringLiteral("开启事务成功"));
    QVariantMap txRecord;
    txRecord.insert(QStringLiteral("ID"), txPatient.id);
    txRecord.insert(QStringLiteral("ID_CARD"), txPatient.idCard);
    txRecord.insert(QStringLiteral("NAME"), txPatient.name);
    txRecord.insert(QStringLiteral("SEX"), 1);
    txRecord.insert(QStringLiteral("DOB"), QStringLiteral("1997-07-07"));
    txRecord.insert(QStringLiteral("AGE"), 29);
    txRecord.insert(QStringLiteral("HEIGHT"), 170.0);
    txRecord.insert(QStringLiteral("WEIGHT"), 60.0);
    txRecord.insert(QStringLiteral("MOBILEPHONE"), txPatient.mobilePhone);
    txRecord.insert(QStringLiteral("DEPARTMENT_ID"), QStringLiteral("DEP01"));
    check(EntityDao::insert(QStringLiteral("Patient"), txRecord, &message),
          QStringLiteral("事务内插入成功"), message);
    check(db.rollback(), QStringLiteral("回滚成功"));
    check(PatientDao::totalCount() == beforeTx, QStringLiteral("回滚后记录数不变"),
          QStringLiteral("%1 vs %2").arg(PatientDao::totalCount()).arg(beforeTx));

    db.close();
    check(!db.isOpen(), QStringLiteral("数据库可正常关闭"));
    QString badError;
    const bool badOpen = db.open(QStringLiteral("Z:/dsh-no-such-dir/hospital.db"), &badError);
    check(!badOpen, QStringLiteral("非法路径连接失败并返回错误"));
    check(!badError.isEmpty(), QStringLiteral("连接失败有明确提示"), badError);
    check(db.open(path, &error), QStringLiteral("恢复连接到测试库"), error);

    // ---------------------------------------------------------------- 一致性汇总
    section(QStringLiteral("10. 增删改查后的一致性"));
    PatientPage finalPage;
    finalPage.refreshData();
    const int sqlCount = queryInt(QStringLiteral("SELECT COUNT(*) FROM Patient"));
    check(finalPage.model()->rowCount() == sqlCount, QStringLiteral("模型行数 == SELECT COUNT(*)"),
          QStringLiteral("%1 vs %2").arg(finalPage.model()->rowCount()).arg(sqlCount));
    check(sqlCount == PatientDao::totalCount(), QStringLiteral("DAO 计数 == SQL 计数"));
    check(queryInt(QStringLiteral("SELECT COUNT(*) FROM Patient WHERE AGE IS NULL")) == 0,
          QStringLiteral("所有患者年龄字段均已填充"));
    check(queryInt(QStringLiteral(
              "SELECT COUNT(*) FROM Patient WHERE DEPARTMENT_ID NOT IN "
              "(SELECT ID FROM Department)")) == 0,
          QStringLiteral("患者科室外键全部有效"));

    db.close();
    QFile::remove(path);
    QFile::remove(path + QStringLiteral("-journal"));

    // ---------------------------------------------------------------- 汇总输出
    log(QString());
    log(QStringLiteral("--------------------------------------------------"));
    log(QStringLiteral("测试结果：通过 %1 项，失败 %2 项").arg(g_passCount).arg(g_failCount));
    log(g_allPassed ? QStringLiteral("结论：全部通过 ✔")
                    : QStringLiteral("结论：存在失败项 ✘"));
    log(QStringLiteral("--------------------------------------------------"));

    const QString logPath = dbPath + QStringLiteral(".selftest.log");
    QFile file(logPath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&file);
        out.setEncoding(QStringConverter::Utf8);
        for (const QString &line : g_log)
            out << line << '\n';
    }

    return g_allPassed ? 0 : 1;
}
