// See portraits.h. Formats (docs/NOTES-RE.fr.md):
// - assets.pka: package directory -> files by hash -> {offset, sizes, 4 = LZ4};
// - .pkg: u32 0, u32 n, n entries of 0x50 bytes (name[0x40], size, stored size, offset, 4 = LZ4);
// - .phyre texture: header, then BC7 blocks, bottom-up.
#include "portraits.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <vector>

#include "addresses.h"
#include "bc7_tables.h"
#include "enemies.h"
#include "game_internal.h"
#include "log.h"

namespace portraits {
namespace {

using Bytes = std::vector<uint8_t>;

// End of every package made here: the uninstaller only deletes files that have it, and a new
// version of the mod makes its own again.
// Two versions: made from the game's art, or with the player's picture of that enemy (LoadPicture).
const char kMark[] = "CS3FreeParty-portrait-6a", kMarkPicture[] = "CS3FreeParty-portrait-6b";
// Put there by tools/cs4_pack.py: the drawings of Cold Steel IV, better than anything made here.
const char kMarkCs4[] = "CS3FreeParty-portrait-c4";
static_assert(sizeof(kMark) == sizeof(kMarkPicture));

bool WriteFileAll(const std::wstring& path, const Bytes& data) {
  HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;
  DWORD put = 0;
  bool ok = WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &put, nullptr) && put == data.size();
  CloseHandle(f);
  return ok;
}

bool ReadFileAll(const std::wstring& path, Bytes* data) {
  HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;
  data->resize(GetFileSize(f, nullptr) & 0xFFFFFF);
  DWORD got = 0;
  const bool ok = ReadFile(f, data->data(), static_cast<DWORD>(data->size()), &got, nullptr) && got == data->size() && got;
  CloseHandle(f);
  return ok;
}

uint32_t U32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }

bool Lz4Decompress(const uint8_t* src, size_t len, size_t usize, Bytes* out) {
  out->assign(usize, 0);
  size_t ip = 0, op = 0;
  while (ip < len) {
    const uint8_t token = src[ip++];
    size_t lit = token >> 4;
    if (lit == 15)
      for (uint8_t b = 255; b == 255 && ip < len;) lit += (b = src[ip++]);
    if (ip + lit > len || op + lit > usize) return false;
    memcpy(out->data() + op, src + ip, lit);
    ip += lit;
    op += lit;
    if (ip >= len) break;
    if (ip + 2 > len) return false;
    const size_t off = src[ip] | (src[ip + 1] << 8);
    ip += 2;
    size_t ml = token & 15;
    if (ml == 15)
      for (uint8_t b = 255; b == 255 && ip < len;) ml += (b = src[ip++]);
    ml += 4;
    if (off == 0 || off > op || op + ml > usize) return false;
    for (size_t k = 0; k < ml; ++k, ++op) (*out)[op] = (*out)[op - off];
  }
  return op == usize;
}

// --- packages ----------------------------------------------------------------------------
// --- images ------------------------------------------------------------------------------

struct Img {
  int w = 0, h = 0;
  std::vector<uint8_t> px;  // RGBA, top-down
  Img() = default;
  Img(int width, int height) : w(width), h(height), px(static_cast<size_t>(width) * height * 4, 0) {}
  uint8_t* at(int x, int y) { return px.data() + (static_cast<size_t>(y) * w + x) * 4; }
  const uint8_t* at(int x, int y) const { return px.data() + (static_cast<size_t>(y) * w + x) * 4; }
};

void FlipV(Img* im) {
  const size_t row = static_cast<size_t>(im->w) * 4;
  std::vector<uint8_t> tmp(row);
  for (int y = 0; y < im->h / 2; ++y) {
    uint8_t* a = im->at(0, y);
    uint8_t* b = im->at(0, im->h - 1 - y);
    memcpy(tmp.data(), a, row);
    memcpy(a, b, row);
    memcpy(b, tmp.data(), row);
  }
}

Img Crop(const Img& src, int x0, int y0, int x1, int y1) {  // outside = transparent
  Img out(x1 - x0, y1 - y0);
  for (int y = y0; y < y1; ++y)
    for (int x = x0; x < x1; ++x)
      if (x >= 0 && y >= 0 && x < src.w && y < src.h) memcpy(out.at(x - x0, y - y0), src.at(x, y), 4);
  return out;
}

// Separable resampling, triangle filter widened when shrinking, on premultiplied alpha.
Img Resize(const Img& src, int nw, int nh) {
  if (nw == src.w && nh == src.h) return src;
  auto pass = [](const std::vector<float>& in, int w, int h, int nw, bool horizontal, std::vector<float>* out) {
    const int n = horizontal ? w : h, m = horizontal ? h : w;
    const float scale = static_cast<float>(nw) / n;
    const float support = scale < 1.0f ? 1.0f / scale : 1.0f;
    out->assign(static_cast<size_t>(nw) * m * 4, 0.0f);
    for (int i = 0; i < nw; ++i) {
      const float center = (i + 0.5f) / scale;
      const int lo = std::max(0, static_cast<int>(std::floor(center - support)));
      const int hi = std::min(n - 1, static_cast<int>(std::ceil(center + support)));
      std::vector<float> wts;
      float sum = 0.0f;
      for (int j = lo; j <= hi; ++j) {
        const float wt = std::max(0.0f, 1.0f - std::fabs((j + 0.5f - center) / support));
        wts.push_back(wt);
        sum += wt;
      }
      if (sum <= 0.0f) continue;
      for (int k = 0; k < m; ++k) {
        float acc[4] = {};
        for (int j = lo; j <= hi; ++j) {
          const float wt = wts[j - lo] / sum;
          const size_t idx = horizontal ? (static_cast<size_t>(k) * w + j) * 4 : (static_cast<size_t>(j) * w + k) * 4;
          for (int c = 0; c < 4; ++c) acc[c] += in[idx + c] * wt;
        }
        const size_t o = horizontal ? (static_cast<size_t>(k) * nw + i) * 4 : (static_cast<size_t>(i) * w + k) * 4;
        for (int c = 0; c < 4; ++c) (*out)[o + c] = acc[c];
      }
    }
  };
  std::vector<float> a(src.px.size());
  for (size_t i = 0; i < src.px.size(); i += 4) {
    const float al = src.px[i + 3] / 255.0f;
    a[i] = src.px[i] * al;
    a[i + 1] = src.px[i + 1] * al;
    a[i + 2] = src.px[i + 2] * al;
    a[i + 3] = src.px[i + 3];
  }
  std::vector<float> b, c;
  pass(a, src.w, src.h, nw, true, &b);    // nw x h
  pass(b, nw, src.h, nh, false, &c);      // nw x nh
  Img out(nw, nh);
  for (size_t i = 0; i < out.px.size(); i += 4) {
    const float al = c[i + 3];
    const float k = al > 0.01f ? 255.0f / al : 0.0f;
    for (int ch = 0; ch < 3; ++ch) out.px[i + ch] = static_cast<uint8_t>(std::clamp(c[i + ch] * k + 0.5f, 0.0f, 255.0f));
    out.px[i + 3] = static_cast<uint8_t>(std::clamp(al + 0.5f, 0.0f, 255.0f));
  }
  return out;
}

void Over(Img* dst, const Img& src, int ox, int oy) {  // alpha composite, src over dst
  for (int y = 0; y < src.h; ++y) {
    const int dy = y + oy;
    if (dy < 0 || dy >= dst->h) continue;
    for (int x = 0; x < src.w; ++x) {
      const int dx = x + ox;
      if (dx < 0 || dx >= dst->w) continue;
      const uint8_t* s = src.at(x, y);
      uint8_t* d = dst->at(dx, dy);
      const float sa = s[3] / 255.0f, da = d[3] / 255.0f;
      const float oa = sa + da * (1.0f - sa);
      if (oa <= 0.0f) {
        memset(d, 0, 4);
        continue;
      }
      for (int c = 0; c < 3; ++c) d[c] = static_cast<uint8_t>((s[c] * sa + d[c] * da * (1.0f - sa)) / oa + 0.5f);
      d[3] = static_cast<uint8_t>(oa * 255.0f + 0.5f);
    }
  }
}

bool AlphaBox(const Img& im, int thr, int* x0, int* y0, int* x1, int* y1) {
  *x0 = im.w; *y0 = im.h; *x1 = -1; *y1 = -1;
  for (int y = 0; y < im.h; ++y)
    for (int x = 0; x < im.w; ++x)
      if (im.at(x, y)[3] > thr) {
        *x0 = std::min(*x0, x); *x1 = std::max(*x1, x);
        *y0 = std::min(*y0, y); *y1 = std::max(*y1, y);
      }
  ++*x1;
  ++*y1;
  return *x1 > 0;
}
Img Sharpen(const Img& src, float amount) {
  Img out = src;
  for (int y = 1; y + 1 < src.h; ++y)
    for (int x = 1; x + 1 < src.w; ++x) {
      const uint8_t* c = src.at(x, y);
      if (c[3] == 0) continue;
      uint8_t* o = out.at(x, y);
      for (int ch = 0; ch < 3; ++ch) {
        float blur = 0.0f, wsum = 0.0f;
        for (int dy = -1; dy <= 1; ++dy)
          for (int dx = -1; dx <= 1; ++dx) {
            const uint8_t* n = src.at(x + dx, y + dy);
            const float w = static_cast<float>((dx ? 1 : 2) * (dy ? 1 : 2)) * (n[3] / 255.0f);
            blur += n[ch] * w;
            wsum += w;
          }
        if (wsum <= 0.0f) continue;
        const float v = c[ch] + amount * (c[ch] - blur / wsum);
        o[ch] = static_cast<uint8_t>(std::min(255.0f, std::max(0.0f, v + 0.5f)));
      }
    }
  return out;
}
// Text in Georgia (bold, italic as asked), vertical gradient, outline, cut to its box.
Img TextImage(const std::wstring& text, int size, const uint8_t top[3], const uint8_t bottom[3],
              const uint8_t outline[3], bool italic, int stroke) {
  HDC dc = CreateCompatibleDC(nullptr);
  HFONT font = CreateFontW(-size, 0, 0, 0, FW_BOLD, italic, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0,
                           ANTIALIASED_QUALITY, 0, L"Georgia");
  HGDIOBJ old = SelectObject(dc, font);
  SIZE ext{};
  GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &ext);
  const int pad = stroke + size / 3 + 2;
  const int w = ext.cx + 2 * pad, h = ext.cy + 2 * pad;
  BITMAPINFO bi{};
  bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
  bi.bmiHeader.biWidth = w;
  bi.bmiHeader.biHeight = -h;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  auto render = [&](int radius, std::vector<uint8_t>* cover) {
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ ob = SelectObject(dc, bmp);
    memset(bits, 0, static_cast<size_t>(w) * h * 4);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    for (int dy = -radius; dy <= radius; ++dy)
      for (int dx = -radius; dx <= radius; ++dx)
        if (dx * dx + dy * dy <= radius * radius)
          TextOutW(dc, pad + dx, pad + dy, text.c_str(), static_cast<int>(text.size()));
    GdiFlush();
    cover->resize(static_cast<size_t>(w) * h);
    for (size_t i = 0; i < cover->size(); ++i) (*cover)[i] = static_cast<const uint8_t*>(bits)[i * 4 + 1];
    SelectObject(dc, ob);
    DeleteObject(bmp);
  };
  std::vector<uint8_t> fill, edge;
  render(0, &fill);
  render(stroke, &edge);
  SelectObject(dc, old);
  DeleteObject(font);
  DeleteDC(dc);
  Img out(w, h);
  for (int y = 0; y < h; ++y) {
    const float k = static_cast<float>(y) / std::max(1, h - 1);
    for (int x = 0; x < w; ++x) {
      uint8_t* p = out.at(x, y);
      const float f = fill[static_cast<size_t>(y) * w + x] / 255.0f, e = edge[static_cast<size_t>(y) * w + x] / 255.0f;
      for (int c = 0; c < 3; ++c) {
        const float g = top[c] + (bottom[c] - top[c]) * k;
        p[c] = static_cast<uint8_t>(outline[c] * (1.0f - f) + g * f + 0.5f);
      }
      p[3] = static_cast<uint8_t>(std::max(e, f) * 255.0f + 0.5f);
    }
  }
  int x0, y0, x1, y1;
  if (AlphaBox(out, 8, &x0, &y0, &x1, &y1)) out = Crop(out, x0 - 1, y0 - 1, x1 + 1, y1 + 1);
  return out;
}
// BC7 (D3D11): 8 modes, partitions of 2 or 3 subsets, optional rotation and index selection.
struct Bc7Mode {
  int ns, pb, rb, isb, cb, ab, epb, spb, ib, ib2;
};
const Bc7Mode kBc7[8] = {
    {3, 4, 0, 0, 4, 0, 1, 0, 3, 0}, {2, 6, 0, 0, 6, 0, 0, 1, 3, 0}, {3, 6, 0, 0, 5, 0, 0, 0, 2, 0},
    {2, 6, 0, 0, 7, 0, 1, 0, 2, 0}, {1, 0, 2, 1, 5, 6, 0, 0, 2, 3}, {1, 0, 2, 0, 7, 8, 0, 0, 2, 2},
    {1, 0, 0, 0, 7, 7, 1, 0, 4, 0}, {2, 6, 0, 0, 5, 5, 1, 0, 2, 0}};
const uint8_t kW2[4] = {0, 21, 43, 64};
const uint8_t kW3[8] = {0, 9, 18, 27, 37, 46, 55, 64};
const uint8_t kW4[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};

const uint8_t* Weights(int bits) { return bits == 2 ? kW2 : bits == 3 ? kW3 : kW4; }

void Bc7Block(const uint8_t* b, uint8_t out[16][4]) {
  uint64_t lo = 0, hi = 0;
  memcpy(&lo, b, 8);
  memcpy(&hi, b + 8, 8);
  int pos = 0;
  auto read = [&](int n) -> uint32_t {
    uint32_t v = 0;
    for (int i = 0; i < n; ++i, ++pos) {
      const uint64_t word = pos < 64 ? lo : hi;
      v |= static_cast<uint32_t>((word >> (pos & 63)) & 1) << i;
    }
    return v;
  };
  int mode = 0;
  while (mode < 8 && !(b[0] & (1 << mode))) ++mode;
  if (mode == 8) {
    memset(out, 0, 64);
    return;
  }
  read(mode + 1);
  const Bc7Mode& m = kBc7[mode];
  const int part = static_cast<int>(read(m.pb)), rot = static_cast<int>(read(m.rb)), isb = static_cast<int>(read(m.isb));
  int ep[6][4] = {};
  for (int c = 0; c < 3; ++c)
    for (int e = 0; e < m.ns * 2; ++e) ep[e][c] = static_cast<int>(read(m.cb));
  if (m.ab)
    for (int e = 0; e < m.ns * 2; ++e) ep[e][3] = static_cast<int>(read(m.ab));
  int pbit[6] = {};
  bool hasP = m.epb || m.spb;
  if (m.epb)
    for (int e = 0; e < m.ns * 2; ++e) pbit[e] = static_cast<int>(read(1));
  if (m.spb)
    for (int s = 0; s < m.ns; ++s) pbit[2 * s] = pbit[2 * s + 1] = static_cast<int>(read(1));
  for (int e = 0; e < m.ns * 2; ++e)
    for (int c = 0; c < 4; ++c) {
      int bits = c < 3 ? m.cb : m.ab;
      if (bits == 0) {
        ep[e][c] = 255;
        continue;
      }
      int v = ep[e][c];
      if (hasP) {
        v = (v << 1) | pbit[e];
        ++bits;
      }
      v <<= 8 - bits;
      v |= v >> bits;
      ep[e][c] = v & 255;
    }
  auto subset = [&](int i) -> int {
    return m.ns == 2 ? kPartition2[part][i] : m.ns == 3 ? kPartition3[part][i] : 0;
  };
  auto anchor = [&](int i) -> bool {
    if (i == 0) return true;
    if (m.ns == 2) return i == kAnchor2[part];
    if (m.ns == 3) return i == kAnchor3a[part] || i == kAnchor3b[part];
    return false;
  };
  int idx1[16], idx2[16] = {};
  for (int i = 0; i < 16; ++i) idx1[i] = static_cast<int>(read(m.ib - (anchor(i) ? 1 : 0)));
  if (m.ib2)
    for (int i = 0; i < 16; ++i) idx2[i] = static_cast<int>(read(m.ib2 - (i == 0 ? 1 : 0)));
  for (int i = 0; i < 16; ++i) {
    const int s = subset(i);
    const int* e0 = ep[2 * s];
    const int* e1 = ep[2 * s + 1];
    int cw, aw;
    if (!m.ib2) {
      cw = aw = Weights(m.ib)[idx1[i]];
    } else if (!isb) {
      cw = Weights(m.ib)[idx1[i]];
      aw = Weights(m.ib2)[idx2[i]];
    } else {
      cw = Weights(m.ib2)[idx2[i]];
      aw = Weights(m.ib)[idx1[i]];
    }
    for (int c = 0; c < 3; ++c) out[i][c] = static_cast<uint8_t>(((64 - cw) * e0[c] + cw * e1[c] + 32) >> 6);
    out[i][3] = static_cast<uint8_t>(((64 - aw) * e0[3] + aw * e1[3] + 32) >> 6);
    if (rot) std::swap(out[i][3], out[i][rot - 1]);
  }
}

// One BC7 block in mode 6 (two RGBA ends, 16 steps): enough for drawings.
void EncodeBlock(const uint8_t px[16][4], uint8_t* out) {
  float mean[4] = {}, axis[4] = {1, 1, 1, 1}, cov[4][4] = {};
  for (int i = 0; i < 16; ++i)
    for (int c = 0; c < 4; ++c) mean[c] += px[i][c] / 16.0f;
  for (int i = 0; i < 16; ++i)
    for (int a = 0; a < 4; ++a)
      for (int b = 0; b < 4; ++b) cov[a][b] += (px[i][a] - mean[a]) * (px[i][b] - mean[b]);
  for (int turn = 0; turn < 6; ++turn) {  // main direction of the 16 colours
    float next[4] = {}, big = 0;
    for (int a = 0; a < 4; ++a) {
      for (int b = 0; b < 4; ++b) next[a] += cov[a][b] * axis[b];
      big = std::max(big, std::fabs(next[a]));
    }
    if (big < 1e-3f) break;
    for (int a = 0; a < 4; ++a) axis[a] = next[a] / big;
  }
  float len = 0, lo = 1e9f, hi = -1e9f;
  for (float a : axis) len += a * a;
  for (int i = 0; i < 16; ++i) {
    float t = 0;
    for (int c = 0; c < 4; ++c) t += (px[i][c] - mean[c]) * axis[c];
    lo = std::min(lo, t / len);
    hi = std::max(hi, t / len);
  }
  int end[2][4], p[2];
  for (int e = 0; e < 2; ++e) {  // 7 bits per channel and one low bit shared by the four
    float best = 1e9f;
    for (int low = 0; low < 2; ++low) {
      float err = 0;
      int q[4];
      for (int c = 0; c < 4; ++c) {
        const float v = std::clamp(mean[c] + axis[c] * (e ? hi : lo), 0.0f, 255.0f);
        q[c] = std::clamp(static_cast<int>(std::lround((v - low) / 2)), 0, 127);
        err += (q[c] * 2 + low - v) * (q[c] * 2 + low - v);
      }
      if (err < best) {
        best = err;
        p[e] = low;
        memcpy(end[e], q, sizeof(q));
      }
    }
  }
  int idx[16];
  float a[4], d[4], dd = 0;
  for (int c = 0; c < 4; ++c) {
    a[c] = static_cast<float>(end[0][c] * 2 + p[0]);
    d[c] = end[1][c] * 2 + p[1] - a[c];
    dd += d[c] * d[c];
  }
  for (int i = 0; i < 16; ++i) {
    float t = 0;
    for (int c = 0; c < 4; ++c) t += (px[i][c] - a[c]) * d[c];
    const float w = dd > 0 ? t / dd * 64 : 0;
    idx[i] = 0;
    for (int k = 1; k < 16; ++k)
      if (std::fabs(kW4[k] - w) < std::fabs(kW4[idx[i]] - w)) idx[i] = k;
  }
  if (idx[0] >= 8) {  // the first index has no high bit
    std::swap(end[0], end[1]);
    std::swap(p[0], p[1]);
    for (int& i : idx) i = 15 - i;
  }
  uint64_t w[2] = {};
  int pos = 0;
  auto put = [&](uint32_t v, int n) {
    for (int i = 0; i < n; ++i, ++pos) w[pos >> 6] |= static_cast<uint64_t>((v >> i) & 1) << (pos & 63);
  };
  put(0x40, 7);
  for (int c = 0; c < 4; ++c)
    for (int e = 0; e < 2; ++e) put(end[e][c], 7);
  put(p[0], 1);
  put(p[1], 1);
  for (int i = 0; i < 16; ++i) put(idx[i], i ? 4 : 3);
  memcpy(out, w, 16);
}

// --- textures and archives ------------------------------------------------------------------

struct Entry {
  std::string name;
  Bytes data;
};

// Size and place of the pixels: the two sizes are just before the last "PTexture2D", the format
// just after it, the pixels at the end of the file.
bool TextureOf(const Bytes& d, int* w, int* h, size_t* pixels) {
  static const char kClass[] = "PTexture2D";
  for (size_t i = d.size() < 64 ? 0 : d.size() - 64; i-- > 8;) {
    if (memcmp(d.data() + i, kClass, sizeof(kClass)) != 0) continue;
    *w = static_cast<int>(U32(d.data() + i - 8));
    *h = static_cast<int>(U32(d.data() + i - 4));
    if (memcmp(d.data() + i + sizeof(kClass), "BC7", 4) != 0 || *w < 4 || *h < 4 || *w > 4096 || *h > 4096) return false;
    const size_t size = static_cast<size_t>(*w) * *h;
    if (size >= d.size()) return false;
    *pixels = d.size() - size;
    return true;
  }
  return false;
}

bool Decode(const Bytes& d, Img* out) {
  int w, h;
  size_t at;
  if (!TextureOf(d, &w, &h, &at)) return false;
  *out = Img(w, h);
  for (int by = 0; by < h / 4; ++by)
    for (int bx = 0; bx < w / 4; ++bx, at += 16) {
      uint8_t px[16][4];
      Bc7Block(d.data() + at, px);
      for (int i = 0; i < 16; ++i) memcpy(out->at(bx * 4 + i % 4, by * 4 + i / 4), px[i], 4);
    }
  FlipV(out);
  return true;
}

// Replaces the pixels of a texture file.
bool Encode(Img im, Bytes* d) {
  int w, h;
  size_t at;
  if (!TextureOf(*d, &w, &h, &at) || im.w != w || im.h != h) return false;
  FlipV(&im);
  for (int by = 0; by < h / 4; ++by)
    for (int bx = 0; bx < w / 4; ++bx, at += 16) {
      uint8_t px[16][4];
      bool empty = true;
      for (int i = 0; i < 16; ++i) {
        memcpy(px[i], im.at(bx * 4 + i % 4, by * 4 + i / 4), 4);
        empty &= px[i][3] == 0;
      }
      if (empty) memset(px, 0, sizeof(px));
      EncodeBlock(px, d->data() + at);
    }
  return true;
}

// Same for a texture followed by its smaller copies, half the size each time.
bool EncodeAll(Img im, Bytes* d) {
  int w, h;
  size_t at, size = 0;
  if (!TextureOf(*d, &w, &h, &at) || im.w != w || im.h != h || w != h) return false;
  auto blocks = [](int n) { return static_cast<size_t>((n + 3) / 4); };
  for (int n = w; n; n /= 2) size += blocks(n) * blocks(n) * 16;
  if (size >= d->size()) return false;
  uint8_t* out = d->data() + d->size() - size;
  for (int n = w; n; n /= 2) {
    if (n != w) im = Resize(im, n, n);
    Img level = im;
    FlipV(&level);
    for (size_t by = 0; by < blocks(n); ++by)
      for (size_t bx = 0; bx < blocks(n); ++bx, out += 16) {
        uint8_t px[16][4];
        bool empty = true;
        for (int i = 0; i < 16; ++i) {
          memcpy(px[i], level.at(std::min<int>(n - 1, static_cast<int>(bx) * 4 + i % 4), std::min<int>(n - 1, static_cast<int>(by) * 4 + i / 4)), 4);
          empty &= px[i][3] == 0;
        }
        if (empty) memset(px, 0, sizeof(px));
        EncodeBlock(px, out);
      }
  }
  return true;
}

// Plain greedy LZ4: these images are mostly empty.
Bytes Lz4Compress(const Bytes& in) {
  Bytes out;
  std::vector<uint32_t> last(1 << 16, 0);
  const size_t n = in.size();
  auto length = [&](size_t v) {
    for (; v >= 255; v -= 255) out.push_back(255);
    out.push_back(static_cast<uint8_t>(v));
  };
  size_t i = 0, from = 0;
  while (i + 12 < n) {  // the format wants the last bytes stored as they are
    uint32_t& slot = last[(U32(in.data() + i) * 2654435761u) >> 16];
    const size_t c = slot;
    slot = static_cast<uint32_t>(i + 1);
    if (!c || i - (c - 1) > 0xFFFF || U32(in.data() + c - 1) != U32(in.data() + i)) {
      ++i;
      continue;
    }
    size_t m = 4;
    while (i + m + 5 < n && in[c - 1 + m] == in[i + m]) ++m;
    const size_t lit = i - from, off = i - (c - 1);
    out.push_back(static_cast<uint8_t>(std::min<size_t>(lit, 15) << 4 | std::min<size_t>(m - 4, 15)));
    if (lit >= 15) length(lit - 15);
    out.insert(out.end(), in.begin() + from, in.begin() + i);
    out.push_back(static_cast<uint8_t>(off));
    out.push_back(static_cast<uint8_t>(off >> 8));
    if (m - 4 >= 15) length(m - 4 - 15);
    from = i += m;
  }
  const size_t lit = n - from;
  out.push_back(static_cast<uint8_t>(std::min<size_t>(lit, 15) << 4));
  if (lit >= 15) length(lit - 15);
  out.insert(out.end(), in.begin() + from, in.end());
  return out;
}

bool WritePkg(const std::wstring& path, const std::vector<Entry>& files, const char* mark) {
  Bytes out(8 + 0x50 * files.size());
  const uint32_t n = static_cast<uint32_t>(files.size());
  memcpy(out.data() + 4, &n, 4);
  for (size_t k = 0; k < files.size(); ++k) {
    const Bytes z = Lz4Compress(files[k].data);
    const uint32_t v[4] = {static_cast<uint32_t>(files[k].data.size()), static_cast<uint32_t>(z.size()),
                           static_cast<uint32_t>(out.size()), 4};
    uint8_t* e = out.data() + 8 + k * 0x50;
    memcpy(e, files[k].name.c_str(), std::min<size_t>(files[k].name.size(), 0x3F));
    memcpy(e + 0x40, v, 16);
    out.insert(out.end(), z.begin(), z.end());
  }
  out.insert(out.end(), mark, mark + sizeof(kMark));
  // Never half a file under the real name, even if the game is closed meanwhile.
  const std::wstring tmp = path + L".tmp";
  return WriteFileAll(tmp, out) && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
}

// `mark` null: only Cold Steel IV's.
bool IsCurrent(const std::wstring& path, const char* mark) {
  HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;
  char tail[sizeof(kMark)] = {};
  DWORD got = 0;
  SetFilePointer(f, -static_cast<LONG>(sizeof(kMark)), nullptr, FILE_END);
  const bool ok = ReadFile(f, tail, sizeof(tail), &got, nullptr) && got == sizeof(tail) &&
                  ((mark && memcmp(tail, mark, sizeof(kMark)) == 0) || memcmp(tail, kMarkCs4, sizeof(kMark)) == 0);
  CloseHandle(f);
  return ok;
}

class Archive {
 public:
  ~Archive() {
    if (f_ != INVALID_HANDLE_VALUE) CloseHandle(f_);
  }
  bool Open(const std::wstring& path) {
    folder_ = path.substr(0, path.find_last_of(L'\\') + 1);
    f_ = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    uint8_t h[36];
    if (f_ == INVALID_HANDLE_VALUE || !Read(h, 8) || U32(h) != 0x7FF7CF0D) return false;
    const uint32_t packages = U32(h + 4);
    if (packages > 100000) return false;
    for (uint32_t i = 0; i < packages; ++i) {
      if (!Read(h, 36) || U32(h + 32) > 10000) return false;
      std::string name(reinterpret_cast<char*>(h), strnlen(reinterpret_cast<char*>(h), 32));
      Bytes files(96 * static_cast<size_t>(U32(h + 32)));
      if (!Read(files.data(), files.size())) return false;
      if (name.compare(0, 2, "I_") == 0) packages_[name] = std::move(files);  // images only
    }
    if (!Read(h, 4) || U32(h) > 1000000) return false;
    Bytes t(52 * static_cast<size_t>(U32(h)));
    if (!Read(t.data(), t.size())) return false;
    for (size_t i = 0; i < t.size(); i += 52)
      places_[std::string(reinterpret_cast<char*>(t.data() + i), 32)] = Bytes(t.begin() + i + 32, t.begin() + i + 52);
    return true;
  }
  bool Has(const std::string& name) const { return packages_.count(name + ".pkg") != 0; }
  bool Package(const std::string& name, std::vector<Entry>* out) {
    const auto it = packages_.find(name + ".pkg");
    if (it == packages_.end()) return Loose(name, out);
    for (size_t i = 0; i < it->second.size(); i += 96) {
      const char* f = reinterpret_cast<const char*>(it->second.data() + i);
      const auto place = places_.find(std::string(f + 64, 32));
      if (place == places_.end()) return false;
      LARGE_INTEGER off;
      memcpy(&off, place->second.data(), 8);
      const uint32_t stored = U32(place->second.data() + 8), size = U32(place->second.data() + 12), kind = U32(place->second.data() + 16);
      if (stored > (64u << 20) || size > (64u << 20) || !SetFilePointerEx(f_, off, nullptr, FILE_BEGIN)) return false;
      Bytes z(stored);
      Entry e{std::string(f, strnlen(f, 64)), {}};
      if (!Read(z.data(), stored) || (kind != 4 && kind != 0)) return false;
      if (kind == 0) e.data = std::move(z);
      else if (!Lz4Decompress(z.data(), z.size(), size, &e.data)) return false;
      out->push_back(std::move(e));
    }
    return true;
  }
  bool Texture(const std::string& name, Img* out) {
    std::vector<Entry> files;
    if (!Package(name, &files)) return false;
    for (const auto& f : files)
      if (f.name.size() > 6 && f.name.compare(f.name.size() - 6, 6, ".phyre") == 0) return Decode(f.data, out);
    return false;
  }

 private:
  // A file of its own next to the archive: Osborne's drawing, from the Cold Steel IV pack.
  bool Loose(const std::string& name, std::vector<Entry>* out) {
    Bytes d;
    if (!ReadFileAll(folder_ + std::wstring(name.begin(), name.end()) + L".pkg", &d) || d.size() < 8) return false;
    const uint32_t n = U32(d.data() + 4);
    if (n > 100 || d.size() < 8 + size_t{n} * 0x50) return false;
    for (uint32_t i = 0; i < n; ++i) {
      const char* f = reinterpret_cast<const char*>(d.data() + 8 + i * 0x50);
      const uint8_t* v = d.data() + 8 + i * 0x50 + 0x40;
      const uint32_t size = U32(v), stored = U32(v + 4), at = U32(v + 8);
      Entry e{std::string(f, strnlen(f, 64)), {}};
      if (at > d.size() || stored > d.size() - at || size > (64u << 20) || !Lz4Decompress(d.data() + at, stored, size, &e.data)) return false;
      out->push_back(std::move(e));
    }
    return n != 0;
  }
  bool Read(void* p, size_t n) {
    DWORD got = 0;
    return n == 0 || (ReadFile(f_, p, static_cast<DWORD>(n), &got, nullptr) && got == n);
  }
  HANDLE f_ = INVALID_HANDLE_VALUE;
  std::wstring folder_;
  std::map<std::string, Bytes> packages_, places_;
};

// --- the art ----------------------------------------------------------------------------------

// Where each enemy's best drawing is, and where their face is in it.
enum Source {
  kCutIn,  // I_BTLCBC: the S-craft cut-in, 2048 x 2048
  kRush,   // I_EFC: the S-craft's own effect, drawn around the sides of its sheet
  kNote    // I_NOTE_BT: the notebook's 256 x 256 card, on its hexagon background
};
// These are small: the player's own picture, if any, is used everywhere.
bool IsPoor(Source s) { return s == kNote; }
struct Face {
  uint16_t id;
  Source source;
  float x, y, size;  // centre of the face, height of the head
};
const Face kFaces[] = {
    {28, kCutIn, 960, 800, 800},   {29, kCutIn, 960, 820, 900},  {30, kCutIn, 1060, 830, 800},
    {31, kCutIn, 1080, 930, 760},  {32, kCutIn, 980, 830, 900},  {33, kRush, 1370, 634, 440},
    {34, kRush, 1300, 554, 420},   {35, kRush, 1380, 704, 340},  {36, kNote, 122, 62, 80},
    {37, kNote, 118, 62, 80},      {38, kNote, 130, 61, 68},     {39, kRush, 480, 484, 560},
    {40, kCutIn, 1025, 900, 860},  {41, kCutIn, 1000, 850, 740}, {42, kCutIn, 985, 850, 700},  {43, kCutIn, 1072, 860, 680},
};

// With the Cold Steel IV files: its cut-ins, large and seen from the front.
const Face kFacesCs4[] = {{35, kCutIn, 1030, 880, 800}, {36, kCutIn, 1060, 900, 820}, {37, kCutIn, 980, 890, 820}, {39, kCutIn, 1030, 870, 760}};

const Face* FaceOf(uint16_t id) {
  if (enemies::g_hasPack)
    for (const auto& f : kFacesCs4)
      if (f.id == id) return &f;
  for (const auto& f : kFaces)
    if (f.id == id) return &f;
  return nullptr;
}

struct Art {
  Img im;
  float x, y, size;
};

// The notebook's card without its background: what is reached from the border through colours like
// the background's of the same row (or lighter: the hexagons).
void CutOut(Img* im) {
  const int w = im->w, h = im->h;
  std::vector<uint8_t> out(static_cast<size_t>(w) * h, 0);  // 1 = background
  std::vector<std::pair<int, int>> todo;
  std::vector<int> back(static_cast<size_t>(h) * 3, 255);
  for (int y = 0; y < h; ++y)
    for (int c = 0; c < 3; ++c) {
      std::vector<int> v;
      for (int x = 12; x < 34; ++x)
        for (int xx : {x, w - 1 - x})
          if (im->at(xx, y)[3] > 200) v.push_back(im->at(xx, y)[c]);
      if (v.empty()) continue;
      std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
      back[y * 3 + c] = v[v.size() / 2];
    }
  auto like = [&](int x, int y) {
    const uint8_t* p = im->at(x, y);
    if (p[3] < 250) return true;
    int lo = 999, hi = -999;
    for (int c = 0; c < 3; ++c) {
      lo = std::min(lo, p[c] - back[y * 3 + c]);
      hi = std::max(hi, p[c] - back[y * 3 + c]);
    }
    return lo > -26 && hi - lo < 40;
  };
  auto visit = [&](int x, int y) {
    if (x < 0 || y < 0 || x >= w || y >= h || out[y * w + x] || !like(x, y)) return;
    out[y * w + x] = 1;
    todo.push_back({x, y});
  };
  for (int i = 0; i < h; ++i) visit(0, i), visit(w - 1, i);
  for (int i = 0; i < w; ++i) visit(i, 0);
  while (!todo.empty()) {
    const auto [x, y] = todo.back();
    todo.pop_back();
    visit(x + 1, y), visit(x - 1, y), visit(x, y + 1), visit(x, y - 1);
  }
  // Crumbs of the hexagons: every piece but the large ones.
  std::vector<uint8_t> seen(out);
  for (int i = 0; i < w * h; ++i) {
    if (seen[i]) continue;
    std::vector<int> piece{i};
    seen[i] = 1;
    for (size_t k = 0; k < piece.size(); ++k) {
      const int x = piece[k] % w, y = piece[k] / w;
      for (const auto& [dx, dy] : {std::pair<int, int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
        const int nx = x + dx, ny = y + dy;
        if (nx < 0 || ny < 0 || nx >= w || ny >= h || seen[ny * w + nx]) continue;
        seen[ny * w + nx] = 1;
        piece.push_back(ny * w + nx);
      }
    }
    if (piece.size() < 400)
      for (int k : piece) out[k] = 1;
  }
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      uint8_t* p = im->at(x, y);
      int solid = 0;
      for (int j = -1; j <= 1; ++j)
        for (int i = -1; i <= 1; ++i) solid += !out[std::clamp(y + j, 0, h - 1) * w + std::clamp(x + i, 0, w - 1)];
      p[3] = out[y * w + x] ? 0 : static_cast<uint8_t>(p[3] * solid / 9);
    }
}

bool LoadArt(Archive& a, const Face& f, const std::string& model, Art* out) {
  out->x = f.x, out->y = f.y, out->size = f.size;
  if (f.source == kCutIn) return a.Texture("I_BTLCBC" + model, &out->im);
  if (f.source == kNote) {
    if (!a.Texture("I_NOTE_BT_CHR" + model, &out->im) || out->im.w != 256) return false;
    CutOut(&out->im);
    out->im = Crop(out->im, 0, 0, 256, 232);  // under it, the card's rounded edge
    return true;
  }
  Img sheet;
  if (!a.Texture("I_EFC" + model + "_0", &sheet) || sheet.w != 2048 || sheet.h != 2048) return false;
  out->im = Img(2048, 2048 - 690);  // above, smaller copies
  for (int y = 690; y < 2048; ++y)
    for (int x = 0; x < 2048; ++x) memcpy(out->im.at((x + 2048 - 680) % 2048, y - 690), sheet.at(x, y), 4);
  return true;
}

// A full-body drawing the player has put in bin\\x64\\CS3FreeParty-images\\<name>.png: square, framed
// like the game's own menu portraits (tools/make_images.py). GDI+ reads it; loaded only when needed.
std::wstring PicturePath(const std::wstring& game, const char* name) {
  return game + L"\\bin\\x64\\CS3FreeParty-images\\" + std::wstring(name, name + strlen(name)) + L".png";
}

bool LoadPicture(const std::wstring& path, Img* out, bool square = true) {
  struct Input { UINT32 version; void* debug; BOOL noThread, noCodecs; } input = {1, nullptr, FALSE, FALSE};
  struct Data { UINT w, h; INT stride, format; void* scan; UINT_PTR reserved; } data = {};
  HMODULE dll = LoadLibraryW(L"gdiplus.dll");
  if (!dll) return false;
  auto fn = [&](const char* n) { return reinterpret_cast<void*>(GetProcAddress(dll, n)); };
  auto startup = reinterpret_cast<int(WINAPI*)(ULONG_PTR*, const Input*, void*)>(fn("GdiplusStartup"));
  auto shutdown = reinterpret_cast<void(WINAPI*)(ULONG_PTR)>(fn("GdiplusShutdown"));
  auto open = reinterpret_cast<int(WINAPI*)(const wchar_t*, void**)>(fn("GdipCreateBitmapFromFile"));
  auto width = reinterpret_cast<int(WINAPI*)(void*, UINT*)>(fn("GdipGetImageWidth"));
  auto height = reinterpret_cast<int(WINAPI*)(void*, UINT*)>(fn("GdipGetImageHeight"));
  auto lock = reinterpret_cast<int(WINAPI*)(void*, const RECT*, UINT, INT, Data*)>(fn("GdipBitmapLockBits"));
  auto unlock = reinterpret_cast<int(WINAPI*)(void*, Data*)>(fn("GdipBitmapUnlockBits"));
  auto dispose = reinterpret_cast<int(WINAPI*)(void*)>(fn("GdipDisposeImage"));
  ULONG_PTR token = 0;
  bool ok = false;
  if (startup && shutdown && open && width && height && lock && unlock && dispose && startup(&token, &input, nullptr) == 0) {
    void* bitmap = nullptr;
    UINT w = 0, h = 0;
    if (open(path.c_str(), &bitmap) == 0 && bitmap) {
      width(bitmap, &w), height(bitmap, &h);
      const RECT all = {0, 0, static_cast<LONG>(w), static_cast<LONG>(h)};  // x, y, width, height
      if ((!square || w == h) && w >= 32 && w <= 4096 && h <= 4096 && lock(bitmap, &all, 1, 0x26200A, &data) == 0) {  // read, 32-bit ARGB
        *out = Img(static_cast<int>(w), static_cast<int>(h));
        for (UINT y = 0; y < h; ++y) {
          const uint8_t* from = static_cast<const uint8_t*>(data.scan) + static_cast<ptrdiff_t>(data.stride) * y;
          uint8_t* to = out->at(0, static_cast<int>(y));
          for (UINT x = 0; x < w; ++x, from += 4, to += 4) to[0] = from[2], to[1] = from[1], to[2] = from[0], to[3] = from[3];
        }
        unlock(bitmap, &data);
        ok = true;
      }
      dispose(bitmap);
    }
    shutdown(token);
  }
  FreeLibrary(dll);
  return ok;
}

// The picture was replaced after the package was made.
bool IsNewer(const std::wstring& picture, const std::wstring& package) {
  WIN32_FILE_ATTRIBUTE_DATA a, b;
  return GetFileAttributesExW(picture.c_str(), GetFileExInfoStandard, &a) && GetFileAttributesExW(package.c_str(), GetFileExInfoStandard, &b) &&
         CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime) > 0;
}

// The art at `scale`, its face centre at (x, y), on an empty w x h image.
Img Place(const Art& a, int w, int h, double scale, double x, double y) {
  const int x0 = std::max(0, static_cast<int>(a.x - x / scale) - 2), y0 = std::max(0, static_cast<int>(a.y - y / scale) - 2);
  const int x1 = std::min(a.im.w, static_cast<int>(a.x + (w - x) / scale) + 3), y1 = std::min(a.im.h, static_cast<int>(a.y + (h - y) / scale) + 3);
  Img out(w, h);
  if (x1 <= x0 || y1 <= y0) return out;
  const Img part = Resize(Crop(a.im, x0, y0, x1, y1), std::max(1, static_cast<int>(std::lround((x1 - x0) * scale))),
                          std::max(1, static_cast<int>(std::lround((y1 - y0) * scale))));
  Over(&out, part, static_cast<int>(std::lround(x + (x0 - a.x) * scale)), static_cast<int>(std::lround(y + (y0 - a.y) * scale)));
  return out;
}

// Multiplies the opacity by keep(x, y), 0 to 1 (outside = 0, inside = 1, edges in between).
template <typename Fn>
void Mask(Img* im, Fn keep) {
  for (int y = 0; y < im->h; ++y)
    for (int x = 0; x < im->w; ++x) {
      uint8_t* p = im->at(x, y);
      if (p[3]) p[3] = static_cast<uint8_t>(p[3] * std::clamp(keep(x + 0.5f, y + 0.5f), 0.0f, 1.0f) + 0.5f);
    }
}
float Disc(float x, float y, float cx, float cy, float r) { return r - std::hypot(x - cx, y - cy) + 0.5f; }

// Full-size menu portrait and standing battle portrait: a bust resting on the bottom edge. The
// sides, cut in the original, fade out.
Img Bust(const Art& a, int w, int h, double height, double x) {
  Art soft = a;
  const float edge = a.im.w * 0.07f;
  Mask(&soft.im, [&](float px, float) { return std::min(px, a.im.w - px) / edge; });
  const double top = std::max(0.0f, a.y - a.size * 0.6f), scale = height / (a.im.h - top);
  return Place(soft, w, h, scale, x, h - (a.im.h - a.y) * scale);
}

std::string Swap(std::string s, const std::string& a, const std::string& b) {
  for (size_t i = 0; (i = s.find(a, i)) != std::string::npos; i += b.size()) s.replace(i, a.size(), b);
  return s;
}

// Menu portrait: standing, at the place and size of the members' (measured on Rean's and Aurelia's).
// The drawings stop at the chest or the waist, and nothing longer exists in the game: up to 20 %
// larger and 45 pixels lower, so that they end behind the name panel (y = 850), and they fade out.
Img Standing(const Art& a) {
  Art soft = a;
  const float side = a.im.w * 0.07f, bottom = std::min(a.size * 0.5f, a.im.h * 0.15f);
  Mask(&soft.im, [&](float px, float py) { return std::min(std::min(px, a.im.w - px) / side, (a.im.h - py) / bottom); });
  const double below = a.im.h - a.y, need = 850 - 490;
  const double scale = 285 / a.size * std::clamp(need / (below * 285 / a.size), 1.0, 1.2);
  return Place(soft, 2048, 2048, scale, 1024, 490 + std::clamp(need - below * scale, 0.0, 45.0));
}

constexpr int kIconSize = 48, kIconColumns = 16, kIconPage = 400;  // icons 400 and up are on the second sheet
const char kIconSheet[] = "I_ICONFP";

// The game's second sheet of icons with the enemies' faces in free cells. Only the blocks of these
// cells are encoded again: the rest stays as it is.
bool BuildIcons(Archive& a, const std::vector<Img>& faces, const std::wstring& out, const char* mark) {
  std::vector<Entry> all, model;
  if (!a.Package("I_SYSTEM", &all) || !a.Package("I_CHR_F_016", &model)) return false;
  std::vector<Entry> files;
  for (auto& f : model)
    if (f.name == "asset_D3D11.xml") {
      std::string xml(f.data.begin(), f.data.end());
      xml = Swap(Swap(xml, "I_CHR_F_016", kIconSheet), "images/character/chrf_016.dds", "images/system/iconfp.dds");
      files.push_back({f.name, Bytes(xml.begin(), xml.end())});
    }
  for (auto& f : all)
    if (f.name == "icons2.dds.phyre") {
      std::string head(f.data.begin(), f.data.begin() + std::min<size_t>(f.data.size(), 2600));
      head = Swap(head, "images/system/icons2.dds", "images/system/iconfp.dds");  // same length
      std::copy(head.begin(), head.end(), f.data.begin());
      files.push_back({"iconfp.dds.phyre", std::move(f.data)});
    }
  int w, h;
  size_t at;
  if (files.size() != 2 || !TextureOf(files[1].data, &w, &h, &at) || w != 1024 || h != 512) return false;
  for (size_t i = 0; i < faces.size(); ++i) {
    if (!faces[i].w) continue;
    Img cell = faces[i];
    FlipV(&cell);
    const int n = static_cast<int>(kFirstIcon - kIconPage + i);
    const int x = n % kIconColumns * kIconSize, y = h - (n / kIconColumns + 1) * kIconSize;  // rows bottom-up
    for (int by = 0; by < kIconSize / 4; ++by)
      for (int bx = 0; bx < kIconSize / 4; ++bx) {
        uint8_t px[16][4];
        for (int k = 0; k < 16; ++k) memcpy(px[k], cell.at(bx * 4 + k % 4, by * 4 + k / 4), 4);
        EncodeBlock(px, files[1].data.data() + at + 16 * (static_cast<size_t>((y / 4 + by) * (w / 4)) + x / 4 + bx));
      }
  }
  return WritePkg(out, files, mark);
}

// The sheet of small faces and the written name used by the menus (measured on the members').
Img MenuSheet(const Art& a, const std::wstring& name, const Img& written) {
  Img out(1024, 256);
  constexpr float cx = 80, cy = 89;
  Img head = Sharpen(Place(a, 160, 160, 88 / a.size, cx, cy - 6), 0.3f);
  Mask(&head, [&](float x, float y) { return Disc(x, y, cx, cy, 54); });
  Over(&out, head, 0, 0);
  for (int y = 30; y < 148; ++y)  // the golden ring
    for (int x = 20; x < 140; ++x) {
      const float px = x + 0.5f, py = y + 0.5f, r = std::hypot(px - cx, py - cy);
      const float k = std::clamp(0.5f + 0.5f * std::sin(std::atan2(py - cy, px - cx) + 2.2f), 0.0f, 1.0f);
      Img dot(1, 1);
      const float gold = std::min(r - 51.5f, 56.0f - r) + 0.5f, dark = std::min(r - 55.0f, 58.0f - r) + 0.5f;
      const uint8_t edge[4] = {60, 58, 40, static_cast<uint8_t>(std::clamp(dark, 0.0f, 1.0f) * 200)};
      memcpy(dot.px.data(), edge, 4);
      Over(&out, dot, x, y);
      const uint8_t ring[4] = {static_cast<uint8_t>(195 + 60 * k), static_cast<uint8_t>(160 + 92 * k), static_cast<uint8_t>(50 + 190 * k),
                               static_cast<uint8_t>(std::clamp(gold, 0.0f, 1.0f) * 255)};
      memcpy(dot.px.data(), ring, 4);
      Over(&out, dot, x, y);
    }
  Img square = Place(a, 150, 120, 118 / a.size, 76, 58);
  Over(&out, Sharpen(square, 0.3f), 165, 3);
  // The slanted tile: blue behind, white border.
  Img tile(96, 80), face = Place(a, 96, 80, 82 / a.size, 48, 36);
  auto inside = [](float x, float y, float in) {
    const float left = 36 - y * 28 / 75, right = 87 - y * 27 / 75;
    return std::min({x - left - in, right - x - in, y - in, 75 - y - in}) + 0.5f;
  };
  for (int y = 0; y < 80; ++y)
    for (int x = 0; x < 96; ++x) {
      const uint8_t white[4] = {240, 246, 246, 255}, blue[4] = {0, 78, 168, 255};
      memcpy(tile.at(x, y), inside(x + 0.5f, y + 0.5f, 2) > 0.5f ? blue : white, 4);
    }
  Mask(&face, [&](float x, float y) { return inside(x, y, 2); });
  Over(&tile, face, 0, 0);
  Mask(&tile, [&](float x, float y) { return inside(x, y, 0); });
  Over(&out, tile, 0, 168);
  const uint8_t white[3] = {255, 255, 255}, grey[3] = {205, 205, 210}, dark[3] = {35, 35, 40};
  for (int x = 176; x < 784; ++x) {
    const uint8_t line[4] = {235, 235, 240, static_cast<uint8_t>(230 * std::min(1.0f, std::min(x - 176, 783 - x) / 90.0f))};
    for (int y = 220; y < 222; ++y) memcpy(out.at(x, y), line, 4);
  }
  if (written.w == 640 && written.h == 128) {
    Over(&out, written, 160, 128);
    return out;
  }
  const Img text = TextImage(name, 54, white, grey, dark, true, 2);
  Over(&out, text, 480 - text.w / 2, 192 - text.h / 2);
  return out;
}

// Turn-order faces, four expressions in the game: here the same one.
Img BattleFaces(const Art& a) {
  Img out(512, 128), one = Sharpen(Place(a, 128, 128, 76 / a.size, 64, 74), 0.3f);
  Mask(&one, [](float x, float y) { return Disc(x, y, 65, 81, y > 81 ? 40 : 48); });
  for (int i = 0; i < 4; ++i) Over(&out, one, i * 128, 0);
  return out;
}

Img LinkFace(const Art& a) {
  Img out = Place(a, 512, 256, 185 / a.size, 355, 112);
  Mask(&out, [](float x, float y) {
    return std::min({(x - 214) / 55, 490 - x, y - 4, 214 - y, (680 - x - y) / 1.4f});
  });
  return out;
}

// A member's package under the enemy's number, with our image.
bool Build(Archive& a, const std::string& kind, const char* from, const std::string& to, const Img& image, const std::wstring& out, const char* mark) {
  std::vector<Entry> files;
  if (!a.Package(kind + from, &files)) return false;
  for (auto& f : files) {
    std::string raw(f.data.begin(), f.data.end());
    // "I_CHR_016" / "chr_016", "I_BTLFC021" / "btlfc021": the number with what is before it.
    for (const char* before : {"CHR_", "chr_", "CHR_F_", "chrf_", "C", "c"}) {
      f.name = Swap(f.name, std::string(before) + from, before + to);
      if (raw.size() < 4096) raw = Swap(raw, std::string(before) + from, before + to);
      else raw = Swap(raw.substr(0, 2600), std::string(before) + from, before + to) + raw.substr(2600);
    }
    f.data.assign(raw.begin(), raw.end());
    if (f.name.size() > 6 && f.name.compare(f.name.size() - 6, 6, ".phyre") == 0 && !Encode(image, &f.data)) return false;
  }
  return WritePkg(out, files, mark);
}

// The drawing that crosses the screen in an S-craft, for those the game gives none: the effect
// (cic028_0.eff, Siegfried's, under another name) and its image, framed and leaning like the game's.
struct Rush {
  uint16_t id;
  const char* model;
  float scale, turn, x, y;  // of the player's full-body picture; no scale: the image is in the game
};
const Rush kRushes[] = {{36, "037", 1.25f, -9, 1080, 600}, {37, "039", 1.25f, 8, 1080, 590}, {38, "020", 1.35f, -10, 1000, 580}, {39, "032", 0, 0, 0, 0}};
constexpr int kRushBottom = 1860;  // cut there, as the game's: the effect never shows lower

Img RushSheet(const Img& full, const Rush& r) {
  const float k = full.w / 2048.0f, turn = r.turn * 3.14159265f / 180, c = std::cos(turn) * k / r.scale, s = std::sin(turn) * k / r.scale;
  Img out(2048, 2048);
  for (int y = 0; y < kRushBottom; ++y)
    for (int x = 0; x < out.w; ++x) {
      const float dx = x - r.x, dy = y - r.y, sx = 1024 * k + c * dx + s * dy, sy = 490 * k - s * dx + c * dy;
      const int x0 = static_cast<int>(std::floor(sx)), y0 = static_cast<int>(std::floor(sy));
      if (x0 < 0 || y0 < 0 || x0 + 1 >= full.w || y0 + 1 >= full.h) continue;
      float sum[4] = {};
      for (int i = 0; i < 4; ++i) {
        const uint8_t* p = full.at(x0 + i % 2, y0 + i / 2);
        const float part = (i % 2 ? sx - x0 : 1 - sx + x0) * (i / 2 ? sy - y0 : 1 - sy + y0) * p[3];
        for (int ch = 0; ch < 3; ++ch) sum[ch] += p[ch] * part;
        sum[3] += part;
      }
      if (sum[3] < 0.5f) continue;
      uint8_t* p = out.at(x, y);
      for (int ch = 0; ch < 3; ++ch) p[ch] = static_cast<uint8_t>(std::min(255.0f, sum[ch] / sum[3] + 0.5f));
      p[3] = static_cast<uint8_t>(std::min(255.0f, sum[3] + 0.5f));
    }
  return out;
}

// Made after the portraits, whose drawings they use. Returns how many files; -1 if one failed.
int MakeRushes(const std::wstring& game, const std::wstring& outDir) {
  auto wide = [](const std::string& s) { return std::wstring(s.begin(), s.end()); };
  const std::wstring effects = game + L"\\data\\effects\\battle\\";
  Bytes model;
  int made = 0;
  bool failed = false;
  for (const Rush& r : kRushes) {
    const enemies::Enemy* e = enemies::Find(r.id);
    if (!e) continue;
    const std::string number = std::string(r.model) + "_0";
    const std::wstring file = effects + L"cic" + wide(number) + L".eff";
    if (GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES) {
      if (model.empty() && !ReadFileAll(effects + L"cic028_0.eff", &model)) return -1;
      std::string raw(model.begin(), model.end());
      raw = Swap(Swap(raw, "cic028_0", "cic" + number), "I_EFC028_0", "I_EFC" + number);
      raw.append(kMark, sizeof(kMark));  // the game stops reading before
      if (WriteFileAll(file, Bytes(raw.begin(), raw.end()))) ++made;
      else failed = true;
    }
    if (!r.scale) continue;
    // Cold Steel IV's own full-body drawing if it is there, else the player's picture.
    const std::string standing = "I_CHR_0" + std::to_string(r.id);
    const bool native = IsCurrent(game + L"\\data\\asset\\D3D11\\" + wide(standing) + L".pkg", nullptr);
    const std::wstring picture = PicturePath(game, e->name), pkg = outDir + L"\\I_EFC" + wide(number) + L".pkg";
    const bool hasPicture = !native && GetFileAttributesW(picture.c_str()) != INVALID_FILE_ATTRIBUTES;
    const char* mark = hasPicture ? kMarkPicture : kMark;
    if (IsCurrent(pkg, mark) && !(hasPicture && IsNewer(picture, pkg))) continue;
    Archive a;
    std::vector<Entry> files;
    if (!a.Open(game + L"\\data\\asset\\D3D11\\assets.pka") || !a.Package("I_EFC028_0", &files)) return -1;
    Img sheet, full;
    if (native ? a.Texture(standing, &full) : hasPicture && LoadPicture(picture, &full)) sheet = RushSheet(full, r);
    else {
      Art art;
      const Face* f = FaceOf(r.id);
      if (f && LoadArt(a, *f, r.model, &art)) sheet = Place(art, 2048, 2048, 660 / art.size, 1024, 800);
      if (!sheet.w) { failed = true; continue; }
    }
    bool ok = true;
    for (auto& f : files) {
      const size_t head = std::min<size_t>(f.data.size(), 4096);
      std::string raw(f.data.begin(), f.data.begin() + head);
      for (const char* c : {"C", "c"}) {
        raw = Swap(raw, std::string(c) + "028_0", c + number);
        f.name = Swap(f.name, std::string(c) + "028_0", c + number);
      }
      std::copy(raw.begin(), raw.end(), f.data.begin());
      if (f.name.size() > 6 && f.name.compare(f.name.size() - 6, 6, ".phyre") == 0) ok &= EncodeAll(sheet, &f.data);
    }
    if (ok && WritePkg(pkg, files, mark)) ++made;
    else failed = true;
  }
  if (made || failed) Log("S-craft drawings: %d files made%s", made, failed ? ", some failed" : "");
  return failed ? -1 : made;
}

std::atomic<bool> g_iconsReady{false};

DWORD WINAPI Worker(LPVOID) {
  wchar_t path[MAX_PATH];
  GetModuleFileNameW(nullptr, path, MAX_PATH);  // <game>\bin\x64\ed8_3_PC.exe
  std::wstring game = path;
  for (int i = 0; i < 3; ++i) game = game.substr(0, game.find_last_of(L'\\'));
  const std::wstring out = game + L"\\data\\asset\\D3D11";
  Make(game, out);
  const std::wstring icons = out + L"\\I_ICONFP.pkg";
  g_iconsReady = IsCurrent(icons, kMark) || IsCurrent(icons, kMarkPicture);
  return 0;
}

int MakePortraits(const std::wstring& game, const std::wstring& outDir) {
  const char *kMemberId = "016", *kMemberModel = "021";  // Aurelia's packages are the templates
  const DWORD started = GetTickCount();
  Archive archive;
  bool open = false;
  int made = 0, failed = 0;
  const std::wstring icons = outDir + L"\\" + std::wstring(kIconSheet, kIconSheet + strlen(kIconSheet)) + L".pkg";
  // The small faces depend on the pictures of those who have no drawing in the game.
  auto exists = [](const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; };
  const char* iconMark = kMark;
  for (size_t i = 0; i < enemies::kEnemyCount; ++i)
    if (const Face* f = FaceOf(enemies::kEnemies[i].id))
      if (IsPoor(f->source) && exists(PicturePath(game, enemies::kEnemies[i].name))) iconMark = kMarkPicture;
  bool needIcons = !IsCurrent(icons, iconMark);
  for (size_t i = 0; i < enemies::kEnemyCount; ++i)
    if (const Face* f = FaceOf(enemies::kEnemies[i].id))
      if (IsPoor(f->source)) needIcons |= IsNewer(PicturePath(game, enemies::kEnemies[i].name), icons);
  if (enemies::g_hasPack) needIcons |= IsNewer(game + L"\\bin\\x64\\CS3FreeParty-cs4\\liste.txt", icons);  // it adds people
  std::vector<Img> small(enemies::kEnemyCount);
  for (size_t i = 0; i < enemies::kEnemyCount; ++i) {
    const auto& e = enemies::kEnemies[i];
    char id[8];
    snprintf(id, sizeof(id), "%03u", e.id);
    // The number of the drawings ("chr028"), and the one the fight asks for ("C_CHR07G" with the pack).
    const std::string drawn = e.script + 3, model = e.model ? e.model + 5 : drawn;
    struct Target {
      const char* kind;
      bool byId;
    };
    const Face* face = FaceOf(e.id);
    if (!face) continue;
    // The player's picture: for the standing portraits, and for everything if the game has no drawing.
    const std::wstring picture = PicturePath(game, e.name);
    const bool hasPicture = exists(picture);
    // Their name in handwriting, as the game's (tools/make_images.py).
    const std::wstring written = PicturePath(game, (std::string("Nom-") + e.name).c_str());
    const bool hasName = exists(written);
    auto markOf = [&](const Target& t) { return (hasPicture && (IsPoor(face->source) || strcmp(t.kind, "I_CHR_") == 0 || strcmp(t.kind, "I_BTLCHC") == 0)) || (hasName && strcmp(t.kind, "I_CHR_F_") == 0) ? kMarkPicture : kMark; };
    std::vector<Target> todo;
    for (const Target& t : {Target{"I_CHR_", true}, {"I_CHR_F_", true}, {"I_BTLFC", false}, {"I_BTLLFC", false}, {"I_BTLCHC", false}, {"I_BTLCBC", false}, {"I_BTLCEC", false}}) {
      const std::string name = std::string(t.kind) + (t.byId ? id : model);
      const std::wstring pkg = outDir + L"\\" + std::wstring(name.begin(), name.end()) + L".pkg";
      if (IsCurrent(pkg, nullptr)) continue;
      if (!IsCurrent(pkg, markOf(t)) || (markOf(t) == kMarkPicture && IsNewer(picture, pkg))) todo.push_back(t);
    }
    // Five of them have the game's own cut-ins.
    if (todo.size() == 2 && face->source == kCutIn && !todo[0].byId) todo.clear();
    if (todo.empty() && !needIcons) continue;
    if (!open && !(open = archive.Open(game + L"\\data\\asset\\D3D11\\assets.pka"))) {
      Log("portraits: assets.pka not readable, none made");
      return -1;
    }
    Art art;
    if (!LoadArt(archive, *face, drawn, &art)) {
      Log("portraits: no drawing found for %s", e.name);
      ++failed;
      continue;
    }
    Img full;
    if (hasPicture && !LoadPicture(picture, &full)) Log("portraits: picture of %s not readable, it must be a square PNG", e.name);
    if (full.w && IsPoor(face->source)) {
      const float k = full.w / 2048.0f;
      art = {Crop(full, 0, 0, full.w, static_cast<int>(1130 * k)), 1024 * k, 490 * k, 285 * k};  // down to the waist
    }
    const std::wstring name(e.name, e.name + strlen(e.name));
    if (needIcons) small[i] = Sharpen(Place(art, kIconSize, kIconSize, 40 / art.size, 23, 24), 0.3f);
    Img cutIn;
    for (const auto& t : todo) {
      const std::string to = t.byId ? id : model, kind = t.kind, pkg = kind + to;
      if (archive.Has(pkg)) continue;
      Img im;
      if (kind == "I_CHR_") im = full.w ? Resize(full, 2048, 2048) : Standing(art);
      else if (kind == "I_CHR_F_") {
        Img hand;
        if (hasName) LoadPicture(written, &hand, false);
        im = MenuSheet(art, name, hand);
      }
      else if (kind == "I_BTLFC") im = BattleFaces(art);
      else if (kind == "I_BTLLFC") im = LinkFace(art);
      else if (kind == "I_BTLCHC") {
        const float k = full.w / 2048.0f;
        // Down to the thighs, where the game puts its own (measured on five of them); a bust without a full drawing.
        im = full.w ? Place({full, 1024 * k, 490 * k, 285 * k}, 1024, 2048, 0.78 / k, 350, 1195) : Bust(art, 1024, 2048, 920, 380);
        Mask(&im, [](float x, float) { return (850 - x) / 70; });
      } else {
        if (!cutIn.w) cutIn = Place(art, 2048, 2048, 800 / art.size, 1000, 850);
        im = kind == "I_BTLCBC" ? cutIn : Crop(cutIn, 0, 850 - 256, 2048, 850 + 256);
      }
      if (Build(archive, kind, t.byId ? kMemberId : kMemberModel, to, im, outDir + L"\\" + std::wstring(pkg.begin(), pkg.end()) + L".pkg", markOf(t))) ++made;
      else {
        Log("portraits: %s not made", pkg.c_str());
        ++failed;
      }
    }
  }
  if (open && needIcons) {
    if (BuildIcons(archive, small, icons, iconMark)) ++made;
    else {
      Log("portraits: small faces not made");
      ++failed;
    }
  }
  if (made || failed) Log("portraits: %d made, %d failed, %lu ms", made, failed, GetTickCount() - started);
  return failed ? -1 : made;
}

}  // namespace

int Make(const std::wstring& game, const std::wstring& outDir) {
  const int portraits = MakePortraits(game, outDir), rushes = MakeRushes(game, outDir);
  return portraits < 0 || rushes < 0 ? -1 : portraits + rushes;
}

void UseIcons() {
  using namespace game::detail;
  static uint8_t* s_texture = nullptr;
  static bool s_failed = false;
  if (!g_iconsReady || s_failed || !Obj()) return;
  auto** slot = reinterpret_cast<uint8_t**>(Obj() + kOffIcons);
  if (!*slot || *slot == s_texture) return;  // the game's sheet is not loaded yet, or ours is in place
  const auto size = [](const uint8_t* t) { return Readable(t + 0x28, 8) ? *reinterpret_cast<const uint64_t*>(t + 0x28) : 0; };
  if (!s_texture) {
    using LoadTexture = uint8_t* (*)(void*, const char*, void*, uint32_t, uint16_t);
    uint8_t* entry = reinterpret_cast<LoadTexture>(addr::kLoadTexture)(Obj() + kOffTextures, kIconSheet, nullptr, 0, 0xFFFF);
    if (entry && Readable(entry + 8, 8)) s_texture = *reinterpret_cast<uint8_t**>(entry + 8);
  }
  s_failed = !s_texture || size(s_texture) != size(*slot);
  if (s_failed) return Log("small faces: sheet not loaded, the enemies have none in some menus");
  *slot = s_texture;
  Log("small faces of the enemies in place");
}

void Start() {
  HANDLE t = CreateThread(nullptr, 0, Worker, nullptr, CREATE_SUSPENDED, nullptr);
  if (!t) return;
  SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL);
  ResumeThread(t);
  CloseHandle(t);
}

}  // namespace portraits
