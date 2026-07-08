package dev.duqn.miniservice;

import java.nio.charset.StandardCharsets;
import java.security.PrivateKey;
import java.security.PublicKey;
import java.security.SecureRandom;
import java.security.Signature;
import java.util.Base64;

import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;
import javax.crypto.spec.SecretKeySpec;

import org.springframework.stereotype.Service;

@Service
public class CryptoEnvelopeService {
    private static final int GCM_TAG_BITS = 128;
    private static final int GCM_IV_BYTES = 12;

    private final SecureRandom random = new SecureRandom();

    public String open(CryptoEnvelope envelope, PrivateKey decryptKey, PublicKey verifyKey) {
        try {
            //用springboot的私鑰解密
            byte[] plaintext = decrypt(envelope, decryptKey);
            
            //用客戶端的公鑰驗簽
            if (!verify(plaintext, envelope.signature(), verifyKey)) 
            {
                throw new IllegalArgumentException("Signature verification failed");
            }
            return new String(plaintext, StandardCharsets.UTF_8);
        } catch (Exception ex) {
            throw new IllegalArgumentException("Invalid crypto envelope: " + ex.getMessage(), ex);
        }
    }

    //客戶端公鑰加密,springboot私鑰簽名
    public CryptoEnvelope seal(String json, PublicKey encryptKey, PrivateKey signKey) {
        try {
            byte[] plaintext = json.getBytes(StandardCharsets.UTF_8);
            String signature = sign(plaintext, signKey);

            KeyGenerator generator = KeyGenerator.getInstance("AES");
            generator.init(256);
            SecretKey aesKey = generator.generateKey();

            byte[] iv = new byte[GCM_IV_BYTES];
            random.nextBytes(iv);

            Cipher aes = Cipher.getInstance("AES/GCM/NoPadding");
            aes.init(Cipher.ENCRYPT_MODE, aesKey, new GCMParameterSpec(GCM_TAG_BITS, iv));
            byte[] encrypted = aes.doFinal(plaintext);
            int tagBytes = GCM_TAG_BITS / 8;
            byte[] ciphertext = new byte[encrypted.length - tagBytes];
            byte[] tag = new byte[tagBytes];
            System.arraycopy(encrypted, 0, ciphertext, 0, ciphertext.length);
            System.arraycopy(encrypted, ciphertext.length, tag, 0, tag.length);

            Cipher rsa = Cipher.getInstance("RSA/ECB/OAEPWithSHA-1AndMGF1Padding");
            rsa.init(Cipher.ENCRYPT_MODE, encryptKey);

            Base64.Encoder b64 = Base64.getEncoder();
            return new CryptoEnvelope(
                    b64.encodeToString(rsa.doFinal(aesKey.getEncoded())),
                    b64.encodeToString(iv),
                    b64.encodeToString(ciphertext),
                    b64.encodeToString(tag),
                    signature);
        } catch (Exception ex) {
            throw new IllegalStateException("Unable to create crypto envelope", ex);
        }
    }

    private byte[] decrypt(CryptoEnvelope envelope, PrivateKey decryptKey) throws Exception {
        Base64.Decoder b64 = Base64.getDecoder();
        Cipher rsa = Cipher.getInstance("RSA/ECB/OAEPWithSHA-1AndMGF1Padding");
        rsa.init(Cipher.DECRYPT_MODE, decryptKey);
        byte[] aesKey = rsa.doFinal(b64.decode(envelope.encryptedKey()));

        byte[] ciphertext = b64.decode(envelope.ciphertext());
        byte[] tag = b64.decode(envelope.tag());
        byte[] encrypted = new byte[ciphertext.length + tag.length];
        System.arraycopy(ciphertext, 0, encrypted, 0, ciphertext.length);
        System.arraycopy(tag, 0, encrypted, ciphertext.length, tag.length);

        Cipher aes = Cipher.getInstance("AES/GCM/NoPadding");
        aes.init(Cipher.DECRYPT_MODE, new SecretKeySpec(aesKey, "AES"),
                new GCMParameterSpec(GCM_TAG_BITS, b64.decode(envelope.iv())));
        return aes.doFinal(encrypted);
    }

    private static String sign(byte[] plaintext, PrivateKey key) throws Exception {
        Signature signature = Signature.getInstance("SHA256withRSA");
        signature.initSign(key);
        signature.update(plaintext);
        return Base64.getEncoder().encodeToString(signature.sign());
    }

    private static boolean verify(byte[] plaintext, String signatureValue, PublicKey key) throws Exception {
        Signature signature = Signature.getInstance("SHA256withRSA");
        signature.initVerify(key);
        signature.update(plaintext);
        return signature.verify(Base64.getDecoder().decode(signatureValue));
    }
}
