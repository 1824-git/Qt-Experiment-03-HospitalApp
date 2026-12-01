cmake_minimum_required(VERSION 3.16)

project(HospitalApp VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Qt 6.5 及以上均可（本机用 Qt 6.10.3 / MinGW 13.1 实测编译）
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Sql)

qt_standard_project_setup()

qt_add_executable(HospitalApp
    src/main.cpp
    src/appinfo.h
    src/db/databasemanager.h
    src/db/databasemanager.cpp
    src/db/authservice.h
    src/db/authservice.cpp
    src/db/patientdao.h
    src/db/patientdao.cpp
    src/db/entitydao.h
    src/db/entitydao.cpp
    src/model/generictablemodel.h
    src/model/generictablemodel.cpp
    src/delegate/sexdelegate.h
    src/delegate/sexdelegate.cpp
    src/delegate/datedelegate.h
    src/delegate/datedelegate.cpp
    src/delegate/departmentdelegate.h
    src/delegate/departmentdelegate.cpp
    src/ui/dialogservice.h
    src/ui/dialogservice.cpp
    src/ui/theme.h
    src/ui/loginpage.h
    src/ui/loginpage.cpp
    src/ui/homepage.h
    src/ui/homepage.cpp
    src/ui/patientpage.h
    src/ui/patientpage.cpp
    src/ui/patientdialog.h
    src/ui/patientdialog.cpp
    src/ui/entitylistpage.h
    src/ui/entitylistpage.cpp
    src/ui/historypage.h
    src/ui/historypage.cpp
    src/ui/mainwindow.h
    src/ui/mainwindow.cpp
    src/tests/selftest.h
    src/tests/selftest.cpp
    src/tests/demoshots.h
    src/tests/demoshots.cpp
    src/tests/guideddemo.h
    src/tests/guideddemo.cpp
)

# 建库脚本随可执行文件一起打包（程序首次运行时从 :/sql/schema.sql 读取）
qt_add_resources(HospitalApp "sqldata"
    PREFIX "/sql"
    BASE "sql"
    FILES
        sql/schema.sql
        sql/seed.sql
)

target_include_directories(HospitalApp PRIVATE src)

target_link_libraries(HospitalApp PRIVATE Qt6::Widgets Qt6::Sql)

# 注意：这里故意不设置 WIN32_EXECUTABLE。
# 程序作为控制台程序构建，方便在命令行运行 --selftest / --demo-shots 并看到输出；
# GUI 模式启动时 main() 会调用 FreeConsole() 隐藏控制台窗口（见 src/main.cpp）。

# MSVC 需要 /utf-8 才能正确解析源文件里的中文（源文件保存为 UTF-8）
if (MSVC)
    target_compile_options(HospitalApp PRIVATE /utf-8)
endif()

if (MINGW)
    target_compile_options(HospitalApp PRIVATE -finput-charset=UTF-8 -fexec-charset=UTF-8)
endif()
