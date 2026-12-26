#ifndef LIBARCHIV_H
#define LIBARCHIV_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* libarchiv: cipher/decipher convergente por seed.
 * A seed deriva deterministicamente do conteudo (SHA-256), como no
 * modo --sypher-seed do archiv: conteudo igual + mesma senha gera a
 * mesma cifra. A seed NAO vai na saida cifrada; guarde-a separada
 * (como o .key), pois decipher precisa de senha + seed.
 * Risco convergente: igualdade de conteudos vaza entre cifras. */
#define ARCHIV_SEED_SIZE 32
#define ARCHIV_TAG_SIZE 32
#define ARCHIV_HEADER_SIZE 40 /* magic (8) + tag (32) */
typedef enum { ARCHIV_OK=0, ARCHIV_ERR_ARG=-1, ARCHIV_ERR_SPACE=-2, ARCHIV_ERR_AUTH=-3 } archiv_status;
archiv_status archiv_seed(const void *plain, size_t plain_len, uint8_t seed_out[ARCHIV_SEED_SIZE]);
size_t archiv_cipher_size(size_t plain_len);
archiv_status archiv_cipher(const char *password, const void *plain, size_t plain_len, void *out, size_t out_cap, size_t *out_len, uint8_t seed_out[ARCHIV_SEED_SIZE]);
archiv_status archiv_decipher(const char *password, const uint8_t seed[ARCHIV_SEED_SIZE], const void *cipher, size_t cipher_len, void *out, size_t out_cap, size_t *out_len);
#ifdef __cplusplus
}
#endif
#endif /* LIBARCHIV_H */
