// Small HTTP server for the Random Quote Generator. No external libraries.
#include "QuoteStore.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#ifdef _WIN32
  #include <winsock2.h>
#else
  #include <arpa/inet.h>
  #include <csignal>
  #include <sys/select.h>
  #include <sys/socket.h>
  #include <unistd.h>
  typedef int SOCKET;
  const int INVALID_SOCKET = -1;
  #define closesocket close
#endif

const int PORT = 8080;

std::string response(const std::string& status, const std::string& type, const std::string& body) {
    return "HTTP/1.1 " + status + "\r\nContent-Type: " + type + "; charset=utf-8" +
           "\r\nContent-Length: " + std::to_string(body.size()) +
           "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n" + body;
}

std::string jsonEscape(const std::string& s) {
    std::string out;
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
        else if (c < 32) {
            char buf[8];
            std::snprintf(buf, sizeof buf, "\\u%04x", c);
            out += buf;
        } else out += static_cast<char>(c);
    }
    return out;
}

std::string serveFile(const std::string& name, const std::string& type) {
    std::ifstream in("frontend/" + name, std::ios::binary);
    if (!in) return response("404 Not Found", "text/plain", "Run the app from the project folder.");
    std::ostringstream data;
    data << in.rdbuf();
    return response("200 OK", type, data.str());
}

std::string route(const std::string& method, const std::string& path, QuoteStore& store) {
    if (method != "GET") return response("404 Not Found", "text/plain", "Not found");
    if (path == "/") return serveFile("index.html", "text/html");
    if (path == "/style.css") return serveFile("style.css", "text/css");
    if (path == "/app.js") return serveFile("app.js", "application/javascript");
    const std::string api = "/api/quote";
    if (path.compare(0, api.size(), api) != 0 || store.empty())
        return response("404 Not Found", "text/plain", "No quotes found.");
    size_t pos = path.find("?last=");
    int last = pos == std::string::npos ? -1 : std::atoi(path.c_str() + pos + 6);
    int id = store.randomIndex(last);
    const Quote& q = store.get(id);
    return response("200 OK", "application/json", "{\"id\":" + std::to_string(id) +
        ",\"text\":\"" + jsonEscape(q.text) + "\",\"author\":\"" + jsonEscape(q.author) + "\"}");
}

// Returns true once the whole request has arrived, and fills `reply`.
bool handle(const std::string& req, QuoteStore& store, std::string& reply) {
    size_t end = req.find("\r\n\r\n");
    if (end == std::string::npos) return false;
    size_t length = 0, pos = req.find("Content-Length:");
    if (pos == std::string::npos) pos = req.find("content-length:");
    if (pos != std::string::npos && pos < end) length = std::strtoul(req.c_str() + pos + 15, nullptr, 10);
    if (req.size() < end + 4 + length) return false;
    std::istringstream first(req);
    std::string method, path;
    first >> method >> path;
    reply = route(method, path, store);
    return true;
}

int main() {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return 1;
#else
    std::signal(SIGPIPE, SIG_IGN);
#endif
    SOCKET server = socket(AF_INET, SOCK_STREAM, 0);
#ifndef _WIN32
    int yes = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
#endif
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(PORT);
    if (server == INVALID_SOCKET || bind(server, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 ||
        listen(server, 16) != 0) {
        std::cerr << "Cannot start: is port " << PORT << " already in use?\n";
        return 1;
    }
    QuoteStore store("data/quotes.txt");
    std::cout << "Open http://localhost:" << PORT << " in your browser. Press Ctrl+C to stop." << std::endl;

    std::map<SOCKET, std::string> clients;  // socket -> data received so far
    while (true) {
        fd_set ready;
        FD_ZERO(&ready);
        FD_SET(server, &ready);
        SOCKET highest = server;
        for (const auto& c : clients) {
            FD_SET(c.first, &ready);
            if (c.first > highest) highest = c.first;
        }
        if (select(static_cast<int>(highest) + 1, &ready, nullptr, nullptr, nullptr) <= 0) continue;
        for (auto it = clients.begin(); it != clients.end();) {
            if (!FD_ISSET(it->first, &ready)) { ++it; continue; }
            char buf[4096];
            int n = static_cast<int>(recv(it->first, buf, sizeof buf, 0));
            bool done = n <= 0;
            if (n > 0) {
                it->second.append(buf, n);
                std::string reply;
                if (handle(it->second, store, reply)) {
                    send(it->first, reply.data(), static_cast<int>(reply.size()), 0);
                    done = true;
                } else done = it->second.size() > 65536;
            }
            if (done) { closesocket(it->first); it = clients.erase(it); }
            else ++it;
        }
        if (FD_ISSET(server, &ready)) {
            SOCKET client = accept(server, nullptr, nullptr);
            if (client != INVALID_SOCKET) {
                if (clients.size() < 60) clients[client] = "";
                else closesocket(client);
            }
        }
    }
}
