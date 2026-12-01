#include "tests/guideddemo.h"

#include "db/databasemanager.h"
#include "db/patientdao.h"
#include "ui/apppage.h"
#include "ui/dialogservice.h"
#include "ui/entitylistpage.h"
#include "ui/historypage.h"
#include "ui/homepage.h"
#include "ui/loginpage.h"
#include "ui/mainwindow.h"
#include "ui/patientdialog.h"
#include "ui/patientpage.h"

#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QCursor>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFile>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QProcess>
#include <QPushButton>
#include <QStringList>
#include <QTableView>
#include <QTextStream>
#include <QTime>
#include <QThread>
#include <QTimer>

namespace {

QFile g_logFile;
QTextStream g_logStream;
bool g_logReady = false;

void logStep(const QString &message)
{
    if (!g_logReady)
        return;
    g_logStream << QStringLiteral("[%1] %2")
                       .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")), message)
                << Qt::endl;
    g_logStream.flush();
    qInfo().noquote() << message;
}

void settle(int milliseconds)
{
    // 录屏用的节奏：整体放慢 1.5 倍，看起来像人工操作
    QApplication::processEvents();
    QThread::msleep(static_cast<unsigned long>(milliseconds * 3 / 2));
    QApplication::processEvents();
}

void pointTo(QWidget *widget, int pauseMs = 220)
{
    if (!widget)
        return;
    QCursor::setPos(widget->mapToGlobal(widget->rect().center()));
    settle(pauseMs);
}

void sendClickAt(QWidget *widget, const QPoint &localPos)
{
    if (!widget)
        return;
    const QPoint global = widget->mapToGlobal(localPos);
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(localPos), QPointF(global),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(widget, &press);
    settle(80);
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(localPos), QPointF(global),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(widget, &release);
    settle(260);
}

void clickWidget(QWidget *widget)
{
    if (!widget)
        return;
    pointTo(widget);
    sendClickAt(widget, widget->rect().center());
}

QPushButton *findButton(QWidget *scope, const QString &text)
{
    if (!scope)
        return nullptr;
    const QString wanted = QString(text).remove(QLatin1Char(' '));
    for (QPushButton *button : scope->findChildren<QPushButton *>()) {
        if (!button->isVisible())
            continue;
        if (QString(button->text()).remove(QLatin1Char(' ')) == wanted)
            return button;
    }
    return nullptr;
}

void clickButton(QWidget *scope, const QString &text, int pauseMs = 260)
{
    if (QPushButton *button = findButton(scope, text)) {
        clickWidget(button);
        settle(pauseMs);
    } else {
        logStep(QStringLiteral("未找到按钮：%1").arg(text));
    }
}

void typeInto(QLineEdit *edit, const QString &text, int perCharMs = 55)
{
    if (!edit)
        return;
    pointTo(edit, 300);
    edit->setFocus();
    edit->setSelection(0, edit->text().size());
    if (!edit->text().isEmpty()) {
        QKeyEvent del(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        QApplication::sendEvent(edit, &del);
        settle(120);
    }
    for (const QChar ch : text) {
        QKeyEvent key(QEvent::KeyPress, 0, Qt::NoModifier, QString(ch));
        QApplication::sendEvent(edit, &key);
        settle(perCharMs);
    }
    settle(180);
}

void clickRow(QTableView *view, int row)
{
    if (!view || !view->model() || row < 0 || row >= view->model()->rowCount())
        return;
    const QRect rect = view->visualRect(view->model()->index(row, 0));
    if (!rect.isValid())
        return;
    const QPoint target = rect.center();
    QCursor::setPos(view->viewport()->mapToGlobal(target));
    settle(260);
    sendClickAt(view->viewport(), target);
}

int autoAnswerDialog(QMessageBox &box)
{
    // 让确认框真实地出现在画面上停留一会儿；不模拟点击按钮，避免在非 exec 状态下点按钮的风险
    box.show();
    QApplication::processEvents();
    const bool isConfirm = box.standardButtons().testFlag(QMessageBox::Yes);
    settle(isConfirm ? 1800 : 2600);
    box.close();
    settle(200);
    return isConfirm ? int(QMessageBox::Yes) : int(QMessageBox::Ok);
}

} // namespace

int runGuidedDemo(const QString &dbPath)
{
    g_logFile.setFileName(QCoreApplication::applicationDirPath() + QStringLiteral("/guided.log"));
    if (g_logFile.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        g_logStream.setDevice(&g_logFile);
        g_logStream.setEncoding(QStringConverter::Utf8);
        g_logReady = true;
    }

    logStep(QStringLiteral("开始：清理数据库"));
    QFile::remove(dbPath);
    QString error;
    if (!DatabaseManager::instance().open(dbPath, &error)) {
        logStep(QStringLiteral("打开数据库失败：%1").arg(error));
        return 2;
    }

    DialogService::setHandler(autoAnswerDialog);

    MainWindow window(dbPath);
    window.resize(1280, 660);
    window.show();
    window.showLogin();
    window.raise();
    window.activateWindow();
    settle(600);

    // 等待“开始信号”文件（给自己留出开录屏的时间，最多 3 分钟）
    const QString trigger = QCoreApplication::applicationDirPath()
        + QStringLiteral("/guided.start");
    QFile::remove(trigger);
    QElapsedTimer timer;
    timer.start();
    while (!QFile::exists(trigger) && timer.elapsed() < 180000)
        settle(200);
    settle(900);
    logStep(QStringLiteral("收到开始信号，演示开始"));

    LoginPage *login = window.loginPage();
    QLineEdit *userEdit = login->findChild<QLineEdit *>(QStringLiteral("loginUserEdit"));
    QLineEdit *passwordEdit = login->findChild<QLineEdit *>(QStringLiteral("loginPasswordEdit"));

    // ---- 1. 错误口令 ----
    logStep(QStringLiteral("1 登录：错误口令"));
    typeInto(userEdit, QStringLiteral("admin"));
    typeInto(passwordEdit, QStringLiteral("000000"));
    clickButton(login, QStringLiteral("登 录"));
    settle(3000);

    // ---- 2. 正确登录 ----
    logStep(QStringLiteral("2 登录：正确口令"));
    typeInto(passwordEdit, QStringLiteral("123456"), 70);
    clickButton(login, QStringLiteral("登 录"));
    settle(2200);
    logStep(QStringLiteral("已进入首页"));

    HomePage *home = window.homePage();
    pointTo(home->findChild<QWidget *>(QStringLiteral("Card")), 600);
    settle(3500);

    // ---- 3. 患者页 ----
    logStep(QStringLiteral("3 打开患者信息页"));
    clickButton(&window, QStringLiteral("患者信息"));
    settle(1200);
    PatientPage *page = window.patientPage();
    QLineEdit *search = page->findChild<QLineEdit *>(QStringLiteral("patientSearchEdit"));
    QTableView *table = page->tableView();
    pointTo(table, 500);
    settle(1800);

    // ---- 4. 查询 ----
    logStep(QStringLiteral("4 关键字查询 / 无结果"));
    typeInto(search, QStringLiteral("张"));
    clickButton(page, QStringLiteral("查询"));
    settle(2000);
    typeInto(search, QStringLiteral("不存在的患者"), 45);
    clickButton(page, QStringLiteral("查询"));
    settle(2200);

    // ---- 5. 重置 + 科室筛选 ----
    logStep(QStringLiteral("5 重置与科室筛选"));
    clickButton(page, QStringLiteral("重置"));
    settle(1500);
    if (auto *deptFilter = page->findChild<QComboBox *>(QStringLiteral("patientDeptFilter"))) {
        pointTo(deptFilter, 300);
        deptFilter->showPopup();
        settle(900);
        const int index = deptFilter->findText(QStringLiteral("儿科"));
        if (index >= 0) {
            deptFilter->setCurrentIndex(index);
            settle(1200);
        }
        deptFilter->hidePopup();
        settle(1200);
    }
    clickButton(page, QStringLiteral("重置"));
    settle(900);

    // ---- 6. 新增 ----
    logStep(QStringLiteral("6 新增患者（含必填校验）"));
    QTimer::singleShot(900, [] {
        auto *dialog = qobject_cast<PatientDialog *>(QApplication::activeModalWidget());
        if (!dialog) {
            logStep(QStringLiteral("6a 未取到新增对话框"));
            return;
        }
        logStep(QStringLiteral("6a 填写新增表单"));
        typeInto(dialog->nameEdit(), QStringLiteral("王小明"));
        typeInto(dialog->idCardEdit(), QStringLiteral("441901200001011236"));
        settle(1200);
        typeInto(dialog->phoneEdit(), QStringLiteral("13700137000"));
        if (auto *height = qobject_cast<QDoubleSpinBox *>(
                dialog->findChild<QWidget *>(QStringLiteral("patientHeightSpin"))))
            height->setValue(176.5);
        if (auto *weight = qobject_cast<QDoubleSpinBox *>(
                dialog->findChild<QWidget *>(QStringLiteral("patientWeightSpin"))))
            weight->setValue(68.0);
        dialog->setFieldValue(QStringLiteral("department"), QStringLiteral("DEP02"));
        pointTo(dialog->departmentCombo(), 900);
        settle(600);

        logStep(QStringLiteral("6b 必填校验"));
        typeInto(dialog->nameEdit(), QString());
        typeInto(dialog->phoneEdit(), QStringLiteral("123"));
        clickButton(dialog, QStringLiteral("保 存"));
        settle(2600);

        logStep(QStringLiteral("6c 补齐后保存"));
        typeInto(dialog->nameEdit(), QStringLiteral("王小明"));
        typeInto(dialog->phoneEdit(), QStringLiteral("13700137000"));
        clickButton(dialog, QStringLiteral("保 存"));
        settle(600);
    });
    page->triggerAddPatient();
    logStep(QStringLiteral("6d 新增流程返回，列表行数=%1").arg(table->model()->rowCount()));
    settle(2200);
    pointTo(table, 400);
    clickRow(table, table->model()->rowCount() - 1);
    settle(1800);

    // ---- 7. 操作记录（INSERT） ----
    logStep(QStringLiteral("7 操作记录（INSERT）"));
    clickButton(&window, QStringLiteral("操作记录"));
    settle(2600);
    clickButton(&window, QStringLiteral("患者信息"));
    settle(1200);
    clickRow(table, table->model()->rowCount() - 1);
    settle(1200);

    // ---- 8. 修改 ----
    logStep(QStringLiteral("8 修改患者"));
    QTimer::singleShot(900, [] {
        auto *dialog = qobject_cast<PatientDialog *>(QApplication::activeModalWidget());
        if (!dialog) {
            logStep(QStringLiteral("8a 未取到修改对话框"));
            return;
        }
        logStep(QStringLiteral("8a 修改手机号与科室"));
        typeInto(dialog->phoneEdit(), QStringLiteral("13900139888"));
        dialog->setFieldValue(QStringLiteral("department"), QStringLiteral("DEP05"));
        pointTo(dialog->departmentCombo(), 900);
        settle(500);
        clickButton(dialog, QStringLiteral("保 存"));
        settle(600);
    });
    page->triggerEditPatient();
    logStep(QStringLiteral("8b 修改流程返回"));
    settle(2200);
    clickRow(table, table->model()->rowCount() - 1);
    settle(1600);

    // ---- 9. 删除 ----
    logStep(QStringLiteral("9 删除患者（二次确认）"));
    clickButton(page, QStringLiteral("删除"));
    settle(2600);
    logStep(QStringLiteral("9a 删除返回，列表行数=%1").arg(table->model()->rowCount()));
    pointTo(table, 500);
    settle(1800);

    // ---- 10. 操作记录（UPDATE / DELETE） ----
    logStep(QStringLiteral("10 操作记录（UPDATE/DELETE）"));
    clickButton(&window, QStringLiteral("操作记录"));
    settle(2800);

    // ---- 11. 异常：外键约束 ----
    logStep(QStringLiteral("11 科室外键删除"));
    clickButton(&window, QStringLiteral("科室信息"));
    settle(1400);
    EntityListPage *departments = window.departmentPage();
    departments->selectRowById(QStringLiteral("DEP01"));
    settle(900);
    clickButton(departments, QStringLiteral("删除"));
    settle(3400);
    pointTo(departments->tableView(), 600);
    settle(1800);

    // ---- 12. 医生信息 ----
    logStep(QStringLiteral("12 医生信息"));
    clickButton(&window, QStringLiteral("医生信息"));
    settle(2600);

    // ---- 13. 首页 ----
    logStep(QStringLiteral("13 回到首页"));
    clickButton(&window, QStringLiteral("首页"));
    settle(2600);

    // ---- 14. Git 历史 ----
    logStep(QStringLiteral("14 打开 Git 提交历史"));
    QProcess::startDetached(
        QStringLiteral("cmd.exe"),
        {QStringLiteral("/c"), QStringLiteral("start"), QString(),
         QStringLiteral("powershell.exe"), QStringLiteral("-NoExit"), QStringLiteral("-Command"),
         QStringLiteral("& 'C:\\Program Files\\Git\\cmd\\git.exe' -C "
                        "'D:\\QT\\QT homework\\实验3-\\HospitalApp' "
                        "log --oneline --graph --decorate")});
    settle(14000);
    logStep(QStringLiteral("演示结束"));
    return 0;
}
