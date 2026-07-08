#ifndef MAINDIALOG_H
#define MAINDIALOG_H

#include <QDialog>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainDialog;
}
QT_END_NAMESPACE

class QLayout;

class MainDialog : public QDialog
{
    Q_OBJECT

public:
    explicit MainDialog(QWidget *parent = nullptr);
    ~MainDialog() override;

private:
    void setTipLayoutVisible(QLayout *layout, bool visible);
    void showSuccessTip(const QString &message);
    void showErrorTip(const QString &message);
    QString createNextKeyDirectory(QString *errorMessage) const;
    bool generateKeyFiles(const QString &directoryPath, QString *privateKeyPem, QString *publicKeyPem, QString *errorMessage) const;
    bool saveGeneratedFilesAs(const QString &targetDirectoryPath, QString *errorMessage) const;

    Ui::MainDialog *ui;
    QString currentKeyDirectory;
};
#endif // MAINDIALOG_H
