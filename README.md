# OpenSSL + Qt + Spring Boot + PHP 加密通訊示例

這是一個用於學習 OpenSSL 加密封包、Qt 客戶端、Spring Boot API、PHP API 與 MySQL 資料庫互通的示例專案。專案演示了客戶端、Java 後端與 PHP 後端之間如何使用非對稱密鑰、AES-GCM 和簽名驗證傳遞 JSON 資料。

## 截圖

### OpenSSL 密鑰生成工具

![OpenSSL 密鑰生成工具](screenshot/openssl_key_generate.jpg)

### Qt 客戶端請求 Spring Boot / PHP

![Qt 客戶端請求 Java 或 PHP](screenshot/qt_request_java_or_php.jpg)

## 專案結構

```text
.
├── mini_client/             # Qt 客戶端，向 Spring Boot 或 PHP 發送加密請求
├── miniservice/             # Spring Boot API 服務
├── mini_php/                # PHP API 服務
├── openssl_key_generate/    # Qt + OpenSSL 密鑰生成工具
├── screenshot/              # 專案截圖
├── mini_token.sql           # MySQL 示例資料表和初始化資料
└── .gitignore               # 忽略密鑰、證書、build、target 等本機產物
```

密鑰與證書目錄例如 `key_client/`、`key_php/`、`key_springboot/` 不會提交到倉庫。這些內容需要在本機生成或自行配置。

## 核心功能

- Qt 客戶端輸入帳號、密碼與 JSON，封裝成加密 envelope 後請求後端。
- Spring Boot 提供登入、JSON 回傳、Spring Boot 與 PHP 互相加密呼叫等接口。
- PHP 提供與 Spring Boot 類似的加密 API，並可主動呼叫 Spring Boot。
- OpenSSL 密鑰生成工具用於生成客戶端、Spring Boot、PHP 各自使用的公鑰、私鑰與證書。
- MySQL 保存使用者資料，以及 PHP / Spring Boot 各自返回的示例資料。

## 加密流程

請求資料會先序列化為 JSON，然後進行下面的處理：

1. 使用 AES-256-GCM 加密 JSON 明文。
2. 使用接收方公鑰加密 AES 密鑰。
3. 使用發送方私鑰對明文簽名。
4. 接收方用自己的私鑰解密 AES 密鑰，再解密 JSON。
5. 接收方用發送方公鑰驗證簽名。

接口傳輸的 envelope 包含：

```json
{
  "encryptedKey": "...",
  "iv": "...",
  "ciphertext": "...",
  "tag": "...",
  "signature": "..."
}
```

## Spring Boot 服務

Spring Boot 專案位於 `miniservice/`，主要接口包括：

- `GET /`：服務狀態與接口列表
- `POST /api/login`：客戶端加密登入
- `POST /api/json`：客戶端加密 JSON 請求
- `POST /api/php-to-spring`：PHP 加密呼叫 Spring Boot
- `POST /api/spring-to-php`：客戶端請求 Spring Boot，再由 Spring Boot 加密呼叫 PHP
- `GET /api/dev/spring-to-php`：瀏覽器開發測試接口

啟動示例：

```bash
cd miniservice
./mvnw spring-boot:run
```

Windows PowerShell 可使用：

```powershell
cd miniservice
.\mvnw.cmd spring-boot:run
```

資料庫密碼可以通過環境變數覆蓋：

```powershell
$env:MINISERVICE_DB_PASSWORD = "你的資料庫密碼"
```

如果未設定，預設使用 `123456`，方便本機學習測試。

## PHP 服務

PHP API 位於 `mini_php/api.php`，主要接口包括：

- `GET /api.php`：服務狀態
- `POST /api.php/api/login`：客戶端加密登入
- `POST /api.php/api/json`：客戶端加密 JSON 請求
- `POST /api.php/api/php-to-spring`：PHP 加密呼叫 Spring Boot
- `POST /api.php/api/spring-to-php`：Spring Boot 加密呼叫 PHP
- `GET /api.php/dev/php-to-spring`：瀏覽器開發測試接口

本機示例中 PHP 服務地址配置為：

```text
https://miniphp.local
```

可依照自己的 Nginx、Apache 或 PHP 內建服務配置調整。

## Qt 專案

本倉庫包含兩個 Qt / CMake 專案：

- `mini_client/`：客戶端測試工具
- `openssl_key_generate/`：密鑰生成工具

兩個專案都可以用 Qt Creator 打開各自的 `CMakeLists.txt`。OpenSSL 路徑目前寫在 CMake 設定中，示例路徑為：

```text
D:/LIBS/OpenSSL-3.6.3/StaticRelease
```

如果本機 OpenSSL 安裝位置不同，需要在 `CMakeLists.txt` 或 Qt Creator 的 CMake 參數中修改。

## 資料庫

示例資料庫名為 `mini_token`，SQL 初始化檔案位於：

```text
mini_token.sql
```

其中包含：

- `users`：登入使用者表
- `spring_items`：Spring Boot 返回的示例資料
- `php_items`：PHP 返回的示例資料

預設測試帳號：

```text
account: admin
```

密碼由程式中的 bcrypt hash 驗證，用於本機學習測試。

## 本機密鑰目錄

示例程式預設讀取以下本機路徑：

```text
D:/project_x/token_api_projects/key_client/
D:/project_x/token_api_projects/key_springboot/
D:/project_x/token_api_projects/key_php/
```

每組目錄通常包含：

```text
public_key.pem
private_key.pem
certificate.crt
```

這些檔案不會提交到 GitHub。clone 專案後，需要自行生成或放置對應密鑰。

## 安全提醒

這個專案是學習用示例，重點是理解 Qt、Spring Boot、PHP 與 OpenSSL 之間的加密通訊流程。請不要把正式環境的私鑰、資料庫密碼、真實憑證或生產設定提交到倉庫。

