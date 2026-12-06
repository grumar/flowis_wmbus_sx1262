// Host stub of rweather Crypto's AES128 (single-block ECB).
// macOS: CommonCrypto. Linux: OpenSSL libcrypto (link with -lcrypto).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#if defined(__APPLE__)
#include <CommonCrypto/CommonCryptor.h>
#else
#include <openssl/evp.h>
#endif

class AES128 {
  uint8_t key_[16] = {0};

 public:
  bool setKey(const uint8_t *key, size_t len) {
    if (len != 16) return false;
    memcpy(key_, key, 16);
    return true;
  }
  void decryptBlock(uint8_t *out, const uint8_t *in) {
#if defined(__APPLE__)
    size_t moved = 0;
    CCCrypt(kCCDecrypt, kCCAlgorithmAES, kCCOptionECBMode, key_, 16, nullptr, in, 16, out, 16, &moved);
#else
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    int n = 0;
    EVP_DecryptInit_ex(ctx, EVP_aes_128_ecb(), nullptr, key_, nullptr);
    EVP_CIPHER_CTX_set_padding(ctx, 0);
    EVP_DecryptUpdate(ctx, out, &n, in, 16);
    EVP_CIPHER_CTX_free(ctx);
#endif
  }
};
