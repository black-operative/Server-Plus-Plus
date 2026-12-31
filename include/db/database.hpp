#pragma once

#include <string>
#include <vector>
#include <optional>
#include <stop_token>
#include <unordered_map>

using std::vector;
using std::string;
using std::optional;
using std::unordered_map;
using std::stop_token;

using Row = unordered_map<string, string>;

class Database {
    private:
        string username_;
        string password_;
        string database_;

    public:
        Database           (const Database&) = delete;
        Database& operator=(const Database&) = delete;

        Database(
            string username,
            string password,
            string database
        ) : username_(std::move(username)),
            password_(std::move(password)),
            database_(std::move(database))
        {}

        virtual ~Database() = default;

        virtual void          Execute (const string& query, const vector<string>& args, const stop_token& stop) = 0;
        virtual vector<Row>   Query   (const string& query, const vector<string>& args, const stop_token& stop) = 0;
        virtual optional<Row> QueryRow(const string& query, const vector<string>& args, const stop_token& stop) = 0;
};
