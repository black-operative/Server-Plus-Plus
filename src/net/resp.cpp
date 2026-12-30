#include <netdb.h>
#include <unistd.h>
#include <charconv>
#include <iostream>
#include <utility>

#include "net/resp.hpp"

using std::cerr;
using std::cout;
using std::endl;
using std::to_chars;
using std::from_chars;

static bool ParseLength(const string& text, long long& out) {
    const char* end = text.data() + text.size();
    
    auto [ptr, ec] = from_chars(
        text.data(),
        end,
        out
    );

    return 
        ec == std::errc() &&
        ptr == end;
}

static bool ParseScore(const string& text, double& out) {
    const char* end = text.data() + text.size();

    auto [ptr, ec] = from_chars(
        text.data(),
        end,
        out
    );
    
    return 
        ec == std::errc() &&
        ptr == end;
}

static string FormatScore(const double score) {
    char text[32];

    const auto result = to_chars(
        text,
        text + sizeof(text),
        score
    );
    
    return string(
        text,
        result.ptr
    );
}

static vector<string> WithArgs(
          vector<string> head, 
    const vector<string>& tail
) {
    head.insert(
        head.end(),
        tail.begin(),
        tail.end()
    );
    return head;
}

RESP_Handler::RESP_Handler(
    string host,
    string port,
    string user,
    string pass,
    string db
) : host_(std::move(host)), port_(std::move(port))
  , user_(std::move(user)), pass_(std::move(pass))
  , db_(std::move(db))
{
    if (this->host_.empty() || this->port_.empty()) {
        cerr << "[RESP] @ RESP_Handler() : No Connection properties set, assuming 127.0.0.1:6379." 
             << endl;
        if (this->host_.empty()) this->host_ = "127.0.0.1";
        if (this->port_.empty()) this->port_ = "6379";
    }
 
    if (this->pass_.empty()) {
        cerr << "[RESP] @ RESP_Handler() : Auth credentials empty, please execute RESP_Handler::Auth() if permissions aren't granted on open role."
             << endl;
    }
 
    if (this->db_.empty()) {
        cerr << "[RESP] @ RESP_Handler() : No db option provided, assuming db0. Please use RESP_Handler::Select() to change."
             << endl;
    }
 
    if (!this->Connect()) {
        return;
    }
 
    // Failures are reported by Auth() and Select() themselves
    if (!this->pass_.empty() && !this->Auth()) {
        this->Disconnect();
        return;
    }
 
    if (!this->db_.empty() && !this->Select(this->db_)) {
        this->Disconnect();
        return;
    }
 
    cout << "[RESP] : Connected to " << this->host_ << ":" << this->port_
         << " Database : " << (this->db_.empty() ? "0" : this->db_)
         << " @ " << (this->user_.empty() ? "default" : this->user_)
         << endl;
}
 
RESP_Handler::~RESP_Handler() {
    this->Disconnect();
}
 
bool RESP_Handler::Connect() {
    addrinfo hints {};
    hints.ai_family   = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
 
    addrinfo* results = nullptr;

    int status = ::getaddrinfo(
        this->host_.c_str(),
        this->port_.c_str(),
        &hints,
        &results
    );

    if (status != 0) {
        cerr << "[RESP] @ RESP_Handler::Connect() : Failed to resolve " << this->host_ << ":" << this->port_
             << " : " << ::gai_strerror(status)
             << endl;
        return false;
    }
 
    for (addrinfo* addr = results; addr != nullptr; addr = addr->ai_next) {
        this->client_fd = ::socket(
            addr->ai_family,
            addr->ai_socktype,
            addr->ai_protocol
        );

        if (this->client_fd < 0) {
            continue;
        }
 
        if (::connect(this->client_fd, addr->ai_addr, addr->ai_addrlen) == 0) {
            break;
        }
 
        this->Disconnect();
    }
    ::freeaddrinfo(results);
 
    if (this->client_fd < 0) {
        cerr << "[RESP] @ RESP_Handler::Connect() : Failed to connect to server socket " << this->host_ << ":" << this->port_
             << endl;
        return false;
    }
    return true;
}
 
void RESP_Handler::Disconnect() {
    if (this->client_fd >= 0) {
        ::close(this->client_fd);
        this->client_fd = -1;
    }
    this->read_buffer.clear();
}
 
bool RESP_Handler::IsConnected() const {
    return this->client_fd >= 0;
}
 
bool RESP_Handler::SendAll(const string& data) const {
    size_t sent = 0;
    while (sent < data.size()) {
        ssize_t n = ::send(
            this->client_fd,
            data.data() + sent,
            data.size() - sent,
            MSG_NOSIGNAL
        );

        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            cerr << "[RESP] @ RESP_Handler::SendAll() : Failed to send to server"
                 << endl;
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    return true;
}
 
bool RESP_Handler::FillBuffer() {
    char chunk[4096];
    ssize_t n;
    do {
        n = ::recv(
            this->client_fd,
            chunk,
            sizeof(chunk),
            0
        );
    } while (n < 0 && errno == EINTR);
 
    if (n <= 0) {
        cerr << "[RESP] @ RESP_Handler::FillBuffer() : Connection closed or read failed"
             << endl;
        return false;
    }
    this->read_buffer.append(
        chunk,
        static_cast<size_t>(n)
    );
    return true;
}
 
bool RESP_Handler::ReadLine(string& line) {
    size_t pos;
    while ((pos = this->read_buffer.find("\r\n")) == string::npos) {
        if (this->read_buffer.size() > MAX_LINE_LENGTH) {
            cerr << "[RESP] @ RESP_Handler::ReadLine() : Reply line too long"
                 << endl;
            return false;
        }
        if (!this->FillBuffer()) {
            return false;
        }
    }
    line = this->read_buffer.substr(
        0,
        pos
    );
    this->read_buffer.erase(
        0,
        pos + 2
    );

    return true;
}
 
// Reads count bytes of bulk data plus the trailing CRLF
bool RESP_Handler::ReadBytes(const size_t count, string& out) {
    while (this->read_buffer.size() < count + 2) {
        if (!this->FillBuffer()) {
            return false;
        }
    }
    if (this->read_buffer.compare(count, 2, "\r\n") != 0) {
        cerr << "[RESP] @ RESP_Handler::ReadBytes() : Malformed bulk string"
             << endl;
        return false;
    }

    out = this->read_buffer.substr(
        0,
        count
    );
    this->read_buffer.erase(
        0,
        count + 2
    );

    return true;
}
 
bool RESP_Handler::ReadReply(
    char& type,
    vector<op_string>& items,
    const int depth
) {
    string line;
    if (!this->ReadLine(line)) {
        return false;
    }
 
    if (line.empty() || depth > MAX_DEPTH) {
        cerr << "[RESP] @ RESP_Handler::ReadReply() : Malformed reply"
             << endl;
        return false;
    }
 
    type = line.front();
    const string body = line.substr(1);
    long long length = 0;
 
    switch (type) {
        case '+':
        case '-':
        case ':':
            items.emplace_back(body);
            return true;
 
        case '$': {
            if (!ParseLength(body, length) || length < -1 || length > MAX_BULK_LENGTH) {
                break;
            }
            if (length == -1) {
                items.emplace_back(std::nullopt);
                return true;
            }
            string value;
            if (!this->ReadBytes(static_cast<size_t>(length), value)) {
                return false;
            }
            items.emplace_back(std::move(value));
            return true;
        }
 
        case '*':
            if (!ParseLength(body, length) || length < -1 || length > MAX_ARRAY_LENGTH) {
                break;
            }
            if (length == -1) {
                items.emplace_back(std::nullopt);
                return true;
            }
            for (long long i = 0; i < length; ++i) {
                char element_type;
                if (!this->ReadReply(element_type, items, depth + 1)) {
                    return false;
                }
            }
            return true;
        default: ;
    }
 
    cerr << "[RESP] @ RESP_Handler::ReadReply() : Malformed reply"
         << endl;
    return false;
}
 
optional<vector<optional<string>>> RESP_Handler::Execute(
    const vector<string>& args,
          char& type
) {
    if (!this->IsConnected()) {
        cerr << "[RESP] @ RESP_Handler::Execute() : Not connected to server"
             << endl;
        return std::nullopt;
    }
    if (args.empty()) {
        cerr << "[RESP] @ RESP_Handler::Execute() : Empty command"
             << endl;
        return std::nullopt;
    }
 
    // Array of bulk strings, safe for binary data
    string request = "*" + std::to_string(args.size()) + "\r\n";
    for (const string& arg : args) {
        request += "$" + std::to_string(arg.size()) + "\r\n" + arg + "\r\n";
    }
 
    vector<optional<string>> items;
    if (!this->SendAll(request) || !this->ReadReply(type, items)) {
        // The stream can no longer be trusted
        this->Disconnect();
        return std::nullopt;
    }
 
    if (type == '-') {
        cerr << "[RESP] @ RESP_Handler::Execute() : Server error : " << items.front().value_or("")
             << endl;
        return std::nullopt;
    }
    return items;
}
 
optional<vector<optional<string>>> RESP_Handler::Command(const vector<string>& args) {
    char type = 0;
    return this->Execute(
        args,
        type
    );
}
 
op_LL RESP_Handler::ExecuteInteger(
    const vector<string>& args,
    const string& caller
) {
    char type = 0;

    auto items = this->Execute(
        args,
        type
    );

    long long number = 0;
    if (!items || type != ':' || !ParseLength(*items->front(), number)) {
        cerr << "[RESP] @ RESP_Handler::" << caller << "() : Command failed"
             << endl;
        return std::nullopt;
    }
    return number;
}
 
optional<string> RESP_Handler::ExecuteString(
    const vector<string>& args,
    const string& caller
) {
    char type = 0;

    auto items = this->Execute(
        args,
        type
    );

    if (!items || type != '$') {
        cerr << "[RESP] @ RESP_Handler::" << caller << "() : Command failed"
             << endl;
        return std::nullopt;
    }
    return items->front();
}
 
optional<vector<string>> RESP_Handler::ExecuteList(
    const vector<string>& args,
    const string& caller
) {
    char type = 0;

    const auto items = this->Execute(
        args,
        type
    );

    if (!items || type != '*') {
        cerr << "[RESP] @ RESP_Handler::" << caller << "() : Command failed"
             << endl;
        return std::nullopt;
    }
 
    vector<string> values;
    values.reserve(items->size());
    for (const optional<string>& item : *items) {
        if (!item) {
            cerr << "[RESP] @ RESP_Handler::" << caller << "() : Unexpected null in reply"
                 << endl;
            return std::nullopt;
        }
        values.push_back(*item);
    }
    return values;
}
 
bool RESP_Handler::ExpectOk(
    const vector<string>& args,
    const string& caller
) {
    char type = 0;

    const auto items = this->Execute(
        args,
        type
    );

    if (!items || type != '+' || items->front() != "OK") {
        cerr << "[RESP] @ RESP_Handler::" << caller << "() : Command failed"
             << endl;
        return false;
    }
    return true;
}
 
bool RESP_Handler::Auth() {
    if (this->pass_.empty()) {
        cerr << "[RESP] @ RESP_Handler::Auth() : No password set"
             << endl;
        return false;
    }
 
    vector<string> args { "AUTH" };
    if (!this->user_.empty()) {
        args.push_back(this->user_);
    }
    args.push_back(this->pass_);
 
    return this->ExpectOk(
        args,
        "Auth"
    );
}
 
bool RESP_Handler::Auth(const string& user, const string& pass) {
    const string old_user = this->user_;
    const string old_pass = this->pass_;

    this->user_ = user;
    this->pass_ = pass;
    if (!this->Auth()) {
        this->user_ = old_user;
        this->pass_ = old_pass;
        return false;
    }
    return true;
}

bool RESP_Handler::Select(const string& db) {
    if (!this->ExpectOk({ "SELECT", db }, "Select")) {
        return false;
    }
    this->db_ = db;
    return true;
}
 
bool RESP_Handler::Ping() {
    char type = 0;

    const auto items = this->Execute(
        { "PING" },
        type
    );

    return 
        items &&
        type == '+' &&
        items->front() == "PONG";
}
 
bool RESP_Handler::Set(const string& key, const string& value) {
    return this->ExpectOk(
        { "SET", key, value },
        "Set"
    );
}
 
optional<string> RESP_Handler::Get(const string& key) {
    return this->ExecuteString(
        { "GET", key },
        "Get"
    );
}
 
bool RESP_Handler::Del(const string& key) {
    return this->ExecuteInteger(
        { "DEL", key },
        "Del"
    ).value_or(0) > 0;
}
 
// True on success, whether the field is new or overwritten
bool RESP_Handler::HSet(
    const string& key,
    const string& field,
    const string& value
) {
    return this->ExecuteInteger(
        { "HSET", key, field, value },
        "HSet"
    ).has_value();
}
 
bool RESP_Handler::HSet(
    const string& key,
    const unordered_map<string, string>& fields
) {
    vector<string> args { "HSET", key };
    for (const auto& [field, value] : fields) {
        args.push_back(field);
        args.push_back(value);
    }
    return this->ExecuteInteger(
        args,
        "HSet"
    ).has_value();
}
 
optional<string> RESP_Handler::HGet(
    const string& key,
    const string& field
) {
    return this->ExecuteString(
        { "HGET", key, field },
        "HGet"
    );
}
 
optional<unordered_map<string, string>> RESP_Handler::HGetAll(const string& key) {
    auto values = this->ExecuteList(
        { "HGETALL", key },
        "HGetAll"
    );

    if (!values || values->size() % 2 != 0) {
        return std::nullopt;
    }
 
    unordered_map<string, string> fields;
    for (size_t i = 0; i < values->size(); i += 2) {
        fields.emplace(
            (*values)[i],
            (*values)[i + 1]
        );
    }
    return fields;
}
 
bool RESP_Handler::HDel(const string& key, const string& field) {
    return this->ExecuteInteger(
        { "HDEL", key, field },
        "HDel"
    ).value_or(0) > 0;
}
 
op_LL RESP_Handler::LPush(
    const string& key,
    const vector<string>& values
) {
    return this->ExecuteInteger(
        WithArgs(
            { "LPUSH", key },
            values
        ),
        "LPush"
    );
}
 
op_LL RESP_Handler::RPush(
    const string& key,
    const vector<string>& values
) {
    return this->ExecuteInteger(
        WithArgs(
            { "RPUSH", key },
            values
        ),
        "RPush"
    );
}
 
optional<string> RESP_Handler::LPop(const string& key) {
    return this->ExecuteString(
        { "LPOP", key },
        "LPop"
    );
}
 
optional<string> RESP_Handler::RPop(const string& key) {
    return this->ExecuteString(
        { "RPOP", key },
        "RPop"
    );
}
 
optional<vector<string>> RESP_Handler::LRange(
    const string& key,
          long long start,
          long long stop
) {
    return this->ExecuteList(
        { "LRANGE", key, std::to_string(start), std::to_string(stop) },
        "LRange"
    );
}
 
op_LL RESP_Handler::SAdd(
    const string& key,
    const vector<string>& members
) {
    return this->ExecuteInteger(
        WithArgs(
            { "SADD", key },
            members
        ),
        "SAdd"
    );
}
 
bool RESP_Handler::SRem(const string& key, const string& member) {
    return this->ExecuteInteger(
        { "SREM", key, member },
        "SRem"
    ).value_or(0) > 0;
}
 
optional<bool> RESP_Handler::SIsMember(
    const string& key,
    const string& member
) {
    auto found = this->ExecuteInteger(
        { "SISMEMBER", key, member },
        "SIsMember"
    );

    if (!found) {
        return std::nullopt;
    }
    return *found == 1;
}
 
optional<unordered_set<string>> RESP_Handler::SMembers(const string& key) {
    auto values = this->ExecuteList(
        { "SMEMBERS", key },
        "SMembers"
    );

    if (!values) {
        return std::nullopt;
    }
    return unordered_set<string>(
        values->begin(),
        values->end()
    );
}
 
// True on success, whether the member is new or rescored
bool RESP_Handler::ZAdd(
    const string& key,
    const string& member,
          double score
) {
    return this->ExecuteInteger(
        { "ZADD", key, FormatScore(score), member },
        "ZAdd"
    ).has_value();
}
 
bool RESP_Handler::ZRem(const string& key, const string& member) {
    return this->ExecuteInteger(
        { "ZREM", key, member },
        "ZRem"
    ).value_or(0) > 0;
}
 
optional<double> RESP_Handler::ZScore(
    const string& key,
    const string& member
) {
    auto text = this->ExecuteString(
        { "ZSCORE", key, member },
        "ZScore"
    );

    double score = 0;
    if (!text || !ParseScore(*text, score)) {
        return std::nullopt;
    }
    return score;
}
 
optional<vector<string>> RESP_Handler::ZRange(
    const string& key,
          long long start,
          long long stop
) {
    return this->ExecuteList(
        { "ZRANGE", key, std::to_string(start), std::to_string(stop) },
        "ZRange"
    );
}
 
optional<vector<pair<string, double>>> RESP_Handler::ZRangeWithScores(
    const string& key,
          long long start,
          long long stop
) {
    auto values = this->ExecuteList(
        { "ZRANGE", key, std::to_string(start), std::to_string(stop), "WITHSCORES" },
        "ZRangeWithScores"
    );

    if (!values || values->size() % 2 != 0) {
        return std::nullopt;
    }
 
    vector<pair<string, double>> members;
    for (size_t i = 0; i < values->size(); i += 2) {
        double score = 0;
        if (!ParseScore((*values)[i + 1], score)) {
            cerr << "[RESP] @ RESP_Handler::ZRangeWithScores() : Malformed score"
                 << endl;
            return std::nullopt;
        }
        members.emplace_back(
            (*values)[i],
            score
        );
    }
    return members;
}