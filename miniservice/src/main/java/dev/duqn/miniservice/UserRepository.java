package dev.duqn.miniservice;

import java.sql.ResultSet;
import java.sql.SQLException;
import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Optional;

import org.springframework.jdbc.core.JdbcTemplate;
import org.springframework.stereotype.Repository;

@Repository
public class UserRepository {
    private static final DateTimeFormatter DISPLAY_TIME = DateTimeFormatter.ofPattern("yyyy-MM-dd HH:mm:ss");

    private final JdbcTemplate jdbc;
    private final String db;

    public UserRepository(JdbcTemplate jdbc, AppProperties properties) {
        this.jdbc = jdbc;
        this.db = properties.getDatabase().getName();
    }

    public Optional<AppUser> findByAccount(String account) {
        List<AppUser> users = jdbc.query("SELECT id, account, password_hash, display_name, last_login_at FROM `" + db + "`.`users` WHERE account = ?",
                (rs, rowNum) -> mapUser(rs), account);
        return users.stream().findFirst();
    }

    public void updateLastLogin(long userId, LocalDateTime at) {
        jdbc.update("UPDATE `" + db + "`.`users` SET last_login_at = ? WHERE id = ?", at, userId);
    }

    public List<Map<String, Object>> springItems() {
        return jdbc.query("SELECT id, title, body, created_at FROM `" + db + "`.`spring_items` ORDER BY id",
                (rs, rowNum) -> {
                    Map<String, Object> row = new LinkedHashMap<>();
                    row.put("id", rs.getLong("id"));
                    row.put("title", rs.getString("title"));
                    row.put("body", rs.getString("body"));
                    row.put("created_at", formatTimestamp(rs, "created_at"));
                    return row;
                });
    }

    private static AppUser mapUser(ResultSet rs) throws SQLException {
        return new AppUser(
                rs.getLong("id"),
                rs.getString("account"),
                rs.getString("password_hash"),
                rs.getString("display_name"),
                rs.getTimestamp("last_login_at") == null ? null : rs.getTimestamp("last_login_at").toLocalDateTime());
    }

    private static String formatTimestamp(ResultSet rs, String column) throws SQLException {
        return rs.getTimestamp(column) == null ? null : DISPLAY_TIME.format(rs.getTimestamp(column).toLocalDateTime());
    }

    public record AppUser(long id, String account, String passwordHash, String displayName, LocalDateTime lastLoginAt) {
    }
}
