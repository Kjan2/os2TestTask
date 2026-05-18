#include "system_monitor/http_server.hpp"

#include <cstdlib>
#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
    std::uint16_t port = 8080;
    std::filesystem::path static_root = "frontend/dist";

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--port" && i + 1 < argc) {
            port = static_cast<std::uint16_t>(std::stoi(argv[++i]));
        } else if (arg == "--static-root" && i + 1 < argc) {
            static_root = argv[++i];
        } else if (arg == "--help") {
            std::cout << "Usage: resource-monitor-server [--port 8080] [--static-root frontend/dist]\n";
            return 0;
        }
    }

    try {
        monitor::Sampler sampler;
        monitor::HttpServer server(sampler, static_root, port);
        server.run();
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}
