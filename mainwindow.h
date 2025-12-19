#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSqlDatabase>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    Ui::MainWindow *ui;
    QString m_connectionName;
    QSqlDatabase m_db;
    QString m_loggedInUserId;
    QString m_editingPatientId;

    void setupConnections();
    void showPage(QWidget *page);
    void showLoginPage();
    void showDashboardPage();
    void showPatientListPage();
    void showPatientEditorPage();

    void initDatabase();
    bool ensureTables();
    bool ensureDefaultUser();
    void configurePatientTable();
    void loadPatients(const QString &keyword = QString());
    void clearPatientEditor();
    bool savePatientFromEditor();
    void populatePatientEditor(const QString &patientId);
    void logMessage(const QString &message);
};
#endif // MAINWINDOW_H
