#include "ui/dialogservice.h"

#include <QApplication>
#include <QAbstractButton>
#include <QImage>
#include <QTimer>

namespace {

DialogService::Handler g_handler;

void styleBox(QMessageBox &box)
{
    box.setObjectName(QStringLiteral("appMessageBox"));
}

int runBox(QMessageBox &box)
{
    if (g_handler) {
        const int result = g_handler(box);
        box.close();
        return result;
    }
    return static_cast<int>(box.exec());
}

} // namespace

namespace DialogService {

void setHandler(Handler handler)
{
    g_handler = std::move(handler);
}

void clearHandler()
{
    g_handler = nullptr;
}

bool hasHandler()
{
    return static_cast<bool>(g_handler);
}

bool confirm(QWidget *parent,
             const QString &title,
             const QString &text,
             const QString &acceptText,
             const QString &rejectText,
             bool destructive)
{
    QMessageBox box(parent);
    styleBox(box);
    box.setIcon(destructive ? QMessageBox::Warning : QMessageBox::Question);
    box.setWindowTitle(title);
    box.setText(text);
    box.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    box.setDefaultButton(destructive ? QMessageBox::No : QMessageBox::Yes);
    if (!acceptText.isEmpty())
        box.button(QMessageBox::Yes)->setText(acceptText);
    if (!rejectText.isEmpty())
        box.button(QMessageBox::No)->setText(rejectText);

    return runBox(box) == QMessageBox::Yes;
}

void info(QWidget *parent, const QString &title, const QString &text)
{
    QMessageBox box(parent);
    styleBox(box);
    box.setIcon(QMessageBox::Information);
    box.setWindowTitle(title);
    box.setText(text);
    box.setStandardButtons(QMessageBox::Ok);
    runBox(box);
}

void warn(QWidget *parent, const QString &title, const QString &text)
{
    QMessageBox box(parent);
    styleBox(box);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(title);
    box.setText(text);
    box.setStandardButtons(QMessageBox::Ok);
    runBox(box);
}

void critical(QWidget *parent, const QString &title, const QString &text)
{
    QMessageBox box(parent);
    styleBox(box);
    box.setIcon(QMessageBox::Critical);
    box.setWindowTitle(title);
    box.setText(text);
    box.setStandardButtons(QMessageBox::Ok);
    runBox(box);
}

QImage grabBox(QWidget *parent, const QString &title, const QString &text,
               QMessageBox::Icon icon, QMessageBox::StandardButtons buttons,
               QMessageBox::StandardButton defaultButton)
{
    QMessageBox box(parent);
    styleBox(box);
    box.setIcon(icon);
    box.setWindowTitle(title);
    box.setText(text);
    box.setStandardButtons(buttons);
    if (defaultButton != QMessageBox::NoButton)
        box.setDefaultButton(defaultButton);
    box.show();
    QApplication::processEvents();
    const QImage image = box.grab().toImage();
    box.close();
    return image;
}

} // namespace DialogService
