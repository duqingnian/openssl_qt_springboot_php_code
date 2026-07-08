package dev.duqn.miniservice;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.KeyFactory;
import java.security.PrivateKey;
import java.security.PublicKey;
import java.security.spec.PKCS8EncodedKeySpec;
import java.security.spec.X509EncodedKeySpec;
import java.util.Base64;

import org.springframework.stereotype.Service;

@Service
public class KeyService {
    private final PublicKey clientPublicKey;
    private final PublicKey springbootPublicKey;
    private final PrivateKey springbootPrivateKey;
    private final PublicKey phpPublicKey;

    public KeyService(AppProperties properties) {
        try {
            AppProperties.Keys keys = properties.getKeys();
            this.clientPublicKey = readPublicKey(keys.getClientPublic());
            this.springbootPublicKey = readPublicKey(keys.getSpringbootPublic());
            this.springbootPrivateKey = readPrivateKey(keys.getSpringbootPrivate());
            this.phpPublicKey = readPublicKey(keys.getPhpPublic());
        } catch (Exception ex) {
            throw new IllegalStateException("Unable to load RSA keys", ex);
        }
    }

    public PublicKey clientPublicKey() {
        return clientPublicKey;
    }

    public PublicKey springbootPublicKey() {
        return springbootPublicKey;
    }

    public PrivateKey springbootPrivateKey() {
        return springbootPrivateKey;
    }

    public PublicKey phpPublicKey() {
        return phpPublicKey;
    }

    private static PublicKey readPublicKey(String file) throws Exception {
        byte[] der = readPem(file, "PUBLIC KEY");
        return KeyFactory.getInstance("RSA").generatePublic(new X509EncodedKeySpec(der));
    }

    private static PrivateKey readPrivateKey(String file) throws Exception {
        byte[] der = readPem(file, "PRIVATE KEY");
        return KeyFactory.getInstance("RSA").generatePrivate(new PKCS8EncodedKeySpec(der));
    }

    private static byte[] readPem(String file, String label) throws Exception {
        String pem = Files.readString(Path.of(file), StandardCharsets.UTF_8);
        String normalized = pem
                .replace("-----BEGIN " + label + "-----", "")
                .replace("-----END " + label + "-----", "")
                .replaceAll("\\s", "");
        return Base64.getDecoder().decode(normalized);
    }
}
