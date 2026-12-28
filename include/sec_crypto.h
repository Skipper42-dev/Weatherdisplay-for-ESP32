/*======================================================================================
 *  sec_crypto — the sealing used by secret_store, with the HMAC passed in
 *
 *  Kept apart from secret_store.cpp, and free of anything ESP-specific, so that the
 *  very same code can be run on a PC against a software HMAC.
 *
 *  THE ONLY PRIMITIVE IS HMAC-SHA256 UNDER THE eFUSE KEY. The chip's HMAC
 *  peripheral (ESP32-S3 and ESP32-P4) computes it with a key that sits in a read-protected eFuse block, so
 *  the key itself is never in RAM, never in flash and never readable by software.
 *  Everything is built from that one function, with a distinct label per use:
 *
 *    keystream block i  = HMAC_K("S3T-enc" 0 name 0 nonce || be32(i))
 *    ciphertext         = value XOR keystream
 *    tag                = HMAC_K("S3T-tag" 0 name 0 ver || nonce || be16(len) || ciphertext)
 *    blob in NVS        = ver(1) || nonce(16) || ciphertext(len) || tag(32)
 *
 *  That is counter-mode encryption with HMAC as the pseudo-random function, then a
 *  MAC over the result (encrypt-then-MAC). The nonce is fresh random for every
 *  write, so the same value never gives the same blob twice. The name is in both
 *  inputs: a blob copied to another name, another chip, or edited by one bit does
 *  not open - it reads as "not set".
 *
 *  The web password is not stored at all, only
 *    HMAC_K("S3T-pw" 0 "webpw" 0 salt || password)   with a random 16-byte salt,
 *  which cannot be tried offline without the chip: the flash alone is not enough.
 *====================================================================================*/
#ifndef SEC_CRYPTO_H
#define SEC_CRYPTO_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define SEC_VER          1
#define SEC_NONCE        16
#define SEC_TAG          32
#define SEC_VALUE_MAX    128          /* longest value: a WiFi password is 63   */
#define SEC_NAME_MAX     15           /* an NVS key                              */
#define SEC_BLOB_MAX     (1 + SEC_NONCE + SEC_VALUE_MAX + SEC_TAG)
#define SEC_PW_BLOB      (1 + SEC_NONCE + SEC_TAG)

/*  HMAC-SHA256 of msg under the device key; false if the hardware refused. */
typedef bool (*sec_hmac_fn)(const uint8_t *msg, size_t len, uint8_t out[32]);

static inline void sec_wipe(void *p, size_t n)
{
  volatile uint8_t *v = (volatile uint8_t *)p;
  while (n--) *v++ = 0;
}

/*  Equal in time independent of where the first difference is. */
static inline bool sec_equal(const uint8_t *a, const uint8_t *b, size_t n)
{
  uint8_t d = 0;
  for (size_t i = 0; i < n; i++) d |= (uint8_t)(a[i] ^ b[i]);
  return d == 0;
}

/*  label 0 name 0 a b - into m, at most cap bytes; 0 if it does not fit. */
static inline size_t sec_msg(uint8_t *m, size_t cap, const char *label, const char *name,
                             const uint8_t *a, size_t al, const uint8_t *b, size_t bl)
{
  size_t ll = strlen(label), nl = strlen(name);
  size_t n  = ll + 1 + nl + 1 + al + bl;
  if (n > cap) return 0;
  uint8_t *p = m;
  memcpy(p, label, ll); p += ll; *p++ = 0;
  memcpy(p, name, nl);  p += nl; *p++ = 0;
  if (al) { memcpy(p, a, al); p += al; }
  if (bl) { memcpy(p, b, bl); p += bl; }
  return n;
}

#define SEC_MSG_CAP  (8 + 1 + SEC_NAME_MAX + 1 + 1 + SEC_NONCE + 2 + SEC_VALUE_MAX)

/*  XOR len bytes of buf with the keystream for (name, nonce). */
static inline bool sec_xor(sec_hmac_fn h, const char *name, const uint8_t *nonce,
                           uint8_t *buf, size_t len)
{
  uint8_t m[SEC_MSG_CAP], ks[32], ctr[4];
  bool    ok = true;

  for (uint32_t i = 0; ok && i * 32 < len; i++) {
    ctr[0] = (uint8_t)(i >> 24); ctr[1] = (uint8_t)(i >> 16);
    ctr[2] = (uint8_t)(i >> 8);  ctr[3] = (uint8_t)i;
    size_t n = sec_msg(m, sizeof(m), "S3T-enc", name, nonce, SEC_NONCE, ctr, 4);
    ok = n && h(m, n, ks);
    size_t k = len - i * 32 < 32 ? len - i * 32 : 32;
    for (size_t j = 0; ok && j < k; j++) buf[i * 32 + j] ^= ks[j];
  }
  sec_wipe(ks, sizeof(ks));
  return ok;
}

/*  The tag over ver || nonce || be16(len) || ciphertext, as laid out in blob. */
static inline bool sec_tag(sec_hmac_fn h, const char *name, const uint8_t *blob,
                           size_t len, uint8_t out[32])
{
  uint8_t m[SEC_MSG_CAP], hdr[1 + SEC_NONCE + 2];
  memcpy(hdr, blob, 1 + SEC_NONCE);
  hdr[1 + SEC_NONCE]     = (uint8_t)(len >> 8);
  hdr[1 + SEC_NONCE + 1] = (uint8_t)len;
  size_t n = sec_msg(m, sizeof(m), "S3T-tag", name, hdr, sizeof(hdr),
                     blob + 1 + SEC_NONCE, len);
  return n && h(m, n, out);
}

/*  Seals value (len bytes) under name with the given fresh nonce. Returns the blob
 *  length, or 0 if the value or the name is too long or the HMAC failed. */
static inline size_t sec_seal(sec_hmac_fn h, const char *name, const uint8_t nonce[SEC_NONCE],
                              const uint8_t *value, size_t len, uint8_t *blob, size_t cap)
{
  size_t total = 1 + SEC_NONCE + len + SEC_TAG;
  if (len > SEC_VALUE_MAX || strlen(name) > SEC_NAME_MAX || total > cap) return 0;

  blob[0] = SEC_VER;
  memcpy(blob + 1, nonce, SEC_NONCE);
  memcpy(blob + 1 + SEC_NONCE, value, len);
  if (!sec_xor(h, name, nonce, blob + 1 + SEC_NONCE, len) ||
      !sec_tag(h, name, blob, len, blob + 1 + SEC_NONCE + len)) {
    sec_wipe(blob, total);
    return 0;
  }
  return total;
}

/*  Opens a blob into out (cap bytes, NUL-terminated). Returns the value length, or
 *  -1 for a blob that is malformed, of another version, sealed under another name
 *  or key, or altered. out is wiped on any failure. */
static inline int sec_open(sec_hmac_fn h, const char *name, const uint8_t *blob, size_t blen,
                           char *out, size_t cap)
{
  uint8_t t[32];
  if (cap) out[0] = 0;
  if (blen < 1 + SEC_NONCE + SEC_TAG || blob[0] != SEC_VER) return -1;
  size_t len = blen - 1 - SEC_NONCE - SEC_TAG;
  if (len > SEC_VALUE_MAX || len + 1 > cap) return -1;

  if (!sec_tag(h, name, blob, len, t) || !sec_equal(t, blob + 1 + SEC_NONCE + len, SEC_TAG))
    return -1;

  memcpy(out, blob + 1 + SEC_NONCE, len);
  if (!sec_xor(h, name, blob + 1, (uint8_t *)out, len)) {
    sec_wipe(out, len);
    return -1;
  }
  out[len] = 0;
  return (int)len;
}

/*  The stored form of a password: ver || salt || HMAC_K("S3T-pw" 0 "webpw" 0 salt || pw). */
static inline bool sec_pw_hash(sec_hmac_fn h, const uint8_t salt[SEC_NONCE], const char *pw,
                               uint8_t out[32])
{
  uint8_t m[SEC_MSG_CAP];
  size_t  pl = strlen(pw);
  if (pl > SEC_VALUE_MAX) return false;
  size_t n = sec_msg(m, sizeof(m), "S3T-pw", "webpw", salt, SEC_NONCE, (const uint8_t *)pw, pl);
  bool ok = n && h(m, n, out);
  sec_wipe(m, sizeof(m));
  return ok;
}

#endif /* SEC_CRYPTO_H */
