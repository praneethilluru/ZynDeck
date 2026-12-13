#include "lan_discovery.h"

#include <asio/ip/multicast.hpp>
#include <asio/ip/udp.hpp>
#include <asio/steady_timer.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <functional>
#include <sstream>

#include "lan_identity.h"

namespace crossdesk::lan {
namespace {

using Udp = asio::ip::udp;
using Error = asio::error_code;

uint64_t NowSteadyMs() {
  return static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now().time_since_epoch())
          .count());
}

uint64_t NowEpochMs() {
  return static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now().time_since_epoch())
          .count());
}

bool ParseMacBytes(const std::string& mac, std::array<uint8_t, 6>& out) {
  std::string hex;
  hex.reserve(12);
  for (unsigned char c : mac) {
    if (std::isxdigit(c)) hex.push_back(static_cast<char>(c));
  }
  if (hex.size() != 12) return false;
  for (size_t i = 0; i < 6; ++i) {
    unsigned int byte = 0;
    if (std::sscanf(hex.substr(i * 2, 2).c_str(), "%2x", &byte) != 1)
      return false;
    out[i] = static_cast<uint8_t>(byte);
  }
  return true;
}

std::string UrlEncode(const std::string& value) {
  std::ostringstream out;
  for (unsigned char c : value) {
    if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      out << static_cast<char>(c);
    } else {
      char buf[4];
      std::snprintf(buf, sizeof(buf), "%%%02X", c);
      out << buf;
    }
  }
  return out.str();
}

}  // namespace

LanDiscovery::LanDiscovery() = default;

LanDiscovery::~LanDiscovery() { Stop(); }

void LanDiscovery::Start(const std::string& local_id,
                         const std::string& device_name,
                         const std::string& platform, unsigned listen_port,
                         const std::string& mac_address) {
  {
    std::lock_guard lock(mutex_);
    local_id_ = local_id;
    device_name_ = device_name;
    platform_ = platform;
    listen_port_ = listen_port;
    mac_address_ = mac_address;
  }
  if (running_.exchange(true)) {
    probe_requested_.store(true);
    return;
  }
  worker_ = std::thread([this] { RunLoop(); });
}

void LanDiscovery::UpdateLocalEndpoint(const std::string& local_id,
                                       const std::string& device_name,
                                       unsigned listen_port) {
  std::lock_guard lock(mutex_);
  if (!local_id.empty()) local_id_ = local_id;
  if (!device_name.empty()) device_name_ = device_name;
  if (listen_port > 0 && listen_port <= 65535) listen_port_ = listen_port;
}

void LanDiscovery::Stop() {
  if (!running_.exchange(false)) return;
  if (worker_.joinable()) worker_.join();
}

void LanDiscovery::ProbeNow() { probe_requested_.store(true); }

std::vector<DiscoveredPeer> LanDiscovery::Snapshot() const {
  std::lock_guard lock(mutex_);
  const uint64_t now = NowSteadyMs();
  std::vector<DiscoveredPeer> active;
  active.reserve(peers_.size());
  for (const auto& peer : peers_) {
    if (now >= peer.last_seen_ms && now - peer.last_seen_ms <= 20000) {
      active.push_back(peer);
    }
  }
  return active;
}

std::string LanDiscovery::BuildBeaconPayload(bool probe_reply) const {
  std::lock_guard lock(mutex_);
  nlohmann::json msg{
      {"zyndeck_beacon", 1},
      {"kind", probe_reply ? "reply" : "announce"},
      {"id", local_id_},
      {"name", device_name_},
      {"os", platform_},
      {"port", listen_port_},
      {"mac", mac_address_},
      {"ts", NowEpochMs()},
  };
  return msg.dump();
}

void LanDiscovery::RunLoop() {
  asio::io_context io;
  Udp::socket socket(io);
  Error ec;
  socket.open(Udp::v4(), ec);
  if (ec) {
    running_.store(false);
    return;
  }
  socket.set_option(Udp::socket::reuse_address(true), ec);
  socket.set_option(asio::socket_base::broadcast(true), ec);
  socket.bind(Udp::endpoint(Udp::v4(), kDiscoveryPort), ec);
  if (ec) {
    // Fallback to ephemeral port if another ZynDeck process holds 52889.
    ec.clear();
    socket.bind(Udp::endpoint(Udp::v4(), 0), ec);
  }
  if (!ec) {
    Error join_ec;
    socket.set_option(
        asio::ip::multicast::join_group(
            asio::ip::make_address_v4(kMulticastGroup)),
        join_ec);
  }

  std::array<char, 2048> buffer{};
  Udp::endpoint sender;

  auto send_beacon = [&](bool reply, const Udp::endpoint* target = nullptr) {
    const std::string payload = BuildBeaconPayload(reply);
    Error send_ec;
    if (target) {
      socket.send_to(asio::buffer(payload), *target, 0, send_ec);
      return;
    }
    socket.send_to(
        asio::buffer(payload),
        Udp::endpoint(asio::ip::address_v4::broadcast(), kDiscoveryPort), 0,
        send_ec);
    socket.send_to(
        asio::buffer(payload),
        Udp::endpoint(asio::ip::make_address_v4(kMulticastGroup),
                      kDiscoveryPort),
        0, send_ec);
  };

  std::function<void()> do_recv;
  do_recv = [&] {
    socket.async_receive_from(
        asio::buffer(buffer), sender, [&](Error recv_ec, size_t bytes) {
          if (!running_.load()) return;
          if (!recv_ec && bytes > 0 && bytes < buffer.size()) {
            try {
              const auto msg = nlohmann::json::parse(
                  buffer.data(), buffer.data() + bytes);
              if (msg.is_object() && msg.value("zyndeck_beacon", 0) == 1) {
                const std::string peer_id = msg.value("id", std::string{});
                const std::string peer_name = msg.value("name", std::string{});
                const std::string peer_os = msg.value("os", std::string{"unknown"});
                const unsigned peer_port = msg.value("port", 52888u);
                const std::string peer_mac = msg.value("mac", std::string{});
                const std::string kind = msg.value("kind", std::string{"announce"});
                const uint64_t ts = msg.value("ts", uint64_t{0});
                const std::string sender_ip = sender.address().to_string();

                bool is_self = false;
                {
                  std::lock_guard lock(mutex_);
                  is_self = (!local_id_.empty() && peer_id == local_id_);
                }
                if (!is_self && (!peer_id.empty() || !peer_name.empty())) {
                  int ping = 1;
                  const uint64_t now_epoch = NowEpochMs();
                  if (ts > 0 && now_epoch >= ts && now_epoch - ts < 5000) {
                    ping = std::max(1, static_cast<int>(now_epoch - ts));
                  }
                  const uint64_t now_steady = NowSteadyMs();
                  std::lock_guard lock(mutex_);
                  auto it = std::find_if(
                      peers_.begin(), peers_.end(), [&](const DiscoveredPeer& p) {
                        return (!peer_id.empty() && p.device_id == peer_id) ||
                               (p.address == sender_ip && p.port == peer_port);
                      });
                  if (it == peers_.end()) {
                    peers_.push_back(DiscoveredPeer{
                        peer_id, peer_name.empty() ? sender_ip : peer_name,
                        peer_os, sender_ip, peer_port, peer_mac, ping,
                        now_steady});
                  } else {
                    if (!peer_id.empty()) it->device_id = peer_id;
                    if (!peer_name.empty()) it->device_name = peer_name;
                    it->platform = peer_os;
                    it->address = sender_ip;
                    it->port = peer_port;
                    if (!peer_mac.empty()) it->mac_address = peer_mac;
                    it->ping_ms = ping;
                    it->last_seen_ms = now_steady;
                  }
                  if (kind == "announce") {
                    send_beacon(true, &sender);
                  }
                }
              }
            } catch (...) {
            }
          }
          if (running_.load()) do_recv();
        });
  };

  asio::steady_timer timer(io);
  uint64_t ticks = 0;
  std::function<void()> schedule_tick;
  schedule_tick = [&] {
    if (!running_.load()) {
      Error close_ec;
      socket.close(close_ec);
      io.stop();
      return;
    }
    if (probe_requested_.exchange(false) || (ticks % 16 == 0)) {
      send_beacon(false);
    }
    if (ticks % 20 == 0) {
      std::lock_guard lock(mutex_);
      const uint64_t now = NowSteadyMs();
      peers_.erase(
          std::remove_if(peers_.begin(), peers_.end(),
                         [now](const DiscoveredPeer& p) {
                           return now > p.last_seen_ms &&
                                  now - p.last_seen_ms > 25000;
                         }),
          peers_.end());
    }
    ++ticks;
    timer.expires_after(std::chrono::milliseconds(250));
    timer.async_wait([&](Error wait_ec) {
      if (!wait_ec) schedule_tick();
    });
  };

  do_recv();
  schedule_tick();
  io.run();
}

bool LanDiscovery::SendWakeOnLan(const std::string& mac_address,
                                 const std::string& broadcast_ip) {
  std::array<uint8_t, 6> mac{};
  if (!ParseMacBytes(mac_address, mac)) return false;

  std::array<uint8_t, 102> packet{};
  std::fill_n(packet.begin(), 6, 0xFF);
  for (size_t i = 0; i < 16; ++i) {
    std::copy(mac.begin(), mac.end(), packet.begin() + 6 + i * 6);
  }

  Error ec;
  asio::io_context io;
  Udp::socket sock(io);
  sock.open(Udp::v4(), ec);
  if (ec) return false;
  sock.set_option(asio::socket_base::broadcast(true), ec);
  const auto addr = asio::ip::make_address_v4(
      broadcast_ip.empty() ? "255.255.255.255" : broadcast_ip, ec);
  if (ec) return false;
  sock.send_to(asio::buffer(packet), Udp::endpoint(addr, 9), 0, ec);
  return !ec;
}

std::string LanDiscovery::BuildPairingUri(const std::string& device_id,
                                          const std::string& lan_address,
                                          unsigned lan_port,
                                          const std::string& platform,
                                          const std::string& pin_or_token) {
  std::ostringstream uri;
  uri << "zyndeck://pair?v=1";
  if (!device_id.empty()) uri << "&id=" << UrlEncode(device_id);
  if (!lan_address.empty()) uri << "&host=" << UrlEncode(lan_address);
  if (lan_port > 0) uri << "&port=" << lan_port;
  if (!platform.empty()) uri << "&os=" << UrlEncode(platform);
  if (!pin_or_token.empty()) uri << "&token=" << UrlEncode(pin_or_token);
  return uri.str();
}

}  // namespace crossdesk::lan
