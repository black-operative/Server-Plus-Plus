# Server++

[![C++20](https://img.shields.io/badge/C%2B%2B-20-brightgreen.svg)](https://isocpp.org/)
[![CMake](https://img.shields.io/badge/CMake-3.15%2B-blue.svg)](https://cmake.org/)
[![License](https://img.shields.io/badge/License-MITNC--1.1-red.svg)](./LICENSE)
[![Build](https://img.shields.io/badge/build-local-lightgrey.svg)](#)

```plaintext
=================================================================================
                    _____                                      
                   / ____|                           _     _   
                  | (___   ___ _ ____   _____ _ __ _| |_ _| |_ 
                   \___ \ / _ \ '__\ \ / / _ \ '__|_   _|_   _|                  
                   ____) |  __/ |   \ V /  __/ |    |_|   |_|  
                  |_____/ \___|_|    \_/ \___|_|               
  
=================================================================================
```

Server++ — A Minimal, demo-ready HTTP server framework written in modern C++ (C++20). Provides routing, middleware support, a small `.env` config reader, and a built-in Valkey / Redis client. Great for demos showing a C++ REST backend without heavy dependencies.

---

## Quick facts

- Language: **C++20**
- Build: **CMake**
- Focus: Learning / Demo / Small local services
- License: **MITNC-1.1**

---

## Features

- Lightweight router with parameterized routes and wildcard support
  - `GET`, `POST`, `PUT`, `PATCH`, `DELETE`, `OPTIONS`
  - Path params (e.g. `/users/:id`) and simple wildcard (`/static/*`)
- Middleware support (pre-route hooks that can short-circuit)
- Simple `http_request` / `http_response` types
- Concurrent multi-threaded TCP server using a C++20 `std::jthread` pool (configurable worker count)
- `.env` value reader (`getValue`) for small config
- Dependency-free RESP client (`RESP_Handler`) for [Valkey](https://valkey.io/) / [Redis](https://redis.io/), for caching and shared state
  - Strings, hashes, lists, sets and sorted sets, plus any other command via `Command`
  - `AUTH` and database selection on connect
- Small surface area — easy to wire into DAOs and business logic

---

## Badges & Quick Links

- C++20, CMake build
- Local build tested on Linux/macOS/Windows (WSL)
- Example endpoints included in `src/main.cpp`

---

## Files of interest

- `include/net/server.hpp` + `src/net/server.cpp` — TCP server + accept loop
- `include/thread/thread_pool.hpp` + `src/thread/thread_pool.cpp` - C++20 jthread worker pool for concurrent client handling
- `include/net/router.hpp` + `src/net/router.cpp` — router + middleware
- `include/net/route.hpp` + `src/net/route.cpp` — route matching & params
- `include/net/http_types.hpp` + `src/net/http_types.cpp` — request/response
- `include/util/dot_env.hpp` + `src/util/dot_env.cpp` — `.env` reader
- `include/net/resp.hpp` + `src/net/resp.cpp` — RESP client for Valkey / Redis
- `src/main.cpp` — minimal demo wiring

---

## Quick start

### Create `.env` in project root

```ini
# .env
# Creating this .env file is optional to configure the Server itself as the values listed below are default for the server
# .env is encourage for DB and other configs
PORT=4001
THREADS=4

# Optional Valkey / Redis credentials, leave them out if your server has no auth
VALKEY_USER=<USERNAME>
VALKEY_PASS=<PASSWORD>
```

`.env.example` lists the same keys. If you copy it, replace or delete every `<...>` placeholder.

The demo in `src/main.cpp` also tries a Valkey / Redis server on `localhost:6379`. The server is optional: without one, the connection errors are logged and the HTTP server still starts.

### Build

```bash
mkdir -p build
cmake -S . -B build
cmake --build build --target Server++
```

### Run

```bash
./build/Server++
```

### Try with curl

```bash
curl http://localhost:4001/
```

## Example usage (copy/paste)

`Note:` Example uses nlohmann/json
for convenience. Add it to your project via `find_package(nlohmann_json REQUIRED)` or a single-header copy.

```cpp
#include <iostream>

#include "net/server.hpp"
#include "util/dot_env.hpp"
#include "util/json.hpp"        // <- This can be copy pasted from neils nlohmann's json repository's single_include directory

using json = nlohmann::json;

int main() {
    // Read port from .env or use 4001
    int port    = 4001;
    int threads = 4;

    try {
        auto p = getValue("PORT");
        auto t = getValue("THREADS");
        if (!p.empty()) port    = stoi(p);
        if (!t.empty()) threads = stoi(t);
    } catch (const std::exception& e) {
        cerr << "[SERVER] : Bad config: " << e.what() << "\n";
        return 1;
    }
                
    Server server(port, threads);
    auto& r = server.get_router();

    // Logging middleware
    r.use(
        [] (
            const http_request& req, 
            http_response& res
        ) -> bool {
            std::cout << req.method << " " << req.path << std::endl;
            return true; 
        }
    );

    // Simple GET
    r.GET(
        "/", 
        [] (
            const http_request& req, 
            http_response& res, 
            const route_parameters& params
        ) {
            res.version = "HTTP/1.1";
            res.status_code = 200;
            res.status_txt  = "OK";
            
            res.body = "Hello from Server++";

            res.headers["Content-Type"] = "text/plain";
        }
    );

    // Echo JSON POST
    r.POST(
        "/api/data", 
        [] (
            const http_request& req, 
            http_response& res, 
            const route_parameters& params
        ) {
            json out;
            out["msg"] = "POST Received";

            try {
                out["req"] = json::parse(req.body);
            } catch (...) {
                out["req"] = nullptr;
                out["error"] = "Invalid JSON";
            }
            
            res.version = "HTTP/1.1";
            res.status_code = 201;
            res.status_txt  = "Created";
            
            res.body = out.dump(4);
            
            res.headers["Content-Type"] = "application/json";
        }
    );

    server.start();
    return 0;
}
```

## Valkey / Redis (RESP client)

`RESP_Handler` talks to a Valkey or Redis server over the RESP2 protocol using POSIX sockets, so no client library is needed. It is built as part of the `Server++` target.

### Connect and use

```cpp
#include <iostream>

#include "net/resp.hpp"
#include "util/dot_env.hpp"

int main() {
    RESP_Handler valkey(
        "localhost",
        "6379",
        getValue("VALKEY_USER"),
        getValue("VALKEY_PASS"),
        "0"
    );
    if (!valkey.Ping()) {
        return 1;
    }

    // Strings
    valkey.Set("greeting", "Hello from Server++ !");
    if (auto greeting = valkey.Get("greeting")) {
        std::cout << *greeting << std::endl;
    }

    // Hashes
    valkey.HSet(
        "user:42",
        {
            { "name", "Ada" },
            { "role", "admin" }
        }
    );
    if (auto user = valkey.HGetAll("user:42")) {
        for (const auto& [field, value] : *user) {
            std::cout << field << " = " << value << std::endl;
        }
    }

    // Lists
    valkey.RPush("jobs", { "build", "test" });
    auto job = valkey.LPop("jobs");

    // Sets
    valkey.SAdd("tags", { "cpp", "http" });
    if (valkey.SIsMember("tags", "cpp").value_or(false)) {
        std::cout << "Tagged with cpp" << std::endl;
    }

    // Sorted sets
    valkey.ZAdd("scores", "ada", 98.5);
    auto ranking = valkey.ZRangeWithScores("scores");

    // Anything without a helper, e.g. a key that expires in 60 seconds
    valkey.Command({ "SET", "session:abc", "42", "EX", "60" });

    return 0;
}
```

### Caching in a route handler

A `RESP_Handler` is **not thread-safe**, and route handlers run on multiple worker threads. Guard a shared handler with a mutex, or give each thread its own.

```cpp
#include <mutex>

#include "net/resp.hpp"
#include "net/server.hpp"
#include "util/dot_env.hpp"

int main() {
    RESP_Handler cache(
        "localhost",
        "6379",
        getValue("VALKEY_USER"),
        getValue("VALKEY_PASS")
    );
    std::mutex cache_mutex;

    Server server(4001, 4);
    auto& r = server.get_router();

    r.GET(
        "/users/:id",
        [&] (
            const http_request&,
            http_response& res,
            const route_parameters& params
        ) {
            const string key = "user:" + params.at("id") + ":profile";

            optional<string> body;
            {
                std::lock_guard<std::mutex> lock(cache_mutex);
                body = cache.Get(key);
            }

            if (!body) {
                // Cache miss: replace this with your database / DAO lookup
                body = "User " + params.at("id");

                std::lock_guard<std::mutex> lock(cache_mutex);
                cache.Command({ "SET", key, *body, "EX", "60" });
            }

            res.status_code = 200;
            res.status_txt  = "OK";
            res.body        = *body;

            res.headers["Content-Type"] = "text/plain";
        }
    );

    server.start();
    return 0;
}
```

### Connection behaviour

- The constructor connects, then runs `AUTH` if a password is given and `SELECT` if a db is given. It does not throw: check `IsConnected()` or `Ping()`.
- A rejected password or db closes the connection.
- A username without a password is ignored.
- There is **no automatic reconnect**. After a network or protocol error the handler stays disconnected, so create a new one. A server error reply (e.g. wrong key type) keeps the connection open.
- Calls block and have **no timeout**: an unresponsive server stalls the calling thread.
- No TLS support, so keep the server on localhost or a trusted network.
- Failures are logged to `stderr` with an `[RESP]` prefix.

## API Reference (essential)

### Server

- `Server::Server(int port, size_t thread_count = 4)` — initializes server and allocates worker threads
- `Server::start()` — start accept loop, blocking
- `Server::stop()` — stops server, closes socket
- `Server::get_router()` — reference to Router to register routes & middleware

### Router

- `GET(path, handler)`, `POST(path, handler)`, `PUT`, `PATCH`, `DELETE`
- `use(middleware)` — register middleware: bool(const http_request&, http_response&)
- `handle(req, res)` — internal : run middleware + matched route

### http_request

- `method`, `path`, `version`, `headers (map)`, `body`
- `parse(raw_request_string)` method provided

### http_response

- `version`, `status_code`, `status_txt`, `headers (map)`, `body`
- `toString()` to get full wire representation

### RESP_Handler

Methods returning `optional` give `nullopt` on failure. Single-value reads (`Get`, `HGet`, `LPop`, `RPop`, `ZScore`) also give `nullopt` when the key, field or member is missing. Collection reads give an empty container when there is no data.

#### Connection

- `RESP_Handler(host = "localhost", port = "6379", user = "", pass = "", db = "")` — connects on construction; an empty host or port falls back to `127.0.0.1:6379`
- `IsConnected()` — true while the socket is open
- `Ping()` — true if the server answers `PONG`
- `Auth()` — re-send the stored credentials
- `Auth(user, pass)` — switch credentials; the old ones are kept if rejected
- `Select(db)` — switch database, e.g. `Select("1")`

#### Keys & strings

- `Set(key, value)` — true on success
- `Get(key)` — `optional<string>`
- `Del(key)` — true only if a key was removed

#### Hashes

- `HSet(key, field, value)`, `HSet(key, fields)` — set one field or an `unordered_map` of fields; true on success, new or overwritten
- `HGet(key, field)` — `optional<string>`
- `HGetAll(key)` — `optional<unordered_map<string, string>>`
- `HDel(key, field)` — true only if a field was removed

#### Lists

- `LPush(key, values)`, `RPush(key, values)` — push to the head / tail; returns the new length
- `LPop(key)`, `RPop(key)` — `optional<string>`
- `LRange(key, start = 0, stop = -1)` — `optional<vector<string>>`, the whole list by default

#### Sets

- `SAdd(key, members)` — returns the number of new members
- `SRem(key, member)` — true only if the member was removed
- `SIsMember(key, member)` — `optional<bool>`
- `SMembers(key)` — `optional<unordered_set<string>>`

#### Sorted sets

- `ZAdd(key, member, score)` — true on success, new or rescored
- `ZRem(key, member)` — true only if the member was removed
- `ZScore(key, member)` — `optional<double>`
- `ZRange(key, start = 0, stop = -1)` — `optional<vector<string>>`, ascending by score
- `ZRangeWithScores(key, start = 0, stop = -1)` — `optional<vector<pair<string, double>>>`

#### Raw commands

- `Command(args)` — run any request/reply command, e.g. `Command({ "EXPIRE", "greeting", "60" })`; returns `optional<vector<optional<string>>>`
  - A single value or integer is one element, a null is a `nullopt` element, and nested arrays are flattened
  - Not for `SUBSCRIBE` / `MONITOR` style commands that stream replies

## Routes & Parameter Examples

| Route            | Example request        | params           |
| ---------------- | ---------------------- | ---------------- |
| `GET /users/:id` | `/users/42`            | `{ "id": "42" }` |
| `GET /static/*`  | `/static/css/main.css` | wildcard match   |
| `POST /api/data` | JSON body accepted     | none             |

## Architecture

![Architecture](assets/Architecture.svg)

## Request → Router → Handler flowchart

![Flowchart](assets/Flowchart.svg)

## License

MITNC see [LICENSE](LICENSE)
