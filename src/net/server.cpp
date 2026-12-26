#include <csignal>
#include <iostream>

#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "net/server.hpp"

constexpr auto BUFFER_SIZE = 65536;

using std::endl;
using std::cout;
using std::cerr;

static std::atomic<Server*> global_server_ptr = nullptr;

// Ctrl+C graceful shutdown handler
static void handle_sigint(int) {
    if (Server* server = global_server_ptr.load()) {
        server->stop();
    }
}

// Constructor
Server::Server(const uint16_t port, const size_t thread_count)
    : pool_(thread_count)
{
    this->port_      = port;
    this->running_   = false;
    this->server_fd_ = -1;

    global_server_ptr.store(this);

    server_fd_ = socket(
        AF_INET, 
        SOCK_STREAM, 
        0
    );
    if (server_fd_ < 0) {
        cerr << "\n[SERVER] : socket() failed\n";
        return;
    }

    constexpr int enable = 1;
    if (
        setsockopt(
            server_fd_,
            SOL_SOCKET, 
            SO_REUSEADDR, 
            &enable, 
            sizeof(enable)
        ) < 0
    ) {
        cerr << "\n[SERVER] : setsockopt() failed\n";
        close(server_fd_);
        return;
    }

    server_addr_.sin_family      = AF_INET;
    server_addr_.sin_addr.s_addr = INADDR_ANY;
    server_addr_.sin_port        = htons(this->port_);

    if (
        bind(
            server_fd_,
            reinterpret_cast<struct sockaddr *>(&server_addr_),
            sizeof(server_addr_)
        ) < 0
    ) {
        cerr << "\n[SERVER] : bind() failed\n";
        close(server_fd_);
        return;
    }
}

// Start server
bool Server::start() {
    if (server_fd_ < 0) {
        cerr << "[SERVER] : start() -> Cannot start — invalid FD\n";
        return false;
    }

    if (listen(server_fd_, 128) < 0) {
        cerr << "[SERVER] : listen() failed\n";
        return false;
    }

    cout << "[SERVER] : Listening on port " << this->port_ << endl;

    signal(SIGINT, handle_sigint);

    running_ = true;
    accept_loop();

    return true;
}

// Stop server
void Server::stop() {
    running_ = false;
    close(server_fd_);
    cout << "\n[SERVER] : Shutdown complete.\n";
}

// Accept loop
void Server::accept_loop() {
    while (running_) {
        sockaddr_in client_addr{};
        socklen_t len = sizeof(client_addr);

        int client_fd = accept(
            server_fd_,
            reinterpret_cast<sockaddr *>(&client_addr),
            &len
        );

        if (client_fd < 0) {
            if (running_)
                cerr << "[SERVER] accept() failed\n";
            continue;
        }

        char c_addr[INET_ADDRSTRLEN];
        inet_ntop(
            AF_INET, 
            &(client_addr.sin_addr), 
            c_addr,
            INET_ADDRSTRLEN
        );
        cout << "\n[SERVER] : Connection accepted : " << c_addr << endl;

        // Package handle_client function, client_fd and push to thread pool queue
        pool_.enqueue(
            [this, client_fd] () {
                this->handle_client(client_fd);
            }
        );
    }
}

// Handle one client request
void Server::handle_client(int client_fd) const {
    struct timeval timeout{};
    timeout.tv_sec  = 5;
    timeout.tv_usec = 0;

    if (
        setsockopt(
            client_fd,
            SOL_SOCKET,
            SO_RCVTIMEO,
            &timeout,
            sizeof(timeout)
        ) < 0
    ) {
        cerr << "\n[SERVER] @ handle_client() : setsockopt() failed\n";
        close(client_fd);
        return;
    }

    try {
        char buffer[BUFFER_SIZE];
        ssize_t bytes = recv(client_fd, buffer, sizeof(buffer), 0);
        if (bytes <= 0) {
            if (bytes < 0)
                cerr << "[SERVER] @handle_client() : Client timed out or read error.\n";
            close(client_fd);
            return;
        }

        string raw(buffer, static_cast<size_t>(bytes));

        http_request req;
        req.parse(raw);

        http_response res;

        router_.handle(req, res);

        string out = res.toString();
        send(client_fd, out.c_str(), out.size(), 0);
    } catch (...) {
        cerr << "[SERVER] @handle_client() : Unhandled exception.\n";
    }

    close(client_fd);
}
