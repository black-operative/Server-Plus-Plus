#pragma once

#include <memory>
#include <mutex>
#include <stop_token>
#include <condition_variable>

#include <pqxx/pqxx>

#include "db/database.hpp"

using std::mutex;
using std::unique_ptr;
using std::condition_variable_any;

using Connection = std::unique_ptr<pqxx::connection>;

class Postgres_Database : public Database {
    private:
        class Lease {
            private:
                Postgres_Database& database_;
                Connection         connection_;

            public:
                Lease           (const Lease&) = delete;
                Lease& operator=(const Lease&) = delete;

                explicit Lease(Postgres_Database& db, const stop_token& stop);

                ~Lease();

                pqxx::connection& get_connection();
        };

        string                 options_;
        vector<Connection>     idle_;
        mutex                  pool_mutex_;
        condition_variable_any available_;

        pqxx::result Run(const string& query, const vector<string>& args, const stop_token &stop = {});
        static Row   ToRow(const pqxx::row& source);

    public:
        Postgres_Database(
            const string& username,
            const string& password,
            const string& database,
            const string& host      = "localhost",
            const string& port      = "5432",
                  size_t  pool_size = 4
        );

        void          Execute (const string& query, const vector<string>& args, const stop_token& stop) override;
        vector<Row>   Query   (const string& query, const vector<string>& args, const stop_token& stop) override;
        optional<Row> QueryRow(const string& query, const vector<string>& args, const stop_token& stop) override;
};
