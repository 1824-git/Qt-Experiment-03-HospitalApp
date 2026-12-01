#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QObject>
#include <QSqlDatabase>
#include <QString>

// 数据库服务的单例：负责连接、建库、错误收集与操作记录写入。
// 全局只有一个连接，所有 DAO / Model 都通过 instance().db() / database() 取到同一个连接。
class DatabaseManager : public QObject
{
    Q_OBJECT

public:
    static DatabaseManager &instance();

    // 连接（必要时创建库文件、执行 schema.sql / seed.sql）
    // 失败时返回 false，并通过 error 返回给用户看的中文提示。
    bool open(const QString &filePath, QString *error = nullptr);
    void close();

    bool isOpen() const;
    QString filePath() const;
    QString lastError() const;

    // 具名连接名，DAO / Model 都通过它拿连接，避免多处 addDatabase 冲突
    QSqlDatabase database() const;

    // 确保连接已注册（可早于 open 调用），供 QSqlTableModel 构造时捕获同一个连接
    QSqlDatabase connection();

    // 记录一条操作日志（失败不影响主流程，但会记录 lastError）
    // userId / userName 为空时自动使用当前登录用户
    bool logEvent(const QString &userId,
                  const QString &userName,
                  const QString &event,
                  const QString &detail);

    void setCurrentUser(const QString &userId, const QString &userName);
    QString currentUserId() const { return m_currentUserId; }
    QString currentUserName() const { return m_currentUserName; }

    static QString sha256(const QString &text);

    bool beginTransaction();
    bool commit();
    bool rollback();

    // 统计表行数（表名由代码给出，不接受用户输入）
    int rowCount(const QString &tableName);

signals:
    void connectionFailed(const QString &message);

private:
    explicit DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager() override;

    bool executeScript(const QString &resourcePath, QString *error);
    bool tableExists(const QString &tableName);

    QString m_connectionName;
    QString m_path;
    QString m_lastError;
    QString m_currentUserId;
    QString m_currentUserName;
};

#endif // DATABASEMANAGER_H
