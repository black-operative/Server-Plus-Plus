#pragma once

#include <string>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using std::pair;
using std::string;
using std::optional;
using std::vector;
using std::unordered_map;
using std::unordered_set;

template<typename T>
using op_vector = optional<vector<T>>;
using op_string = optional<string>;
using op_LL     = optional<long long>;  

constexpr long long MAX_BULK_LENGTH  = 512LL * 1024 * 1024;
constexpr long long MAX_ARRAY_LENGTH = 1024 * 1024;
constexpr size_t    MAX_LINE_LENGTH  = 64 * 1024;
constexpr int       MAX_DEPTH        = 32;

class RESP_Handler {
    private:
        string host_;
        string port_;
        string user_;
        string pass_;
        string db_;

        int client_fd = -1;
        string read_buffer;

        [[nodiscard]] bool Connect();
        void Disconnect();

        [[nodiscard]] bool SendAll   (const string& data) const;
        [[nodiscard]] bool FillBuffer();
        [[nodiscard]] bool ReadLine  (string& line);
        [[nodiscard]] bool ReadBytes (size_t count, string& out);
        [[nodiscard]] bool ReadReply (char& type, vector<op_string>& items, int depth = 0);

        [[nodiscard]] op_vector<op_string> Execute       (const vector<string>& args, char& type);
        [[nodiscard]] op_LL                ExecuteInteger(const vector<string>& args, const string& caller);
        [[nodiscard]] op_string            ExecuteString (const vector<string>& args, const string& caller);
        [[nodiscard]] op_vector<string>    ExecuteList   (const vector<string>& args, const string& caller);

        [[nodiscard]] bool ExpectOk(const vector<string>& args, const string& caller);

    public:
        explicit RESP_Handler(
            string host = "localhost",
            string port = "6379",
            string user = "",
            string pass = "",
            string db   = ""
        );
        ~RESP_Handler();

        RESP_Handler           (const RESP_Handler&) = delete;
        RESP_Handler& operator=(const RESP_Handler&) = delete;

        [[nodiscard]] bool IsConnected() const;

        [[nodiscard]] op_vector<op_string> Command(const vector<string>& args);

        [[nodiscard]] bool Auth();
        [[nodiscard]] bool Auth(const string& user, const string& pass);
        [[nodiscard]] bool Select(const string& db);
        [[nodiscard]] bool Ping();

        [[nodiscard]] bool      Set(const string& key, const string& value);
        [[nodiscard]] op_string Get(const string& key);
        [[nodiscard]] bool      Del(const string& key);

        [[nodiscard]] bool                                    HSet   (const string& key, const string& field, const string& value);
        [[nodiscard]] bool                                    HSet   (const string& key, const unordered_map<string, string>& fields);
        [[nodiscard]] op_string                               HGet   (const string& key, const string& field);
        [[nodiscard]] optional<unordered_map<string, string>> HGetAll(const string& key);
        [[nodiscard]] bool                                    HDel   (const string& key, const string& field);

        [[nodiscard]] op_LL             LPush (const string& key, const vector<string>& values);
        [[nodiscard]] op_LL             RPush (const string& key, const vector<string>& values);
        [[nodiscard]] op_string         LPop  (const string& key);
        [[nodiscard]] op_string         RPop  (const string& key);
        [[nodiscard]] op_vector<string> LRange(const string& key, long long start = 0, long long stop = -1);

        [[nodiscard]] op_LL                           SAdd     (const string& key, const vector<string>& members);
        [[nodiscard]] bool                            SRem     (const string& key, const string& member);
        [[nodiscard]] optional<bool>                  SIsMember(const string& key, const string& member);
        [[nodiscard]] optional<unordered_set<string>> SMembers (const string& key);

        [[nodiscard]] bool                            ZAdd(const string& key, const string& member, double score);
        [[nodiscard]] bool                            ZRem(const string& key, const string& member);
        [[nodiscard]] optional<double>                ZScore(const string& key, const string& member);
        [[nodiscard]] op_vector<string>               ZRange(const string& key, long long start = 0, long long stop = -1);
        [[nodiscard]] op_vector<pair<string, double>> ZRangeWithScores(const string& key, long long start = 0, long long stop = -1);
};