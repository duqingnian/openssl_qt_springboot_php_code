package dev.duqn.miniservice;

import java.net.URI;
import java.net.http.HttpClient;
import java.net.http.HttpRequest;
import java.net.http.HttpResponse;
import java.time.Instant;
import java.time.LocalDateTime;
import java.time.ZoneId;
import java.time.format.DateTimeFormatter;
import java.util.LinkedHashMap;
import java.util.Map;

import org.springframework.http.HttpStatus;
import org.springframework.security.crypto.bcrypt.BCrypt;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.ResponseStatus;
import org.springframework.web.bind.annotation.RestController;
import org.springframework.web.server.ResponseStatusException;

import com.fasterxml.jackson.core.type.TypeReference;
import com.fasterxml.jackson.databind.ObjectMapper;

@RestController
public class ApiController {
    private static final ZoneId TOKYO = ZoneId.of("Asia/Tokyo");
    private static final DateTimeFormatter DISPLAY_TIME = DateTimeFormatter.ofPattern("yyyy-MM-dd HH:mm:ss");

    private final ObjectMapper mapper = new ObjectMapper();
    private final CryptoEnvelopeService crypto;
    private final KeyService keys;
    private final UserRepository users;
    private final AppProperties properties;
    private final HttpClient httpClient = HttpClient.newHttpClient();

    public ApiController(CryptoEnvelopeService crypto, KeyService keys, UserRepository users, AppProperties properties) 
    {
        this.crypto = crypto;
        this.keys = keys;
        this.users = users;
        this.properties = properties;
    }

    @GetMapping("/")
    public Map<String, Object> home() {
        return Map.of(
                "service", "miniservice",
                "status", "ok",
                "endpoints", new String[] { "/api/login", "/api/json", "/api/php-to-spring", "/api/spring-to-php", "/api/dev/spring-to-php" });
    }

    @PostMapping("/api/login")
    public CryptoEnvelope login(@RequestBody CryptoEnvelope envelope) throws Exception {
        Map<String, Object> request = openClientEnvelope(envelope);
        String account = String.valueOf(request.getOrDefault("account", ""));
        String password = String.valueOf(request.getOrDefault("password", ""));
        UserRepository.AppUser user = users.findByAccount(account)
                .filter(found -> BCrypt.checkpw(password, found.passwordHash()))
                .orElseThrow(() -> new ResponseStatusException(HttpStatus.UNAUTHORIZED, "Invalid account or password"));

        LocalDateTime now = LocalDateTime.now(TOKYO);
        users.updateLastLogin(user.id(), now);

        Map<String, Object> response = new LinkedHashMap<>();
        response.put("ok", true);
        response.put("server", "springboot");
        response.put("user", Map.of("id", user.id(), "account", user.account(), "displayName", user.displayName()));
        response.put("loginAt", DISPLAY_TIME.format(now));
        response.put("table", users.springItems());
        return sealForClient(response);
    }

    @PostMapping("/api/json")
    public CryptoEnvelope acceptJson(@RequestBody CryptoEnvelope envelope) throws Exception {
        Map<String, Object> request = openClientEnvelope(envelope);
        long userId = numberValue(request.get("userId"));
        String account = String.valueOf(request.getOrDefault("account", ""));
        Instant now = Instant.now();
        LocalDateTime local = LocalDateTime.ofInstant(now, TOKYO);

        Map<String, Object> response = new LinkedHashMap<>();
        response.put("ok", true);
        response.put("server", "springboot");
        response.put("userId", userId);
        response.put("account", account);
        response.put("datetime", DISPLAY_TIME.format(local));
        response.put("timestamp10", now.getEpochSecond());
        response.put("timestamp13", now.toEpochMilli());
        response.put("requestJson", request.get("payload"));
        response.put("table", users.springItems());
        return sealForClient(response);
    }

    @PostMapping("/api/php-to-spring")
    public CryptoEnvelope phpToSpring(@RequestBody CryptoEnvelope envelope) throws Exception {
        String plaintext = crypto.open(envelope, keys.springbootPrivateKey(), keys.phpPublicKey());
        Map<String, Object> request = mapper.readValue(plaintext, new TypeReference<>() {});
        Map<String, Object> response = new LinkedHashMap<>();
        response.put("ok", true);
        response.put("server", "springboot");
        response.put("from", "php");
        response.put("received", request);
        response.put("table", users.springItems());
        return crypto.seal(mapper.writeValueAsString(response), keys.phpPublicKey(), keys.springbootPrivateKey());
    }

    @PostMapping("/api/spring-to-php")
    public CryptoEnvelope springToPhp(@RequestBody CryptoEnvelope envelope) throws Exception {
        Map<String, Object> clientRequest = openClientEnvelope(envelope);
        Map<String, Object> phpResponse = callPhpFromSpring(clientRequest);

        Map<String, Object> response = new LinkedHashMap<>();
        response.put("ok", true);
        response.put("server", "springboot");
        response.put("called", "php");
        response.put("phpResponse", phpResponse);
        return sealForClient(response);
    }

    @GetMapping("/api/dev/spring-to-php")
    public Map<String, Object> devSpringToPhp() throws Exception {
        Map<String, Object> devRequest = new LinkedHashMap<>();
        devRequest.put("from", "browser-dev");
        devRequest.put("message", "Spring Boot creates an encrypted envelope and POSTs it to PHP.");
        devRequest.put("sentAt", DISPLAY_TIME.format(LocalDateTime.now(TOKYO)));

        Map<String, Object> response = new LinkedHashMap<>();
        response.put("ok", true);
        response.put("server", "springboot");
        response.put("mode", "browser-dev");
        response.put("phpResponse", callPhpFromSpring(devRequest));
        return response;
    }

    @ResponseStatus(HttpStatus.BAD_REQUEST)
    private Map<String, Object> openClientEnvelope(CryptoEnvelope envelope) throws Exception {
        String plaintext = crypto.open(envelope, keys.springbootPrivateKey(), keys.clientPublicKey());
        //System.out.println("openClientEnvelope plaintext: "+plaintext);
        //openClientEnvelope plaintext: {"account":"admin","password":"xiali623745"}
        return mapper.readValue(plaintext, new TypeReference<>() {});
    }

    private CryptoEnvelope sealForClient(Map<String, Object> body) throws Exception {
        return crypto.seal(mapper.writeValueAsString(body), keys.clientPublicKey(), keys.springbootPrivateKey());
    }

    private Map<String, Object> callPhpFromSpring(Map<String, Object> requestPayload) throws Exception {
        Map<String, Object> phpRequest = new LinkedHashMap<>();
        phpRequest.put("from", "springboot");
        phpRequest.put("sentAt", DISPLAY_TIME.format(LocalDateTime.now(TOKYO)));
        phpRequest.put("requestPayload", requestPayload);
        phpRequest.put("table", users.springItems());

        CryptoEnvelope requestToPhp = crypto.seal(
                mapper.writeValueAsString(phpRequest),
                keys.phpPublicKey(),
                keys.springbootPrivateKey());
        CryptoEnvelope phpEnvelope = postEnvelopeToPhp("/api.php/api/spring-to-php", requestToPhp);
        String phpPlaintext = crypto.open(phpEnvelope, keys.springbootPrivateKey(), keys.phpPublicKey());
        return mapper.readValue(phpPlaintext, new TypeReference<>() {});
    }

    private CryptoEnvelope postEnvelopeToPhp(String path, CryptoEnvelope envelope) throws Exception {
        String baseUrl = properties.getPhp().getBaseUrl();
        while (baseUrl.endsWith("/")) {
            baseUrl = baseUrl.substring(0, baseUrl.length() - 1);
        }
        HttpRequest request = HttpRequest.newBuilder()
                .uri(URI.create(baseUrl + path))
                .header("Content-Type", "application/json")
                .POST(HttpRequest.BodyPublishers.ofString(mapper.writeValueAsString(envelope)))
                .build();
        HttpResponse<String> response = httpClient.send(request, HttpResponse.BodyHandlers.ofString());
        if (response.statusCode() < 200 || response.statusCode() >= 300) {
            throw new IllegalStateException("PHP returned HTTP " + response.statusCode() + ": " + response.body());
        }
        return mapper.readValue(response.body(), CryptoEnvelope.class);
    }

    private static long numberValue(Object value) {
        if (value instanceof Number number) {
            return number.longValue();
        }
        return Long.parseLong(String.valueOf(value));
    }
}
