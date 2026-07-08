package dev.duqn.miniservice;

import org.springframework.boot.context.properties.ConfigurationProperties;

@ConfigurationProperties(prefix = "app")
public class AppProperties {
    private final Database database = new Database();
    private final Keys keys = new Keys();
    private final Php php = new Php();

    public Database getDatabase() {
        return database;
    }

    public Keys getKeys() {
        return keys;
    }

    public Php getPhp() {
        return php;
    }

    public static class Database {
        private String name;

        public String getName() {
            return name;
        }

        public void setName(String name) {
            this.name = name;
        }
    }

    public static class Keys {
        private String clientPublic;
        private String springbootPublic;
        private String springbootPrivate;
        private String phpPublic;

        public String getClientPublic() {
            return clientPublic;
        }

        public void setClientPublic(String clientPublic) {
            this.clientPublic = clientPublic;
        }

        public String getSpringbootPublic() {
            return springbootPublic;
        }

        public void setSpringbootPublic(String springbootPublic) {
            this.springbootPublic = springbootPublic;
        }

        public String getSpringbootPrivate() {
            return springbootPrivate;
        }

        public void setSpringbootPrivate(String springbootPrivate) {
            this.springbootPrivate = springbootPrivate;
        }

        public String getPhpPublic() {
            return phpPublic;
        }

        public void setPhpPublic(String phpPublic) {
            this.phpPublic = phpPublic;
        }
    }

    public static class Php {
        private String baseUrl;

        public String getBaseUrl() {
            return baseUrl;
        }

        public void setBaseUrl(String baseUrl) {
            this.baseUrl = baseUrl;
        }
    }
}
