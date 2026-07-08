#include "MainDialog.h"
#include "ui_MainDialog.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLayout>
#include <QPushButton>
#include <QUrl>

#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <openssl/x509.h>

#include <memory>

namespace {
using EvpPkeyPtr = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
using EvpPkeyCtxPtr = std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)>;
using BioPtr = std::unique_ptr<BIO, decltype(&BIO_free)>;
using X509Ptr = std::unique_ptr<X509, decltype(&X509_free)>;

QString opensslErrors()
{
    QStringList messages;
    unsigned long errorCode = 0;
    while ((errorCode = ERR_get_error()) != 0) {
        char buffer[256] = {};
        ERR_error_string_n(errorCode, buffer, sizeof(buffer));
        messages.append(QString::fromLatin1(buffer));
    }
    return messages.isEmpty() ? QStringLiteral("unknown OpenSSL error") : messages.join(QStringLiteral("\n"));
}

QString bioToString(BIO *bio)
{
    BUF_MEM *memory = nullptr;
    BIO_get_mem_ptr(bio, &memory);
    if (memory == nullptr || memory->data == nullptr) {
        return {};
    }
    return QString::fromUtf8(memory->data, qsizetype(memory->length));
}

bool writeTextFile(const QString &filePath, const QString &content, QString *errorMessage)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        *errorMessage = QStringLiteral("Failed to open %1: %2").arg(QDir::toNativeSeparators(filePath), file.errorString());
        return false;
    }

    const QByteArray data = content.toUtf8();
    if (file.write(data) != data.size()) {
        *errorMessage = QStringLiteral("Failed to write %1: %2").arg(QDir::toNativeSeparators(filePath), file.errorString());
        return false;
    }
    return true;
}
} // namespace

MainDialog::MainDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::MainDialog)
{
    ui->setupUi(this);
    this->setLayout(ui->main_layout);
    this->resize(580,640);

    setTipLayoutVisible(ui->layout_tip_success, false);
    setTipLayoutVisible(ui->layout_tip_error, false);
    ui->label_key_localtion->clear();
    ui->plainTextEdit_private_key->clear();
    ui->plainTextEdit_public_key->clear();
    ui->btn_save_as->setEnabled(false);

    connect(ui->btn_close_tip_success, &QPushButton::clicked, this, [this]() {
        setTipLayoutVisible(ui->layout_tip_success, false);
    });
    connect(ui->btn_close_tip_error, &QPushButton::clicked, this, [this]() {
        setTipLayoutVisible(ui->layout_tip_error, false);
    });
    connect(ui->btn_open_folder, &QPushButton::clicked, this, [this]() {
        if (!currentKeyDirectory.isEmpty()) {
            QDesktopServices::openUrl(QUrl::fromLocalFile(currentKeyDirectory));
        }
    });
    connect(ui->btn_save_as, &QPushButton::clicked, this, [this]() {
        const QString targetDirectory = QFileDialog::getExistingDirectory(
            this,
            QStringLiteral("Select save directory"),
            currentKeyDirectory.isEmpty() ? QCoreApplication::applicationDirPath() : currentKeyDirectory,
            QFileDialog::ShowDirsOnly);
        if (targetDirectory.isEmpty()) {
            return;
        }

        QString errorMessage;
        if (!saveGeneratedFilesAs(targetDirectory, &errorMessage)) {
            showErrorTip(errorMessage);
            return;
        }

        showSuccessTip(QStringLiteral("Key files saved to %1.").arg(QDir::toNativeSeparators(targetDirectory)));
    });
    connect(ui->btn_generate, &QPushButton::clicked, this, [this]() {
        setTipLayoutVisible(ui->layout_tip_success, false);
        setTipLayoutVisible(ui->layout_tip_error, false);
        ui->btn_generate->setEnabled(false);

        QString errorMessage;
        const QString keyDirectory = createNextKeyDirectory(&errorMessage);
        if (keyDirectory.isEmpty()) {
            showErrorTip(errorMessage);
            ui->btn_generate->setEnabled(true);
            return;
        }

        QString privateKeyPem;
        QString publicKeyPem;
        if (!generateKeyFiles(keyDirectory, &privateKeyPem, &publicKeyPem, &errorMessage)) {
            showErrorTip(errorMessage);
            ui->btn_generate->setEnabled(true);
            return;
        }

        currentKeyDirectory = keyDirectory;
        ui->plainTextEdit_private_key->setPlainText(privateKeyPem.trimmed());
        ui->plainTextEdit_public_key->setPlainText(publicKeyPem.trimmed());
        ui->label_key_localtion->setText(QDir::toNativeSeparators(keyDirectory));
        ui->btn_open_folder->setEnabled(true);
        ui->btn_save_as->setEnabled(true);
        showSuccessTip(QStringLiteral("Key pair and certificate generated successfully."));
        ui->btn_generate->setEnabled(true);
    });
}

MainDialog::~MainDialog()
{
    delete ui;
}

void MainDialog::setTipLayoutVisible(QLayout *layout, bool visible)
{
    for (int i = 0; i < layout->count(); ++i) {
        QLayoutItem *item = layout->itemAt(i);
        if (item->widget() != nullptr) {
            item->widget()->setVisible(visible);
        }
        if (item->layout() != nullptr) {
            setTipLayoutVisible(item->layout(), visible);
        }
    }
}

void MainDialog::showSuccessTip(const QString &message)
{
    ui->tip_success->setText(QStringLiteral("Success: %1").arg(message));
    setTipLayoutVisible(ui->layout_tip_error, false);
    setTipLayoutVisible(ui->layout_tip_success, true);
}

void MainDialog::showErrorTip(const QString &message)
{
    ui->tip_error->setText(QStringLiteral("Error: %1").arg(message));
    setTipLayoutVisible(ui->layout_tip_success, false);
    setTipLayoutVisible(ui->layout_tip_error, true);
}

QString MainDialog::createNextKeyDirectory(QString *errorMessage) const
{
    QDir appDirectory(QCoreApplication::applicationDirPath());
    for (int index = 1; index <= 999; ++index) {
        const QString directoryName = QStringLiteral("key_%1").arg(index, 3, 10, QChar('0'));
        const QString directoryPath = appDirectory.filePath(directoryName);
        if (QFileInfo::exists(directoryPath)) {
            continue;
        }

        if (!appDirectory.mkpath(directoryName)) {
            *errorMessage = QStringLiteral("Failed to create key directory: %1").arg(QDir::toNativeSeparators(directoryPath));
            return {};
        }
        return QFileInfo(directoryPath).absoluteFilePath();
    }

    *errorMessage = QStringLiteral("Failed to create key directory: key_001 to key_999 already exist.");
    return {};
}

bool MainDialog::generateKeyFiles(const QString &directoryPath, QString *privateKeyPem, QString *publicKeyPem, QString *errorMessage) const
{
    ERR_clear_error();

    EvpPkeyCtxPtr keyContext(EVP_PKEY_CTX_new_from_name(nullptr, "RSA", nullptr), EVP_PKEY_CTX_free);
    if (!keyContext) {
        *errorMessage = opensslErrors();
        return false;
    }
    if (EVP_PKEY_keygen_init(keyContext.get()) <= 0 ||
        EVP_PKEY_CTX_set_rsa_keygen_bits(keyContext.get(), 2048) <= 0) {
        *errorMessage = opensslErrors();
        return false;
    }

    EVP_PKEY *rawKey = nullptr;
    if (EVP_PKEY_keygen(keyContext.get(), &rawKey) <= 0) {
        *errorMessage = opensslErrors();
        return false;
    }
    EvpPkeyPtr key(rawKey, EVP_PKEY_free);

    BioPtr privateBio(BIO_new(BIO_s_mem()), BIO_free);
    BioPtr publicBio(BIO_new(BIO_s_mem()), BIO_free);
    BioPtr certificateBio(BIO_new(BIO_s_mem()), BIO_free);
    if (!privateBio || !publicBio || !certificateBio) {
        *errorMessage = opensslErrors();
        return false;
    }

    if (PEM_write_bio_PrivateKey(privateBio.get(), key.get(), nullptr, nullptr, 0, nullptr, nullptr) != 1 ||
        PEM_write_bio_PUBKEY(publicBio.get(), key.get()) != 1) {
        *errorMessage = opensslErrors();
        return false;
    }

    X509Ptr certificate(X509_new(), X509_free);
    if (!certificate) {
        *errorMessage = opensslErrors();
        return false;
    }

    ASN1_INTEGER_set(X509_get_serialNumber(certificate.get()), 1);
    X509_gmtime_adj(X509_getm_notBefore(certificate.get()), 0);
    X509_gmtime_adj(X509_getm_notAfter(certificate.get()), 60L * 60L * 24L * 365L);
    X509_set_version(certificate.get(), 2);
    if (X509_set_pubkey(certificate.get(), key.get()) != 1) {
        *errorMessage = opensslErrors();
        return false;
    }

    X509_NAME *name = X509_get_subject_name(certificate.get());
    X509_NAME_add_entry_by_txt(name, "C", MBSTRING_ASC, reinterpret_cast<const unsigned char *>("CN"), -1, -1, 0);
    X509_NAME_add_entry_by_txt(name, "O", MBSTRING_ASC, reinterpret_cast<const unsigned char *>("Qt OpenSSL Key Generator"), -1, -1, 0);
    X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char *>("localhost"), -1, -1, 0);
    X509_set_issuer_name(certificate.get(), name);

    if (X509_sign(certificate.get(), key.get(), EVP_sha256()) <= 0 ||
        PEM_write_bio_X509(certificateBio.get(), certificate.get()) != 1) {
        *errorMessage = opensslErrors();
        return false;
    }

    *privateKeyPem = bioToString(privateBio.get());
    *publicKeyPem = bioToString(publicBio.get());
    const QString certificatePem = bioToString(certificateBio.get());

    const QDir keyDirectory(directoryPath);
    return writeTextFile(keyDirectory.filePath(QStringLiteral("private_key.pem")), *privateKeyPem, errorMessage) &&
           writeTextFile(keyDirectory.filePath(QStringLiteral("public_key.pem")), *publicKeyPem, errorMessage) &&
           writeTextFile(keyDirectory.filePath(QStringLiteral("certificate.crt")), certificatePem, errorMessage);
}

bool MainDialog::saveGeneratedFilesAs(const QString &targetDirectoryPath, QString *errorMessage) const
{
    if (currentKeyDirectory.isEmpty()) {
        *errorMessage = QStringLiteral("No generated key files to save.");
        return false;
    }

    const QDir sourceDirectory(currentKeyDirectory);
    const QDir targetDirectory(targetDirectoryPath);
    const QStringList fileNames = {
        QStringLiteral("private_key.pem"),
        QStringLiteral("public_key.pem"),
        QStringLiteral("certificate.crt")
    };

    for (const QString &fileName : fileNames) {
        const QString sourcePath = sourceDirectory.filePath(fileName);
        const QString targetPath = targetDirectory.filePath(fileName);
        if (!QFileInfo::exists(sourcePath)) {
            *errorMessage = QStringLiteral("Source file does not exist: %1").arg(QDir::toNativeSeparators(sourcePath));
            return false;
        }

        if (QFileInfo::exists(targetPath) && !QFile::remove(targetPath)) {
            *errorMessage = QStringLiteral("Failed to overwrite %1.").arg(QDir::toNativeSeparators(targetPath));
            return false;
        }

        if (!QFile::copy(sourcePath, targetPath)) {
            *errorMessage = QStringLiteral("Failed to save %1.").arg(QDir::toNativeSeparators(targetPath));
            return false;
        }
    }

    return true;
}
