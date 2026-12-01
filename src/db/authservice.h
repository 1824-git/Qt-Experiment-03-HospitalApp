#ifndef AUTHSERVICE_H
#define AUTHSERVICE_H

#include <QDateTime>
#include <QHash>
#include <QString>

// 登录认证服务：负责校验凭据、统计失败次数、锁定账号，并写入操作记录。
// 与界面无关（MVC 中的 Model/业务层），界面只拿 Outcome 显示结果。
class AuthService
{
public:
    enum class Result {
        Ok,             // 登录成功
        EmptyInput,     // 用户名或口令为空
        NoSuchUser,     // 用户不存在
        WrongPassword,  // 口令错误
        Locked,         // 失败次数过多，暂时锁定
        DbError         // 数据库查询失败
    };

    struct Outcome {
        Result result = Result::DbError;
        QString message;
        QString userId;
        QString userName;
        QString fullName;
        QString role;
        int remainingAttempts = 0;
        int lockSeconds = 0;
    };

    static constexpr int kMaxAttempts = 5;      // 允许连续失败次数
    static constexpr int kLockSeconds = 60;     // 锁定时长

    Outcome login(const QString &userName, const QString &password);
    void logout(const QString &userId, const QString &userName);

    // 测试 / 演示辅助：清空失败计数与锁定状态
    void resetAttempts();
    int failureCount(const QString &userName) const;

private:
    QHash<QString, int> m_failures;
    QHash<QString, QDateTime> m_lockedUntil;
};

#endif // AUTHSERVICE_H
