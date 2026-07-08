#include "MainDialog.h"
#include "ui_MainDialog.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QSslError>
#include <QUrl>
#include <stdexcept>
#include <QDebug>

MainDialog::MainDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::MainDialog)
    , m_network(new QNetworkAccessManager(this))
{
    ui->setupUi(this);
    this->setLayout(ui->layout_main);
    ui->comboBox_server->addItem(QStringLiteral("java"), QStringLiteral("http://localhost:8080"));
    ui->comboBox_server->addItem(QStringLiteral("php"), QStringLiteral("https://miniphp.local"));
    refreshEndpointOptions();
    refreshUrlPreview();
    ui->lineEdit_account->setText(QStringLiteral("admin"));
    ui->lineEdit_password->setEchoMode(QLineEdit::Password);
    ui->plainTextEdit_json->setPlainText(QStringLiteral("{\n  \"message\": \"hello api\",\n  \"value\": 123\n}"));

    try {
        m_crypto.reset(new OpenSslCrypto(
            QStringLiteral("D:/project_x/token_api_projects/key_client/private_key.pem"),
            QStringLiteral("D:/project_x/token_api_projects/key_client/public_key.pem"),
            QStringLiteral("D:/project_x/token_api_projects/key_springboot/public_key.pem"),
            QStringLiteral("D:/project_x/token_api_projects/key_php/public_key.pem")));
    } catch (const std::exception &ex) {
        appendError(QStringLiteral("OpenSSL init failed: %1").arg(QString::fromLocal8Bit(ex.what())));
    }

    connect(ui->pushButton_login, &QPushButton::clicked, this, &MainDialog::login);
    connect(ui->pushButton_send_json, &QPushButton::clicked, this, &MainDialog::sendJson);
    connect(ui->comboBox_server, &QComboBox::currentIndexChanged, this, [this]() {
        refreshEndpointOptions();
        refreshUrlPreview();
    });
    connect(ui->comboBox_api, &QComboBox::currentIndexChanged, this, &MainDialog::refreshUrlPreview);
}

MainDialog::~MainDialog()
{
    delete ui;
}

void MainDialog::login()
{
    QJsonObject payload{
        {"account", ui->lineEdit_account->text()},
        {"password", ui->lineEdit_password->text()},
    };
    postEncrypted(QStringLiteral("/api/login"), payload, RequestKind::Login);
}

void MainDialog::sendJson()
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(ui->plainTextEdit_json->toPlainText().toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || (!document.isObject() && !document.isArray())) {
        appendError(QStringLiteral("json parse failed: %1").arg(error.errorString()));
        return;
    }

    QJsonObject payload{
        {"userId", static_cast<double>(m_userId)},
        {"account", m_account},
        {"payload", document.isObject() ? QJsonValue(document.object()) : QJsonValue(document.array())},
    };
    postEncrypted(selectedApiPath(), payload, RequestKind::SendJson);
}

void MainDialog::refreshEndpointOptions()
{
    ui->comboBox_api->clear();
    ui->comboBox_api->addItem(QStringLiteral("login"), QStringLiteral("/api/login"));
    ui->comboBox_api->addItem(QStringLiteral("json"), QStringLiteral("/api/json"));
    if (isPhpServer()) {
        ui->comboBox_api->addItem(QStringLiteral("php-to-spring"), QStringLiteral("/api/php-to-spring"));
    } else {
        ui->comboBox_api->addItem(QStringLiteral("spring-to-php"), QStringLiteral("/api/spring-to-php"));
    }
    ui->comboBox_api->setCurrentIndex(1);
}

void MainDialog::refreshUrlPreview()
{
    const QString path = selectedApiPath();
    const QString effectivePath = isPhpServer() ? QStringLiteral("/api.php") + path : path;
    ui->lineEdit_url->setText(baseUrl() + effectivePath);
}

void MainDialog::postEncrypted(const QString &path, const QJsonObject &payload, RequestKind kind)
{
    if (!m_crypto) {
        appendError(QStringLiteral("crypto is not initialized"));
        return;
    }

    ui->progressBar->setValue(0);
    ui->pushButton_login->setEnabled(false);
    ui->pushButton_send_json->setEnabled(false);

    try {
        const QString effectivePath = isPhpServer() ? QStringLiteral("/api.php") + path : path;
        QUrl url(baseUrl() + effectivePath);
        QNetworkRequest request(url);
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        const QByteArray body = QJsonDocument(sealForCurrentServer(payload)).toJson(QJsonDocument::Compact);

        qDebug() << "request body:" << QString(body);

        QNetworkReply *reply = m_network->post(request, body);

        connect(reply, &QNetworkReply::uploadProgress, this, [this](qint64 sent, qint64 total) {
            if (total > 0) {
                ui->progressBar->setValue(static_cast<int>((sent * 50) / total));
            }
        });
        connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
            if (total > 0) {
                ui->progressBar->setValue(50 + static_cast<int>((received * 50) / total));
            }
        });
        connect(reply, &QNetworkReply::sslErrors, this, [reply](const QList<QSslError> &) {
            reply->ignoreSslErrors();
        });
        connect(reply, &QNetworkReply::finished, this, [this, reply, kind]() {
            handleReply(reply, kind);
        });
    } catch (const std::exception &ex) {
        appendError(QString::fromLocal8Bit(ex.what()));
        ui->pushButton_login->setEnabled(true);
        ui->pushButton_send_json->setEnabled(m_userId > 0);
    }
}

void MainDialog::handleReply(QNetworkReply *reply, RequestKind kind)
{
    reply->deleteLater();
    ui->progressBar->setValue(100);
    ui->pushButton_login->setEnabled(true);

    const QByteArray raw = reply->readAll();

    qDebug() << "reply->readAll():" << QString(raw);

    if (reply->error() != QNetworkReply::NoError) {
        appendError(QStringLiteral("network error: %1\n%2").arg(reply->errorString(), QString::fromUtf8(raw)));
        ui->pushButton_send_json->setEnabled(m_userId > 0);
        return;
    }

    QJsonParseError error;
    const QJsonDocument envelopeDocument = QJsonDocument::fromJson(raw, &error);
    if (error.error != QJsonParseError::NoError || !envelopeDocument.isObject()) {
        appendError(QStringLiteral("invalid response JSON: %1\n%2").arg(error.errorString(), QString::fromUtf8(raw)));
        ui->pushButton_send_json->setEnabled(m_userId > 0);
        return;
    }

    try {
        const QJsonObject response = openFromCurrentServer(envelopeDocument.object());
        appendResponse(response);
        if (kind == RequestKind::Login) {
            const QJsonObject user = response.value(QStringLiteral("user")).toObject();
            m_userId = static_cast<qint64>(user.value(QStringLiteral("id")).toDouble());
            m_account = user.value(QStringLiteral("account")).toString();
        }
    } catch (const std::exception &ex) {
        appendError(QString::fromLocal8Bit(ex.what()));
    }
    ui->pushButton_send_json->setEnabled(m_userId > 0);
}

QJsonObject MainDialog::sealForCurrentServer(const QJsonObject &payload) const
{
    return isPhpServer() ? m_crypto->sealForPhp(payload) : m_crypto->sealForSpringboot(payload);
}

QJsonObject MainDialog::openFromCurrentServer(const QJsonObject &envelope) const
{
    return isPhpServer() ? m_crypto->openFromPhp(envelope) : m_crypto->openFromSpringboot(envelope);
}

bool MainDialog::isPhpServer() const
{
    return ui->comboBox_server->currentText() == QStringLiteral("php");
}

QString MainDialog::baseUrl() const
{
    QString url = ui->comboBox_server->currentData().toString().trimmed();
    while (url.endsWith(QLatin1Char('/'))) {
        url.chop(1);
    }
    return url;
}

QString MainDialog::selectedApiPath() const
{
    return ui->comboBox_api->currentData().toString();
}

void MainDialog::appendResponse(const QJsonObject &object)
{
    ui->plainTextEdit_response->appendPlainText(QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented)));
}

void MainDialog::appendError(const QString &message)
{
    ui->plainTextEdit_response->appendPlainText(QStringLiteral("[error] %1").arg(message));
}
