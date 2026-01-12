#include "httplib.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <filesystem>
#include <unordered_map>

// Sử dụng namespace filesystem của C++17
namespace fs = std::filesystem;

// CẤU HÌNH
const std::string STATIC_DIR = "/app/html";
const int PORT = 8080;

// Biến toàn cục để cache index.html vào RAM
std::string GLOBAL_INDEX_CONTENT;
bool GLOBAL_INDEX_IS_GZIPPED = false;

// Hàm đọc file Binary
std::string read_file(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return "";
    std::stringstream buffer;
    buffer << f.rdbuf();
    return buffer.str();
}

// Hàm đoán MIME Type dựa trên đuôi file gốc (bỏ qua đuôi .gz)
std::string get_mime_type(std::string path) {
    // Nếu path có đuôi .gz, cắt đi để lấy đuôi thật
    if (path.size() >= 3 && path.substr(path.size() - 3) == ".gz") {
        path = path.substr(0, path.size() - 3);
    }

    // Lấy extension từ path
    std::string ext = fs::path(path).extension().string();

    // Map các đuôi phổ biến
    if (ext == ".html") return "text/html";
    if (ext == ".js")   return "application/javascript";
    if (ext == ".css")  return "text/css";
    if (ext == ".json") return "application/json";
    if (ext == ".svg")  return "image/svg+xml";
    if (ext == ".png")  return "image/png";
    if (ext == ".jpg")  return "image/jpeg";
    if (ext == ".ico")  return "image/x-icon";
    if (ext == ".txt")  return "text/plain";
    if (ext == ".xml")  return "application/xml";

    return "application/octet-stream";
}

// Khởi tạo: Load index.html (hoặc .gz) vào RAM
void init_index_memory() {
    std::string path_gz = STATIC_DIR + "/index.html.gz";
    std::string path_raw = STATIC_DIR + "/index.html";

    if (fs::exists(path_gz)) {
        std::cout << "[INIT] Found compressed index.html.gz. Loading to RAM..." << std::endl;
        GLOBAL_INDEX_CONTENT = read_file(path_gz);
        GLOBAL_INDEX_IS_GZIPPED = true;
    } else if (fs::exists(path_raw)) {
        std::cout << "[INIT] Found raw index.html. Loading to RAM..." << std::endl;
        GLOBAL_INDEX_CONTENT = read_file(path_raw);
        GLOBAL_INDEX_IS_GZIPPED = false;
    } else {
        std::cerr << "[CRITICAL] index.html NOT FOUND in " << STATIC_DIR << std::endl;
        GLOBAL_INDEX_CONTENT = "<h1>Error: Deployment missing index.html</h1>";
    }
}

int main() {
    // 1. Khởi tạo dữ liệu
    init_index_memory();

    httplib::Server svr;

    // 2. LOGIC CHÍNH: Xử lý request tìm file tĩnh (Gzip Only)
    // Chạy trước khi routing để bắt các file .js, .css
    svr.set_pre_routing_handler([&](const httplib::Request& req, httplib::Response& res) {
        // Chỉ xử lý GET request
        if (req.method != "GET") return httplib::Server::HandlerResponse::Unhandled;

        // Bỏ qua root (để handler khác lo)
        if (req.path == "/") return httplib::Server::HandlerResponse::Unhandled;

        // Logic: Request /main.js -> Tìm /main.js.gz trên đĩa
        std::string requested_file = STATIC_DIR + req.path;
        std::string gzip_file = requested_file + ".gz";

        // Kiểm tra xem file .gz có tồn tại không
        if (fs::exists(gzip_file)) {
            // Đọc file .gz
            std::string body = read_file(gzip_file);

            // Set Header trả về
            res.set_content(body, get_mime_type(req.path).c_str());
            res.set_header("Content-Encoding", "gzip"); // Báo trình duyệt file này đã nén
            res.set_header("Cache-Control", "public, max-age=31536000"); // Cache 1 năm
            res.status = 200;

            return httplib::Server::HandlerResponse::Handled;
        }

        // Nếu không tìm thấy file .gz, thử tìm file gốc (trường hợp ảnh png/jpg không nén)
        if (fs::exists(requested_file)) {
            std::string body = read_file(requested_file);
            res.set_content(body, get_mime_type(req.path).c_str());
            res.set_header("Cache-Control", "public, max-age=31536000");
            res.status = 200;
            return httplib::Server::HandlerResponse::Handled;
        }

        // Không tìm thấy gì -> Để logic 404 bên dưới xử lý
        return httplib::Server::HandlerResponse::Unhandled;
    });

    // 3. SPA FALLBACK (Xử lý 404 -> index.html)
    svr.set_error_handler([&](const httplib::Request& req, httplib::Response& res) {
        if (res.status == 404) {
            // Trả về nội dung index đã load trong RAM
            res.set_content(GLOBAL_INDEX_CONTENT, "text/html");
            res.status = 200; // Fake 200 OK để React Router chạy

            // Nếu index trong RAM là bản nén, thêm header
            if (GLOBAL_INDEX_IS_GZIPPED) {
                res.set_header("Content-Encoding", "gzip");
            }
        }
    });

    // 4. Logger đơn giản
    svr.set_logger([](const httplib::Request& req, const httplib::Response& res) {
        std::cout << req.method << " " << req.path << " -> " << res.status << std::endl;
    });

    // 5. Start Server
    std::cout << ">>> React C++ Server (Gzip Mode) running on port " << PORT << std::endl;
    svr.listen("0.0.0.0", PORT);

    return 0;
}