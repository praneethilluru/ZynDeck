/*
 * ZynDeck Zero-Server Instant LAN Discovery & Wake-on-LAN
 * Copyright (c) 2026 ZynDeck Contributors (GPL-3.0-only)
 */

#ifndef _LAN_DISCOVERY_H_
#define _LAN_DISCOVERY_H_

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace crossdesk::lan {

struct DiscoveredPeer {
  std::string device_id;
  std::string device_name;
  std::string platform;
  std::string address;
  unsigned port = 52888;
  std::string mac_address;
  int ping_ms = 1;
  uint64_t last_seen_ms = 0;
};

class LanDiscovery {
 public:
  static constexpr unsigned kDiscoveryPort = 52889;
  static constexpr const char* kMulticastGroup = "224.0.0.251";

  LanDiscovery();
  ~LanDiscovery();

  LanDiscovery(const LanDiscovery&) = delete;
  LanDiscovery& operator=(const LanDiscovery&) = delete;

  void Start(const std::string& local_id, const std::string& device_name,
             const std::string& platform, unsigned listen_port,
             const std::string& mac_address = {});
  void UpdateLocalEndpoint(const std::string& local_id,
                           const std::string& device_name,
                           unsigned listen_port);
  void Stop();

  void ProbeNow();
  std::vector<DiscoveredPeer> Snapshot() const;

  // Send IEEE 802.3 Wake-on-LAN magic packet (6x 0xFF + 16x MAC) to UDP port 9.
  static bool SendWakeOnLan(const std::string& mac_address,
                            const std::string& broadcast_ip = "255.255.255.255");

  static std::string BuildPairingUri(const std::string& device_id,
                                     const std::string& lan_address,
                                     unsigned lan_port,
                                     const std::string& platform,
                                     const std::string& pin_or_token = {});

 private:
  void RunLoop();
  std::string BuildBeaconPayload(bool probe_reply) const;

  mutable std::mutex mutex_;
  std::string local_id_;
  std::string device_name_;
  std::string platform_;
  std::string mac_address_;
  unsigned listen_port_ = 52888;
  std::vector<DiscoveredPeer> peers_;

  std::atomic<bool> running_{false};
  std::atomic<bool> probe_requested_{false};
  std::thread worker_;
};

}  // namespace crossdesk::lan

#endif
