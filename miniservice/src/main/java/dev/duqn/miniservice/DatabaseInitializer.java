package dev.duqn.miniservice;

import org.springframework.jdbc.core.JdbcTemplate;
import org.springframework.stereotype.Component;

import jakarta.annotation.PostConstruct;

@Component
public class DatabaseInitializer {
    private static final String ADMIN_BCRYPT = "$2y$12$N3FRvVPxTLLWmGA6eoLjc.GSa9DwHmnglsSjBdVju1vmKYafBWrOW";

    private final JdbcTemplate jdbc;
    private final String databaseName;

    public DatabaseInitializer(JdbcTemplate jdbc, AppProperties properties) {
        this.jdbc = jdbc;
        this.databaseName = properties.getDatabase().getName();
    }

    @PostConstruct
    public void initialize() {
        jdbc.execute("CREATE DATABASE IF NOT EXISTS `" + databaseName + "` DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci");
        jdbc.execute("CREATE TABLE IF NOT EXISTS `" + databaseName + "`.`users` ("
                + "id BIGINT PRIMARY KEY AUTO_INCREMENT,"
                + "account VARCHAR(80) NOT NULL UNIQUE,"
                + "password_hash VARCHAR(120) NOT NULL,"
                + "display_name VARCHAR(120) NOT NULL,"
                + "last_login_at DATETIME NULL,"
                + "created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP"
                + ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");
        jdbc.execute("CREATE TABLE IF NOT EXISTS `" + databaseName + "`.`spring_items` ("
                + "id BIGINT PRIMARY KEY AUTO_INCREMENT,"
                + "title VARCHAR(120) NOT NULL,"
                + "body VARCHAR(500) NOT NULL,"
                + "created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP"
                + ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");
        jdbc.update("INSERT INTO `" + databaseName + "`.`users` (account, password_hash, display_name) "
                + "VALUES (?, ?, ?) ON DUPLICATE KEY UPDATE account = account", "admin", ADMIN_BCRYPT, "Administrator");
        jdbc.update("INSERT INTO `" + databaseName + "`.`spring_items` (title, body) "
                + "SELECT ?, ? WHERE NOT EXISTS (SELECT 1 FROM `" + databaseName + "`.`spring_items`)",
                "springboot-row", "This row is returned by the Spring Boot API.");
    }
}
