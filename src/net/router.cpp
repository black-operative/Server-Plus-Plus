#include "../../include/net/router.hpp"

#include <iostream>
#include <exception>

using std::cerr;
using std::endl;
using std::exception;

Router::Router() {
    this->not_found_handler = [] (
        const http_request&,
              http_response& res,
        const route_parameters&
    ) {
        res.status_code = 404;
        res.status_txt  = "Not Found";
        res.body        = "404 - Route not found";
    };

    this->error_handler = [] (
        const http_request&,
              http_response& res,
        const route_parameters&
    ) {
        res.status_code = 500;
        res.status_txt  = "Internal Server Error";
        res.body        = "500 - Internal server error";
    };
}

string Router::path_to_regex(
    const string&   path,
    vector<string>& param_names
) {
    string pattern = "^";
    size_t i       = 0;

    while (i < path.length()) {
        if (path[i] == ':') {
            const size_t start = ++i;
            while (i < path.length() && path[i] != '/') i++;

            string param_name = path.substr(start, i - start);
            param_names.push_back(param_name);
            
            pattern += "([^/]+)";
        } else if (path[i] == '*') {
            pattern += ".*";
            i++;
        } else {
            if (string(".^$|()[]{}+?\\").find(path[i]) != string::npos) 
                pattern += '\\';

            pattern += path[i];
            i++;
        }
    }

    pattern += '$';
    return pattern;
}


void Router::GET(
    const string& path,
    const route_handler& handler
) {
    route(
        "GET", 
        path, 
        handler
    );
}

void Router::POST(
    const string& path, 
    const route_handler& handler
) {
    route(
        "POST", 
        path, 
        handler
    );
}

void Router::PUT(
    const string& path, 
    const route_handler& handler
) {
    route(
        "PUT", 
        path, 
        handler
    );
}

void Router::DELETE(
    const string& path, 
    const route_handler& handler
) {
    route(
        "DELETE", 
        path, 
        handler
    );
}

void Router::PATCH(
    const string& path,
    const route_handler& handler
) {
    route(
        "PATCH",
        path,
        handler
    );
}

void Router::OPTIONS(
    const string& path,
    const route_handler& handler
) {
    route(
        "OPTIONS",
        path,
        handler
    );
}

void Router::route(
    const string& method, 
    const string& path, 
    const route_handler& handler
) {
    routes.emplace_back(method, path, handler);
}

void Router::use(const middleware &m) {
    middlewares.push_back(m);
}

void Router::set_not_found(const route_handler& handler) {
    not_found_handler = handler;
}

void Router::set_error(const route_handler& handler) {
    error_handler = handler;
}

void Router::handle(const http_request& req, http_response& res) const {
    try {
        // Initialize response defaults
        res.version = "HTTP/1.1";
        res.headers["Content-Type"] = "text/plain";
        
        // Run middlewares
        for (auto& mw : this->middlewares) {
            if (!mw(req, res)) {
                return; // Middleware stopped the chain
            }
        }
        
        // Find matching route
        route_parameters params;
        for (const auto& route : this->routes) {
            if (
                route.match(
                    req.method, 
                    req.path, 
                    params
                )
            ) {
                route.handler_(req, res, params);
                return;
            }
        }
        
        // Auto OPTIONS introspection: no explicit handler matched
        if (req.method == "OPTIONS") {
            vector<string> allowed;
            for (const auto& r : routes) {
                if (route_parameters tmp; r.path_matches(req.path, tmp))
                    allowed.push_back(r.method_);
            }
            if (!allowed.empty()) {
                allowed.emplace_back("OPTIONS");
                sort(allowed.begin(), allowed.end());
                allowed.erase(
                    unique(
                        allowed.begin(), 
                        allowed.end()
                    ), 
                    allowed.end()
                );

                string allow_val;
                for (size_t i = 0; i < allowed.size(); ++i) {
                    if (i) allow_val += ", ";
                    allow_val += allowed[i];
                }
                res.status_code      = 200;
                res.status_txt       = "OK";
                res.headers["Allow"] = allow_val;
                res.body             = "";
                return;
            }
        }

        // No route matched
        not_found_handler(req, res, params);
        
    } catch (const exception& e) {
        cerr << "[ROUTER] @handle() : " << req.method << ' ' << req.path
             << " : " << e.what() << endl;

        const route_parameters empty_params;
        error_handler(
            req,
            res,
            empty_params
        );
    }
}
