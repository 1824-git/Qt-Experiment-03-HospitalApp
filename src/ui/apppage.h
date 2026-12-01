#ifndef APPPAGE_H
#define APPPAGE_H

// QStackedWidget 各页的索引约定，页面与主窗口共用，避免魔法数字
enum class AppPage {
    Login = 0,
    Home = 1,
    Patients = 2,
    Doctors = 3,
    Departments = 4,
    History = 5
};

inline int pageIndex(AppPage page)
{
    return static_cast<int>(page);
}

#endif // APPPAGE_H
