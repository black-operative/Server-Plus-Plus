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
        string host;
        string port;
        string user;
        string pass;
        string db;
 
        int client_fd = -1;
        string read_buffer;
 
        bool Connect();
        void Disconnect();
 
        bool SendAll   (const string& data);
        bool FillBuffer();
        bool ReadLine  (string& line);
        bool ReadBytes (size_t count, string& out);
        bool ReadReply (char& type, vector<op_string>& items, int depth = 0);
 
        op_vector<op_string> Execute       (const vector<string>& args, char& type);
        op_LL                ExecuteInteger(const vector<string>& args, const string& caller);
        op_string            ExecuteString (const vector<string>& args, const string& caller);
        op_vector<string>    ExecuteList   (const vector<string>& args, const string& caller);
 
        bool ExpectOk(const vector<string>& args, const string& caller);
 
    public:
        RESP_Handler(
            string host = "localhost",
            string port = "6379",
            string user = "",
            string pass = "",
            string db   = ""
        );
        ~RESP_Handler();
 
        RESP_Handler           (const RESP_Handler&) = delete;
        RESP_Handler& operator=(const RESP_Handler&) = delete;
 
        bool IsConnected() const;
 
        op_vector<op_string> Command(const vector<string>& args);
 
        bool Auth();
        bool Auth(const string& user, const string& pass);
        bool Select(const string& db);
        bool Ping();
 
        bool      Set(const string& key, const string& value);
        op_string Get(const string& key);
        bool      Del(const string& key);
 
        bool                                    HSet   (const string& key, const string& field, const string& value);
        bool                                    HSet   (const string& key, const unordered_map<string, string>& fields);
        op_string                               HGet   (const string& key, const string& field);
        optional<unordered_map<string, string>> HGetAll(const string& key);
        bool                                    HDel   (const string& key, const string& field);
 
        op_LL             LPush (const string& key, const vector<string>& values);
        op_LL             RPush (const string& key, const vector<string>& values);
        op_string         LPop  (const string& key);
        op_string         RPop  (const string& key);
        op_vector<string> LRange(const string& key, long long start = 0, long long stop = -1);
 
        op_LL                           SAdd     (const string& key, const vector<string>& members);
        bool                            SRem     (const string& key, const string& member);
        optional<bool>                  SIsMember(const string& key, const string& member);
        optional<unordered_set<string>> SMembers (const string& key);
 
        bool                            ZAdd(const string& key, const string& member, double score);
        bool                            ZRem(const string& key, const string& member);
        optional<double>                ZScore(const string& key, const string& member);
        op_vector<string>               ZRange(const string& key, long long start = 0, long long stop = -1);
        op_vector<pair<string, double>> ZRangeWithScores(const string& key, long long start = 0, long long stop = -1);
};