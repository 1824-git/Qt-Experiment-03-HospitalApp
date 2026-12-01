-- ---------------------------------------------------------------------------
-- 医院诊疗系统 数据库结构（SQLite —— Qt 自带 QSQLITE 驱动）
-- 实验 3：QtSQL 数据库模块与 View-Model 结构的使用
-- 说明：字段长度按“合适大小”调整；SQLite 为动态类型，TEXT/INTEGER/REAL 为存储类，
--       约束（NOT NULL / UNIQUE / CHECK / FOREIGN KEY）仍按列声明生效。
-- 该文件既用于程序首次运行时自动建库，也可直接在 Navicat / DB Browser 中执行。
-- ---------------------------------------------------------------------------

PRAGMA foreign_keys = ON;

-- 科室信息
CREATE TABLE IF NOT EXISTS Department (
    ID               TEXT PRIMARY KEY,              -- 科室编号 DEP01
    NAME             TEXT NOT NULL UNIQUE,          -- 科室名称
    LOCATION         TEXT,                          -- 所在位置
    PHONE            TEXT                           -- 联系电话
);

-- 医生信息
CREATE TABLE IF NOT EXISTS Doctor (
    ID               TEXT PRIMARY KEY,              -- 医生编号 D001
    EMPLOYEE_NO      TEXT NOT NULL UNIQUE,          -- 工号
    NAME             TEXT NOT NULL,                 -- 姓名
    DEPARTMENT_ID    TEXT NOT NULL REFERENCES Department(ID),  -- 所属科室
    TITLE            TEXT,                          -- 职称
    PHONE            TEXT,                          -- 手机号
    CREATEDTIMESTAMP TEXT NOT NULL DEFAULT (datetime('now', 'localtime'))
);

-- 患者信息
CREATE TABLE IF NOT EXISTS Patient (
    ID               TEXT PRIMARY KEY,              -- 患者编号 P2026001
    ID_CARD          TEXT NOT NULL UNIQUE,          -- 身份证号（18 位）
    NAME             TEXT NOT NULL,                 -- 姓名
    SEX              INTEGER NOT NULL DEFAULT 1 CHECK (SEX IN (0, 1)),  -- 1 男 / 0 女
    DOB              TEXT NOT NULL,                 -- 出生日期 yyyy-MM-dd
    AGE              INTEGER,                       -- 年龄（按出生日期推算）
    HEIGHT           REAL,                          -- 身高 cm
    WEIGHT           REAL,                          -- 体重 kg
    MOBILEPHONE      TEXT,                          -- 手机号（11 位）
    DEPARTMENT_ID    TEXT REFERENCES Department(ID),-- 就诊科室
    CREATEDTIMESTAMP TEXT NOT NULL DEFAULT (datetime('now', 'localtime'))
);

-- 系统用户（登录）
CREATE TABLE IF NOT EXISTS User (
    ID               TEXT PRIMARY KEY,              -- 用户编号 U001
    FULLNAME         TEXT NOT NULL,                 -- 姓名
    USERNAME         TEXT NOT NULL UNIQUE,          -- 登录名
    PASSWORD         TEXT NOT NULL,                 -- 口令的 SHA-256 十六进制摘要
    ROLE             TEXT NOT NULL DEFAULT 'doctor',-- 角色 admin / doctor
    CREATEDTIMESTAMP TEXT NOT NULL DEFAULT (datetime('now', 'localtime'))
);

-- 用户操作记录
CREATE TABLE IF NOT EXISTS History (
    ID               INTEGER PRIMARY KEY AUTOINCREMENT,
    USER_ID          TEXT,                          -- 操作者编号（外键 → User.ID）
    USERNAME         TEXT,                          -- 操作者登录名
    EVENT            TEXT NOT NULL,                 -- LOGIN / LOGOUT / INSERT / UPDATE / DELETE / QUERY
    DETAIL           TEXT,                          -- 操作详情
    TIMESTAMP        TEXT NOT NULL DEFAULT (datetime('now', 'localtime'))
);

CREATE INDEX IF NOT EXISTS idx_patient_name    ON Patient(NAME);
CREATE INDEX IF NOT EXISTS idx_patient_dept    ON Patient(DEPARTMENT_ID);
CREATE INDEX IF NOT EXISTS idx_doctor_dept     ON Doctor(DEPARTMENT_ID);
CREATE INDEX IF NOT EXISTS idx_history_time    ON History(TIMESTAMP);
CREATE INDEX IF NOT EXISTS idx_history_user    ON History(USERNAME);
