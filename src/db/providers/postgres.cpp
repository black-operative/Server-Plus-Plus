#include "db/providers/postgres.hpp"

#include <iostream>

using std::endl;
using std::cout;
using std::cerr;
using std::nullopt;
using std::lock_guard;
using std::unique_lock;
using std::make_unique;

static string Quote(const string& s) {
    string out = "'";
    for (const char c : s) {
        if (c == '\'' || c == '\\')
            out += '\\';
        out += c;
    }
    return out + "'";
}

Postgres_Database::Lease::Lease(Postgres_Database& db, const stop_token& stop) : database_(db) {
    unique_lock lock(this->database_.pool_mutex_);

    if (
        !this->database_.available_.wait(
            lock,
            stop,
            [&] {
                return this->database_.idle_.size();
            }
        ) || stop.stop_requested()
    ) {
        throw std::runtime_error("\n[PG_DATABASE] : Database Call Cancelled.");
    }
    this->connection_ = std::move(this->database_.idle_.back());
    this->database_.idle_.pop_back();
}

Postgres_Database::Lease::~Lease() {
    {
        lock_guard lock(this->database_.pool_mutex_);
        this->database_.idle_.push_back(std::move(this->connection_));
    }
    this->database_.available_.notify_one();
}

pqxx::connection & Postgres_Database::Lease::get_connection() {
    if (!this->connection_->is_open())
        this->connection_ = make_unique<pqxx::connection>(
            this->database_.options_
        );

    return *this->connection_;
}

pqxx::result Postgres_Database::Run(
    const string&         query,
    const vector<string>& args,
    const stop_token&     stop
) {
    pqxx::params arguments;
    for (const string& arg : args) arguments.append(arg);

    Lease lease(*this, stop);
    pqxx::work transaction(lease.get_connection());

    #if PQXX_VERSION_MAJOR > 7 || (PQXX_VERSION_MAJOR == 7 && PQXX_VERSION_MINOR >= 10)
        pqxx::result result = transaction.exec(query, arguments);
    #else
        pqxx::result result = transaction.exec_params(query, arguments);
    #endif
    transaction.commit();

    return result;
}

Row Postgres_Database::ToRow(const pqxx::row &source) {
    Row row;
    for (const auto& entry : source) {
        if (entry.is_null()) continue;
        row.emplace(
            entry.name(),
            string(entry.c_str(), entry.size())
        );
    }
    return row;
}

Postgres_Database:: Postgres_Database(
    const string& username,
    const string& password,
    const string& database,
    const string& host,
    const string& port,
    const size_t  pool_size
) : Database(username, password, database) {
    this->options_ =
        "host="      + Quote(host)     +
        " port="     + Quote(port)     +
        " dbname="   + Quote(database) +
        " user="     + Quote(username) +
        " password=" + Quote(password) +
        " connect_timeout=10";

    cout << options_ << endl;
    std::cin.get();

    if (pool_size <= 0) {
        throw std::invalid_argument("\n[PG_DATABASE] : pool_size must be > 0.");
    }

    this->idle_.reserve(pool_size);
    for (size_t i = 0; i < pool_size; i++) {
        this->idle_.push_back(
            make_unique<pqxx::connection>(options_)
        );
    }
    std::cout << "\n[PG_DATABASE] : Setup complete with " << pool_size << " connections." << endl;
}

void Postgres_Database::Execute(
    const string&         query,
    const vector<string>& args,
    const stop_token&     stop
) {
    Run(query, args, stop);
}

vector<Row> Postgres_Database::Query(
    const string&         query,
    const vector<string>& args,
    const stop_token&     stop
) {
    const pqxx::result res = Run(query, args, stop);
    vector<Row> rows;
    rows.reserve(static_cast<size_t>(res.size()));

    for (pqxx::result::size_type i = 0; i < res.size(); i++) {
        rows.push_back(
            ToRow(
                static_cast<pqxx::row>(res[i])
            )
        );
    }

    return rows;
}

optional<Row> Postgres_Database::QueryRow(
    const string&         query,
    const vector<string>& args,
    const stop_token&     stop
) {
    const pqxx::result res = Run(query, args, stop);

    Row row = ToRow(static_cast<pqxx::row>(res[0]));
    if (row.empty())
        return nullopt;

    return row;
}
