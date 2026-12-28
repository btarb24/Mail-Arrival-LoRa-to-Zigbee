/* AES-128 CMAC (RFC 4493), encrypt-only software AES. Portable C. */
#ifndef CMAC_H
#define CMAC_H
#include <stdint.h>
#include <stddef.h>
void aes128_encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);
void aes_cmac(const uint8_t key[16], const uint8_t *msg, size_t len, uint8_t mac[16]);
#endif
