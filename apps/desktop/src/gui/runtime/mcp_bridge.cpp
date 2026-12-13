#include "mcp_bridge.h"

#include <asio/ip/tcp.hpp>
#include <asio/read_until.hpp>
#include <asio/streambuf.hpp>
#include <asio/write.hpp>
#include <nlohmann/json.hpp>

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
    std::string method, path;
    req_stream >> method >> path;

    nlohmann::json body{
        {"app", "ZynDeck"},
        {"protocol", "mcp-bridge/1.0"},
        {"enabled", enabled_.load()},
        {"permission_mode", permission_mode_.load()},
        {"endpoint", Endpoint()},
        {"tools", {"zyndeck_open", "zyndeck_list_devices", "zyndeck_screenshot",
                   "zyndeck_action", "zyndeck_clipboard_sync", "zyndeck_files_transfer"}},
    };

    if (path.rfind("/mcp/request", 0) == 0) {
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
