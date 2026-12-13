#include "mcp_bridge.h"

#include <asio/ip/tcp.hpp>
#include <asio/read.hpp>
#include <asio/read_until.hpp>
#include <asio/streambuf.hpp>
#include <asio/write.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <sstream>

namespace crossdesk {
namespace {
using Tcp = asio::ip::tcp;
}

McpBridge::McpBridge() = default;

McpBridge::~McpBridge() { StopServer(); }

std::string McpBridge::CurrentTimeLabel() {
  const auto now = std::chrono::system_clock::to_time_t(
      std::chrono::system_clock::now());
  std::tm local{};
#ifdef _WIN32
  localtime_s(&local, &now);
#else
  localtime_r(&now, &local);
#endif
  char buf[16]{};
  std::strftime(buf, sizeof(buf), "%H:%M:%S", &local);
  return buf;
}

void McpBridge::SetEnabled(bool enabled) {
  if (enabled_.exchange(enabled) == enabled) return;
  if (enabled) {
    RecordAction("ZynDeck MCP", "bridge.start", Endpoint(), "approved");
    StartServer();
  } else {
    RecordAction("ZynDeck MCP", "bridge.stop", Endpoint(), "blocked");
    StopServer();
  }
}

void McpBridge::SetPermissionMode(int mode) {
  if (mode < 0 || mode > 2) mode = 1;
  permission_mode_.store(mode);
  const char* label = mode == 0 ? "observe_only"
                      : mode == 1 ? "ask_per_action"
                                  : "full_control";
  RecordAction("Policy", "permission.mode", label, "approved");
}

void McpBridge::RecordAction(const std::string& agent, const std::string& tool,
                             const std::string& target,
                             const std::string& status) {
  std::lock_guard lock(mutex_);
  logs_.push_front(McpActionLogEntry{next_id_++, CurrentTimeLabel(), agent,
                                      tool, target, status});
  while (logs_.size() > 64) logs_.pop_back();
}

void McpBridge::EnqueueApproval(const std::string& agent,
                                const std::string& tool,
                                const std::string& summary) {
  std::lock_guard lock(mutex_);
  const uint64_t id = next_id_++;
  pending_.push_back(McpPendingApproval{id, agent, tool, summary});
  logs_.push_front(
      McpActionLogEntry{id, CurrentTimeLabel(), agent, tool, summary, "pending"});
  while (logs_.size() > 64) logs_.pop_back();
}

bool McpBridge::ResolvePendingApproval(uint64_t id, bool approve) {
  std::lock_guard lock(mutex_);
  for (auto it = pending_.begin(); it != pending_.end(); ++it) {
    if (it->id == id || id == 0) {
      const auto item = *it;
      pending_.erase(it);
      logs_.push_front(McpActionLogEntry{
          next_id_++, CurrentTimeLabel(), item.agent, item.tool, item.summary,
          approve ? "approved" : "blocked"});
      while (logs_.size() > 64) logs_.pop_back();
      return true;
    }
  }
  return false;
}

void McpBridge::ClearLogs() {
  std::lock_guard lock(mutex_);
  logs_.clear();
}

std::optional<McpPendingApproval> McpBridge::PendingApproval() const {
  std::lock_guard lock(mutex_);
  if (pending_.empty()) return std::nullopt;
  return pending_.front();
}

std::vector<McpActionLogEntry> McpBridge::RecentLogs() const {
  std::lock_guard lock(mutex_);
  return {logs_.begin(), logs_.end()};
}

void McpBridge::StartServer() {
  if (server_running_.exchange(true)) return;
  server_thread_ = std::thread([this] { RunServer(); });
}

void McpBridge::StopServer() {
  if (!server_running_.exchange(false)) return;
  // Poke loopback acceptor so blocking accept exits promptly.
  asio::error_code ec;
  asio::io_context io;
  Tcp::socket poke(io);
  poke.connect(Tcp::endpoint(asio::ip::address_v4::loopback(), kDefaultPort), ec);
  if (server_thread_.joinable()) server_thread_.join();
}

void McpBridge::RunServer() {
  asio::io_context io;
  asio::error_code ec;
  Tcp::acceptor acceptor(io);
  acceptor.open(Tcp::v4(), ec);
  if (ec) {
    server_running_.store(false);
    return;
  }
  acceptor.set_option(Tcp::acceptor::reuse_address(true), ec);
  acceptor.bind(Tcp::endpoint(asio::ip::address_v4::loopback(), kDefaultPort), ec);
  if (ec) {
    server_running_.store(false);
    return;
  }
  acceptor.listen(8, ec);
  while (server_running_.load() && !ec) {
    Tcp::socket client(io);
    acceptor.accept(client, ec);
    if (ec || !server_running_.load()) break;

    asio::streambuf req_buf;
    asio::read_until(client, req_buf, "\r\n\r\n", ec);
    if (ec) continue;

    std::istream req_stream(&req_buf);
    std::string method, path, version;
    req_stream >> method >> path >> version;
    std::string rest_line;
    std::getline(req_stream, rest_line);

    size_t content_length = 0;
    std::string header_line;
    while (std::getline(req_stream, header_line)) {
      if (!header_line.empty() && header_line.back() == '\r') {
        header_line.pop_back();
      }
      if (header_line.empty()) break;
      const auto colon = header_line.find(':');
      if (colon == std::string::npos) continue;
      std::string key = header_line.substr(0, colon);
      for (auto& ch : key) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
      if (key == "content-length") {
        try {
          content_length = static_cast<size_t>(std::stoul(header_line.substr(colon + 1)));
        } catch (...) {
          content_length = 0;
        }
      }
    }

    std::string req_body;
    if (content_length > 0 && content_length <= 65536) {
      req_body.resize(content_length);
      const size_t already = req_buf.size();
      const size_t copy_len = std::min(already, content_length);
      if (copy_len > 0) {
        req_stream.read(req_body.data(), static_cast<std::streamsize>(copy_len));
      }
      if (copy_len < content_length) {
        asio::read(client,
                   asio::buffer(req_body.data() + copy_len, content_length - copy_len),
                   ec);
      }
    }

    nlohmann::json body{
        {"app", "ZynDeck"},
        {"protocol", "mcp-bridge/1.0"},
        {"enabled", enabled_.load()},
        {"permission_mode", permission_mode_.load()},
        {"endpoint", Endpoint()},
        {"tools", {"zyndeck_open", "zyndeck_list_devices", "zyndeck_screenshot",
                   "zyndeck_action", "zyndeck_clipboard_sync", "zyndeck_files_transfer"}},
    };

    if (method == "POST" && !req_body.empty()) {
      try {
        const auto rpc = nlohmann::json::parse(req_body);
        const std::string rpc_method = rpc.value("method", std::string{});
        const auto rpc_id = rpc.contains("id") ? rpc["id"] : nlohmann::json(nullptr);
        if (rpc_method == "initialize") {
          body = {
              {"jsonrpc", "2.0"},
              {"id", rpc_id},
              {"result", {
                  {"protocolVersion", "2024-11-05"},
                  {"capabilities", {{"tools", {{"listChanged", false}}}}},
                  {"serverInfo", {{"name", "zyndeck-bridge"}, {"version", "1.7.10"}}},
              }},
          };
          RecordAction("MCP Client", "initialize", "Connected", "approved");
        } else if (rpc_method == "tools/list") {
          body = {
              {"jsonrpc", "2.0"},
              {"id", rpc_id},
              {"result", {
                  {"tools", nlohmann::json::array({
                      {{"name", "zyndeck_list_devices"}, {"description", "List local LAN & recent ZynDeck devices"}},
                      {{"name", "zyndeck_screenshot"}, {"description", "Capture active session frame"}},
                      {{"name", "zyndeck_action"}, {"description", "Send gated pointer/keyboard automation step"}},
                      {{"name", "zyndeck_clipboard_sync"}, {"description", "Read or sync session clipboard"}},
                  })},
              }},
          };
        } else if (rpc_method == "tools/call") {
          const auto params = rpc.value("params", nlohmann::json::object());
          const std::string tool_name = params.value("name", std::string{"zyndeck_action"});
          const int mode = permission_mode_.load();
          std::string outcome = "approved";
          if (mode == 0 && tool_name != "zyndeck_list_devices" && tool_name != "zyndeck_screenshot") {
            outcome = "blocked";
            RecordAction("MCP Agent", tool_name, "Blocked (Observe Only)", "blocked");
          } else if (mode == 1 && tool_name != "zyndeck_list_devices") {
            outcome = "pending_user_approval";
            EnqueueApproval("MCP Agent", tool_name, "Requested permission via JSON-RPC");
          } else {
            RecordAction("MCP Agent", tool_name, "Auto-approved", "approved");
          }
          body = {
              {"jsonrpc", "2.0"},
              {"id", rpc_id},
              {"result", {
                  {"content", nlohmann::json::array({{{"type", "text"}, {"text", outcome}}})},
                  {"isError", outcome == "blocked"},
              }},
          };
        } else {
          body = {{"jsonrpc", "2.0"}, {"id", rpc_id}, {"result", nlohmann::json::object()}};
        }
      } catch (...) {
        body = {{"jsonrpc", "2.0"}, {"error", {{"code", -32700}, {"message", "Parse error"}}}};
      }
    } else if (path.rfind("/mcp/request", 0) == 0) {
      const int mode = permission_mode_.load();
      if (mode == 0) {
        RecordAction("External Agent", "control.request", "Denied (Observe Only)", "blocked");
        body["status"] = "denied_observe_only";
      } else if (mode == 1) {
        EnqueueApproval("External Agent", "remote_input", "Requested remote control step");
        body["status"] = "pending_user_approval";
      } else {
        RecordAction("External Agent", "remote_input", "Auto-approved", "approved");
        body["status"] = "approved";
      }
    }

    const std::string json_str = body.dump();
    std::ostringstream resp;
    resp << "HTTP/1.1 200 OK\r\n"
         << "Content-Type: application/json\r\n"
         << "Content-Length: " << json_str.size() << "\r\n"
         << "Connection: close\r\n\r\n"
         << json_str;
    const std::string out = resp.str();
    asio::write(client, asio::buffer(out), ec);
  }
}

}  // namespace crossdesk
