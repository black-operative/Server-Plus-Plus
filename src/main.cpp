#include <iostream>
#include <string>

#include "net/resp.hpp"
#include "net/server.hpp"
#include "util/dot_env.hpp"

using std::stoi;
using std::cerr;

int main(int argc, char** argv) {
    int port    = 4001;
    int threads = 4;
    
    string valkey_user     = "";
    string valkey_password = ""; 

    try {
        auto p = getValue("PORT");
        auto t = getValue("THREADS");
        auto vu = getValue("VALKEY_USER");
        auto vp = getValue("VALKEY_PASS");
        
        if (!p.empty()) port             = stoi(p);
        if (!t.empty()) threads          = stoi(t);
        if (!vu.empty()) valkey_user     = vu;
        if (!vp.empty()) valkey_password = vp;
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
    if (valkey.Ping()) {
        valkey.Set(
            "greeting",
            "Hello from Server++ !"
        );

        auto greeting = valkey.Get("greeting");
        if (greeting) {
            std::cout << "[RESP] : greeting = " << *greeting
                      << std::endl;
        }
    }

    Server server(port, threads);

    auto& r = server.get_router();

    r.GET(
        "/",
        [] (
            const http_request& req,
                  http_response& res,
            const route_parameters&
        ) {
            res.status_code = 200;
            res.status_txt  = "OK";
            res.body        = "<h1>Hello from Server++ !</h1>";

            res.headers["Content-Type"] = "text/html";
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
            res.body        = "{\"msg\":\"hello\"}";
            res.headers["Content-Type"] = "application/json";
        }
    );

    server.start();

    return 0;
}
