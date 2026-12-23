#pragma once

// Streams a JSON request body that embeds every photo of a PhotoBatch as
// base64, WITHOUT ever holding the full body (or a full base64 photo) in memory.
// Arduino-free so it can be unit-tested on the host (tests/host/run.sh).
//
// Layout:  head + { imagePrefix + base64(photo) + imageSuffix } * N + tail

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

#include "photo_batch.h"

inline size_t base64EncodedLen(size_t n) { return 4 * ((n + 2) / 3); }

// Encodes n bytes into out (no NUL terminator). Returns the number of chars written.
inline size_t base64Encode(const uint8_t *in, size_t n, char *out) {
    static const char kTable[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t o = 0;
    size_t i = 0;
    for (; i + 2 < n; i += 3) {
        const uint32_t v = (uint32_t(in[i]) << 16) | (uint32_t(in[i + 1]) << 8) | in[i + 2];
        out[o++] = kTable[(v >> 18) & 63];
        out[o++] = kTable[(v >> 12) & 63];
        out[o++] = kTable[(v >> 6) & 63];
        out[o++] = kTable[v & 63];
    }
    if (i < n) {
        uint32_t v = uint32_t(in[i]) << 16;
        const bool two = (i + 1 < n);
        if (two) v |= uint32_t(in[i + 1]) << 8;
        out[o++] = kTable[(v >> 18) & 63];
        out[o++] = kTable[(v >> 12) & 63];
        out[o++] = two ? kTable[(v >> 6) & 63] : '=';
        out[o++] = '=';
    }
    return o;
}

class BatchBody {
public:
    BatchBody(std::string head, std::string imagePrefix, std::string imageSuffix,
              std::string tail, const PhotoBatch &photos)
        : head_(std::move(head)),
          prefix_(std::move(imagePrefix)),
          suffix_(std::move(imageSuffix)),
          tail_(std::move(tail)),
          photos_(photos) {}

    size_t totalSize() const {
        size_t total = head_.size() + tail_.size();
        for (size_t i = 0; i < photos_.count(); i++) {
            total += prefix_.size() + base64EncodedLen(photos_.size(i)) + suffix_.size();
        }
        return total;
    }

    // Copies up to maxLen bytes of the body into out. Returns 0 at the end.
    size_t read(uint8_t *out, size_t maxLen) {
        size_t produced = 0;
        while (produced < maxLen) {
            const size_t n = readSegment(out + produced, maxLen - produced);
            if (n == 0) {
                if (!advanceSegment()) break;
                continue;
            }
            produced += n;
            offset_ += n;
        }
        return produced;
    }

    void rewind() {
        segment_ = 0;
        offset_ = 0;
    }

private:
    // Segments: 0 = head; for photo k: 1+3k prefix, 2+3k base64, 3+3k suffix; last = tail.
    size_t segmentCount() const { return 2 + 3 * photos_.count(); }

    bool advanceSegment() {
        if (segment_ + 1 >= segmentCount()) return false;
        segment_++;
        offset_ = 0;
        return true;
    }

    size_t copyText(const std::string &s, uint8_t *out, size_t maxLen) const {
        if (offset_ >= s.size()) return 0;
        size_t n = s.size() - offset_;
        if (n > maxLen) n = maxLen;
        memcpy(out, s.data() + offset_, n);
        return n;
    }

    // Stateless: derives chars [offset_, ...) of base64(data) one 4-char group at a time.
    size_t copyBase64(const uint8_t *data, size_t len, uint8_t *out, size_t maxLen) const {
        const size_t total = base64EncodedLen(len);
        size_t written = 0;
        size_t off = offset_;
        while (written < maxLen && off < total) {
            const size_t group = off / 4;
            const size_t inPos = group * 3;
            size_t inLen = len - inPos;
            if (inLen > 3) inLen = 3;
            char tmp[4];
            base64Encode(data + inPos, inLen, tmp);
            for (size_t k = off % 4; k < 4 && written < maxLen; k++) {
                out[written++] = static_cast<uint8_t>(tmp[k]);
                off++;
            }
        }
        return written;
    }

    size_t readSegment(uint8_t *out, size_t maxLen) const {
        if (segment_ == 0) return copyText(head_, out, maxLen);
        if (segment_ == segmentCount() - 1) return copyText(tail_, out, maxLen);
        const size_t photo = (segment_ - 1) / 3;
        switch ((segment_ - 1) % 3) {
            case 0:
                return copyText(prefix_, out, maxLen);
            case 1:
                return copyBase64(photos_.data(photo), photos_.size(photo), out, maxLen);
            default:
                return copyText(suffix_, out, maxLen);
        }
    }

    std::string head_, prefix_, suffix_, tail_;
    const PhotoBatch &photos_;
    size_t segment_ = 0;
    size_t offset_ = 0;
};
