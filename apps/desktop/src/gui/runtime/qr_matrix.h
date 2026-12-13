/*
 * ZynDeck QR Code Generator (ISO/IEC 18004, Byte mode, ECC Level M, V1-V6)
 * Copyright (c) 2026 ZynDeck Contributors (GPL-3.0-only)
 */

#ifndef _QR_MATRIX_H_
#define _QR_MATRIX_H_

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace crossdesk::qr {

struct QrBitmap {
  int size = 0;  // width == height in modules (without quiet zone)
  std::vector<uint8_t> modules;  // 1 = dark, 0 = light

  bool At(int x, int y) const {
    if (x < 0 || y < 0 || x >= size || y >= size) return false;
    return modules[static_cast<size_t>(y * size + x)] != 0;
  }

  // Render crisp RGBA pixels (with quiet zone) ready for slint::SharedPixelBuffer.
  std::vector<uint8_t> RenderRgba(int scale = 6, int quiet = 2) const {
    if (size <= 0) return {};
    const int dim = (size + quiet * 2) * scale;
    std::vector<uint8_t> rgba(static_cast<size_t>(dim * dim * 4), 255);
    for (int my = 0; my < size; ++my) {
      for (int mx = 0; mx < size; ++mx) {
        if (!At(mx, my)) continue;
        const int px0 = (mx + quiet) * scale;
        const int py0 = (my + quiet) * scale;
        for (int dy = 0; dy < scale; ++dy) {
          for (int dx = 0; dx < scale; ++dx) {
            const size_t idx =
                static_cast<size_t>(((py0 + dy) * dim + (px0 + dx)) * 4);
            rgba[idx + 0] = 0x0B;
            rgba[idx + 1] = 0x0F;
            rgba[idx + 2] = 0x17;
            rgba[idx + 3] = 0xFF;
          }
        }
      }
    }
    return rgba;
  }
};

namespace detail {

inline uint8_t GfMul(uint8_t x, uint8_t y) {
  uint8_t r = 0;
  for (int i = 7; i >= 0; --i) {
    r = static_cast<uint8_t>((r << 1) ^ ((r >> 7) * 0x11D));
    if (((y >> i) & 1) != 0) r ^= x;
  }
  return r;
}

inline std::vector<uint8_t> RsDivisor(int degree) {
  std::vector<uint8_t> result(static_cast<size_t>(degree), 0);
  result.back() = 1;
  uint8_t root = 1;
  for (int i = 0; i < degree; ++i) {
    for (int j = 0; j < degree; ++j) {
      result[static_cast<size_t>(j)] = GfMul(result[static_cast<size_t>(j)], root);
      if (j + 1 < degree) {
        result[static_cast<size_t>(j)] ^= result[static_cast<size_t>(j + 1)];
      }
    }
    root = GfMul(root, 0x02);
  }
  return result;
}

inline std::vector<uint8_t> RsRemainder(const std::vector<uint8_t>& data,
                                        const std::vector<uint8_t>& divisor) {
  std::vector<uint8_t> result(divisor.size(), 0);
  for (uint8_t b : data) {
    const uint8_t factor = b ^ result[0];
    std::rotate(result.begin(), result.begin() + 1, result.end());
    result.back() = 0;
    for (size_t i = 0; i < divisor.size(); ++i) {
      result[i] ^= GfMul(divisor[i], factor);
    }
  }
  return result;
}

struct VersionSpec {
  int version;
  int data_bytes;
  int ecc_bytes_per_block;
  int blocks;
  int align_pos;  // 0 if none, otherwise second coordinate
};

// Error Correction Level M specs for Versions 1..6 (handles up to 106 bytes).
inline constexpr std::array<VersionSpec, 6> kVersionSpecsM{{
    {1, 16, 10, 1, 0},
    {2, 28, 16, 1, 18},
    {3, 44, 26, 1, 22},
    {4, 64, 18, 2, 26},
    {5, 86, 24, 2, 30},
    {6, 108, 16, 4, 34},
}};

inline void AppendBits(uint32_t val, int len, std::vector<uint8_t>& bits) {
  for (int i = len - 1; i >= 0; --i) {
    bits.push_back(static_cast<uint8_t>((val >> i) & 1u));
  }
}

}  // namespace detail

inline QrBitmap Encode(const std::string& text) {
  const int byte_len = static_cast<int>(text.size());
  const detail::VersionSpec* spec = nullptr;
  for (const auto& candidate : detail::kVersionSpecsM) {
    if (2 + byte_len <= candidate.data_bytes) {
      spec = &candidate;
      break;
    }
  }
  if (!spec) {
    // Truncate gracefully to V6 max if text exceeds 106 bytes.
    spec = &detail::kVersionSpecsM.back();
  }
  const int usable_bytes = std::min(byte_len, spec->data_bytes - 2);

  std::vector<uint8_t> bits;
  bits.reserve(static_cast<size_t>(spec->data_bytes * 8));
  detail::AppendBits(0x4, 4, bits);  // Byte mode
  detail::AppendBits(static_cast<uint32_t>(usable_bytes), 8, bits);
  for (int i = 0; i < usable_bytes; ++i) {
    detail::AppendBits(static_cast<uint8_t>(text[static_cast<size_t>(i)]), 8, bits);
  }
  const int cap_bits = spec->data_bytes * 8;
  detail::AppendBits(0, std::min(4, cap_bits - static_cast<int>(bits.size())), bits);
  while (bits.size() % 8 != 0) bits.push_back(0);
  for (uint8_t pad = 0xEC; static_cast<int>(bits.size()) < cap_bits;
       pad = (pad == 0xEC ? 0x11 : 0xEC)) {
    detail::AppendBits(pad, 8, bits);
  }

  std::vector<uint8_t> data_codewords(static_cast<size_t>(spec->data_bytes), 0);
  for (size_t i = 0; i < bits.size(); ++i) {
    if (bits[i]) data_codewords[i >> 3] |= static_cast<uint8_t>(1u << (7 - (i & 7)));
  }

  // Split into RS blocks and compute ECC
  const int nblocks = spec->blocks;
  const int short_len = spec->data_bytes / nblocks;
  const int num_long = spec->data_bytes % nblocks;
  const int num_short = nblocks - num_long;
  const auto rs_div = detail::RsDivisor(spec->ecc_bytes_per_block);

  std::vector<std::vector<uint8_t>> blocks_data(static_cast<size_t>(nblocks));
  std::vector<std::vector<uint8_t>> blocks_ecc(static_cast<size_t>(nblocks));
  size_t offset = 0;
  for (int b = 0; b < nblocks; ++b) {
    const int len = short_len + (b >= num_short ? 1 : 0);
    blocks_data[static_cast<size_t>(b)].assign(
        data_codewords.begin() + static_cast<ptrdiff_t>(offset),
        data_codewords.begin() + static_cast<ptrdiff_t>(offset + len));
    blocks_ecc[static_cast<size_t>(b)] =
        detail::RsRemainder(blocks_data[static_cast<size_t>(b)], rs_div);
    offset += static_cast<size_t>(len);
  }

  std::vector<uint8_t> all_codewords;
  const int max_data_len = short_len + (num_long > 0 ? 1 : 0);
  for (int i = 0; i < max_data_len; ++i) {
    for (int b = 0; b < nblocks; ++b) {
      if (i < static_cast<int>(blocks_data[static_cast<size_t>(b)].size())) {
        all_codewords.push_back(blocks_data[static_cast<size_t>(b)][static_cast<size_t>(i)]);
      }
    }
  }
  for (int i = 0; i < spec->ecc_bytes_per_block; ++i) {
    for (int b = 0; b < nblocks; ++b) {
      all_codewords.push_back(blocks_ecc[static_cast<size_t>(b)][static_cast<size_t>(i)]);
    }
  }

  const int sz = spec->version * 4 + 17;
  std::vector<uint8_t> grid(static_cast<size_t>(sz * sz), 0);
  std::vector<uint8_t> is_func(static_cast<size_t>(sz * sz), 0);
  auto set_func = [&](int x, int y, bool dark) {
    if (x >= 0 && y >= 0 && x < sz && y < sz) {
      grid[static_cast<size_t>(y * sz + x)] = dark ? 1 : 0;
      is_func[static_cast<size_t>(y * sz + x)] = 1;
    }
  };

  auto draw_finder = [&](int cx, int cy) {
    for (int dy = -4; dy <= 4; ++dy) {
      for (int dx = -4; dx <= 4; ++dx) {
        const int dist = std::max(std::abs(dx), std::abs(dy));
        set_func(cx + dx, cy + dy, dist != 2 && dist != 4);
      }
    }
  };
  draw_finder(3, 3);
  draw_finder(sz - 4, 3);
  draw_finder(3, sz - 4);

  if (spec->align_pos > 0) {
    const int p = spec->align_pos;
    for (int dy = -2; dy <= 2; ++dy) {
      for (int dx = -2; dx <= 2; ++dx) {
        const int dist = std::max(std::abs(dx), std::abs(dy));
        set_func(p + dx, p + dy, dist != 1);
      }
    }
  }

  for (int i = 8; i < sz - 8; ++i) {
    set_func(i, 6, (i % 2) == 0);
    set_func(6, i, (i % 2) == 0);
  }
  set_func(8, sz - 8, true);

  // Reserve format info slots
  for (int i = 0; i <= 8; ++i) {
    if (i != 6) {
      set_func(8, i, false);
      set_func(i, 8, false);
    }
  }
  for (int i = 0; i < 8; ++i) {
    set_func(sz - 1 - i, 8, false);
    if (i < 7) set_func(8, sz - 1 - i, false);
  }

  // Place data bits in zig-zag
  size_t bit_idx = 0;
  const size_t total_bits = all_codewords.size() * 8;
  for (int right = sz - 1; right >= 1; right -= 2) {
    if (right == 6) right = 5;
    for (int vert = 0; vert < sz; ++vert) {
      for (int j = 0; j < 2; ++j) {
        const int x = right - j;
        const bool upward = ((right + 1) & 2) == 0;
        const int y = upward ? (sz - 1 - vert) : vert;
        if (!is_func[static_cast<size_t>(y * sz + x)] && bit_idx < total_bits) {
          const uint8_t b = all_codewords[bit_idx >> 3];
          grid[static_cast<size_t>(y * sz + x)] =
              static_cast<uint8_t>((b >> (7 - (bit_idx & 7))) & 1u);
          ++bit_idx;
        }
      }
    }
  }

  auto apply_mask_and_format = [&](int mask, std::vector<uint8_t>& out) {
    out = grid;
    for (int y = 0; y < sz; ++y) {
      for (int x = 0; x < sz; ++x) {
        if (is_func[static_cast<size_t>(y * sz + x)]) continue;
        bool invert = false;
        switch (mask) {
          case 0: invert = ((x + y) % 2) == 0; break;
          case 1: invert = (y % 2) == 0; break;
          case 2: invert = (x % 3) == 0; break;
          case 3: invert = ((x + y) % 3) == 0; break;
          case 4: invert = ((x / 3 + y / 2) % 2) == 0; break;
          case 5: invert = ((x * y) % 2 + (x * y) % 3) == 0; break;
          case 6: invert = (((x * y) % 2 + (x * y) % 3) % 2) == 0; break;
          case 7: invert = (((x + y) % 2 + (x * y) % 3) % 2) == 0; break;
        }
        if (invert) out[static_cast<size_t>(y * sz + x)] ^= 1u;
      }
    }
    // Format bits for Level M (00) + mask (3 bits), BCH(15,5) + XOR 0x5412
    const uint32_t data = static_cast<uint32_t>(mask) & 7u;  // Level M = 0
    uint32_t rem = data;
    for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    const uint32_t bits15 = ((data << 10) | rem) ^ 0x5412u;
    auto put_fmt = [&](int x, int y, int idx) {
      out[static_cast<size_t>(y * sz + x)] =
          static_cast<uint8_t>((bits15 >> idx) & 1u);
    };
    for (int i = 0; i <= 5; ++i) put_fmt(8, i, i);
    put_fmt(8, 7, 6);
    put_fmt(8, 8, 7);
    put_fmt(7, 8, 8);
    for (int i = 9; i < 15; ++i) put_fmt(14 - i, 8, i);
    for (int i = 0; i < 8; ++i) put_fmt(sz - 1 - i, 8, i);
    for (int i = 8; i < 15; ++i) put_fmt(8, sz - 15 + i, i);
  };

  int best_mask = 0;
  int best_penalty = 1 << 30;
  std::vector<uint8_t> best_grid;
  std::vector<uint8_t> candidate_grid;
  for (int mask = 0; mask < 8; ++mask) {
    apply_mask_and_format(mask, candidate_grid);
    int penalty = 0;
    for (int y = 0; y < sz; ++y) {
      int run = 1;
      for (int x = 1; x < sz; ++x) {
        if (candidate_grid[static_cast<size_t>(y * sz + x)] ==
            candidate_grid[static_cast<size_t>(y * sz + x - 1)]) {
          ++run;
          if (run == 5) penalty += 3;
          else if (run > 5) ++penalty;
        } else {
          run = 1;
        }
      }
    }
    for (int x = 0; x < sz; ++x) {
      int run = 1;
      for (int y = 1; y < sz; ++y) {
        if (candidate_grid[static_cast<size_t>(y * sz + x)] ==
            candidate_grid[static_cast<size_t>((y - 1) * sz + x)]) {
          ++run;
          if (run == 5) penalty += 3;
          else if (run > 5) ++penalty;
        } else {
          run = 1;
        }
      }
    }
    if (penalty < best_penalty) {
      best_penalty = penalty;
      best_mask = mask;
      best_grid = candidate_grid;
    }
  }
  (void)best_mask;
  return QrBitmap{sz, std::move(best_grid)};
}

}  // namespace crossdesk::qr

#endif
