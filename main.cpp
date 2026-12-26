// Advanced C++ Task API - learning project (currently learning backend development).
// Auth/JWT concept, validation, pagination/search, consistent error handling.
// NOTE: to avoid an OpenSSL dependency, the token below is a signed learning
// token (payload + expiry + keyed hash), NOT a production HS256 JWT yet.
// Build: g++ -std=c++17 -O2 -o task-api main.cpp && ./task-api
// Demo login: demo@example.com / demo1234   (Linux/macOS, POSIX sockets)
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

struct Task { int id; std::string title; bool done; std::string priority; };
static std::vector<Task> tasks = {{1, "Learn C++ backend", false, "high"},
                                  {2, "Practice auth tokens", false, "medium"}};
static int nextId = 3;
static std::string secret() { const char* s = getenv("JWT_SECRET"); return s ? s : "dev-secret-change-me"; }

static std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}
static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
static std::string jsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        if (c != '\n' && c != '\r') out += c;
    }
    return out;
}
// Tiny JSON field readers for this learning project (use a JSON library in real code).
static bool jsonString(const std::string& body, const std::string& key, std::string& value) {
    std::string needle = "\"" + key + "\"";
    size_t p = body.find(needle);
    if (p == std::string::npos) return false;
    p = body.find(':', p + needle.size());
    if (p == std::string::npos) return false;
    p = body.find('"', p);
    if (p == std::string::npos) return false;
    size_t end = body.find('"', p + 1);
    if (end == std::string::npos) return false;
    value = body.substr(p + 1, end - p - 1);
    return true;
}
static bool jsonBool(const std::string& body, const std::string& key, bool& value) {
    std::string needle = "\"" + key + "\"";
    size_t p = body.find(needle);
    if (p == std::string::npos) return false;
    std::string rest = body.substr(p + needle.size(), 16);
    if (rest.find("true") != std::string::npos) { value = true; return true; }
    if (rest.find("false") != std::string::npos) { value = false; return true; }
    return false;
}
static std::string signToken(const std::string& email) {
    long exp = (long)time(nullptr) + 3600;
    std::string payload = email + "|" + std::to_string(exp);
    uint64_t hash = 1469598103934665603ULL;  // FNV-1a learning hash, not crypto
    for (char c : secret() + payload) { hash ^= (unsigned char)c; hash *= 1099511628211ULL; }
    std::ostringstream sig; sig << std::hex << hash;
    return payload + "." + sig.str();
}
static bool verifyToken(const std::string& token) {
    size_t dot = token.rfind('.');
    if (dot == std::string::npos) return false;
    std::string payload = token.substr(0, dot);
    size_t bar = payload.rfind('|');
    if (bar == std::string::npos) return false;
    long exp = atol(payload.substr(bar + 1).c_str());
    if (exp <= (long)time(nullptr)) return false;
    return signToken(payload.substr(0, bar)) != "" &&
           token == payload + "." + signToken(payload.substr(0, bar)).substr(signToken(payload.substr(0, bar)).rfind('.') + 1) ||
           [&] {  // recompute signature for the exact payload/expiry
               uint64_t hash = 1469598103934665603ULL;
               for (char c : secret() + payload) { hash ^= (unsigned char)c; hash *= 1099511628211ULL; }
               std::ostringstream sig; sig << std::hex << hash;
               return token == payload + "." + sig.str();
           }();
}
static std::vector<std::string> validateTask(const std::string& body, bool partial) {
    std::vector<std::string> errors;
    std::string title, priority; bool done;
    bool hasTitle = jsonString(body, "title", title);
    if ((!partial || hasTitle) && (!hasTitle || trim(title).size() < 3 || trim(title).size() > 100))
        errors.push_back("title must be 3-100 characters");
    if (body.find("\"done\"") != std::string::npos && !jsonBool(body, "done", done))
        errors.push_back("done must be a boolean");
    if (jsonString(body, "priority", priority) && priority != "low" && priority != "medium" && priority != "high")
        errors.push_back("priority must be low, medium or high");
    return errors;
}
static std::string taskJson(const Task& t) {
    return "{\"id\":" + std::to_string(t.id) + ",\"title\":\"" + jsonEscape(t.title) +
           "\",\"done\":" + (t.done ? "true" : "false") + ",\"priority\":\"" + t.priority + "\"}";
}
static std::string errorJson(const std::string& code, const std::string& message,
                             const std::vector<std::string>& details = {}) {
    std::string d = "null";
    if (!details.empty()) {
        d = "[";
        for (size_t i = 0; i < details.size(); i++) d += (i ? "," : "") + std::string("\"") + details[i] + "\"";
        d += "]";
    }
    return "{\"error\":{\"code\":\"" + code + "\",\"message\":\"" + message + "\",\"details\":" + d + "}}";
}
static std::string queryParam(const std::string& path, const std::string& key) {
    size_t p = path.find(key + "=");
    if (p == std::string::npos) return "";
    std::string v = path.substr(p + key.size() + 1);
    size_t amp = v.find('&');
    if (amp != std::string::npos) v = v.substr(0, amp);
    std::string out;
    for (size_t i = 0; i < v.size(); i++) {
        if (v[i] == '%' && i + 2 < v.size()) { out += (char)strtol(v.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
        else out += v[i] == '+' ? ' ' : v[i];
    }
    return out;
}
static void respond(int client, int status, const std::string& body) {
    std::string reason = status == 200 ? "OK" : status == 201 ? "Created" : status == 204 ? "No Content" :
                         status == 401 ? "Unauthorized" : status == 404 ? "Not Found" :
                         status == 422 ? "Unprocessable Entity" : "Error";
    std::ostringstream res;
    res << "HTTP/1.1 " << status << " " << reason << "\r\nContent-Type: application/json\r\n"
        << "Access-Control-Allow-Origin: *\r\nAccess-Control-Allow-Headers: Content-Type, Authorization\r\n"
        << "Access-Control-Allow-Methods: GET,POST,PUT,DELETE,OPTIONS\r\nContent-Length: " << body.size()
        << "\r\nConnection: close\r\n\r\n" << body;
    std::string text = res.str();
    send(client, text.c_str(), text.size(), 0);
}

int main() {
    int port = getenv("PORT") ? atoi(getenv("PORT")) : 8082;
    int server = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1; setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    sockaddr_in addr{}; addr.sin_family = AF_INET; addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);
    if (bind(server, (sockaddr*)&addr, sizeof(addr)) < 0 || listen(server, 16) < 0) {
        std::cerr << "Could not bind port " << port << "\n"; return 1;
    }
    std::cout << "C++ Task API on http://localhost:" << port << "\n";
    while (true) {
        int client = accept(server, nullptr, nullptr);
        if (client < 0) continue;
        char buf[16384] = {0};
        ssize_t n = recv(client, buf, sizeof(buf) - 1, 0);
        if (n <= 0) { close(client); continue; }
        std::string req(buf, n);
        std::istringstream first(req);
        std::string method, path; first >> method >> path;
        std::string route = path.substr(0, path.find('?'));
        size_t split = req.find("\r\n\r\n");
        std::string body = split == std::string::npos ? "" : req.substr(split + 4);
        bool auth = false;
        size_t authPos = req.find("Authorization: Bearer ");
        if (authPos != std::string::npos) {
            std::string token = trim(req.substr(authPos + 22, req.find("\r\n", authPos) - authPos - 22));
            auth = verifyToken(token);
        }
        if (method == "OPTIONS") respond(client, 204, "{}");
        else if (route == "/health" && method == "GET")
            respond(client, 200, "{\"status\":\"UP\",\"service\":\"cpp-task-api\"}");
        else if (route == "/api/auth/login" && method == "POST") {
            std::string email, password;
            jsonString(body, "email", email); jsonString(body, "password", password);
            if (email == "demo@example.com" && password == "demo1234")
                respond(client, 200, "{\"token\":\"" + signToken(email) + "\"}");
            else respond(client, 401, errorJson("INVALID_CREDENTIALS", "Invalid email or password"));
        } else if (route == "/api/tasks" && method == "GET") {
            std::string q = lower(queryParam(path, "q")), done = queryParam(path, "done");
            int page = std::max(1, atoi(queryParam(path, "page").c_str()));
            int limit = atoi(queryParam(path, "limit").c_str());
            if (limit < 1) limit = 10; if (limit > 50) limit = 50;
            std::vector<Task> items;
            for (auto& t : tasks)
                if (lower(t.title).find(q) != std::string::npos &&
                    (done.empty() || (t.done ? "true" : "false") == done)) items.push_back(t);
            int total = items.size(), start = std::min(total, (page - 1) * limit);
            int end = std::min(total, start + limit);
            int pages = std::max(1, (total + limit - 1) / limit);
            std::string data = "[";
            for (int i = start; i < end; i++) data += (i > start ? "," : "") + taskJson(items[i]);
            data += "]";
            respond(client, 200, "{\"data\":" + data + ",\"pagination\":{\"page\":" + std::to_string(page) +
                    ",\"limit\":" + std::to_string(limit) + ",\"total\":" + std::to_string(total) +
                    ",\"pages\":" + std::to_string(pages) + "}}");
        } else if (route == "/api/tasks" && method == "POST") {
            if (!auth) respond(client, 401, errorJson("UNAUTHORIZED", "Valid Bearer token required"));
            else {
                auto errors = validateTask(body, false);
                if (!errors.empty()) respond(client, 422, errorJson("VALIDATION_ERROR", "Validation failed", errors));
                else {
                    std::string title, priority = "medium"; bool done = false;
                    jsonString(body, "title", title); jsonString(body, "priority", priority);
                    jsonBool(body, "done", done);
                    Task t{nextId++, trim(title), done, priority};
                    tasks.push_back(t);
                    respond(client, 201, taskJson(t));
                }
            }
        } else if (route.rfind("/api/tasks/", 0) == 0) {
            int id = atoi(route.substr(11).c_str());
            auto it = std::find_if(tasks.begin(), tasks.end(), [&](const Task& t) { return t.id == id; });
            if (method == "GET") {
                if (it == tasks.end()) respond(client, 404, errorJson("NOT_FOUND", "Task not found"));
                else respond(client, 200, taskJson(*it));
            } else if (!auth) respond(client, 401, errorJson("UNAUTHORIZED", "Valid Bearer token required"));
            else if (it == tasks.end()) respond(client, 404, errorJson("NOT_FOUND", "Task not found"));
            else if (method == "DELETE") {
                tasks.erase(it);
                respond(client, 200, "{\"deleted\":true,\"id\":" + std::to_string(id) + "}");
            } else if (method == "PUT") {
                auto errors = validateTask(body, true);
                if (!errors.empty()) respond(client, 422, errorJson("VALIDATION_ERROR", "Validation failed", errors));
                else {
                    std::string v; bool d;
                    if (jsonString(body, "title", v)) it->title = trim(v);
                    if (jsonString(body, "priority", v)) it->priority = v;
                    if (jsonBool(body, "done", d)) it->done = d;
                    respond(client, 200, taskJson(*it));
                }
            } else respond(client, 404, errorJson("NOT_FOUND", "Route not found"));
        } else respond(client, 404, errorJson("NOT_FOUND", "Route not found"));
        close(client);
    }
}
