#include "db/authservice.h"

#include "db/databasemanager.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

AuthService::Outcome AuthService::login(const QString &userName, const QString &password)
{
    Outcome outcome;

    const QString name = userName.trimmed();
    if (name.isEmpty() || password.isEmpty()) {
        outcome.result = Result::EmptyInput;
        outcome.message = (name.isEmpty() && password.isEmpty())
            ? QStringLiteral("请输入用户名和密码。")
            : (name.isEmpty() ? QStringLiteral("请输入用户名。")
                              : QStringLiteral("请输入密码。"));
        return outcome;
    }

    if (!DatabaseManager::instance().isOpen()) {
        outcome.result = Result::DbError;
        outcome.message = QStringLiteral("数据库未连接，无法校验用户身份。");
        return outcome;
    }

    // 1) 锁定检查
    const QDateTime lockedUntil = m_lockedUntil.value(name);
    if (lockedUntil.isValid()) {
        const qint64 remain = QDateTime::currentDateTime().secsTo(lockedUntil);
        if (remain > 0) {
            outcome.result = Result::Locked;
            outcome.lockSeconds = static_cast<int>(remain);
            outcome.message = QStringLiteral("该账号已连续 %1 次登录失败，已锁定，请 %2 秒后再试。")
                                  .arg(kMaxAttempts)
                                  .arg(remain);
            return outcome;
        }
        m_lockedUntil.remove(name);
        m_failures.remove(name);
    }

    // 2) 查询用户（参数化查询，避免 SQL 注入）
    QSqlQuery query(DatabaseManager::instance().database());
    query.prepare(QStringLiteral(
        "SELECT ID, FULLNAME, USERNAME, PASSWORD, ROLE FROM User WHERE USERNAME = ?"));
    query.addBindValue(name);
    if (!query.exec()) {
        outcome.result = Result::DbError;
        outcome.message = QStringLiteral("查询用户失败：%1").arg(query.lastError().text());
        return outcome;
    }

    if (!query.next()) {
        const int failures = ++m_failures[name];
        outcome.result = Result::NoSuchUser;
        outcome.remainingAttempts = qMax(0, kMaxAttempts - failures);
        outcome.message = QStringLiteral("用户“%1”不存在，请检查用户名。").arg(name);
        if (failures >= kMaxAttempts) {
            m_lockedUntil.insert(name, QDateTime::currentDateTime().addSecs(kLockSeconds));
            outcome.result = Result::Locked;
            outcome.lockSeconds = kLockSeconds;
            outcome.message = QStringLiteral("用户“%1”连续 %2 次登录失败，账号锁定 %3 秒。")
                                  .arg(name).arg(kMaxAttempts).arg(kLockSeconds);
        }
        DatabaseManager::instance().logEvent(QString(), name, QStringLiteral("LOGIN_FAIL"),
                                             QStringLiteral("用户名不存在"));
        return outcome;
    }

    const QString userId   = query.value(0).toString();
    const QString fullName = query.value(1).toString();
    const QString userNameInDb = query.value(2).toString();
    const QString storedPwd = query.value(3).toString();
    const QString role      = query.value(4).toString();

    // 3) 口令比对（数据库存的是 SHA-256 摘要）
    if (DatabaseManager::sha256(password).compare(storedPwd, Qt::CaseInsensitive) != 0) {
        const int failures = ++m_failures[name];
        outcome.result = Result::WrongPassword;
        outcome.remainingAttempts = qMax(0, kMaxAttempts - failures);
        outcome.message = QStringLiteral("密码错误，%1 次后该账号将被锁定。")
                              .arg(outcome.remainingAttempts);
        if (failures >= kMaxAttempts) {
            m_lockedUntil.insert(name, QDateTime::currentDateTime().addSecs(kLockSeconds));
            outcome.result = Result::Locked;
            outcome.lockSeconds = kLockSeconds;
            outcome.message = QStringLiteral("密码连续错误 %1 次，账号锁定 %2 秒。")
                                  .arg(kMaxAttempts).arg(kLockSeconds);
        }
        DatabaseManager::instance().logEvent(userId, userNameInDb, QStringLiteral("LOGIN_FAIL"),
                                             QStringLiteral("密码错误（第 %1 次）").arg(failures));
        return outcome;
    }

    // 4) 成功：清空计数并记录登录日志
    m_failures.remove(name);
    m_lockedUntil.remove(name);

    outcome.result = Result::Ok;
    outcome.userId = userId;
    outcome.userName = userNameInDb;
    outcome.fullName = fullName;
    outcome.role = role;
    outcome.message = QStringLiteral("欢迎回来，%1！").arg(fullName);

    DatabaseManager::instance().logEvent(userId, userNameInDb, QStringLiteral("LOGIN"),
                                         QStringLiteral("登录成功"));
    return outcome;
}

void AuthService::logout(const QString &userId, const QString &userName)
{
    if (userId.isEmpty() && userName.isEmpty())
        return;
    DatabaseManager::instance().logEvent(userId, userName, QStringLiteral("LOGOUT"),
                                         QStringLiteral("退出登录"));
}

void AuthService::resetAttempts()
{
    m_failures.clear();
    m_lockedUntil.clear();
}

int AuthService::failureCount(const QString &userName) const
{
    return m_failures.value(userName, 0);
}
