// Host-side unit tests for the Arduino-free multi-photo core.
// Build/run: bash tests/host/run.sh
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "batch_body.h"
#include "photo_batch.h"

static std::string b64(const std::string &in) {
    std::string out(base64EncodedLen(in.size()), '\0');
    const size_t n = base64Encode(reinterpret_cast<const uint8_t *>(in.data()), in.size(), &out[0]);
    out.resize(n);
    return out;
}

static void test_base64_vectors() {
    assert(b64("") == "");
    assert(b64("f") == "Zg==");
    assert(b64("fo") == "Zm8=");
    assert(b64("foo") == "Zm9v");
    assert(b64("foob") == "Zm9vYg==");
    assert(b64("fooba") == "Zm9vYmE=");
    assert(b64("foobar") == "Zm9vYmFy");
    for (size_t n = 0; n <= 20; n++) {
        const std::string s(n, 'x');
        assert(b64(s).size() == base64EncodedLen(n));
    }
}

static void test_photo_batch_limits() {
    PhotoBatch batch(3);
    assert(batch.maxPhotos() == 3);
    assert(batch.count() == 0);

    uint8_t a[3] = {1, 2, 3};
    assert(batch.add(a, 3) == 1);
    a[0] = 99;  // mutate the source; the stored copy must not change
    assert(batch.data(0)[0] == 1);
    assert(batch.size(0) == 3);

    uint8_t b[2] = {4, 5};
    assert(batch.add(b, 2) == 2);
    assert(batch.add(b, 2) == 3);
    assert(batch.add(b, 2) == -1);  // full
    assert(batch.count() == 3);
    assert(batch.add(b, 0) == -2 || batch.count() == 3);  // never grows past the limit

    batch.clear();
    assert(batch.count() == 0);
    assert(batch.add(b, 2) == 1);
}

// Allocator that succeeds a limited number of times, then fails (simulates PSRAM full).
static int g_allocBudget = 0;
static uint8_t *limitedAlloc(size_t n) {
    if (g_allocBudget <= 0) return nullptr;
    g_allocBudget--;
    return static_cast<uint8_t *>(malloc(n));
}

static void test_photo_batch_alloc_failure_keeps_existing() {
    g_allocBudget = 2;
    PhotoBatch batch(5, limitedAlloc);
    uint8_t a[2] = {1, 2};
    assert(batch.add(a, 2) == 1);
    assert(batch.add(a, 2) == 2);
    assert(batch.add(a, 2) == -2);  // allocation failed: reported, not silently accepted
    assert(batch.count() == 2);
    assert(batch.data(0)[0] == 1 && batch.size(1) == 2);  // earlier photos intact
    g_allocBudget = 1;
    assert(batch.add(a, 2) == 3);  // recovers once memory is available again
}

static void test_photo_batch_rejects_empty() {
    PhotoBatch batch(3);
    uint8_t x = 7;
    assert(batch.add(&x, 0) == -2);
    assert(batch.count() == 0);
}

static std::string drain(BatchBody &body, size_t chunk) {
    std::string out;
    std::vector<uint8_t> buf(chunk);
    for (;;) {
        const size_t n = body.read(buf.data(), chunk);
        if (n == 0) break;
        out.append(reinterpret_cast<const char *>(buf.data()), n);
    }
    return out;
}

static void test_batch_body_total_and_chunking() {
    PhotoBatch batch(5);
    const uint8_t p1[3] = {0xFF, 0xD8, 0x01};
    const uint8_t p2[1] = {0x02};
    assert(batch.add(p1, 3) == 1);
    assert(batch.add(p2, 1) == 2);

    const std::string expected = std::string("H") + "<" + "/9gB" + ">" + "<" + "Ag==" + ">" + "T";
    BatchBody body("H", "<", ">", "T", batch);
    assert(body.totalSize() == expected.size());
    assert(drain(body, 1) == expected);
    body.rewind();
    assert(drain(body, 3) == expected);
    body.rewind();
    assert(drain(body, 4096) == expected);
}

static void test_batch_body_large_photo_across_chunk_sizes() {
    std::string photo(1001, '\0');  // length not a multiple of 3
    for (size_t i = 0; i < photo.size(); i++) photo[i] = static_cast<char>(i * 31 + 7);
    PhotoBatch batch(2);
    assert(batch.add(reinterpret_cast<const uint8_t *>(photo.data()), photo.size()) == 1);

    const std::string expected = "{[" + b64(photo) + "]}";
    BatchBody body("{[", "", "", "]}", batch);
    assert(body.totalSize() == expected.size());
    const size_t chunks[] = {1, 2, 5, 7, 64, 4095};
    for (size_t chunk : chunks) {
        body.rewind();
        assert(drain(body, chunk) == expected);
    }
}

static void test_batch_body_no_photos() {
    PhotoBatch batch(5);
    BatchBody body("H", "<", ">", "T", batch);
    assert(body.totalSize() == 2);
    assert(drain(body, 7) == "HT");
}

int main() {
    test_base64_vectors();
    test_photo_batch_limits();
    test_photo_batch_alloc_failure_keeps_existing();
    test_photo_batch_rejects_empty();
    test_batch_body_total_and_chunking();
    test_batch_body_large_photo_across_chunk_sizes();
    test_batch_body_no_photos();
    std::puts("PASS");
    return 0;
}
