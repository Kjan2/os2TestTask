#pragma once

#include "system_monitor/sampler.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>

namespace monitor {

class HttpServer {
public:
    HttpServer(Sampler& sampler, std::filesystem::path static_root, std::uint16_t port);
    ~HttpServer();

    HttpServer(const HttpServer&) = delete;
    HttpServer& operator=(const HttpServer&) = delete;

    void run();
    void stop();

private:
    void handle_client(int client_fd);
    void send_http_response(int client_fd, int status, const std::string& content_type, const std::string& body);

    Sampler& sampler_;
    std::filesystem::path static_root_;
    std::uint16_t port_;
    std::atomic<bool> running_{false};
    int server_fd_ = -1;
};

} // namespace monitor
