#ifndef OPENSSLCRYPTO_H
#define OPENSSLCRYPTO_H

#include <QByteArray>
#include <QJsonObject>
#include <QString>

#include <openssl/evp.h>

class OpenSslCrypto
{
public:
    OpenSslCrypto(const QString &clientPrivateKeyPath,
                  const QString &clientPublicKeyPath,
                  const QString &springbootPublicKeyPath,
                  const QString &phpPublicKeyPath);
    ~OpenSslCrypto();

    OpenSslCrypto(const OpenSslCrypto &) = delete;
    OpenSslCrypto &operator=(const OpenSslCrypto &) = delete;

    QJsonObject sealForSpringboot(const QJsonObject &payload) const;
    QJsonObject sealForPhp(const QJsonObject &payload) const;
    QJsonObject openFromSpringboot(const QJsonObject &envelope) const;
    QJsonObject openFromPhp(const QJsonObject &envelope) const;

private:
    EVP_PKEY *m_clientPrivateKey = nullptr;
    EVP_PKEY *m_clientPublicKey = nullptr;
    EVP_PKEY *m_springbootPublicKey = nullptr;
    EVP_PKEY *m_phpPublicKey = nullptr;

    QJsonObject seal(const QJsonObject &payload, EVP_PKEY *recipientPublicKey) const;
    QJsonObject open(const QJsonObject &envelope, EVP_PKEY *senderPublicKey) const;
    static EVP_PKEY *readPrivateKey(const QString &path);
    static EVP_PKEY *readPublicKey(const QString &path);
    static QByteArray rsaEncrypt(EVP_PKEY *publicKey, const QByteArray &data);
    static QByteArray rsaDecrypt(EVP_PKEY *privateKey, const QByteArray &data);
    static QByteArray aesGcmEncrypt(const QByteArray &plaintext, const QByteArray &key, const QByteArray &iv, QByteArray *tag);
    static QByteArray aesGcmDecrypt(const QByteArray &ciphertext, const QByteArray &key, const QByteArray &iv, const QByteArray &tag);
    static QByteArray sign(EVP_PKEY *privateKey, const QByteArray &plaintext);
    static bool verify(EVP_PKEY *publicKey, const QByteArray &plaintext, const QByteArray &signature);
};

#endif // OPENSSLCRYPTO_H
