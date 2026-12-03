#include "sleep_image.h"

#include <Arduino.h>
#include <SD_MMC.h>
#include <JPEGDEC.h>
#include <PNGdec.h>
#include <esp_random.h>
#include <vector>

#include "draw.h"

namespace {

// Survives deep sleep, so the same picture is not shown twice in a row.
RTC_DATA_ATTR uint32_t lastPickHash = 0;

uint32_t nameHash(const String& name) {
  uint32_t h = 2166136261UL;
  for (size_t i = 0; i < name.length(); i++) { h ^= uint8_t(name[i]); h *= 16777619UL; }
  return h;
}

bool isPicture(const String& name) {
  // macOS writes hidden "._name.png" companion files onto FAT cards.
  if (name.startsWith(".")) return false;
  String lower = name;
  lower.toLowerCase();
  return lower.endsWith(".png") || lower.endsWith(".jpg") || lower.endsWith(".jpeg");
}

std::vector<String> listPictures() {
  std::vector<String> names;
  File dir = SD_MMC.open(SLEEP_IMAGE_DIR);
  if (!dir || !dir.isDirectory()) return names;
  for (File entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
    if (!entry.isDirectory()) {
      String name = entry.name();
      const int slash = name.lastIndexOf('/');
      if (slash >= 0) name = name.substring(slash + 1);
      if (isPicture(name)) names.push_back(name);
    }
    entry.close();
  }
  dir.close();
  return names;
}

// ── Downscaling accumulator ────────────────────────────────────────────────
// Decoders hand us source pixels (rows or blocks); each one is averaged into
// its target cell, so no full-size image buffer is ever needed.
struct Accumulator {
  int srcW = 0, srcH = 0;   // decoded size
  int dstW = 0, dstH = 0;   // fitted size
  uint32_t* sum = nullptr;
  uint16_t* count = nullptr;

  bool begin(int sw, int sh, int dw, int dh) {
    srcW = sw; srcH = sh; dstW = dw; dstH = dh;
    sum = static_cast<uint32_t*>(ps_calloc(size_t(dw) * dh, sizeof(uint32_t)));
    count = static_cast<uint16_t*>(ps_calloc(size_t(dw) * dh, sizeof(uint16_t)));
    return sum && count;
  }
  void end() {
    free(sum); free(count);
    sum = nullptr; count = nullptr;
  }
  inline void add(int x, int y, uint8_t gray) {
    if (x < 0 || y < 0 || x >= srcW || y >= srcH) return;
    const int tx = int(int64_t(x) * dstW / srcW);
    const int ty = int(int64_t(y) * dstH / srcH);
    const size_t i = size_t(ty) * dstW + tx;
    sum[i] += gray;
    if (count[i] < 0xFFFF) count[i]++;
  }
};

Accumulator acc;

inline uint8_t grayFrom565(uint16_t p) {
  const int r = ((p >> 11) & 0x1F) * 255 / 31;
  const int g = ((p >> 5) & 0x3F) * 255 / 63;
  const int b = (p & 0x1F) * 255 / 31;
  return uint8_t((r * 299 + g * 587 + b * 114) / 1000);
}

// Fit inside the box, never enlarging (small pictures stay crisp, centered).
void fitSize(int w, int h, int boxW, int boxH, int& outW, int& outH) {
  outW = w; outH = h;
  if (w > boxW || h > boxH) {
    if (int64_t(w) * boxH > int64_t(h) * boxW) {
      outW = boxW;
      outH = max(1, int(int64_t(h) * boxW / w));
    } else {
      outH = boxH;
      outW = max(1, int(int64_t(w) * boxH / h));
    }
  }
}

// ── File callbacks shared by both decoders ─────────────────────────────────
File imageFile;

void* openCb(const char* path, int32_t* size) {
  imageFile = SD_MMC.open(path);
  if (!imageFile) return nullptr;
  *size = imageFile.size();
  return &imageFile;
}
void closeCb(void* handle) {
  if (handle) static_cast<File*>(handle)->close();
}
template <typename F> int32_t readCb(F* file, uint8_t* buf, int32_t len) {
  return static_cast<File*>(file->fHandle)->read(buf, len);
}
template <typename F> int32_t seekCb(F* file, int32_t pos) {
  return static_cast<File*>(file->fHandle)->seek(pos) ? pos : -1;
}

// ── JPEG ───────────────────────────────────────────────────────────────────
int jpegDraw(JPEGDRAW* d) {
  const uint8_t* gray = reinterpret_cast<const uint8_t*>(d->pPixels);
  for (int y = 0; y < d->iHeight; y++)
    for (int x = 0; x < d->iWidth; x++)
      acc.add(d->x + x, d->y + y, gray[y * d->iWidth + x]);
  return 1;
}

bool decodeJpeg(const String& path, int boxW, int boxH) {
  JPEGDEC* jpeg = new JPEGDEC();
  if (!jpeg) return false;
  bool ok = false;
  if (jpeg->open(path.c_str(), openCb, closeCb, readCb<JPEGFILE>, seekCb<JPEGFILE>, jpegDraw)) {
    const int w = jpeg->getWidth(), h = jpeg->getHeight();
    int fw, fh;
    fitSize(w, h, boxW, boxH, fw, fh);
    // Let the decoder shrink by 2/4/8 while it still stays above the target.
    int scale = 1, option = 0;
    if (w / 8 >= fw && h / 8 >= fh)      { scale = 8; option = JPEG_SCALE_EIGHTH; }
    else if (w / 4 >= fw && h / 4 >= fh) { scale = 4; option = JPEG_SCALE_QUARTER; }
    else if (w / 2 >= fw && h / 2 >= fh) { scale = 2; option = JPEG_SCALE_HALF; }
    jpeg->setPixelType(EIGHT_BIT_GRAYSCALE);
    if (acc.begin((w + scale - 1) / scale, (h + scale - 1) / scale, fw, fh)) {
      ok = jpeg->decode(0, 0, option) == 1;
      if (!ok) Serial.printf("[Sleep] JPEG decode error %d\n", jpeg->getLastError());
    }
    jpeg->close();
  } else {
    Serial.printf("[Sleep] JPEG open error %d\n", jpeg->getLastError());
  }
  delete jpeg;
  return ok;
}

// ── PNG ────────────────────────────────────────────────────────────────────
PNG* pngDecoder = nullptr;
uint16_t* pngLine = nullptr;

int pngDraw(PNGDRAW* d) {
  // Transparent pixels are blended onto white.
  pngDecoder->getLineAsRGB565(d, pngLine, PNG_RGB565_LITTLE_ENDIAN, 0xFFFFFFFF);
  for (int x = 0; x < d->iWidth; x++) acc.add(x, d->y, grayFrom565(pngLine[x]));
  return 1;
}

bool decodePng(const String& path, int boxW, int boxH) {
  pngDecoder = new PNG();
  if (!pngDecoder) return false;
  bool ok = false;
  if (pngDecoder->open(path.c_str(), openCb, closeCb, readCb<PNGFILE>, seekCb<PNGFILE>, pngDraw) == PNG_SUCCESS) {
    const int w = pngDecoder->getWidth(), h = pngDecoder->getHeight();
    int fw, fh;
    fitSize(w, h, boxW, boxH, fw, fh);
    pngLine = static_cast<uint16_t*>(ps_malloc(size_t(w) * sizeof(uint16_t)));
    if (pngLine && acc.begin(w, h, fw, fh)) {
      ok = pngDecoder->decode(nullptr, 0) == PNG_SUCCESS;
      if (!ok) Serial.printf("[Sleep] PNG decode error %d\n", pngDecoder->getLastError());
    }
    free(pngLine);
    pngLine = nullptr;
    pngDecoder->close();
  } else {
    Serial.printf("[Sleep] PNG open error %d (too wide or unsupported?)\n",
                  pngDecoder->getLastError());
  }
  delete pngDecoder;
  pngDecoder = nullptr;
  return ok;
}

// ── Atkinson dithering onto the panel ──────────────────────────────────────
// Atkinson diffuses only 3/4 of the error, so light colors (e.g. yellow fills)
// become clean white and outlines stay crisp, while photos still get shading.
void ditherToPanel(int boxX, int boxY, int boxW, int boxH) {
  const int w = acc.dstW, h = acc.dstH;
  int16_t* g = static_cast<int16_t*>(ps_malloc(size_t(w) * h * sizeof(int16_t)));
  if (!g) return;
  for (int i = 0; i < w * h; i++) g[i] = acc.count[i] ? int16_t(acc.sum[i] / acc.count[i]) : 255;
  const int x0 = boxX + (boxW - w) / 2, y0 = boxY + (boxH - h) / 2;
  auto spread = [&](int x, int y, int e) {
    if (x >= 0 && x < w && y < h) g[y * w + x] += e;
  };
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      const int old = g[y * w + x];
      const int val = old < 128 ? 0 : 255;
      if (!val) px(x0 + x, y0 + y, BLACK);
      const int e = (old - val) / 8;
      spread(x + 1, y, e); spread(x + 2, y, e);
      spread(x - 1, y + 1, e); spread(x, y + 1, e); spread(x + 1, y + 1, e);
      spread(x, y + 2, e);
    }
  }
  free(g);
}

}  // namespace

bool drawRandomSleepImage(int boxX, int boxY, int boxW, int boxH) {
  const std::vector<String> names = listPictures();
  if (names.empty()) return false;

  // Try up to a few random picks so one broken file cannot block the rest.
  for (int attempt = 0; attempt < 3; attempt++) {
    size_t pick = esp_random() % names.size();
    if (names.size() > 1 && nameHash(names[pick]) == lastPickHash)
      pick = (pick + 1 + esp_random() % (names.size() - 1)) % names.size();
    const String& name = names[pick];
    const String path = String(SLEEP_IMAGE_DIR) + "/" + name;
    String lower = name;
    lower.toLowerCase();

    const uint32_t started = millis();
    const bool ok = lower.endsWith(".png") ? decodePng(path, boxW, boxH)
                                           : decodeJpeg(path, boxW, boxH);
    if (ok) {
      ditherToPanel(boxX, boxY, boxW, boxH);
      acc.end();
      lastPickHash = nameHash(name);
      Serial.printf("[Sleep] picture %s (%lu ms)\n", name.c_str(),
                    static_cast<unsigned long>(millis() - started));
      return true;
    }
    acc.end();
    Serial.printf("[Sleep] could not draw %s\n", name.c_str());
    if (names.size() == 1) break;
  }
  return false;
}
