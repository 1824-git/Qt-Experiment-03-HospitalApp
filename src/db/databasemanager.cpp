#include "db/databasemanager.h"

#include <QCryptographicHash>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QTextStream>
#include <QVariant>

namespace {

constexpr auto kConnectionName = "hospital-main-connection";

// 把脚本按分号切成单条语句（忽略字符串常量里的分号），供 QSqlQuery::exec 逐条执行。
QStringList splitStatements(const QString &script)
{
    QStringList statements;
    QString current;
    bool insideString = false;
    for (const QChar ch : script) {
        if (ch == QLatin1Char('\''))
            insideString = !insideString;
        if (ch == QLatin1Char(';') && !insideString) {
            if (!current.trimmed().isEmpty())
                statements << current.trimmed();
            current.clear();
            continue;
        }
        current.append(ch);
    }
    if (!current.trimmed().isEmpty())
        statements << current.trimmed();
    return statements;
}

QString shorten(const QString &text, int length = 70)
{
    return text.size() <= length ? text : text.left(length) + QStringLiteral("…");
}

} // namespace

DatabaseManager &DatabaseManager::instance()
{
    static DatabaseManager manager;
    return manager;
}

DatabaseManager::DatabaseManager(QObject *parent)
    : QObject(parent)
    , m_connectionName(QString::fromLatin1(kConnectionName))
{
}

DatabaseManager::~DatabaseManager()
{
    // QApplication 析构之后 Qt 会拒绝再访问 QSqlDatabase（"requires a QCoreApplication"），
    // 因此进程退出时才析构的单例只在应用对象仍存在时关闭连接。
    if (QCoreApplication::instance())
        close();
}

bool DatabaseManager::open(const QString &filePath, QString *error)
{
    m_lastError.clear();
    m_path = filePath;

    auto fail = [this, error](const QString &message) {
        m_lastError = message;
        if (error)
            *error = message;
        emit connectionFailed(message);
        return false;
    };

    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        return fail(QStringLiteral("未加载 Qt SQLite 驱动（QSQLITE）。\n请确认 Qt 安装目录下的 "
                                   "plugins/sqldrivers/qsqlite.dll 存在且可被程序找到。"));
    }

    const QFileInfo info(filePath);
    QDir parentDir = info.absoluteDir();
    if (!parentDir.exists() && !parentDir.mkpath(QStringLiteral("."))) {
        return fail(QStringLiteral("无法创建数据库目录：\n%1").arg(parentDir.absolutePath()));
    }

    QSqlDatabase db = connection();
    if (db.isOpen())
        db.close();
    db.setDatabaseName(filePath);
    if (!db.open()) {
        const QString detail = db.lastError().text().trimmed();
        return fail(QStringLiteral("无法打开数据库：\n%1\n\n%2")
                        .arg(QDir::toNativeSeparators(filePath),
                             detail.isEmpty() ? QStringLiteral("（无更多信息）") : detail));
    }

    {
        QSqlQuery pragma(db);
        pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    }

    // 首次运行（库文件不存在或缺少数据表）时建库并写入演示数据
    if (!tableExists(QStringLiteral("Patient"))) {
        QString scriptError;
        if (!executeScript(QStringLiteral(":/sql/schema.sql"), &scriptError)) {
            close();
            return fail(QStringLiteral("创建数据表失败。\n\n%1").arg(scriptError));
        }
        if (!executeScript(QStringLiteral(":/sql/seed.sql"), &scriptError)) {
            close();
            return fail(QStringLiteral("写入初始数据失败。\n\n%1").arg(scriptError));
        }
    }

    return true;
}

void DatabaseManager::close()
{
    if (!QSqlDatabase::contains(m_connectionName)) {
        m_path.clear();
        return;
    }
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (db.isOpen())
        db.close();
    m_path.clear();
}

QSqlDatabase DatabaseManager::connection()
{
    if (!QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase created = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
        created.setConnectOptions(QString());   // 占位，真正的路径在 open() 中设置
    }
    return QSqlDatabase::database(m_connectionName, false);
}

bool DatabaseManager::isOpen() const
{
    if (!QSqlDatabase::contains(m_connectionName))
        return false;
    const QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    return db.isValid() && db.isOpen();
}

QString DatabaseManager::filePath() const
{
    return m_path;
}

QString DatabaseManager::lastError() const
{
    return m_lastError;
}

QSqlDatabase DatabaseManager::database() const
{
    return QSqlDatabase::database(m_connectionName, false);
}

bool DatabaseManager::logEvent(const QString &userId,
                               const QString &userName,
                               const QString &event,
                               const QString &detail)
{
    if (!isOpen())
        return false;

    // 未显式指定操作者时，使用当前登录用户
    const QString effectiveUserId = userId.isEmpty() ? m_currentUserId : userId;
    const QString effectiveUserName = userName.isEmpty() ? m_currentUserName : userName;

    QSqlQuery query(database());
    query.prepare(QStringLiteral(
        "INSERT INTO History (USER_ID, USERNAME, EVENT, DETAIL) VALUES (?, ?, ?, ?)"));
    query.addBindValue(effectiveUserId);
    query.addBindValue(effectiveUserName.isEmpty() ? QStringLiteral("system") : effectiveUserName);
    query.addBindValue(event);
    query.addBindValue(detail);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return false;
    }
    return true;
}

void DatabaseManager::setCurrentUser(const QString &userId, const QString &userName)
{
    m_currentUserId = userId;
    m_currentUserName = userName;
}

QString DatabaseManager::sha256(const QString &text)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256).toHex());
}

bool DatabaseManager::beginTransaction()
{
    if (!isOpen())
        return false;
    return database().transaction();
}

bool DatabaseManager::commit()
{
    if (!isOpen())
        return false;
    return database().commit();
}

bool DatabaseManager::rollback()
{
    if (!isOpen())
        return false;
    return database().rollback();
}

int DatabaseManager::rowCount(const QString &tableName)
{
    if (!isOpen())
        return 0;
    QSqlQuery query(database());
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM %1").arg(tableName)) || !query.next())
        return 0;
    return query.value(0).toInt();
}

bool DatabaseManager::executeScript(const QString &resourcePath, QString *error)
{
    QFile file(resourcePath);

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error)
            *error = QStringLiteral("无法读取建库脚本 %1：%2").arg(resourcePath, file.errorString());
        return false;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    const QString script = stream.readAll();
    file.close();

    QSqlQuery query(database());
    const QStringList statements = splitStatements(script);
    for (const QString &statement : statements) {
        if (!query.exec(statement)) {
            if (error) {
                *error = QStringLiteral("执行语句失败：\n%1\n\n原因：%2")
                             .arg(shorten(statement),
                                  query.lastError().text().trimmed());
            }
            return false;
        }
    }
    return true;
}

bool DatabaseManager::tableExists(const QString &tableName)
{
    if (!isOpen())
        return false;

    QSqlQuery query(database());
    query.prepare(QStringLiteral(
        "SELECT name FROM sqlite_master WHERE type = 'table' AND name = ?"));
    query.addBindValue(tableName);
    if (!query.exec())
        return false;
    return query.next();
}
