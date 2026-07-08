<?php
declare(strict_types=1);

const DB_DSN = 'mysql:host=localhost;port=3308;charset=utf8mb4';
const DB_NAME = 'mini_token';
const DB_USER = 'root';
const DB_PASS = '123456';
const ADMIN_BCRYPT = '$2y$12$N3FRvVPxTLLWmGA6eoLjc.GSa9DwHmnglsSjBdVju1vmKYafBWrOW';

const CLIENT_PUBLIC_KEY = 'D:/project_x/token_api_projects/key_client/public_key.pem';
const PHP_PUBLIC_KEY = 'D:/project_x/token_api_projects/key_php/public_key.pem';
const PHP_PRIVATE_KEY = 'D:/project_x/token_api_projects/key_php/private_key.pem';
const SPRINGBOOT_PUBLIC_KEY = 'D:/project_x/token_api_projects/key_springboot/public_key.pem';
const SPRINGBOOT_URL = 'http://localhost:8080/api/php-to-spring';

main();

function main(): void
{
    try {
        $path = parse_url($_SERVER['REQUEST_URI'] ?? '/', PHP_URL_PATH) ?: '/';
        if ($path === '/' || $path === '/api.php') {
            json_response(['service' => 'mini_php', 'status' => 'ok', 'endpoints' => ['/api/login', '/api/json', '/api/php-to-spring', '/api.php/dev/php-to-spring']]);
        }

        $pdo = db();
        initialize_database($pdo);

        if ($path === '/dev/php-to-spring' || $path === '/api.php/dev/php-to-spring') {
            dev_php_to_spring($pdo);
        }

        if ($_SERVER['REQUEST_METHOD'] !== 'POST') {
            json_response(['ok' => false, 'error' => 'POST required'], 405);
        }

        if ($path === '/api/login' || $path === '/api.php/api/login') {
            login($pdo);
        }
        if ($path === '/api/json' || $path === '/api.php/api/json') {
            accept_json($pdo);
        }
        if ($path === '/api/php-to-spring' || $path === '/api.php/api/php-to-spring') {
            php_to_spring($pdo);
        }
        if ($path === '/api/spring-to-php' || $path === '/api.php/api/spring-to-php') {
            spring_to_php($pdo);
        }

        json_response(['ok' => false, 'error' => 'Not found'], 404);
    } catch (Throwable $e) {
        json_response(['ok' => false, 'error' => $e->getMessage()], 500);
    }
}

function login(PDO $pdo): void
{
    $request = open_from_client(read_envelope());
    $account = (string)($request['account'] ?? '');
    $password = (string)($request['password'] ?? '');

    $stmt = $pdo->prepare('SELECT id, account, password_hash, display_name FROM `' . DB_NAME . '`.`users` WHERE account = ?');
    $stmt->execute([$account]);
    $user = $stmt->fetch(PDO::FETCH_ASSOC);
    if (!$user || !password_verify($password, $user['password_hash'])) {
        json_response(['ok' => false, 'error' => 'Invalid account or password'], 401);
    }

    $now = new DateTimeImmutable('now', new DateTimeZone('Asia/Tokyo'));
    $pdo->prepare('UPDATE `' . DB_NAME . '`.`users` SET last_login_at = ? WHERE id = ?')
        ->execute([$now->format('Y-m-d H:i:s'), $user['id']]);

    $response = [
        'ok' => true,
        'server' => 'php',
        'user' => [
            'id' => (int)$user['id'],
            'account' => $user['account'],
            'displayName' => $user['display_name'],
        ],
        'loginAt' => $now->format('Y-m-d H:i:s'),
        'table' => php_items($pdo),
    ];
    json_response(seal_for_client($response));
}

function accept_json(PDO $pdo): void
{
    $request = open_from_client(read_envelope());
    $now = new DateTimeImmutable('now', new DateTimeZone('Asia/Tokyo'));
    $response = [
        'ok' => true,
        'server' => 'php',
        'userId' => (int)($request['userId'] ?? 0),
        'account' => (string)($request['account'] ?? ''),
        'datetime' => $now->format('Y-m-d H:i:s'),
        'timestamp10' => $now->getTimestamp(),
        'timestamp13' => ((int)$now->format('U')) * 1000 + (int)floor(((int)$now->format('u')) / 1000),
        'requestJson' => $request['payload'] ?? null,
        'table' => php_items($pdo),
    ];
    json_response(seal_for_client($response));
}

function php_to_spring(PDO $pdo): void
{
    $springResponse = call_springboot_from_php($pdo);
    json_response(seal_for_client([
        'ok' => true,
        'server' => 'php',
        'called' => 'springboot',
        'springResponse' => $springResponse,
    ]));
}

function dev_php_to_spring(PDO $pdo): void
{
    $springResponse = call_springboot_from_php($pdo);
    json_response([
        'ok' => true,
        'server' => 'php',
        'mode' => 'browser-dev',
        'explain' => 'PHP created an encrypted envelope, POSTed it to Spring Boot, decrypted and verified the Spring Boot response.',
        'springResponse' => $springResponse,
    ]);
}

function call_springboot_from_php(PDO $pdo): array
{
    $payload = [
        'from' => 'mini_php',
        'sentAt' => (new DateTimeImmutable('now', new DateTimeZone('Asia/Tokyo')))->format('Y-m-d H:i:s'),
        'table' => php_items($pdo),
    ];
    $envelope = seal($payload, SPRINGBOOT_PUBLIC_KEY, PHP_PRIVATE_KEY);

    $ch = curl_init(SPRINGBOOT_URL);
    curl_setopt_array($ch, [
        CURLOPT_POST => true,
        CURLOPT_HTTPHEADER => ['Content-Type: application/json'],
        CURLOPT_POSTFIELDS => json_encode($envelope, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES),
        CURLOPT_RETURNTRANSFER => true,
        CURLOPT_TIMEOUT => 10,
    ]);
    $raw = curl_exec($ch);
    if ($raw === false) {
        throw new RuntimeException(curl_error($ch));
    }
    $status = curl_getinfo($ch, CURLINFO_RESPONSE_CODE);
    curl_close($ch);
    if ($status < 200 || $status >= 300) {
        throw new RuntimeException('Spring Boot returned HTTP ' . $status . ': ' . $raw);
    }

    $reply = json_decode($raw, true, flags: JSON_THROW_ON_ERROR);
    return open($reply, PHP_PRIVATE_KEY, SPRINGBOOT_PUBLIC_KEY);
}

function spring_to_php(PDO $pdo): void
{
    $request = open(read_envelope(), PHP_PRIVATE_KEY, SPRINGBOOT_PUBLIC_KEY);
    $now = new DateTimeImmutable('now', new DateTimeZone('Asia/Tokyo'));
    $response = [
        'ok' => true,
        'server' => 'php',
        'from' => 'springboot',
        'received' => $request,
        'datetime' => $now->format('Y-m-d H:i:s'),
        'table' => php_items($pdo),
    ];
    json_response(seal($response, SPRINGBOOT_PUBLIC_KEY, PHP_PRIVATE_KEY));
}

function open_from_client(array $envelope): array
{
    return open($envelope, PHP_PRIVATE_KEY, CLIENT_PUBLIC_KEY);
}

function seal_for_client(array $payload): array
{
    return seal($payload, CLIENT_PUBLIC_KEY, PHP_PRIVATE_KEY);
}

function open(array $envelope, string $privateKeyFile, string $senderPublicKeyFile): array
{
    foreach (['encryptedKey', 'iv', 'ciphertext', 'tag', 'signature'] as $field) {
        if (!isset($envelope[$field])) {
            throw new InvalidArgumentException('Missing envelope field: ' . $field);
        }
    }

    $privateKey = openssl_pkey_get_private(file_get_contents($privateKeyFile));
    $publicKey = openssl_pkey_get_public(file_get_contents($senderPublicKeyFile));
    if (!$privateKey || !$publicKey) {
        throw new RuntimeException('Unable to load key material');
    }

    $aesKey = '';
    if (!openssl_private_decrypt(base64_decode($envelope['encryptedKey']), $aesKey, $privateKey, OPENSSL_PKCS1_OAEP_PADDING)) {
        throw new RuntimeException('Unable to decrypt AES key');
    }

    $plaintext = openssl_decrypt(
        base64_decode($envelope['ciphertext']),
        'aes-256-gcm',
        $aesKey,
        OPENSSL_RAW_DATA,
        base64_decode($envelope['iv']),
        base64_decode($envelope['tag'])
    );
    if ($plaintext === false) {
        throw new RuntimeException('Unable to decrypt payload');
    }

    $verified = openssl_verify($plaintext, base64_decode($envelope['signature']), $publicKey, OPENSSL_ALGO_SHA256);
    if ($verified !== 1) {
        throw new RuntimeException('Signature verification failed');
    }

    return json_decode($plaintext, true, flags: JSON_THROW_ON_ERROR);
}

function seal(array $payload, string $recipientPublicKeyFile, string $senderPrivateKeyFile): array
{
    $plaintext = json_encode($payload, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES | JSON_THROW_ON_ERROR);
    $privateKey = openssl_pkey_get_private(file_get_contents($senderPrivateKeyFile));
    $publicKey = openssl_pkey_get_public(file_get_contents($recipientPublicKeyFile));
    if (!$privateKey || !$publicKey) {
        throw new RuntimeException('Unable to load key material');
    }

    $signature = '';
    if (!openssl_sign($plaintext, $signature, $privateKey, OPENSSL_ALGO_SHA256)) {
        throw new RuntimeException('Unable to sign payload');
    }

    $aesKey = random_bytes(32);
    $iv = random_bytes(12);
    $tag = '';
    $ciphertext = openssl_encrypt($plaintext, 'aes-256-gcm', $aesKey, OPENSSL_RAW_DATA, $iv, $tag);
    if ($ciphertext === false) {
        throw new RuntimeException('Unable to encrypt payload');
    }

    $encryptedKey = '';
    if (!openssl_public_encrypt($aesKey, $encryptedKey, $publicKey, OPENSSL_PKCS1_OAEP_PADDING)) {
        throw new RuntimeException('Unable to encrypt AES key');
    }

    return [
        'encryptedKey' => base64_encode($encryptedKey),
        'iv' => base64_encode($iv),
        'ciphertext' => base64_encode($ciphertext),
        'tag' => base64_encode($tag),
        'signature' => base64_encode($signature),
    ];
}

function read_envelope(): array
{
    $raw = file_get_contents('php://input');
    if ($raw === false || trim($raw) === '') {
        throw new InvalidArgumentException('Empty request body');
    }
    return json_decode($raw, true, flags: JSON_THROW_ON_ERROR);
}

function db(): PDO
{
    return new PDO(DB_DSN, DB_USER, DB_PASS, [
        PDO::ATTR_ERRMODE => PDO::ERRMODE_EXCEPTION,
        PDO::ATTR_DEFAULT_FETCH_MODE => PDO::FETCH_ASSOC,
    ]);
}

function initialize_database(PDO $pdo): void
{
    $pdo->exec('CREATE DATABASE IF NOT EXISTS `' . DB_NAME . '` DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci');
    $pdo->exec('CREATE TABLE IF NOT EXISTS `' . DB_NAME . '`.`users` (
        id BIGINT PRIMARY KEY AUTO_INCREMENT,
        account VARCHAR(80) NOT NULL UNIQUE,
        password_hash VARCHAR(120) NOT NULL,
        display_name VARCHAR(120) NOT NULL,
        last_login_at DATETIME NULL,
        created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
    ) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4');
    $pdo->exec('CREATE TABLE IF NOT EXISTS `' . DB_NAME . '`.`php_items` (
        id BIGINT PRIMARY KEY AUTO_INCREMENT,
        title VARCHAR(120) NOT NULL,
        body VARCHAR(500) NOT NULL,
        created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
    ) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4');

    $stmt = $pdo->prepare('INSERT INTO `' . DB_NAME . '`.`users` (account, password_hash, display_name)
        VALUES (?, ?, ?) ON DUPLICATE KEY UPDATE account = account');
    $stmt->execute(['admin', ADMIN_BCRYPT, 'Administrator']);

    $count = (int)$pdo->query('SELECT COUNT(*) FROM `' . DB_NAME . '`.`php_items`')->fetchColumn();
    if ($count === 0) {
        $pdo->prepare('INSERT INTO `' . DB_NAME . '`.`php_items` (title, body) VALUES (?, ?)')
            ->execute(['php-row', 'This row is returned by the PHP API.']);
    }
}

function php_items(PDO $pdo): array
{
    return $pdo->query('SELECT id, title, body, created_at FROM `' . DB_NAME . '`.`php_items` ORDER BY id')->fetchAll();
}

function json_response(mixed $data, int $status = 200): never
{
    http_response_code($status);
    header('Content-Type: application/json; charset=utf-8');
    echo json_encode($data, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES | JSON_PRETTY_PRINT);
    exit;
}
