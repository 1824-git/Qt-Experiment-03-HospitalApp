#include "appinfo.h"
#include "db/databasemanager.h"
#include "tests/demoshots.h"
#include "tests/guideddemo.h"
#include "tests/selftest.h"
#include "ui/dialogservice.h"
#include "ui/mainwindow.h"
#include "ui/theme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>

#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#endif

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("HospitalApp"));
    QApplication::setApplicationVersion(AppInfo::appVersion());
    QApplication::setOrganizationName(QStringLiteral("DGUT-CS"));
    app.setStyleSheet(appStyleSheet());

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("实验3：医院诊疗系统用户信息管理（Qt SQL + View/Model）"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption dbOption({QStringLiteral("d"), QStringLiteral("db")},
                                QStringLiteral("指定数据库文件路径"), QStringLiteral("path"));
    QCommandLineOption freshOption(QStringLiteral("fresh"),
                                   QStringLiteral("启动前删除旧数据库文件，重新建库并写入演示数据"));
    QCommandLineOption selftestOption(QStringLiteral("selftest"),
                                      QStringLiteral("运行自动化测试（数据一致性 / 异常场景）后退出"));
    QCommandLineOption shotsOption(QStringLiteral("demo-shots"),
                                   QStringLiteral("按脚本生成演示截图后退出"), QStringLiteral("dir"));
    QCommandLineOption guidedOption(QStringLiteral("guided"),
                                    QStringLiteral("以人工节奏驱动演示（移动鼠标、逐字输入），用于录屏"));
    parser.addOptions({dbOption, freshOption, selftestOption, shotsOption, guidedOption});
    parser.process(app);

    const QString defaultDb = QDir(QCoreApplication::applicationDirPath())
                                  .absoluteFilePath(AppInfo::databaseFileName());
    const QString dbPath = parser.isSet(dbOption) ? parser.value(dbOption) : defaultDb;

    if (parser.isSet(freshOption))
        QFile::remove(dbPath);

    const bool headless = parser.isSet(selftestOption) || parser.isSet(shotsOption)
        || parser.isSet(guidedOption);
    if (!headless) {
#ifdef Q_OS_WIN
        // GUI 模式隐藏控制台窗口（程序以控制台子系统构建，便于命令行运行测试）
        FreeConsole();
#endif
    }

    if (parser.isSet(selftestOption))
        return runSelfTest(dbPath);

    if (parser.isSet(shotsOption))
        return runDemoShots(dbPath, parser.value(shotsOption));

    if (parser.isSet(guidedOption))
        return runGuidedDemo(dbPath);

    // 先连接数据库，再构建界面：这样各页的 QSqlTableModel 在创建时连接已就绪
    QString error;
    const bool opened = DatabaseManager::instance().open(dbPath, &error);

    MainWindow window(dbPath);
    window.show();

    if (!opened) {
        // 数据库连接失败：明确提示原因，并允许用户重试
        DialogService::critical(
            &window, QStringLiteral("数据库连接失败"),
            QStringLiteral("%1\n\n程序将以“未连接”状态运行，登录与数据功能不可用。"
                           "请检查数据库文件路径、目录权限，"
                           "或 Qt 安装目录下 plugins/sqldrivers/qsqlite.dll 是否完整。")
                .arg(error));
        while (true) {
            const bool retry = DialogService::confirm(
                &window, QStringLiteral("重试连接"),
                QStringLiteral("要重新尝试连接数据库吗？"), QStringLiteral("重试"),
                QStringLiteral("退出程序"));
            if (!retry)
                return 1;
            if (window.openDatabase(&error))
                break;
            DialogService::critical(&window, QStringLiteral("数据库连接失败"), error);
        }
    }
    window.showLogin();

    return app.exec();
}
