#pragma once

#include <atomic>

#include <arpa/inet.h>

#include "router.hpp"
#include "thread/thread_pool.hpp"

using std::atomic;

class Server {
    private:
        uint16_t     port_;
        int          server_fd_;
        sockaddr_in  server_addr_{};
        Router       router_;
        atomic<bool> running_;
        Thread_Pool  pool_;

        void accept_loop();
        void handle_client(int client_fd) const;
        
    public:
        explicit Server(
            uint16_t port         = 5001,
            size_t   thread_count = 4
        );

        bool start(); // Start server
        void stop();  // Stop gracefully
        
        Router& get_router() { return this->router_; }
};