#include <iostream>
#include <memory>
#include <string>

#include "db/database.hpp"
#ifdef SERVER_DB_POSTGRES
    #include "db/providers/postgres.hpp"
#endif
#include "net/resp.hpp"
#include "net/server.hpp"
#include "util/dot_env.hpp"

using std::stoi;
using std::cerr;
using std::cout;
using std::unique_ptr;
using std::make_unique;

int main() {
    uint16_t port    = 4001;
    size_t   threads = 4;

    string valkey_user;
    string valkey_password;

    #if defined(SERVER_DB_POSTGRES) || defined(SERVER_DB_MYSQL) || \
        defined(SERVER_DB_MARIADB)  || defined(SERVER_DB_SQLITE)
        string db_host;
        string db_port;
        string db_user;
        string db_pass;
        string db_name;
    #endif

    try {
        auto p  = getValue("PORT");
        auto t  = getValue("THREADS");
        auto vu = getValue("VALKEY_USER");
        auto vp = getValue("VALKEY_PASS");

        if (!p.empty())  port            = static_cast<uint16_t>(stoi(p));
        if (!t.empty())  threads         = static_cast<size_t>(stoi(t));
        if (!vu.empty()) valkey_user     = vu;
        if (!vp.empty()) valkey_password = vp;

        #if defined(SERVER_DB_POSTGRES) || defined(SERVER_DB_MYSQL) || \
            defined(SERVER_DB_MARIADB)  || defined(SERVER_DB_SQLITE)
            auto dbh = getValue("DB_HOST");
            auto dbp = getValue("DB_PORT");
            auto dbu = getValue("DB_USER");
            auto dbs = getValue("DB_PASS");
            auto dbn = getValue("DB_NAME");

            if (!dbh.empty()) db_host = dbh;
            if (!dbp.empty()) db_port = dbp;
            if (!dbu.empty()) db_user = dbu;
            if (!dbs.empty()) db_pass = dbs;
            if (!dbn.empty()) db_name = dbn;
        #endif
    } catch (const std::exception& e) {
        cerr << "[SERVER] : Bad config: " << e.what() << "\n";
        return 1;
    }

    RESP_Handler valkey(
        "localhost",
        "6379",
        valkey_user,
        valkey_password,
        "0"
    );
    if (valkey.Ping())
        cout << "\n[RESP] : Valkey is responsive.";

    unique_ptr<Database> db;

    #ifdef SERVER_DB_POSTGRES
        if (db_name.empty()) {
            cerr << "\n[PG_DATABASE] : DB_NAME not set, skipping database setup.\n";
        } else {
            try {
                db = make_unique<Postgres_Database>(
                    db_user,
                    db_pass,
                    db_name,
                    db_host.empty() ? "localhost" : db_host,
                    db_port.empty() ? "5432"      : db_port
                );
            } catch (const std::exception& e) {
                cerr << "\n[PG_DATABASE] : Connection failed: " << e.what() << '\n';
            }
        }
    #endif

    Server server(port, threads);

    auto& r = server.get_router();

    r.GET(
        "/",
        [] (
            const http_request&,
                  http_response& res,
            const route_parameters&
        ) {
            res.status_code = 200;
            res.status_txt  = "OK";
            res.body        = "<h1>Hello from Server++ !</h1>";

            res.headers["Content-Type"] = "text/html";
        }
    );

    r.GET(
        "/health",
        [&db] (
            const http_request&,
                  http_response& res,
            const route_parameters&
        ) {
            string db_status = "disabled";
            bool   healthy   = true;

            #if defined(SERVER_DB_POSTGRES) || defined(SERVER_DB_MYSQL) || \
                defined(SERVER_DB_MARIADB)  || defined(SERVER_DB_SQLITE)
                if (!db) {
                    db_status = "down";
                    healthy   = false;
                } else {
                    try {
                        const auto row = db->QueryRow(
                            "SELECT 1 AS ok;",
                            {},
                            {}
                        );
                        db_status = row ? "up" : "down";
                        healthy   = row.has_value();
                    } catch (const std::exception&) {
                        db_status = "down";
                        healthy   = false;
                    }
                }
            #endif

            res.status_code = healthy ? 200 : 503;
            res.status_txt  = healthy ? "OK" : "Service Unavailable";
            res.body        = R"({"server":"up","db":")" + db_status + R"("})";

            res.headers["Content-Type"] = "application/json";
        }
    );

    // Explicit OPTIONS handler with CORS headers
    r.OPTIONS(
        "/api/data",
        [] (
            const http_request&,
                  http_response& res,
            const route_parameters&
        ) {
            res.status_code = 200;
            res.status_txt  = "OK";
            res.headers["Allow"]                        = "GET, POST, OPTIONS";
            res.headers["Access-Control-Allow-Origin"]  = "*";
            res.headers["Access-Control-Allow-Methods"] = "GET, POST, OPTIONS";
            res.body = "";
        }
    );

    // GET /api/data — auto-introspection will also cover OPTIONS for this path
    r.GET(
        "/api/data",
        [] (
            const http_request&,
                  http_response& res,
            const route_parameters&
        ) {
            res.status_code = 200;
            res.status_txt  = "OK";
            res.body        = R"({"msg":"hello"})";
            res.headers["Content-Type"] = "application/json";
        }
    );

    server.start();

    return 0;
}
