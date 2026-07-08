#ifndef MAINDIALOG_H
#define MAINDIALOG_H

#include <QDialog>
#include <QJsonObject>
#include <QNetworkReply>
#include <QScopedPointer>

#include "OpenSslCrypto.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainDialog;
}
QT_END_NAMESPACE

class MainDialog : public QDialog
{
    Q_OBJECT

public:
    explicit MainDialog(QWidget *parent = nullptr);
    ~MainDialog() override;

private:
    Ui::MainDialog *ui;
    QNetworkAccessManager *m_network = nullptr;
    QScopedPointer<OpenSslCrypto> m_crypto;
    qint64 m_userId = 0;
    QString m_account;

    enum class RequestKind {
        Login,
        SendJson
    };

    void login();
    void sendJson();
    void refreshEndpointOptions();
    void refreshUrlPreview();
    void postEncrypted(const QString &path, const QJsonObject &payload, RequestKind kind);
    void handleReply(QNetworkReply *reply, RequestKind kind);
    QJsonObject sealForCurrentServer(const QJsonObject &payload) const;
    QJsonObject openFromCurrentServer(const QJsonObject &envelope) const;
    bool isPhpServer() const;
    QString baseUrl() const;
    QString selectedApiPath() const;
    void appendResponse(const QJsonObject &object);
    void appendError(const QString &message);
};
#endif // MAINDIALOG_H
