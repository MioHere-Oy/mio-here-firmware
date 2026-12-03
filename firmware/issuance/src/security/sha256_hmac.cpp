#include "ihere/security/sha256_hmac.hpp"
#include <cstring>

namespace ihere::security {
namespace {
constexpr std::uint32_t k[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};

std::uint32_t rotr(std::uint32_t x, std::uint32_t n) { return (x >> n) | (x << (32 - n)); }
std::uint32_t load_be(const std::uint8_t* p) {
  return (static_cast<std::uint32_t>(p[0]) << 24) |
         (static_cast<std::uint32_t>(p[1]) << 16) |
         (static_cast<std::uint32_t>(p[2]) << 8) |
         static_cast<std::uint32_t>(p[3]);
}
void store_be(std::uint8_t* p, std::uint32_t v) {
  p[0] = static_cast<std::uint8_t>(v >> 24);
  p[1] = static_cast<std::uint8_t>(v >> 16);
  p[2] = static_cast<std::uint8_t>(v >> 8);
  p[3] = static_cast<std::uint8_t>(v);
}

void hmac_sha256_segments(const std::uint8_t* key, std::size_t key_size,
                          const std::uint8_t* a, std::size_t a_size,
                          const std::uint8_t* b, std::size_t b_size,
                          const std::uint8_t* c, std::size_t c_size,
                          std::uint8_t out[Sha256::kDigestSize]) {
  std::uint8_t key_block[Sha256::kBlockSize]{};
  if (key_size > Sha256::kBlockSize) {
    Sha256::digest(key, key_size, key_block);
  } else if (key != nullptr && key_size > 0) {
    std::memcpy(key_block, key, key_size);
  }
  std::uint8_t ipad[Sha256::kBlockSize]{};
  std::uint8_t opad[Sha256::kBlockSize]{};
  for (std::size_t i = 0; i < Sha256::kBlockSize; ++i) {
    ipad[i] = key_block[i] ^ 0x36;
    opad[i] = key_block[i] ^ 0x5C;
  }
  std::uint8_t inner[Sha256::kDigestSize]{};
  Sha256 sha;
  sha.update(ipad, sizeof(ipad));
  sha.update(a, a_size);
  sha.update(b, b_size);
  sha.update(c, c_size);
  sha.final(inner);
  Sha256 outer;
  outer.update(opad, sizeof(opad));
  outer.update(inner, sizeof(inner));
  outer.final(out);
}
}  // namespace

Sha256::Sha256() {
  state_[0]=0x6a09e667; state_[1]=0xbb67ae85; state_[2]=0x3c6ef372; state_[3]=0xa54ff53a;
  state_[4]=0x510e527f; state_[5]=0x9b05688c; state_[6]=0x1f83d9ab; state_[7]=0x5be0cd19;
}

void Sha256::transform(const std::uint8_t block[kBlockSize]) {
  std::uint32_t w[64]{};
  for (std::uint8_t i = 0; i < 16; ++i) w[i] = load_be(block + i * 4);
  for (std::uint8_t i = 16; i < 64; ++i) {
    const auto s0 = rotr(w[i-15], 7) ^ rotr(w[i-15], 18) ^ (w[i-15] >> 3);
    const auto s1 = rotr(w[i-2], 17) ^ rotr(w[i-2], 19) ^ (w[i-2] >> 10);
    w[i] = w[i-16] + s0 + w[i-7] + s1;
  }
  std::uint32_t a=state_[0], b=state_[1], c=state_[2], d=state_[3];
  std::uint32_t e=state_[4], f=state_[5], g=state_[6], h=state_[7];
  for (std::uint8_t i = 0; i < 64; ++i) {
    const auto s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
    const auto ch = (e & f) ^ ((~e) & g);
    const auto temp1 = h + s1 + ch + k[i] + w[i];
    const auto s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
    const auto maj = (a & b) ^ (a & c) ^ (b & c);
    const auto temp2 = s0 + maj;
    h = g; g = f; f = e; e = d + temp1;
    d = c; c = b; b = a; a = temp1 + temp2;
  }
  state_[0]+=a; state_[1]+=b; state_[2]+=c; state_[3]+=d;
  state_[4]+=e; state_[5]+=f; state_[6]+=g; state_[7]+=h;
}

void Sha256::update(const std::uint8_t* data, std::size_t size) {
  if (data == nullptr || size == 0) return;
  bit_count_ += static_cast<std::uint64_t>(size) * 8u;
  while (size > 0) {
    const auto take = (size < kBlockSize - buffer_size_) ? size : (kBlockSize - buffer_size_);
    std::memcpy(buffer_ + buffer_size_, data, take);
    buffer_size_ += take;
    data += take;
    size -= take;
    if (buffer_size_ == kBlockSize) {
      transform(buffer_);
      buffer_size_ = 0;
    }
  }
}

void Sha256::final(std::uint8_t out[kDigestSize]) {
  buffer_[buffer_size_++] = 0x80;
  if (buffer_size_ > 56) {
    while (buffer_size_ < kBlockSize) buffer_[buffer_size_++] = 0;
    transform(buffer_);
    buffer_size_ = 0;
  }
  while (buffer_size_ < 56) buffer_[buffer_size_++] = 0;
  for (std::uint8_t i = 0; i < 8; ++i) {
    buffer_[56 + i] = static_cast<std::uint8_t>(bit_count_ >> (56 - 8 * i));
  }
  transform(buffer_);
  for (std::uint8_t i = 0; i < 8; ++i) store_be(out + i * 4, state_[i]);
}

void Sha256::digest(const std::uint8_t* data, std::size_t size,
                    std::uint8_t out[kDigestSize]) {
  Sha256 sha;
  sha.update(data, size);
  sha.final(out);
}

void HmacSha256::compute(const std::uint8_t* key, std::size_t key_size,
                         const std::uint8_t* data, std::size_t data_size,
                         std::uint8_t out[Sha256::kDigestSize]) {
  std::uint8_t key_block[Sha256::kBlockSize]{};
  if (key_size > Sha256::kBlockSize) {
    Sha256::digest(key, key_size, key_block);
  } else if (key != nullptr && key_size > 0) {
    std::memcpy(key_block, key, key_size);
  }
  std::uint8_t ipad[Sha256::kBlockSize]{};
  std::uint8_t opad[Sha256::kBlockSize]{};
  for (std::size_t i = 0; i < Sha256::kBlockSize; ++i) {
    ipad[i] = key_block[i] ^ 0x36;
    opad[i] = key_block[i] ^ 0x5C;
  }
  std::uint8_t inner[Sha256::kDigestSize]{};
  Sha256 sha;
  sha.update(ipad, sizeof(ipad));
  sha.update(data, data_size);
  sha.final(inner);
  Sha256 outer;
  outer.update(opad, sizeof(opad));
  outer.update(inner, sizeof(inner));
  outer.final(out);
}

void HkdfSha256::extract(const std::uint8_t* salt, std::size_t salt_size,
                         const std::uint8_t* ikm, std::size_t ikm_size,
                         std::uint8_t prk[Sha256::kDigestSize]) {
  std::uint8_t zero_salt[Sha256::kDigestSize]{};
  if (salt == nullptr || salt_size == 0) {
    HmacSha256::compute(zero_salt, sizeof(zero_salt), ikm, ikm_size, prk);
    return;
  }
  HmacSha256::compute(salt, salt_size, ikm, ikm_size, prk);
}

bool HkdfSha256::expand(const std::uint8_t prk[Sha256::kDigestSize],
                        const std::uint8_t* info, std::size_t info_size,
                        std::uint8_t* out, std::size_t out_size) {
  if (prk == nullptr || out == nullptr) return false;
  if (out_size > 255u * Sha256::kDigestSize) return false;
  std::uint8_t previous[Sha256::kDigestSize]{};
  std::size_t previous_size = 0;
  std::size_t produced = 0;
  std::uint8_t counter = 1;
  while (produced < out_size) {
    std::uint8_t ctr[1]{counter};
    hmac_sha256_segments(prk, Sha256::kDigestSize,
                         previous, previous_size,
                         info, info_size,
                         ctr, sizeof(ctr),
                         previous);
    const auto take = (out_size - produced < Sha256::kDigestSize)
                          ? out_size - produced
                          : Sha256::kDigestSize;
    std::memcpy(out + produced, previous, take);
    produced += take;
    previous_size = Sha256::kDigestSize;
    ++counter;
  }
  return true;
}

bool HkdfSha256::derive(const std::uint8_t* salt, std::size_t salt_size,
                        const std::uint8_t* ikm, std::size_t ikm_size,
                        const std::uint8_t* info, std::size_t info_size,
                        std::uint8_t* out, std::size_t out_size) {
  std::uint8_t prk[Sha256::kDigestSize]{};
  extract(salt, salt_size, ikm, ikm_size, prk);
  return expand(prk, info, info_size, out, out_size);
}
}  // namespace ihere::security
