#include "mainwindow.h"
#include "./ui_mainwindow.h"

#include <QAbstractItemView>
#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QHeaderView>
#include <QMessageBox>
#include <QSqlError>
#include <QSqlQuery>
#include <QTextStream>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    initDatabase();
    setupConnections();
    showLoginPage();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setupConnections()
{
    connect(ui->btnPatientSearch, &QPushButton::clicked, this, [this]() {
        loadPatients(ui->editPatientKeyword->text().trimmed());
    });

    connect(ui->btnLogin, &QPushButton::clicked, this, [this]() {
        if (ui->editUsername->text().trimmed().isEmpty()
            || ui->editPassword->text().isEmpty()) {
            statusBar()->showMessage(tr("请输入用户名和密码"), 3000);
            return;
        }
        QSqlQuery query(m_db);
        query.prepare("SELECT ID FROM User WHERE USERNAME = :username AND PASSWORD = :password");
        query.bindValue(":username", ui->editUsername->text().trimmed());
        query.bindValue(":password", ui->editPassword->text());
        if (query.exec() && query.next()) {
            m_loggedInUserId = query.value(0).toString();
            showDashboardPage();
        } else {
            QMessageBox::warning(this, tr("登录失败"), tr("用户名或密码错误"));
        }
    });

    connect(ui->btnRegister, &QPushButton::clicked, this, [this]() {
        QMessageBox::information(this, tr("提示"), tr("注册功能待实现"));
    });

    connect(ui->btnGoDepartment, &QPushButton::clicked, this, [this]() {
        QMessageBox::information(this, tr("提示"), tr("科室管理界面待实现"));
    });

    connect(ui->btnGoDoctor, &QPushButton::clicked, this, [this]() {
        QMessageBox::information(this, tr("提示"), tr("医生管理界面待实现"));
    });

    connect(ui->btnGoPatient, &QPushButton::clicked, this, [this]() {
        showPatientListPage();
    });

    connect(ui->btnPatientListBack, &QToolButton::clicked, this, [this]() {
        showDashboardPage();
    });

    connect(ui->btnPatientListLogout, &QToolButton::clicked, this, [this]() {
        showLoginPage();
    });

    connect(ui->btnPatientAdd, &QPushButton::clicked, this, [this]() {
        ui->labelPatientEditorTitle->setText(tr("新增患者"));
        m_editingPatientId.clear();
        clearPatientEditor();
        showPatientEditorPage();
    });

    connect(ui->btnPatientEdit, &QPushButton::clicked, this, [this]() {
        int row = ui->tablePatients->currentRow();
        if (row < 0) {
            QMessageBox::information(this, tr("提示"), tr("请先选择一条记录"));
            return;
        }
        const QString patientId = ui->tablePatients->item(row, 0)->text();
        if (patientId.isEmpty()) {
            QMessageBox::warning(this, tr("提示"), tr("未找到患者ID"));
            return;
        }
        populatePatientEditor(patientId);
        ui->labelPatientEditorTitle->setText(tr("修改患者"));
        showPatientEditorPage();
    });

    connect(ui->btnPatientDelete, &QPushButton::clicked, this, [this]() {
        int row = ui->tablePatients->currentRow();
        if (row < 0) {
            QMessageBox::information(this, tr("提示"), tr("请先选择一条记录"));
            return;
        }
        const QString patientId = ui->tablePatients->item(row, 0)->text();
        if (patientId.isEmpty()) {
            QMessageBox::warning(this, tr("提示"), tr("未找到患者ID"));
            return;
        }
        if (QMessageBox::question(this, tr("确认"), tr("确定删除该患者记录？"))
            == QMessageBox::Yes) {
            QSqlQuery query(m_db);
            query.prepare("DELETE FROM Patient WHERE ID = :id");
            query.bindValue(":id", patientId);
            if (!query.exec()) {
                QMessageBox::critical(this, tr("错误"), tr("删除失败：%1").arg(query.lastError().text()));
            } else {
                loadPatients();
            }
        }
    });

    connect(ui->btnPatientEditorBack, &QToolButton::clicked, this, [this]() {
        showPatientListPage();
    });

    connect(ui->btnPatientCancel, &QPushButton::clicked, this, [this]() {
        showPatientListPage();
    });

    connect(ui->btnPatientSave, &QPushButton::clicked, this, [this]() {
        if (savePatientFromEditor()) {
            loadPatients();
            showPatientListPage();
        }
    });
}

void MainWindow::logMessage(const QString &message)
{
    // 使用绝对路径确保日志文件能被找到
    QString logPath = QCoreApplication::applicationDirPath() + "/database_log.txt";
    QFile logFile(logPath);
    if (logFile.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&logFile);
        out << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss") << " - " << message << "\n";
        logFile.close();
    } else {
        // 如果无法写入日志文件，将错误信息显示在消息框中
        QMessageBox::information(this, tr("日志错误"), tr("无法写入日志文件：%1").arg(logPath));
    }
}

void MainWindow::initDatabase()
{
    logMessage("Starting database initialization...");
    m_connectionName = QStringLiteral("hospital_connection");
    const QString dbName = QStringLiteral("shiyan3"); // 使用用户Navicat中配置的数据库名称

    if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase::removeDatabase(m_connectionName);
    }

    // 先确保目标数据库存在
    const QString adminConnName = QStringLiteral("mysql_admin_connection");
    if (QSqlDatabase::contains(adminConnName)) {
        QSqlDatabase::removeDatabase(adminConnName);
    }
    QSqlDatabase adminDb = QSqlDatabase::addDatabase("QMYSQL", adminConnName);
    adminDb.setHostName(QStringLiteral("localhost"));
    adminDb.setPort(3306);
    adminDb.setUserName(QStringLiteral("root"));
    adminDb.setPassword(QStringLiteral("119119119"));
    adminDb.setDatabaseName(QStringLiteral("mysql"));

    logMessage("Attempting to connect to MySQL admin database...");
    if (adminDb.open()) {
        logMessage("Successfully connected to MySQL admin database");
        QSqlQuery adminQuery(adminDb);
        if (!adminQuery.exec(QStringLiteral("CREATE DATABASE IF NOT EXISTS %1 CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci")
                                 .arg(dbName))) {
            QString errorMsg = tr("创建数据库 %1 失败：%2").arg(dbName, adminQuery.lastError().text());
            logMessage(errorMsg);
            QMessageBox::warning(this, tr("警告"), errorMsg);
        } else {
            logMessage(QStringLiteral("Database %1 created or already exists").arg(dbName));
        }
        adminDb.close();
    } else {
        QString errorMsg = tr("无法连接到 MySQL 管理库：%1\n\n连接信息：\n主机名：localhost\n端口：3306\n用户名：root\n密码：119119119\n数据库：mysql").arg(adminDb.lastError().text());
        logMessage(errorMsg);
        QMessageBox::warning(this, tr("警告"), errorMsg);
    }
    QSqlDatabase::removeDatabase(adminConnName);

    // 正式业务连接
    m_db = QSqlDatabase::addDatabase("QMYSQL", m_connectionName);
    m_db.setHostName(QStringLiteral("localhost"));
    m_db.setPort(3306);
    m_db.setUserName(QStringLiteral("root"));
    m_db.setPassword(QStringLiteral("119119119"));
    m_db.setDatabaseName(dbName);

    logMessage(QStringLiteral("Attempting to connect to database %1...").arg(dbName));
    if (!m_db.open()) {
        QString errorMsg = tr("无法连接数据库：%1").arg(m_db.lastError().text());
        logMessage(errorMsg);
        QMessageBox::critical(this, tr("错误"), errorMsg);
        return;
    }
    logMessage(QStringLiteral("Successfully connected to database %1").arg(dbName));

    // 重新启用表初始化，但修复错误处理
    if (ensureTables()) {
        logMessage("Successfully initialized database tables");
        
        if (ensureDefaultUser()) {
            logMessage("Successfully ensured default user exists");
        } else {
            logMessage("Failed to ensure default user exists");
        }
    } else {
        logMessage("Warning: Table creation failed, but continuing anyway");
    }
}

bool MainWindow::ensureTables()
{
    QSqlQuery query(m_db);
    bool ok = query.exec(
        "CREATE TABLE IF NOT EXISTS User ("
        "ID VARCHAR(50) PRIMARY KEY,"
        "FULLNAME VARCHAR(100) NOT NULL,"
        "USERNAME VARCHAR(50) NOT NULL UNIQUE,"
        "PASSWORD VARCHAR(50) NOT NULL)"
    );

    ok = ok && query.exec(
        "CREATE TABLE IF NOT EXISTS Patient ("
        "ID VARCHAR(50) PRIMARY KEY,"
        "ID_CARD VARCHAR(20),"
        "NAME VARCHAR(50),"
        "SEX INTEGER,"
        "DOB VARCHAR(10),"
        "HEIGHT REAL,"
        "WEIGHT REAL,"
        "MOBILEPHONE VARCHAR(15),"
        "AGE INTEGER,"
        "CREATEDTIMESTAMP DATETIME DEFAULT CURRENT_TIMESTAMP)"
    );

    return ok;
}

bool MainWindow::ensureDefaultUser()
{
    QSqlQuery query(m_db);
    query.prepare("SELECT COUNT(1) FROM User WHERE USERNAME = :username");
    query.bindValue(":username", QStringLiteral("admin"));
    if (!query.exec()) {
        return false;
    }
    if (query.next() && query.value(0).toInt() == 0) {
        QSqlQuery insert(m_db);
        insert.prepare("INSERT INTO User (ID, FULLNAME, USERNAME, PASSWORD) "
                       "VALUES (:id, :fullname, :username, :password)");
        insert.bindValue(":id", QStringLiteral("admin"));
        insert.bindValue(":fullname", QStringLiteral("管理员"));
        insert.bindValue(":username", QStringLiteral("admin"));
        insert.bindValue(":password", QStringLiteral("123456"));
        return insert.exec();
    }
    return true;
}

void MainWindow::configurePatientTable()
{
    ui->tablePatients->setColumnCount(8);
    ui->tablePatients->setHorizontalHeaderLabels(
        {tr("ID"), tr("姓名"), tr("身份证"), tr("性别"), tr("出生日期"), tr("身高"), tr("体重"), tr("手机号")});
    ui->tablePatients->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tablePatients->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tablePatients->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tablePatients->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tablePatients->setColumnHidden(0, true);
}

void MainWindow::loadPatients(const QString &keyword)
{
    if (!m_db.isValid() || !m_db.isOpen()) {
        return;
    }

    ui->tablePatients->setRowCount(0);

    QString sql = "SELECT ID, NAME, ID_CARD, SEX, DOB, HEIGHT, WEIGHT, MOBILEPHONE FROM Patient";
    if (!keyword.isEmpty()) {
        sql += " WHERE NAME LIKE :kw OR ID_CARD LIKE :kw";
    }
    sql += " ORDER BY ID ASC";

    QSqlQuery query(m_db);
    query.prepare(sql);
    if (!keyword.isEmpty()) {
        query.bindValue(":kw", "%" + keyword + "%");
    }

    if (!query.exec()) {
        QString error = query.lastError().text();
        if (error.contains("doesn't exist", Qt::CaseInsensitive)) {
            logMessage(QStringLiteral("Patient table doesn't exist, skipping data loading"));
            QMessageBox::information(this, tr("提示"), tr("患者表不存在，无法加载数据"));
        } else {
            QMessageBox::critical(this, tr("错误"), tr("查询患者列表失败：%1").arg(error));
        }
        return;
    }

    int row = 0;
    while (query.next()) {
        ui->tablePatients->insertRow(row);
        for (int col = 0; col < 8; ++col) {
            const QString text = query.value(col).toString();
            auto *item = new QTableWidgetItem(text);
            ui->tablePatients->setItem(row, col, item);
        }
        ++row;
    }
}

void MainWindow::clearPatientEditor()
{
    ui->editPatientId->clear();
    ui->editPatientName->clear();
    ui->editPatientIdCard->clear();
    ui->comboPatientSex->setCurrentIndex(0);
    ui->datePatientDOB->setDate(QDate::currentDate());
    ui->spinPatientHeight->setValue(170);
    ui->spinPatientWeight->setValue(60);
    ui->editPatientMobile->clear();
}

bool MainWindow::savePatientFromEditor()
{
    if (ui->editPatientId->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("提示"), tr("ID 不能为空"));
        return false;
    }
    if (ui->editPatientName->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("提示"), tr("姓名不能为空"));
        return false;
    }

    const QString id = ui->editPatientId->text().trimmed();
    QSqlQuery query(m_db);
    bool isEdit = !m_editingPatientId.isEmpty();
    if (isEdit) {
        query.prepare("UPDATE Patient SET ID=:newId, NAME=:name, ID_CARD=:idcard, SEX=:sex,"
                      "DOB=:dob, HEIGHT=:height, WEIGHT=:weight, MOBILEPHONE=:mobile "
                      "WHERE ID=:oldId");
        query.bindValue(":oldId", m_editingPatientId);
    } else {
        query.prepare("INSERT INTO Patient (ID, NAME, ID_CARD, SEX, DOB, HEIGHT, WEIGHT, MOBILEPHONE, AGE) "
                      "VALUES (:newId, :name, :idcard, :sex, :dob, :height, :weight, :mobile, :age)");
    }

    const int sexValue = ui->comboPatientSex->currentIndex() == 0 ? 1 : 0;
    const QDate dob = ui->datePatientDOB->date();
    const int age = dob.isValid() ? dob.daysTo(QDate::currentDate()) / 365 : 0;

    query.bindValue(":newId", id);
    query.bindValue(":name", ui->editPatientName->text().trimmed());
    query.bindValue(":idcard", ui->editPatientIdCard->text().trimmed());
    query.bindValue(":sex", sexValue);
    query.bindValue(":dob", dob.toString("yyyy-MM-dd"));
    query.bindValue(":height", ui->spinPatientHeight->value());
    query.bindValue(":weight", ui->spinPatientWeight->value());
    query.bindValue(":mobile", ui->editPatientMobile->text().trimmed());
    query.bindValue(":age", age);

    if (!query.exec()) {
        QMessageBox::critical(this, tr("错误"), tr("保存失败：%1").arg(query.lastError().text()));
        return false;
    }

    m_editingPatientId.clear();
    return true;
}

void MainWindow::populatePatientEditor(const QString &patientId)
{
    QSqlQuery query(m_db);
    query.prepare("SELECT ID, NAME, ID_CARD, SEX, DOB, HEIGHT, WEIGHT, MOBILEPHONE FROM Patient WHERE ID = :id");
    query.bindValue(":id", patientId);
    if (!query.exec() || !query.next()) {
        QMessageBox::warning(this, tr("提示"), tr("无法加载患者信息"));
        return;
    }

    m_editingPatientId = patientId;
    ui->editPatientId->setText(query.value(0).toString());
    ui->editPatientName->setText(query.value(1).toString());
    ui->editPatientIdCard->setText(query.value(2).toString());
    ui->comboPatientSex->setCurrentIndex(query.value(3).toInt() == 1 ? 0 : 1);
    QDate dob = QDate::fromString(query.value(4).toString(), "yyyy-MM-dd");
    if (!dob.isValid()) {
        dob = QDate::currentDate();
    }
    ui->datePatientDOB->setDate(dob);
    ui->spinPatientHeight->setValue(query.value(5).toDouble());
    ui->spinPatientWeight->setValue(query.value(6).toDouble());
    ui->editPatientMobile->setText(query.value(7).toString());
}
void MainWindow::showPage(QWidget *page)
{
    if (page) {
        ui->stackedWidget->setCurrentWidget(page);
    }
}

void MainWindow::showLoginPage()
{
    showPage(ui->pageLogin);
    ui->editPassword->clear();
}

void MainWindow::showDashboardPage()
{
    showPage(ui->pageDashboard);
}

void MainWindow::showPatientListPage()
{
    showPage(ui->pagePatientList);
    loadPatients(ui->editPatientKeyword->text().trimmed());
}

void MainWindow::showPatientEditorPage()
{
    showPage(ui->pagePatientEditor);
}
