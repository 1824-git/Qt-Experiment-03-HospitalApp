# HospitalApp · 医院诊疗系统用户信息管理

《Qt 应用程序开发》实验 3：**QtSQL 数据库模块与 View-Model 结构的使用**。
基于 **Qt 6 + C++17 + Qt SQL（SQLite）** 的单机桌面应用，采用 MVC 分层，
演示数据库连接、`QSqlTableModel` 与 `QTableView` 的 Model/View 绑定、
自定义代理编辑、`QStackedWidget` 页面切换、代码化工具栏与操作日志。

开发者：程英翔（2021414120103，23软件1班）　指导教师：刘文果

---

## 1. 功能

| 模块 | 功能 |
|---|---|
| 登录 | 用户名 + 口令（数据库存 SHA-256 摘要）；区分“用户不存在 / 密码错误 / 账号锁定”；连续 5 次失败锁定 60 秒；登录与失败均写入操作记录 |
| 患者信息 | 列表显示、关键字查询（姓名 / 编号 / 身份证 / 手机号）、按科室筛选、新增、修改、删除（二次确认）、刷新、空结果提示 |
| 代理编辑 | 表格内直接编辑：性别（下拉框代理）、出生日期（日历代理）、就诊科室（下拉框代理）；单元格级校验 + 数据库约束双重校验 |
| 医生信息 | 列表、查询、新增 / 修改 / 删除，科室下拉选择（选做） |
| 科室信息 | 列表、查询、新增 / 修改 / 删除；被引用时删除会被外键约束拒绝并提示（选做） |
| 操作记录 | 登录、增删改操作持久化到 History 表，可按事件类型与关键字查询（选做） |
| 界面 | `QStackedWidget` 切换 6 个页面；工具栏为纯代码创建（导航按钮 + 快速查询框 + 学号姓名 + 退出登录）；状态栏显示操作结果与记录数 |

默认账号：`admin / 123456`（管理员）、`chenxm / 123456`（医生）。
界面顶部工具栏与首页均显示开发者**学号 2021414120103、姓名 程英翔**。

## 2. 目录结构

```
HospitalApp/
├─ CMakeLists.txt            # Qt6::Widgets + Qt6::Sql，AUTOMOC，资源打包 sql/*.sql
├─ README.md
├─ sql/
│  ├─ schema.sql             # 5 张表的 DDL（含约束、索引），程序自动建库时执行
│  └─ seed.sql               # 演示数据（科室 / 医生 / 用户 / 12 位患者）
└─ src/
   ├─ main.cpp               # 入口：连接数据库 → 主窗口；支持 --selftest / --demo-shots 等参数
   ├─ appinfo.h              # 应用与开发者信息常量
   ├─ db/
   │  ├─ databasemanager.*   # 单例：连接、建库、事务、操作日志、当前用户
   │  ├─ authservice.*       # 登录认证、失败计数与锁定
   │  ├─ patientdao.*        # 患者字段校验 + 增删改查（参数化 SQL + 事务）
   │  └─ entitydao.*         # 医生 / 科室的通用 CRUD，唯一键与错误翻译
   ├─ model/
   │  └─ generictablemodel.* # QSqlTableModel 派生：中文表头、显示转换、单元格校验、过滤、提交钩子
   ├─ delegate/
   │  ├─ sexdelegate.*       # 性别下拉代理
   │  ├─ datedelegate.*      # 出生日期日历代理
   │  └─ departmentdelegate.*# 科室下拉代理（数据源由外部注入）
   ├─ ui/
   │  ├─ theme.h             # 全局 QSS
   │  ├─ apppage.h           # QStackedWidget 页面索引
   │  ├─ dialogservice.*     # 统一提示框（可在测试/截图模式下替换响应）
   │  ├─ loginpage.*         # 登录页
   │  ├─ homepage.*          # 首页 / 功能导航
   │  ├─ patientpage.*       # 患者列表与操作栏
   │  ├─ patientdialog.*     # 患者新增 / 修改表单（身份证自动推导生日与性别）
   │  ├─ entitylistpage.*    # 医生 / 科室通用列表页 + 通用记录对话框
   │  ├─ historypage.*       # 操作记录
   │  └─ mainwindow.*        # 主窗口、工具栏、状态栏、页面调度
   └─ tests/
      ├─ selftest.*          # 90 项自动化断言（数据一致性 / 异常 / 边界）
      └─ demoshots.*         # 驱动真实界面生成报告截图
```

## 3. 数据库设计

SQLite 单文件数据库（程序首次运行自动创建 `hospital.db` 并写入演示数据），
`sql/schema.sql` 与 `sql/seed.sql` 同时打进 Qt 资源，可直接在 Navicat /
DB Browser for SQLite 中执行。

| 表 | 说明 | 主要字段 |
|---|---|---|
| `Patient` | 患者信息 | `ID`(PK), `ID_CARD`(UNIQUE), `NAME`, `SEX`, `DOB`, `AGE`, `HEIGHT`, `WEIGHT`, `MOBILEPHONE`, `DEPARTMENT_ID`(FK), `CREATEDTIMESTAMP` |
| `Department` | 科室信息 | `ID`(PK), `NAME`(UNIQUE), `LOCATION`, `PHONE` |
| `Doctor` | 医生信息 | `ID`(PK), `EMPLOYEE_NO`(UNIQUE), `NAME`, `DEPARTMENT_ID`(FK), `TITLE`, `PHONE`, `CREATEDTIMESTAMP` |
| `User` | 系统用户 | `ID`(PK), `FULLNAME`, `USERNAME`(UNIQUE), `PASSWORD`(SHA-256), `ROLE`, `CREATEDTIMESTAMP` |
| `History` | 操作记录 | `ID`(PK,AUTOINCREMENT), `USER_ID`(FK), `USERNAME`, `EVENT`, `DETAIL`, `TIMESTAMP` |

外键通过 `PRAGMA foreign_keys = ON` 启用；患者身份证号、医生工号、科室名称均有 `UNIQUE` 约束。

## 4. 构建

### Qt Creator

1. `文件 → 打开文件或项目…`，选择本目录的 `CMakeLists.txt`；
2. 选择套件（如 `Desktop Qt 6.10.3 MinGW 64-bit`）并 `Configure Project`；
3. `Ctrl+R` 构建运行。

### 命令行（本机实测环境）

```powershell
$env:PATH = "D:\Qt\Tools\mingw1310_64\bin;D:\Qt\Tools\Ninja;D:\Qt\6.10.3\mingw_64\bin;$env:PATH"
cmake -S . -B D:\QT\builds\Lab3Hospital -G Ninja -DCMAKE_BUILD_TYPE=Release `
      -DCMAKE_PREFIX_PATH=D:\Qt\6.10.3\mingw_64
cmake --build D:\QT\builds\Lab3Hospital -j 1
```

> 建议把构建目录放在**英文路径**下（本机为 `D:\QT\builds\Lab3Hospital`），
> 源码目录含中文时 MinGW 的 moc/链接偶发问题更少。

运行时需要 Qt 的 DLL：把 `D:\Qt\6.10.3\mingw_64\bin` 加入 `PATH`，或执行
`windeployqt --release HospitalApp.exe` 后整体分发。

## 5. 运行参数

```
HospitalApp.exe [--db <路径>] [--fresh] [--selftest] [--demo-shots <目录>]
```

| 参数 | 作用 |
|---|---|
| `--db <路径>` | 指定数据库文件，默认是与 exe 同目录的 `hospital.db` |
| `--fresh` | 启动前删除旧库，重新建库并写入演示数据 |
| `--selftest` | 运行 90 项自动化断言（不弹人工对话框），全部通过返回 0 |
| `--demo-shots <目录>` | 按脚本驱动真实界面，生成报告用截图（约 20 张） |

自动化测试输出同时写入 `<db>.selftest.log`。

## 6. 测试

`--selftest` 覆盖 10 组场景，共 **90 项断言**：

1. 建库与初始数据、外键开关；
2. 登录：空输入、用户不存在、密码错误、正确登录、5 次失败锁定、锁定期间拒绝；
3. 患者字段校验：空姓名、身份证长度、未来生日、手机号格式、身高越界、科室不存在；
4. 增删改：自动编号、重复身份证、重复编号、修改回读、删除、重复删除；
5. Model/View：默认 12 条、模糊查询、无结果、重置、科室筛选、代理编辑与校验拒绝、生日改动后年龄重算、模型与数据库行数一致；
6. 新增对话框：必填拦截、错误提示、保存成功；
7. 医生 / 科室：新增、唯一键冲突、外键删除失败、删除成功；
8. 操作记录：各事件类型落库与查询；
9. 事务回滚、数据库连接失败提示；
10. 综合一致性：模型行数 = `SELECT COUNT(*)`、年龄非空、科室外键有效。

## 7. 与任务书的差异说明

- 任务书写“软件条件 Qt 6.7.3”，本机安装的是 **Qt 6.10.3 / 6.11.2**，代码按 Qt 6 API 编写，实测 6.10.3 编译运行通过。
- 任务书建议用 Navicat 设计数据库表。本机未安装 Navicat/MySQL，因此采用 **Qt 自带的 QSQLITE 驱动**，
  建表脚本 `sql/schema.sql` 与 Navicat 中执行等价；报告中给出了表结构设计图与 `PRAGMA table_info` 校验结果。
- 数据库文件默认生成在可执行文件目录，便于随工程一起演示；删除后重新运行会自动重建。
