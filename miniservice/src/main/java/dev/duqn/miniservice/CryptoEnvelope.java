package dev.duqn.miniservice;

public record CryptoEnvelope(
        String encryptedKey,
        String iv,
        String ciphertext,
        String tag,
        String signature
) {
}
