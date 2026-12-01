#include "tests/demoshots.h"

#include "appinfo.h"
#include "db/databasemanager.h"
#include "db/patientdao.h"
#include "ui/apppage.h"
#include "ui/dialogservice.h"
#include "ui/entitylistpage.h"
#include "ui/historypage.h"
#include "ui/loginpage.h"
#include "ui/mainwindow.h"
#include "ui/patientdialog.h"
#include "ui/patientpage.h"

#include <QApplication>
#include <QAbstractItemDelegate>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLineEdit>
#include <QMessageBox>
#include <QScreen>
#include <QTableView>
#include <QThread>
#include <QTimer>

namespace {

QString g_outputDir;
QStringList g_pendingShots;   // 依次抓取接下来弹出的对话框
QStringList g_saved;
QStringList g_failed;

void settle(int milliseconds = 120)
{
    QApplication::processEvents();
    QThread::msleep(static_cast<unsigned long>(milliseconds));
    QApplication::processEvents();
}

bool saveWidget(QWidget *widget, const QString &fileName)
{
    if (!widget)
        return false;
    widget->repaint();
    settle(60);
    const QPixmap pixmap = widget->grab();
    const QString path = QDir(g_outputDir).absoluteFilePath(fileName);
    const bool ok = pixmap.save(path, "PNG");
    if (ok)
        g_saved << fileName;
    else
        g_failed << fileName;
    qInfo().noquote() << (ok ? "saved:  " : "FAILED: ") << fileName
                      << QStringLiteral(" (%1x%2)").arg(pixmap.width()).arg(pixmap.height());
    return ok;
}

// 直接抓取屏幕区域（包含弹出层），再裁剪到窗口范围
// 用于展示“下拉列表展开”这类跨窗口的界面状态。
bool saveScreenWithPopup(QWidget *window, const QString &fileName)
{
    if (!window)
        return false;
    window->raise();
    window->activateWindow();
    settle(250);

    QScreen *screen = window->screen();
    if (!screen)
        return false;

    const QPixmap full = screen->grabWindow(0);
    const qreal dpr = full.devicePixelRatio();
    const QPoint origin = window->mapToGlobal(QPoint(0, 0));
    // 只保留窗口与屏幕可用区域（排除任务栏）的交集
    const QRect windowRect(origin, window->size());
    const QRect region = windowRect.intersected(screen->availableGeometry());
    QPixmap cropped = full.copy(QRect(qRound(region.x() * dpr), qRound(region.y() * dpr),
                                      qRound(region.width() * dpr), qRound(region.height() * dpr)));
    cropped.setDevicePixelRatio(dpr);

    const QString path = QDir(g_outputDir).absoluteFilePath(fileName);
    const bool ok = cropped.save(path, "PNG");
    if (ok)
        g_saved << fileName;
    else
        g_failed << fileName;
    qInfo().noquote() << (ok ? "saved:  " : "FAILED: ") << fileName
                      << QStringLiteral(" (%1x%2, 屏幕截取)").arg(cropped.width()).arg(cropped.height());
    return ok;
}

int dialogHandler(QMessageBox &box)
{
    if (!g_pendingShots.isEmpty()) {
        const QString name = g_pendingShots.takeFirst();
        box.show();
        settle(40);
        saveWidget(&box, name);
        box.close();
    }
    if (box.standardButtons().testFlag(QMessageBox::Yes))
        return QMessageBox::Yes;
    return QMessageBox::Ok;
}

// 等待模态对话框出现，并对它执行一段脚本
template <typename T, typename Callback>
void onNextModal(Callback callback, int delayMs = 260)
{
    QTimer::singleShot(delayMs, [callback] {
        auto *dialog = qobject_cast<T *>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        callback(dialog);
    });
}

} // namespace

int runDemoShots(const QString &dbPath, const QString &outputDir)
{
    g_outputDir = outputDir;
    QDir().mkpath(g_outputDir);
    g_pendingShots.clear();
    g_saved.clear();
    g_failed.clear();

    DialogService::setHandler(dialogHandler);

    // 先连接数据库，再构建界面（与正式启动流程一致）
    QString error;
    if (!DatabaseManager::instance().open(dbPath, &error)) {
        qWarning().noquote() << "openDatabase failed:" << error;
        return 2;
    }

    MainWindow window(dbPath);
    window.resize(1340, 820);
    window.show();
    settle(200);

    window.showLogin();
    settle(250);

    LoginPage *login = window.loginPage();

    // 01 登录界面
    saveWidget(&window, QStringLiteral("01-login.png"));

    // 02 错误凭据
    login->setUserText(QStringLiteral("admin"));
    login->setPasswordText(QStringLiteral("000000"));
    login->triggerLogin();
    settle(150);
    saveWidget(&window, QStringLiteral("02-login-error.png"));

    // 03 连续失败导致账号锁定（用不存在的账号演示，避免影响后续登录）
    for (int i = 0; i < AuthService::kMaxAttempts; ++i) {
        login->setUserText(QStringLiteral("guest"));
        login->setPasswordText(QStringLiteral("wrong-pass"));
        login->triggerLogin();
        settle(30);
    }
    saveWidget(&window, QStringLiteral("03-login-locked.png"));

    // 04 正确登录 → 首页
    login->setUserText(QStringLiteral("admin"));
    login->setPasswordText(QStringLiteral("123456"));
    login->triggerLogin();
    settle(250);
    saveWidget(&window, QStringLiteral("04-home.png"));

    PatientPage *page = window.patientPage();

    // 05 患者列表
    window.navigateTo(AppPage::Patients);
    settle(200);
    page->tableView()->clearSelection();
    page->tableView()->setCurrentIndex(QModelIndex());
    settle(80);
    saveWidget(&window, QStringLiteral("05-patient-list.png"));

    // 06 条件查询（有结果）
    page->setSearchText(QStringLiteral("张"));
    page->triggerSearch();
    settle(150);
    page->tableView()->clearSelection();
    page->tableView()->setCurrentIndex(QModelIndex());
    settle(60);
    saveWidget(&window, QStringLiteral("06-search-hit.png"));

    // 07 查询无结果
    page->setSearchText(QStringLiteral("不存在的患者"));
    page->triggerSearch();
    settle(150);
    saveWidget(&window, QStringLiteral("07-search-empty.png"));

    page->triggerReset();
    settle(120);

    // 08 / 09 新增对话框：先演示必填项校验，再补齐并保存
    QString addedName;
    onNextModal<PatientDialog>([&](PatientDialog *dialog) {
        dialog->setFieldValue(QStringLiteral("name"), QStringLiteral("王小明"));
        dialog->setFieldValue(QStringLiteral("idCard"), QStringLiteral("441901200001011236"));
        dialog->setFieldValue(QStringLiteral("sex"), 1);
        dialog->setFieldValue(QStringLiteral("dob"), QDate(2000, 1, 1));
        dialog->setFieldValue(QStringLiteral("height"), 176.5);
        dialog->setFieldValue(QStringLiteral("weight"), 68.0);
        dialog->setFieldValue(QStringLiteral("phone"), QStringLiteral("13700137000"));
        dialog->setFieldValue(QStringLiteral("department"), QStringLiteral("DEP02"));
        settle(80);
        saveWidget(dialog, QStringLiteral("08-add-dialog.png"));

        dialog->setFieldValue(QStringLiteral("name"), QString());
        dialog->setFieldValue(QStringLiteral("phone"), QStringLiteral("123"));
        dialog->saveNow();
        settle(80);
        saveWidget(dialog, QStringLiteral("09-validation-error.png"));

        dialog->setFieldValue(QStringLiteral("name"), QStringLiteral("王小明"));
        dialog->setFieldValue(QStringLiteral("phone"), QStringLiteral("13700137000"));
        dialog->saveNow();
        addedName = QStringLiteral("王小明");
    });
    page->triggerAddPatient();
    settle(200);
    saveWidget(&window, QStringLiteral("10-after-add.png"));

    // 11 修改对话框（把刚新增的患者改到急诊科）
    onNextModal<PatientDialog>([&](PatientDialog *dialog) {
        dialog->setFieldValue(QStringLiteral("phone"), QStringLiteral("13900139888"));
        dialog->setFieldValue(QStringLiteral("department"), QStringLiteral("DEP05"));
        settle(80);
        saveWidget(dialog, QStringLiteral("11-edit-dialog.png"));
        dialog->saveNow();
    });
    page->triggerEditPatient();
    settle(200);
    saveWidget(&window, QStringLiteral("12-after-edit.png"));

    // 13 / 14 删除：确认框 + 删除后的列表
    QString deletedId;
    {
        // 找到当前选中行对应的编号，便于删除后对比
        const QModelIndexList rows = page->tableView()->selectionModel()->selectedRows();
        if (!rows.isEmpty()) {
            deletedId = page->model()
                            ->data(page->model()->index(rows.first().row(),
                                                        page->model()->columnOf(QStringLiteral("ID"))))
                            .toString();
        }
    }
    g_pendingShots << QStringLiteral("13-delete-confirm.png");
    page->triggerDeletePatient();
    settle(200);
    page->tableView()->clearSelection();
    page->tableView()->setCurrentIndex(QModelIndex());
    settle(80);
    saveWidget(&window, QStringLiteral("14-after-delete.png"));

    // 15 自定义代理：性别列的下拉编辑（用持久编辑器把编辑器本身显示出来）
    {
        auto *view = page->tableView();
        GenericTableModel *model = page->model();
        const int row = qMin(1, model->rowCount() - 1);
        const QModelIndex sexIndex = model->index(row, model->columnOf(QStringLiteral("SEX")));
        view->selectRow(row);
        view->setCurrentIndex(sexIndex);
        view->openPersistentEditor(sexIndex);
        settle(180);
        if (auto *combo = view->findChild<QComboBox *>()) {
            combo->showPopup();
            settle(200);
            if (combo->view() && combo->view()->window()) {
                saveWidget(combo->view()->window(), QStringLiteral("15b-delegate-popup.png"));
                saveScreenWithPopup(&window, QStringLiteral("15-delegate-sex.png"));
            }
            combo->hidePopup();
        }
        view->closePersistentEditor(sexIndex);
        settle(100);
    }

    // 16 医生信息
    window.navigateTo(AppPage::Doctors);
    settle(200);
    saveWidget(&window, QStringLiteral("16-doctors.png"));

    // 17 科室信息
    window.navigateTo(AppPage::Departments);
    settle(200);
    saveWidget(&window, QStringLiteral("17-departments.png"));

    // 18 外键约束：删除仍被引用的科室 → 失败提示
    EntityListPage *departments = window.departmentPage();
    departments->selectRowById(QStringLiteral("DEP01"));
    settle(80);
    g_pendingShots << QStringLiteral("18a-delete-confirm-dept.png")
                   << QStringLiteral("18-delete-fk-error.png");
    departments->triggerDelete();
    settle(200);
    saveWidget(&window, QStringLiteral("19-after-fk-error.png"));

    // 20 操作记录
    window.navigateTo(AppPage::History);
    settle(250);
    saveWidget(&window, QStringLiteral("20-history.png"));

    // 21 关于对话框
    g_pendingShots << QStringLiteral("21-about.png");
    window.showAbout();
    settle(120);

    // 22 数据库连接失败（真实失败：非法路径），提示后恢复连接
    {
        QString failure;
        const bool ok = DatabaseManager::instance().open(
            QStringLiteral("Z:/dsh-no-such-dir/hospital.db"), &failure);
        if (ok) {
            qWarning() << "unexpected success opening invalid path";
        } else {
            g_pendingShots << QStringLiteral("22-db-failure.png");
            DialogService::critical(
                &window, QStringLiteral("数据库连接失败"),
                QStringLiteral("%1\n\n程序将以“未连接”状态运行，登录与数据功能不可用。"
                               "请检查数据库文件路径、目录权限，"
                               "或 Qt 安装目录下 plugins/sqldrivers/qsqlite.dll 是否完整。")
                    .arg(failure));
            // 恢复连接，保证程序退出前状态正常
            if (!window.openDatabase(&error))
                qWarning().noquote() << "restore failed:" << error;
        }
    }

    Q_UNUSED(deletedId)
    Q_UNUSED(addedName)

    qInfo().noquote() << QStringLiteral("\n截图目录：%1\n成功 %2 张，失败 %3 张")
                             .arg(QDir::toNativeSeparators(g_outputDir))
                             .arg(g_saved.size())
                             .arg(g_failed.size());
    if (!g_failed.isEmpty())
        qWarning().noquote() << "失败：" << g_failed.join(QStringLiteral(", "));

    return g_failed.isEmpty() ? 0 : 1;
}
