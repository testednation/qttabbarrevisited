// QTTabBar Native Cryptographic File Hasher (MD5, SHA-1, SHA-256, SHA-512)
// Pure zero-dependency RFC 1321 / FIPS 180-4 implementation.

#include "qt/qt_hash.h"
#include "qt/qt_log.h"
#include <cstdio>
#include <cstring>
#include <vector>

namespace qt {

namespace {

inline uint32_t RotL32(uint32_t x, unsigned n) { return (x << n) | (x >> (32 - n)); }
inline uint32_t RotR32(uint32_t x, unsigned n) { return (x >> n) | (x << (32 - n)); }
inline uint64_t RotR64(uint64_t x, unsigned n) { return (x >> n) | (x << (64 - n)); }

inline uint32_t LoadLE32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
inline uint32_t LoadBE32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}
inline uint64_t LoadBE64(const uint8_t* p) {
    return (uint64_t(LoadBE32(p)) << 32) | uint64_t(LoadBE32(p + 4));
}

std::string BytesToHex(const uint8_t* b, size_t n) {
    static const char kHex[] = "0123456789abcdef";
    std::string out(n * 2, '\0');
    for (size_t i = 0; i < n; ++i) {
        out[i * 2]     = kHex[(b[i] >> 4) & 0xF];
        out[i * 2 + 1] = kHex[b[i] & 0xF];
    }
    return out;
}

// ============================================================================
// MD5 (RFC 1321)
// ============================================================================
class Md5Ctx {
public:
    void Init() {
        state_[0] = 0x67452301u;
        state_[1] = 0xefcdab89u;
        state_[2] = 0x98badcfeu;
        state_[3] = 0x10325476u;
        total_len_ = 0;
        buf_len_ = 0;
    }
    void Update(const uint8_t* data, size_t len) {
        total_len_ += len;
        size_t i = 0;
        if (buf_len_ > 0) {
            size_t take = (64 - buf_len_ < len) ? (64 - buf_len_) : len;
            std::memcpy(buf_ + buf_len_, data, take);
            buf_len_ += take;
            i += take;
            if (buf_len_ == 64) {
                Transform(buf_);
                buf_len_ = 0;
            }
        }
        while (i + 64 <= len) {
            Transform(data + i);
            i += 64;
        }
        if (i < len) {
            buf_len_ = len - i;
            std::memcpy(buf_, data + i, buf_len_);
        }
    }
    void Final(uint8_t out[16]) {
        uint64_t bit_len = total_len_ * 8;
        uint8_t pad = 0x80;
        Update(&pad, 1);
        uint8_t zero = 0x00;
        while (buf_len_ != 56) Update(&zero, 1);
        uint8_t len_bytes[8];
        for (int i = 0; i < 8; ++i) len_bytes[i] = static_cast<uint8_t>((bit_len >> (i * 8)) & 0xFF);
        Update(len_bytes, 8);
        for (int i = 0; i < 4; ++i) {
            out[i * 4 + 0] = static_cast<uint8_t>(state_[i] & 0xFF);
            out[i * 4 + 1] = static_cast<uint8_t>((state_[i] >> 8) & 0xFF);
            out[i * 4 + 2] = static_cast<uint8_t>((state_[i] >> 16) & 0xFF);
            out[i * 4 + 3] = static_cast<uint8_t>((state_[i] >> 24) & 0xFF);
        }
    }
private:
    void Transform(const uint8_t block[64]) {
        static const uint32_t k[64] = {
            0xd76aa478u,0xe8c7b756u,0x242070dbu,0xc1bdceeeu,0xf57c0fafu,0x4787c62au,0xa8304613u,0xfd469501u,
            0x698098d8u,0x8b44f7afu,0xffff5bb1u,0x895cd7beu,0x6b901122u,0xfd987193u,0xa679438eu,0x49b40821u,
            0xf61e2562u,0xc040b340u,0x265e5a51u,0xe9b6c7aau,0xd62f105du,0x02441453u,0xd8a1e681u,0xe7d3fbc8u,
            0x21e1cde6u,0xc33707d6u,0xf4d50d87u,0x455a14edu,0xa9e3e905u,0xfcefa3f8u,0x676f02d9u,0x8d2a4c8au,
            0xfffa3942u,0x8771f681u,0x6d9d6122u,0xfde5380cu,0xa4beea44u,0x4bdecfa9u,0xf6bb4b60u,0xbebfbc70u,
            0x289b7ec6u,0xeaa127fau,0xd4ef3085u,0x04881d05u,0xd9d4d039u,0xe6db99e5u,0x1fa27cf8u,0xc4ac5665u,
            0xf4292244u,0x432aff97u,0xab9423a7u,0xfc93a039u,0x655b59c3u,0x8f0ccc92u,0xffeff47du,0x85845dd1u,
            0x6fa87e4fu,0xfe2ce6e0u,0xa3014314u,0x4e0811a1u,0xf7537e82u,0xbd3af235u,0x2ad7d2bbu,0xeb86d391u
        };
        static const unsigned s[64] = {
            7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,
            5, 9,14,20,5, 9,14,20,5, 9,14,20,5, 9,14,20,
            4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,
            6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21
        };
        uint32_t m[16];
        for (int i = 0; i < 16; ++i) m[i] = LoadLE32(block + i * 4);
        uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3];
        for (unsigned i = 0; i < 64; ++i) {
            uint32_t f, g;
            if (i < 16)      { f = (b & c) | ((~b) & d); g = i; }
            else if (i < 32) { f = (d & b) | ((~d) & c); g = (5 * i + 1) & 15; }
            else if (i < 48) { f = b ^ c ^ d;            g = (3 * i + 5) & 15; }
            else             { f = c ^ (b | (~d));       g = (7 * i) & 15; }
            uint32_t tmp = d;
            d = c;
            c = b;
            b = b + RotL32(a + f + k[i] + m[g], s[i]);
            a = tmp;
        }
        state_[0] += a; state_[1] += b; state_[2] += c; state_[3] += d;
    }
    uint32_t state_[4]{};
    uint64_t total_len_ = 0;
    uint8_t  buf_[64]{};
    size_t   buf_len_ = 0;
};

// ============================================================================
// SHA-1 (FIPS 180-4)
// ============================================================================
class Sha1Ctx {
public:
    void Init() {
        state_[0] = 0x67452301u;
        state_[1] = 0xEFCDAB89u;
        state_[2] = 0x98BADCFEu;
        state_[3] = 0x10325476u;
        state_[4] = 0xC3D2E1F0u;
        total_len_ = 0;
        buf_len_ = 0;
    }
    void Update(const uint8_t* data, size_t len) {
        total_len_ += len;
        size_t i = 0;
        if (buf_len_ > 0) {
            size_t take = (64 - buf_len_ < len) ? (64 - buf_len_) : len;
            std::memcpy(buf_ + buf_len_, data, take);
            buf_len_ += take;
            i += take;
            if (buf_len_ == 64) { Transform(buf_); buf_len_ = 0; }
        }
        while (i + 64 <= len) { Transform(data + i); i += 64; }
        if (i < len) { buf_len_ = len - i; std::memcpy(buf_, data + i, buf_len_); }
    }
    void Final(uint8_t out[20]) {
        uint64_t bit_len = total_len_ * 8;
        uint8_t pad = 0x80; Update(&pad, 1);
        uint8_t zero = 0x00;
        while (buf_len_ != 56) Update(&zero, 1);
        uint8_t len_bytes[8];
        for (int i = 0; i < 8; ++i) len_bytes[7 - i] = static_cast<uint8_t>((bit_len >> (i * 8)) & 0xFF);
        Update(len_bytes, 8);
        for (int i = 0; i < 5; ++i) {
            out[i * 4 + 0] = static_cast<uint8_t>((state_[i] >> 24) & 0xFF);
            out[i * 4 + 1] = static_cast<uint8_t>((state_[i] >> 16) & 0xFF);
            out[i * 4 + 2] = static_cast<uint8_t>((state_[i] >> 8) & 0xFF);
            out[i * 4 + 3] = static_cast<uint8_t>(state_[i] & 0xFF);
        }
    }
private:
    void Transform(const uint8_t block[64]) {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i) w[i] = LoadBE32(block + i * 4);
        for (int i = 16; i < 80; ++i) w[i] = RotL32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3], e = state_[4];
        for (int i = 0; i < 80; ++i) {
            uint32_t f, k;
            if (i < 20)      { f = (b & c) | ((~b) & d);           k = 0x5A827999u; }
            else if (i < 40) { f = b ^ c ^ d;                      k = 0x6ED9EBA1u; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d);    k = 0x8F1BBCDCu; }
            else             { f = b ^ c ^ d;                      k = 0xCA62C1D6u; }
            uint32_t tmp = RotL32(a, 5) + f + e + k + w[i];
            e = d; d = c; c = RotL32(b, 30); b = a; a = tmp;
        }
        state_[0] += a; state_[1] += b; state_[2] += c; state_[3] += d; state_[4] += e;
    }
    uint32_t state_[5]{};
    uint64_t total_len_ = 0;
    uint8_t  buf_[64]{};
    size_t   buf_len_ = 0;
};

// ============================================================================
// SHA-256 (FIPS 180-4)
// ============================================================================
class Sha256Ctx {
public:
    void Init() {
        state_[0] = 0x6a09e667u; state_[1] = 0xbb67ae85u;
        state_[2] = 0x3c6ef372u; state_[3] = 0xa54ff53au;
        state_[4] = 0x510e527fu; state_[5] = 0x9b05688cu;
        state_[6] = 0x1f83d9abu; state_[7] = 0x5be0cd19u;
        total_len_ = 0;
        buf_len_ = 0;
    }
    void Update(const uint8_t* data, size_t len) {
        total_len_ += len;
        size_t i = 0;
        if (buf_len_ > 0) {
            size_t take = (64 - buf_len_ < len) ? (64 - buf_len_) : len;
            std::memcpy(buf_ + buf_len_, data, take);
            buf_len_ += take;
            i += take;
            if (buf_len_ == 64) { Transform(buf_); buf_len_ = 0; }
        }
        while (i + 64 <= len) { Transform(data + i); i += 64; }
        if (i < len) { buf_len_ = len - i; std::memcpy(buf_, data + i, buf_len_); }
    }
    void Final(uint8_t out[32]) {
        uint64_t bit_len = total_len_ * 8;
        uint8_t pad = 0x80; Update(&pad, 1);
        uint8_t zero = 0x00;
        while (buf_len_ != 56) Update(&zero, 1);
        uint8_t len_bytes[8];
        for (int i = 0; i < 8; ++i) len_bytes[7 - i] = static_cast<uint8_t>((bit_len >> (i * 8)) & 0xFF);
        Update(len_bytes, 8);
        for (int i = 0; i < 8; ++i) {
            out[i * 4 + 0] = static_cast<uint8_t>((state_[i] >> 24) & 0xFF);
            out[i * 4 + 1] = static_cast<uint8_t>((state_[i] >> 16) & 0xFF);
            out[i * 4 + 2] = static_cast<uint8_t>((state_[i] >> 8) & 0xFF);
            out[i * 4 + 3] = static_cast<uint8_t>(state_[i] & 0xFF);
        }
    }
private:
    void Transform(const uint8_t block[64]) {
        static const uint32_t k[64] = {
            0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
            0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
            0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
            0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
            0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
            0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
            0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
            0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
        };
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = LoadBE32(block + i * 4);
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = RotR32(w[i - 15], 7) ^ RotR32(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = RotR32(w[i - 2], 17) ^ RotR32(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a=state_[0], b=state_[1], c=state_[2], d=state_[3];
        uint32_t e=state_[4], f=state_[5], g=state_[6], h=state_[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = RotR32(e, 6) ^ RotR32(e, 11) ^ RotR32(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t t1 = h + S1 + ch + k[i] + w[i];
            uint32_t S0 = RotR32(a, 2) ^ RotR32(a, 13) ^ RotR32(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = S0 + maj;
            h = g; g = f; f = e; e = d + t1;
            d = c; c = b; b = a; a = t1 + t2;
        }
        state_[0]+=a; state_[1]+=b; state_[2]+=c; state_[3]+=d;
        state_[4]+=e; state_[5]+=f; state_[6]+=g; state_[7]+=h;
    }
    uint32_t state_[8]{};
    uint64_t total_len_ = 0;
    uint8_t  buf_[64]{};
    size_t   buf_len_ = 0;
};

// ============================================================================
// SHA-512 (FIPS 180-4)
// ============================================================================
class Sha512Ctx {
public:
    void Init() {
        state_[0] = 0x6a09e667f3bcc908ULL; state_[1] = 0xbb67ae8584caa73bULL;
        state_[2] = 0x3c6ef372fe94f82bULL; state_[3] = 0xa54ff53a5f1d36f1ULL;
        state_[4] = 0x510e527fade682d1ULL; state_[5] = 0x9b05688c2b3e6c1fULL;
        state_[6] = 0x1f83d9abfb41bd6bULL; state_[7] = 0x5be0cd19137e2179ULL;
        total_len_ = 0;
        buf_len_ = 0;
    }
    void Update(const uint8_t* data, size_t len) {
        total_len_ += len;
        size_t i = 0;
        if (buf_len_ > 0) {
            size_t take = (128 - buf_len_ < len) ? (128 - buf_len_) : len;
            std::memcpy(buf_ + buf_len_, data, take);
            buf_len_ += take;
            i += take;
            if (buf_len_ == 128) { Transform(buf_); buf_len_ = 0; }
        }
        while (i + 128 <= len) { Transform(data + i); i += 128; }
        if (i < len) { buf_len_ = len - i; std::memcpy(buf_, data + i, buf_len_); }
    }
    void Final(uint8_t out[64]) {
        uint64_t bit_len = total_len_ * 8;
        uint8_t pad = 0x80; Update(&pad, 1);
        uint8_t zero = 0x00;
        while (buf_len_ != 112) Update(&zero, 1);
        uint8_t len_bytes[16] = {};
        for (int i = 0; i < 8; ++i) len_bytes[15 - i] = static_cast<uint8_t>((bit_len >> (i * 8)) & 0xFF);
        Update(len_bytes, 16);
        for (int i = 0; i < 8; ++i) {
            for (int b = 0; b < 8; ++b) {
                out[i * 8 + b] = static_cast<uint8_t>((state_[i] >> (56 - b * 8)) & 0xFF);
            }
        }
    }
private:
    void Transform(const uint8_t block[128]) {
        static const uint64_t k[80] = {
            0x428a2f98d728ae22ULL,0x7137449123ef65cdULL,0xb5c0fbcfec4d3b2fULL,0xe9b5dba58189dbbcULL,
            0x3956c25bf348b538ULL,0x59f111f1b605d019ULL,0x923f82a4af194f9bULL,0xab1c5ed5da6d8118ULL,
            0xd807aa98a3030242ULL,0x12835b0145706fbeULL,0x243185be4ee4b28cULL,0x550c7dc3d5ffb4e2ULL,
            0x72be5d74f27b896fULL,0x80deb1fe3b1696b1ULL,0x9bdc06a725c71235ULL,0xc19bf174cf692694ULL,
            0xe49b69c19ef14ad2ULL,0xefbe4786384f25e3ULL,0x0fc19dc68b8cd5b5ULL,0x240ca1cc77ac9c65ULL,
            0x2de92c6f592b0275ULL,0x4a7484aa6ea6e483ULL,0x5cb0a9dcbd41fbd4ULL,0x76f988da831153b5ULL,
            0x983e5152ee66dfabULL,0xa831c66d2db43210ULL,0xb00327c898fb213fULL,0xbf597fc7beef0ee4ULL,
            0xc6e00bf33da88fc2ULL,0xd5a79147930aa725ULL,0x06ca6351e003826fULL,0x142929670a0e6e70ULL,
            0x27b70a8546d22ffcULL,0x2e1b21385c26c926ULL,0x4d2c6dfc5ac42aedULL,0x53380d139d95b3dfULL,
            0x650a73548baf63deULL,0x766a0abb3c77b2a8ULL,0x81c2c92e47edaee6ULL,0x92722c851482353bULL,
            0xa2bfe8a14cf10364ULL,0xa81a664bbc423001ULL,0xc24b8b70d0f89791ULL,0xc76c51a30654be30ULL,
            0xd192e819d6ef5218ULL,0xd69906245565a910ULL,0xf40e35855771202aULL,0x106aa07032bbd1b8ULL,
            0x19a4c116b8d2d0c8ULL,0x1e376c085141ab53ULL,0x2748774cdf8eeb99ULL,0x34b0bcb5e19b48a8ULL,
            0x391c0cb3c5c95a63ULL,0x4ed8aa4ae3418acbULL,0x5b9cca4f7763e373ULL,0x682e6ff3d6b2b8a3ULL,
            0x748f82ee5defb2fcULL,0x78a5636f43172f60ULL,0x84c87814a1f0ab72ULL,0x8cc702081a6439ecULL,
            0x90befffa23631e28ULL,0xa4506cebde82bde9ULL,0xbef9a3f7b2c67915ULL,0xc67178f2e372532bULL,
            0xca273eceea26619cULL,0xd186b8c721c0c207ULL,0xeada7dd6cde0eb1eULL,0xf57d4f7fee6ed178ULL,
            0x06f067aa72176fbaULL,0x0a637dc5a2c898a6ULL,0x113f9804bef90daeULL,0x1b710b35131c471bULL,
            0x28db77f523047d84ULL,0x32caab7b40c72493ULL,0x3c9ebe0a15c9bebcULL,0x431d67c49c100d4cULL,
            0x4cc5d4becb3e42b6ULL,0x597f299cfc657e2aULL,0x5fcb6fab3ad6faecULL,0x6c44198c4a475817ULL
        };
        uint64_t w[80];
        for (int i = 0; i < 16; ++i) w[i] = LoadBE64(block + i * 8);
        for (int i = 16; i < 80; ++i) {
            uint64_t s0 = RotR64(w[i - 15], 1) ^ RotR64(w[i - 15], 8) ^ (w[i - 15] >> 7);
            uint64_t s1 = RotR64(w[i - 2], 19) ^ RotR64(w[i - 2], 61) ^ (w[i - 2] >> 6);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint64_t a=state_[0], b=state_[1], c=state_[2], d=state_[3];
        uint64_t e=state_[4], f=state_[5], g=state_[6], h=state_[7];
        for (int i = 0; i < 80; ++i) {
            uint64_t S1 = RotR64(e, 14) ^ RotR64(e, 18) ^ RotR64(e, 41);
            uint64_t ch = (e & f) ^ ((~e) & g);
            uint64_t t1 = h + S1 + ch + k[i] + w[i];
            uint64_t S0 = RotR64(a, 28) ^ RotR64(a, 34) ^ RotR64(a, 39);
            uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint64_t t2 = S0 + maj;
            h = g; g = f; f = e; e = d + t1;
            d = c; c = b; b = a; a = t1 + t2;
        }
        state_[0]+=a; state_[1]+=b; state_[2]+=c; state_[3]+=d;
        state_[4]+=e; state_[5]+=f; state_[6]+=g; state_[7]+=h;
    }
    uint64_t state_[8]{};
    uint64_t total_len_ = 0;
    uint8_t  buf_[128]{};
    size_t   buf_len_ = 0;
};

struct AnyHasher {
    HashAlgorithm algo;
    Md5Ctx    md5;
    Sha1Ctx   sha1;
    Sha256Ctx sha256;
    Sha512Ctx sha512;

    explicit AnyHasher(HashAlgorithm a) : algo(a) {
        switch (algo) {
            case HashAlgorithm::MD5:    md5.Init(); break;
            case HashAlgorithm::SHA1:   sha1.Init(); break;
            case HashAlgorithm::SHA256: sha256.Init(); break;
            case HashAlgorithm::SHA512: sha512.Init(); break;
        }
    }
    void Update(const uint8_t* d, size_t n) {
        switch (algo) {
            case HashAlgorithm::MD5:    md5.Update(d, n); break;
            case HashAlgorithm::SHA1:   sha1.Update(d, n); break;
            case HashAlgorithm::SHA256: sha256.Update(d, n); break;
            case HashAlgorithm::SHA512: sha512.Update(d, n); break;
        }
    }
    std::string FinalHex() {
        uint8_t digest[64]{};
        switch (algo) {
            case HashAlgorithm::MD5:    md5.Final(digest);    return BytesToHex(digest, 16);
            case HashAlgorithm::SHA1:   sha1.Final(digest);   return BytesToHex(digest, 20);
            case HashAlgorithm::SHA256: sha256.Final(digest); return BytesToHex(digest, 32);
            case HashAlgorithm::SHA512: sha512.Final(digest); return BytesToHex(digest, 64);
        }
        return {};
    }
};

} // namespace

const wchar_t* HashAlgorithmName(HashAlgorithm algo) {
    switch (algo) {
        case HashAlgorithm::MD5:    return L"MD5";
        case HashAlgorithm::SHA1:   return L"SHA-1";
        case HashAlgorithm::SHA256: return L"SHA-256";
        case HashAlgorithm::SHA512: return L"SHA-512";
        default:                    return L"SHA-256";
    }
}

std::string ComputeBufferHash(HashAlgorithm algo, const uint8_t* data, size_t len) {
    AnyHasher h(algo);
    if (data && len > 0) h.Update(data, len);
    return h.FinalHex();
}

std::string ComputeStringHash(HashAlgorithm algo, const std::string& text) {
    return ComputeBufferHash(algo, reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

FileHashResult ComputeFileHash(HashAlgorithm algo,
                               const std::wstring& file_path,
                               HashProgressCallback progress_cb) {
    FileHashResult res;
#ifdef _WIN32
    FILE* f = _wfopen(file_path.c_str(), L"rb");
#else
    FILE* f = std::fopen(WideToUtf8(file_path).c_str(), "rb");
#endif
    if (!f) return res;

    std::fseek(f, 0, SEEK_END);
    long fsz = std::ftell(f);
    res.file_size = (fsz > 0) ? static_cast<uint64_t>(fsz) : 0;
    std::rewind(f);

    AnyHasher hasher(algo);
    std::vector<uint8_t> chunk(65536);
    uint64_t done = 0;
    while (true) {
        size_t n = std::fread(chunk.data(), 1, chunk.size(), f);
        if (n > 0) {
            hasher.Update(chunk.data(), n);
            done += n;
            if (progress_cb && !progress_cb(done, res.file_size)) {
                std::fclose(f);
                res.cancelled = true;
                return res;
            }
        }
        if (n < chunk.size()) break;
    }
    std::fclose(f);

    res.hex_lower = hasher.FinalHex();
    res.hex_upper.reserve(res.hex_lower.size());
    for (char c : res.hex_lower) {
        res.hex_upper.push_back(static_cast<wchar_t>((c >= 'a' && c <= 'f') ? (c - 'a' + 'A') : c));
    }
    res.ok = true;
    return res;
}

} // namespace qt
