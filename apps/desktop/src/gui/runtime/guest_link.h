/*
 * ZynDeck Ephemeral Browser Guest Link Generator
 * Copyright (c) 2026 ZynDeck Contributors (GPL-3.0-only)
 */

#ifndef _GUEST_LINK_H_
#define _GUEST_LINK_H_

#include <openssl/rand.h>

#include <chrono>
#include <cstdio>
#include <string>

namespace crossdesk {

struct GuestLinkSession {
  bool active = false;
  bool view_only = true;
  int expiry_minutes = 60;
  std::string token;
  std::string url;
  uint64_t expires_epoch_s = 0;

  void Generate(const std::string& device_id, const std::string& host_hint,
                bool view_only_mode, int minutes) {
    unsigned char raw[12]{};
    RAND_bytes(raw, sizeof(raw));
    static constexpr char kHex[] = "0123456789abcdef";
    token.clear();
    token.reserve(24);
    for (unsigned char b : raw) {
      token.push_back(kHex[(b >> 4) & 0x0F]);
      token.push_back(kHex[b & 0x0F]);
    }

    view_only = view_only_mode;
    expiry_minutes = minutes > 0 ? minutes : 60;
    const auto now_s = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
    expires_epoch_s = now_s + static_cast<uint64_t>(expiry_minutes) * 60;

    std::string compact_id;
    for (char c : device_id) {
      if (c >= '0' && c <= '9') compact_id.push_back(c);
    }
    const std::string base = host_hint.empty() ? "http://127.0.0.1:8080" : host_hint;
    url = base + "/#guest=" + token +
          (compact_id.empty() ? "" : "&id=" + compact_id) +
          "&mode=" + (view_only ? "observe" : "control") +
          "&exp=" + std::to_string(expires_epoch_s);
    active = true;
  }

  void Revoke() {
    active = false;
    token.clear();
    url.clear();
    expires_epoch_s = 0;
  }

  std::string RemainingLabel() const {
    if (!active) return "Inactive";
    const auto now_s = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
    if (now_s >= expires_epoch_s) return "Expired";
    const uint64_t rem_min = (expires_epoch_s - now_s + 59) / 60;
    if (rem_min >= 60) {
      return std::to_string(rem_min / 60) + "h " + std::to_string(rem_min % 60) + "m";
    }
    return std::to_string(rem_min) + "m left";
  }
};

}  // namespace crossdesk

#endif
