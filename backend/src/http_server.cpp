#include "system_monitor/http_server.hpp"

#include "system_monitor/json.hpp"

#include <array>
#include <fstream>
#include <iostream>
#include <netinet/in.h>
#include <sstream>
#include <stdexcept>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace monitor {
namespace {

std::string read_request(int fd) {
    std::string request;
    std::array<char, 4096> buffer{};
    while (request.find("\r\n\r\n") == std::string::npos) {
        const auto bytes = recv(fd, buffer.data(), buffer.size(), 0);
        if (bytes <= 0) {
            break;
        }
        request.append(buffer.data(), static_cast<std::size_t>(bytes));
        if (request.size() > 16384) {
            break;
        }
    }
    return request;
}

std::string request_path(const std::string& request) {
    std::istringstream input(request);
    std::string method;
    std::string path;
    input >> method >> path;
    const auto query = path.find('?');
    if (query != std::string::npos) {
        path.resize(query);
    }
    return path.empty() ? "/" : path;
}

std::string mime_type(const std::filesystem::path& path) {
    const auto ext = path.extension().string();
    if (ext == ".html") {
        return "text/html; charset=utf-8";
    }
    if (ext == ".css") {
        return "text/css; charset=utf-8";
    }
    if (ext == ".js") {
        return "application/javascript; charset=utf-8";
    }
    if (ext == ".svg") {
        return "image/svg+xml";
    }
    return "application/octet-stream";
}

std::string read_file_or_empty(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return {};
    }
    std::ostringstream output;
    output << file.rdbuf();
    return output.str();
}

bool send_all(int fd, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        const auto bytes = send(fd, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
        if (bytes <= 0) {
            return false;
        }
        sent += static_cast<std::size_t>(bytes);
    }
    return true;
}

} // namespace

HttpServer::HttpServer(Sampler& sampler, std::filesystem::path static_root, std::uint16_t port)
    : sampler_(sampler), static_root_(std::move(static_root)), port_(port) {}

HttpServer::~HttpServer() {
    stop();
}

void HttpServer::run() {
    server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd_ < 0) {
        throw std::runtime_error("failed to create socket");
    }

    int opt = 1;
    setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port_);

    if (bind(server_fd_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        throw std::runtime_error("failed to bind 127.0.0.1:" + std::to_string(port_));
    }
    if (listen(server_fd_, 32) < 0) {
        throw std::runtime_error("failed to listen");
    }

    running_ = true;
    std::cout << "resource monitor listening on http://127.0.0.1:" << port_ << "\n";
    while (running_) {
        const int client_fd = accept(server_fd_, nullptr, nullptr);
        if (client_fd < 0) {
            if (running_) {
                std::cerr << "accept failed\n";
            }
            continue;
        }
        std::thread(&HttpServer::handle_client, this, client_fd).detach();
    }
}

void HttpServer::stop() {
    running_ = false;
    if (server_fd_ >= 0) {
        close(server_fd_);
        server_fd_ = -1;
    }
}

void HttpServer::handle_client(int client_fd) {
    const auto request = read_request(client_fd);
    if (request.empty()) {
        close(client_fd);
        return;
    }

    try {
        const auto path = request_path(request);
        if (path == "/api/snapshot") {
            send_http_response(client_fd, 200, "application/json; charset=utf-8", snapshot_to_json(sampler_.sample()));
            close(client_fd);
            return;
        }

        auto file_path = static_root_ / (path == "/" ? "index.html" : path.substr(1));
        file_path = std::filesystem::weakly_canonical(file_path);
        const auto root = std::filesystem::weakly_canonical(static_root_);
        if (file_path.string().find(root.string()) != 0) {
            send_http_response(client_fd, 403, "text/plain; charset=utf-8", "Forbidden\n");
            close(client_fd);
            return;
        }

        const auto body = read_file_or_empty(file_path);
        if (body.empty()) {
            send_http_response(client_fd, 404, "text/plain; charset=utf-8", "Not found\n");
        } else {
            send_http_response(client_fd, 200, mime_type(file_path), body);
        }
    } catch (const std::exception& ex) {
        send_http_response(client_fd, 500, "text/plain; charset=utf-8", std::string("Internal error: ") + ex.what() + "\n");
    }
    close(client_fd);
}

void HttpServer::send_http_response(int client_fd, int status, const std::string& content_type, const std::string& body) {
    const char* message = status == 200 ? "OK" : status == 400 ? "Bad Request" : status == 403 ? "Forbidden" : status == 404 ? "Not Found" : "Internal Server Error";
    std::ostringstream response;
    response << "HTTP/1.1 " << status << " " << message << "\r\n";
    response << "Content-Type: " << content_type << "\r\n";
    response << "Content-Length: " << body.size() << "\r\n";
    response << "Connection: close\r\n\r\n";
    response << body;
    send_all(client_fd, response.str());
}

} // namespace monitor
