#include "OpenSslCrypto.h"

#include <QFile>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <stdexcept>
#include <vector>

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/rsa.h>

namespace {
QString lastOpenSslError()
{
    char buffer[256] = {};
    ERR_error_string_n(ERR_get_error(), buffer, sizeof(buffer));
    return QString::fromLatin1(buffer);
}

void require(bool ok, const QString &message)
{
    if (!ok) {
        throw std::runtime_error((message + ": " + lastOpenSslError()).toStdString());
    }
}

QByteArray fromBase64Field(const QJsonObject &object, const QString &name)
{
    return QByteArray::fromBase64(object.value(name).toString().toLatin1());
}
}

OpenSslCrypto::OpenSslCrypto(const QString &clientPrivateKeyPath,
                             const QString &clientPublicKeyPath,
                             const QString &springbootPublicKeyPath,
                             const QString &phpPublicKeyPath)
    : m_clientPrivateKey(readPrivateKey(clientPrivateKeyPath))
    , m_clientPublicKey(readPublicKey(clientPublicKeyPath))
    , m_springbootPublicKey(readPublicKey(springbootPublicKeyPath))
    , m_phpPublicKey(readPublicKey(phpPublicKeyPath))
{
}

OpenSslCrypto::~OpenSslCrypto()
{
    EVP_PKEY_free(m_clientPrivateKey);
    EVP_PKEY_free(m_clientPublicKey);
    EVP_PKEY_free(m_springbootPublicKey);
    EVP_PKEY_free(m_phpPublicKey);
}

QJsonObject OpenSslCrypto::sealForSpringboot(const QJsonObject &payload) const
{
    return seal(payload, m_springbootPublicKey);
}

QJsonObject OpenSslCrypto::sealForPhp(const QJsonObject &payload) const
{
    return seal(payload, m_phpPublicKey);
}

QJsonObject OpenSslCrypto::openFromSpringboot(const QJsonObject &envelope) const
{
    return open(envelope, m_springbootPublicKey);
}

QJsonObject OpenSslCrypto::openFromPhp(const QJsonObject &envelope) const
{
    return open(envelope, m_phpPublicKey);
}

QJsonObject OpenSslCrypto::seal(const QJsonObject &payload, EVP_PKEY *recipientPublicKey) const
{
    const QByteArray plaintext = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    const QByteArray signature = sign(m_clientPrivateKey, plaintext);

    QByteArray aesKey(32, Qt::Uninitialized);
    QByteArray iv(12, Qt::Uninitialized);
    require(RAND_bytes(reinterpret_cast<unsigned char *>(aesKey.data()), aesKey.size()) == 1, "RAND_bytes AES key failed");
    require(RAND_bytes(reinterpret_cast<unsigned char *>(iv.data()), iv.size()) == 1, "RAND_bytes IV failed");

    QByteArray tag;
    const QByteArray ciphertext = aesGcmEncrypt(plaintext, aesKey, iv, &tag);
    const QByteArray encryptedKey = rsaEncrypt(recipientPublicKey, aesKey);

    return {
        {"encryptedKey", QString::fromLatin1(encryptedKey.toBase64())},
        {"iv", QString::fromLatin1(iv.toBase64())},
        {"ciphertext", QString::fromLatin1(ciphertext.toBase64())},
        {"tag", QString::fromLatin1(tag.toBase64())},
        {"signature", QString::fromLatin1(signature.toBase64())},
    };
}

QJsonObject OpenSslCrypto::open(const QJsonObject &envelope, EVP_PKEY *senderPublicKey) const
{
    const QByteArray aesKey = rsaDecrypt(m_clientPrivateKey, fromBase64Field(envelope, "encryptedKey"));
    const QByteArray iv = fromBase64Field(envelope, "iv");
    const QByteArray ciphertext = fromBase64Field(envelope, "ciphertext");
    const QByteArray tag = fromBase64Field(envelope, "tag");
    const QByteArray plaintext = aesGcmDecrypt(ciphertext, aesKey, iv, tag);
    const QByteArray signature = fromBase64Field(envelope, "signature");
    if (!verify(senderPublicKey, plaintext, signature)) {
        throw std::runtime_error("response signature verification failed");
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(plaintext, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        throw std::runtime_error(("invalid JSON response: " + parseError.errorString()).toStdString());
    }
    return document.object();
}

EVP_PKEY *OpenSslCrypto::readPrivateKey(const QString &path)
{
    BIO *bio = BIO_new_file(path.toLocal8Bit().constData(), "rb");
    require(bio != nullptr, "open private key failed");
    EVP_PKEY *key = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
    BIO_free(bio);
    require(key != nullptr, "read private key failed");
    return key;
}

EVP_PKEY *OpenSslCrypto::readPublicKey(const QString &path)
{
    BIO *bio = BIO_new_file(path.toLocal8Bit().constData(), "rb");
    require(bio != nullptr, "open public key failed");
    EVP_PKEY *key = PEM_read_bio_PUBKEY(bio, nullptr, nullptr, nullptr);
    BIO_free(bio);
    require(key != nullptr, "read public key failed");
    return key;
}

QByteArray OpenSslCrypto::rsaEncrypt(EVP_PKEY *publicKey, const QByteArray &data)
{
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new(publicKey, nullptr);
    require(ctx != nullptr, "EVP_PKEY_CTX_new encrypt failed");
    require(EVP_PKEY_encrypt_init(ctx) == 1, "EVP_PKEY_encrypt_init failed");
    require(EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_OAEP_PADDING) == 1, "set OAEP padding failed");

    size_t outLen = 0;
    require(EVP_PKEY_encrypt(ctx, nullptr, &outLen,
                             reinterpret_cast<const unsigned char *>(data.constData()), data.size()) == 1,
            "EVP_PKEY_encrypt size failed");
    QByteArray out(static_cast<qsizetype>(outLen), Qt::Uninitialized);
    require(EVP_PKEY_encrypt(ctx, reinterpret_cast<unsigned char *>(out.data()), &outLen,
                             reinterpret_cast<const unsigned char *>(data.constData()), data.size()) == 1,
            "EVP_PKEY_encrypt failed");
    EVP_PKEY_CTX_free(ctx);
    out.resize(static_cast<qsizetype>(outLen));
    return out;
}

QByteArray OpenSslCrypto::rsaDecrypt(EVP_PKEY *privateKey, const QByteArray &data)
{
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new(privateKey, nullptr);
    require(ctx != nullptr, "EVP_PKEY_CTX_new decrypt failed");
    require(EVP_PKEY_decrypt_init(ctx) == 1, "EVP_PKEY_decrypt_init failed");
    require(EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_OAEP_PADDING) == 1, "set OAEP padding failed");

    size_t outLen = 0;
    require(EVP_PKEY_decrypt(ctx, nullptr, &outLen,
                             reinterpret_cast<const unsigned char *>(data.constData()), data.size()) == 1,
            "EVP_PKEY_decrypt size failed");
    QByteArray out(static_cast<qsizetype>(outLen), Qt::Uninitialized);
    require(EVP_PKEY_decrypt(ctx, reinterpret_cast<unsigned char *>(out.data()), &outLen,
                             reinterpret_cast<const unsigned char *>(data.constData()), data.size()) == 1,
            "EVP_PKEY_decrypt failed");
    EVP_PKEY_CTX_free(ctx);
    out.resize(static_cast<qsizetype>(outLen));
    return out;
}

QByteArray OpenSslCrypto::aesGcmEncrypt(const QByteArray &plaintext, const QByteArray &key, const QByteArray &iv, QByteArray *tag)
{
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    require(ctx != nullptr, "EVP_CIPHER_CTX_new encrypt failed");
    require(EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1, "AES-GCM init failed");
    require(EVP_EncryptInit_ex(ctx, nullptr, nullptr,
                               reinterpret_cast<const unsigned char *>(key.constData()),
                               reinterpret_cast<const unsigned char *>(iv.constData())) == 1,
            "AES-GCM key/iv failed");

    QByteArray out(plaintext.size() + 16, Qt::Uninitialized);
    int len = 0;
    int total = 0;
    require(EVP_EncryptUpdate(ctx, reinterpret_cast<unsigned char *>(out.data()), &len,
                              reinterpret_cast<const unsigned char *>(plaintext.constData()), plaintext.size()) == 1,
            "AES-GCM update failed");
    total += len;
    require(EVP_EncryptFinal_ex(ctx, reinterpret_cast<unsigned char *>(out.data()) + total, &len) == 1,
            "AES-GCM final failed");
    total += len;
    out.resize(total);

    tag->resize(16);
    require(EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, tag->size(), tag->data()) == 1, "AES-GCM tag failed");
    EVP_CIPHER_CTX_free(ctx);
    return out;
}

QByteArray OpenSslCrypto::aesGcmDecrypt(const QByteArray &ciphertext, const QByteArray &key, const QByteArray &iv, const QByteArray &tag)
{
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    require(ctx != nullptr, "EVP_CIPHER_CTX_new decrypt failed");
    require(EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1, "AES-GCM init failed");
    require(EVP_DecryptInit_ex(ctx, nullptr, nullptr,
                               reinterpret_cast<const unsigned char *>(key.constData()),
                               reinterpret_cast<const unsigned char *>(iv.constData())) == 1,
            "AES-GCM key/iv failed");

    QByteArray out(ciphertext.size(), Qt::Uninitialized);
    int len = 0;
    int total = 0;
    require(EVP_DecryptUpdate(ctx, reinterpret_cast<unsigned char *>(out.data()), &len,
                              reinterpret_cast<const unsigned char *>(ciphertext.constData()), ciphertext.size()) == 1,
            "AES-GCM update failed");
    total += len;
    require(EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, tag.size(), const_cast<char *>(tag.constData())) == 1,
            "AES-GCM set tag failed");
    require(EVP_DecryptFinal_ex(ctx, reinterpret_cast<unsigned char *>(out.data()) + total, &len) == 1,
            "AES-GCM final failed");
    total += len;
    EVP_CIPHER_CTX_free(ctx);
    out.resize(total);
    return out;
}

QByteArray OpenSslCrypto::sign(EVP_PKEY *privateKey, const QByteArray &plaintext)
{
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    require(ctx != nullptr, "EVP_MD_CTX_new sign failed");
    require(EVP_DigestSignInit(ctx, nullptr, EVP_sha256(), nullptr, privateKey) == 1, "DigestSignInit failed");
    require(EVP_DigestSignUpdate(ctx, plaintext.constData(), plaintext.size()) == 1, "DigestSignUpdate failed");
    size_t signatureLen = 0;
    require(EVP_DigestSignFinal(ctx, nullptr, &signatureLen) == 1, "DigestSignFinal size failed");
    QByteArray signature(static_cast<qsizetype>(signatureLen), Qt::Uninitialized);
    require(EVP_DigestSignFinal(ctx, reinterpret_cast<unsigned char *>(signature.data()), &signatureLen) == 1,
            "DigestSignFinal failed");
    EVP_MD_CTX_free(ctx);
    signature.resize(static_cast<qsizetype>(signatureLen));
    return signature;
}

bool OpenSslCrypto::verify(EVP_PKEY *publicKey, const QByteArray &plaintext, const QByteArray &signature)
{
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    require(ctx != nullptr, "EVP_MD_CTX_new verify failed");
    require(EVP_DigestVerifyInit(ctx, nullptr, EVP_sha256(), nullptr, publicKey) == 1, "DigestVerifyInit failed");
    require(EVP_DigestVerifyUpdate(ctx, plaintext.constData(), plaintext.size()) == 1, "DigestVerifyUpdate failed");
    const int result = EVP_DigestVerifyFinal(ctx,
                                             reinterpret_cast<const unsigned char *>(signature.constData()),
                                             signature.size());
    EVP_MD_CTX_free(ctx);
    return result == 1;
}
