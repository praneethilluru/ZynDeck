/*
 * ZynDeck Native AI Agent & MCP Bridge Runtime
 * Copyright (c) 2026 ZynDeck Contributors (GPL-3.0-only)
 */

#ifndef _MCP_BRIDGE_H_
#define _MCP_BRIDGE_H_

#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace crossdesk {

struct McpActionLogEntry {
  uint64_t id = 0;
  std::string timestamp;
  std::string agent;
  std::string tool;
  std::string target;
  std::string status;  // "approved", "blocked", "pending", "executed"
};

struct McpPendingApproval {
  uint64_t id = 0;
  std::string agent;
  std::string tool;
  std::string summary;
};

class McpBridge {
 public:
  // Permission modes: 0 = Observe Only, 1 = Ask Per Action, 2 = Full Control
  enum class PermissionMode { ObserveOnly = 0, AskPerAction = 1, FullControl = 2 };

  static constexpr unsigned kDefaultPort = 52890;

  McpBridge();
  ~McpBridge();

  McpBridge(const McpBridge&) = delete;
  McpBridge& operator=(const McpBridge&) = delete;

  void SetEnabled(bool enabled);
  bool IsEnabled() const { return enabled_.load(); }

  void SetPermissionMode(int mode);
  int GetPermissionMode() const { return permission_mode_.load(); }

  std::string Endpoint() const {
    return "http://127.0.0.1:" + std::to_string(kDefaultPort) + "/mcp";
  }

  void RecordAction(const std::string& agent, const std::string& tool,
                    const std::string& target, const std::string& status);
  void EnqueueApproval(const std::string& agent, const std::string& tool,
                       const std::string& summary);
  bool ResolvePendingApproval(uint64_t id, bool approve);
  void ClearLogs();

  std::optional<McpPendingApproval> PendingApproval() const;
  std::vector<McpActionLogEntry> RecentLogs() const;

 private:
  void StartServer();
  void StopServer();
  void RunServer();
  static std::string CurrentTimeLabel();

  mutable std::mutex mutex_;
  std::atomic<bool> enabled_{false};
  std::atomic<bool> server_running_{false};
  std::atomic<int> permission_mode_{1};
  uint64_t next_id_ = 1;
  std::deque<McpActionLogEntry> logs_;
  std::deque<McpPendingApproval> pending_;
  std::thread server_thread_;
};

}  // namespace crossdesk

#endif
