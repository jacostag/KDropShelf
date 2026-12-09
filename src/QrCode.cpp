#include "QrCode.h"

#include <QBuffer>
#include <QByteArray>
#include <array>
#include <cstdint>
#include <vector>

namespace QrCode {
namespace {

struct VersionSpec {
  int version;
  int totalCodewords;
  int ecCodewordsPerBlock;
  int numBlocks;
  int alignCenter; // 0 for version 1
};

// ISO/IEC 18004 Level L capacities for Versions 1..6 (all single-group blocks)
constexpr std::array<VersionSpec, 6> kVersions{{
  {1, 26, 7, 1, 0},
  {2, 44, 10, 1, 18},
  {3, 70, 15, 1, 22},
  {4, 100, 20, 1, 26},
  {5, 134, 26, 1, 30},
  {6, 172, 18, 2, 34},
}};

uint8_t gfMul(uint8_t a, uint8_t b) {
  uint8_t res = 0;
  for (int i = 0; i < 8; ++i) {
    if (b & 1) {
      res ^= a;
    }
    const bool hi = (a & 0x80) != 0;
    a = static_cast<uint8_t>(a << 1);
    if (hi) {
      a ^= 0x1D;
    }
    b >>= 1;
  }
  return res;
}

std::vector<uint8_t> rsGenerator(int degree) {
  std::vector<uint8_t> poly(static_cast<size_t>(degree) + 1, 0);
  poly[static_cast<size_t>(degree)] = 1;
  uint8_t root = 1;
  for (int i = 0; i < degree; ++i) {
    for (int j = 0; j < degree; ++j) {
      poly[static_cast<size_t>(j)] = gfMul(poly[static_cast<size_t>(j)], root) ^ poly[static_cast<size_t>(j + 1)];
    }
    poly[static_cast<size_t>(degree)] = gfMul(poly[static_cast<size_t>(degree)], root);
    root = gfMul(root, 2);
  }
  return poly;
}

std::vector<uint8_t> rsRemainder(const std::vector<uint8_t> &data, int ecCount) {
  const std::vector<uint8_t> gen = rsGenerator(ecCount);
  std::vector<uint8_t> rem(static_cast<size_t>(ecCount), 0);
  for (uint8_t b : data) {
    const uint8_t factor = b ^ rem[0];
    rem.erase(rem.begin());
    rem.push_back(0);
    for (int i = 0; i < ecCount; ++i) {
      rem[static_cast<size_t>(i)] ^= gfMul(gen[static_cast<size_t>(i + 1)], factor);
    }
  }
  return rem;
}

void appendBits(std::vector<uint8_t> &bits, uint32_t value, int count) {
  for (int i = count - 1; i >= 0; --i) {
    bits.push_back(static_cast<uint8_t>((value >> i) & 1u));
  }
}

uint32_t formatInfoBits(int mask) {
  // EC Level L = 01 (binary)
  const uint32_t data = (0b01u << 3) | static_cast<uint32_t>(mask & 0x7);
  uint32_t rem = data;
  for (int i = 0; i < 10; ++i) {
    rem = (rem << 1) ^ ((rem >> 9) * 0x537u);
  }
  return ((data << 10) | rem) ^ 0x5412u;
}

bool maskCondition(int mask, int r, int c) {
  switch (mask) {
    case 0: return ((r + c) % 2) == 0;
    case 1: return (r % 2) == 0;
    case 2: return (c % 3) == 0;
    case 3: return ((r + c) % 3) == 0;
    case 4: return (((r / 2) + (c / 3)) % 2) == 0;
    case 5: return ((r * c) % 2 + (r * c) % 3) == 0;
    case 6: return (((r * c) % 2 + (r * c) % 3) % 2) == 0;
    case 7: return (((r + c) % 2 + (r * c) % 3) % 2) == 0;
    default: return false;
  }
}

int computePenalty(const std::vector<uint8_t> &grid, int size) {
  int penalty = 0;
  auto at = [&](int r, int c) -> uint8_t {
    return grid[static_cast<size_t>(r * size + c)];
  };

  // Horizontal & vertical runs
  for (int r = 0; r < size; ++r) {
    int runH = 1;
    int runV = 1;
    for (int c = 1; c < size; ++c) {
      if (at(r, c) == at(r, c - 1)) {
        ++runH;
        if (runH == 5) {
          penalty += 3;
        } else if (runH > 5) {
          penalty += 1;
        }
      } else {
        runH = 1;
      }

      if (at(c, r) == at(c - 1, r)) {
        ++runV;
        if (runV == 5) {
          penalty += 3;
        } else if (runV > 5) {
          penalty += 1;
        }
      } else {
        runV = 1;
      }
    }
  }

  // 2x2 blocks
  for (int r = 0; r < size - 1; ++r) {
    for (int c = 0; c < size - 1; ++c) {
      const uint8_t v = at(r, c);
      if (v == at(r, c + 1) && v == at(r + 1, c) && v == at(r + 1, c + 1)) {
        penalty += 3;
      }
    }
  }
  return penalty;
}

} // namespace

QImage renderToImage(const QString &text, int scale, int quietZone) {
  const QByteArray payload = text.toUtf8();
  if (payload.isEmpty()) {
    return {};
  }

  // Select smallest fitting version (1..6, Level L, Byte mode)
  const VersionSpec *spec = nullptr;
  for (const auto &v : kVersions) {
    const int dataBytes = v.totalCodewords - v.ecCodewordsPerBlock * v.numBlocks;
    const int capacityBytes = dataBytes - 2; // 4-bit mode + 8-bit length + 4-bit terminator
    if (payload.size() <= capacityBytes) {
      spec = &v;
      break;
    }
  }
  if (!spec) {
    return {};
  }

  const int dataCodewords = spec->totalCodewords - spec->ecCodewordsPerBlock * spec->numBlocks;
  std::vector<uint8_t> bits;
  bits.reserve(static_cast<size_t>(dataCodewords * 8));
  appendBits(bits, 0b0100u, 4); // Byte mode
  appendBits(bits, static_cast<uint32_t>(payload.size()), 8);
  for (char ch : payload) {
    appendBits(bits, static_cast<uint8_t>(ch), 8);
  }

  const size_t totalDataBits = static_cast<size_t>(dataCodewords * 8);
  const int term = static_cast<int>(std::min<size_t>(4, totalDataBits - bits.size()));
  appendBits(bits, 0, term);
  while ((bits.size() % 8) != 0) {
    bits.push_back(0);
  }

  std::vector<uint8_t> data;
  data.reserve(static_cast<size_t>(dataCodewords));
  for (size_t i = 0; i < bits.size(); i += 8) {
    uint8_t byte = 0;
    for (int b = 0; b < 8; ++b) {
      byte = static_cast<uint8_t>((byte << 1) | bits[i + static_cast<size_t>(b)]);
    }
    data.push_back(byte);
  }
  constexpr uint8_t kPad[2] = {0xEC, 0x11};
  int padIdx = 0;
  while (static_cast<int>(data.size()) < dataCodewords) {
    data.push_back(kPad[padIdx & 1]);
    ++padIdx;
  }

  // Split into blocks & compute Reed-Solomon EC codewords
  const int blockDataLen = dataCodewords / spec->numBlocks;
  std::vector<std::vector<uint8_t>> dataBlocks(static_cast<size_t>(spec->numBlocks));
  std::vector<std::vector<uint8_t>> ecBlocks(static_cast<size_t>(spec->numBlocks));
  for (int b = 0; b < spec->numBlocks; ++b) {
    const auto beginIt = data.begin() + b * blockDataLen;
    dataBlocks[static_cast<size_t>(b)].assign(beginIt, beginIt + blockDataLen);
    ecBlocks[static_cast<size_t>(b)] = rsRemainder(dataBlocks[static_cast<size_t>(b)], spec->ecCodewordsPerBlock);
  }

  std::vector<uint8_t> finalCodewords;
  finalCodewords.reserve(static_cast<size_t>(spec->totalCodewords));
  for (int i = 0; i < blockDataLen; ++i) {
    for (int b = 0; b < spec->numBlocks; ++b) {
      finalCodewords.push_back(dataBlocks[static_cast<size_t>(b)][static_cast<size_t>(i)]);
    }
  }
  for (int i = 0; i < spec->ecCodewordsPerBlock; ++i) {
    for (int b = 0; b < spec->numBlocks; ++b) {
      finalCodewords.push_back(ecBlocks[static_cast<size_t>(b)][static_cast<size_t>(i)]);
    }
  }

  const int size = spec->version * 4 + 17;
  std::vector<uint8_t> modules(static_cast<size_t>(size * size), 0);
  std::vector<uint8_t> isFunc(static_cast<size_t>(size * size), 0);

  auto setFunc = [&](int r, int c, bool dark) {
    if (r >= 0 && r < size && c >= 0 && c < size) {
      modules[static_cast<size_t>(r * size + c)] = dark ? 1 : 0;
      isFunc[static_cast<size_t>(r * size + c)] = 1;
    }
  };

  auto drawFinder = [&](int topR, int topC) {
    for (int dr = -1; dr <= 7; ++dr) {
      for (int dc = -1; dc <= 7; ++dc) {
        const int r = topR + dr;
        const int c = topC + dc;
        if (r < 0 || r >= size || c < 0 || c >= size) {
          continue;
        }
        const int dist = std::max(std::abs(dr - 3), std::abs(dc - 3));
        setFunc(r, c, dist != 2 && dist != 4);
      }
    }
  };

  drawFinder(0, 0);
  drawFinder(0, size - 7);
  drawFinder(size - 7, 0);

  // Timing patterns
  for (int i = 8; i < size - 8; ++i) {
    setFunc(6, i, (i % 2) == 0);
    setFunc(i, 6, (i % 2) == 0);
  }

  // Alignment pattern (Versions 2..6)
  if (spec->alignCenter > 0) {
    for (int dr = -2; dr <= 2; ++dr) {
      for (int dc = -2; dc <= 2; ++dc) {
        const int dist = std::max(std::abs(dr), std::abs(dc));
        setFunc(spec->alignCenter + dr, spec->alignCenter + dc, dist != 1);
      }
    }
  }

  // Reserve format info areas & dark module
  for (int i = 0; i <= 8; ++i) {
    if (i != 6) {
      setFunc(8, i, false);
      setFunc(i, 8, false);
    }
  }
  for (int i = size - 8; i < size; ++i) {
    setFunc(8, i, false);
    setFunc(i, 8, false);
  }
  setFunc(size - 8, 8, true);

  // Place data bits in upward/downward 2-column zig-zag
  size_t bitIdx = 0;
  const size_t totalBits = finalCodewords.size() * 8;
  bool upward = true;
  for (int right = size - 1; right >= 1; right -= 2) {
    if (right == 6) {
      right = 5;
    }
    for (int step = 0; step < size; ++step) {
      const int r = upward ? (size - 1 - step) : step;
      for (int j = 0; j < 2; ++j) {
        const int c = right - j;
        if (isFunc[static_cast<size_t>(r * size + c)]) {
          continue;
        }
        bool dark = false;
        if (bitIdx < totalBits) {
          dark = ((finalCodewords[bitIdx / 8] >> (7 - (bitIdx % 8))) & 1u) != 0;
          ++bitIdx;
        }
        modules[static_cast<size_t>(r * size + c)] = dark ? 1 : 0;
      }
    }
    upward = !upward;
  }

  // Evaluate all 8 masks and pick lowest penalty
  int bestMask = 0;
  int bestPenalty = 1'000'000'000;
  std::vector<uint8_t> bestGrid;

  for (int mask = 0; mask < 8; ++mask) {
    std::vector<uint8_t> candidate = modules;
    for (int r = 0; r < size; ++r) {
      for (int c = 0; c < size; ++c) {
        if (!isFunc[static_cast<size_t>(r * size + c)] && maskCondition(mask, r, c)) {
          candidate[static_cast<size_t>(r * size + c)] ^= 1;
        }
      }
    }

    const uint32_t fmt = formatInfoBits(mask);
    auto writeFmt = [&](int r, int c, int bitPos) {
      candidate[static_cast<size_t>(r * size + c)] = static_cast<uint8_t>((fmt >> bitPos) & 1u);
    };
    for (int i = 0; i <= 5; ++i) {
      writeFmt(8, i, 14 - i);
    }
    writeFmt(8, 7, 8);
    writeFmt(8, 8, 7);
    writeFmt(7, 8, 6);
    for (int i = 9; i < 15; ++i) {
      writeFmt(14 - i, 8, 14 - i);
    }
    for (int i = 0; i < 8; ++i) {
      writeFmt(8, size - 1 - i, i);
    }
    for (int i = 0; i < 7; ++i) {
      writeFmt(size - 7 + i, 8, 14 - i);
    }
    candidate[static_cast<size_t>((size - 8) * size + 8)] = 1;

    const int p = computePenalty(candidate, size);
    if (p < bestPenalty) {
      bestPenalty = p;
      bestMask = mask;
      bestGrid = std::move(candidate);
    }
  }
  Q_UNUSED(bestMask);

  const int imgSize = (size + quietZone * 2) * scale;
  QImage img(imgSize, imgSize, QImage::Format_RGB32);
  img.fill(Qt::white);

  for (int r = 0; r < size; ++r) {
    for (int c = 0; c < size; ++c) {
      if (!bestGrid[static_cast<size_t>(r * size + c)]) {
        continue;
      }
      const int x0 = (c + quietZone) * scale;
      const int y0 = (r + quietZone) * scale;
      for (int dy = 0; dy < scale; ++dy) {
        QRgb *scan = reinterpret_cast<QRgb *>(img.scanLine(y0 + dy));
        for (int dx = 0; dx < scale; ++dx) {
          scan[x0 + dx] = qRgb(18, 20, 24);
        }
      }
    }
  }
  return img;
}

QString renderToDataUrl(const QString &text, int scale, int quietZone) {
  const QImage img = renderToImage(text, scale, quietZone);
  if (img.isNull()) {
    return {};
  }
  QByteArray pngBytes;
  QBuffer buf(&pngBytes);
  buf.open(QIODevice::WriteOnly);
  if (!img.save(&buf, "PNG")) {
    return {};
  }
  return QStringLiteral("data:image/png;base64,") + QString::fromLatin1(pngBytes.toBase64());
}

} // namespace QrCode
