/*
 * TweetNaCl requires an application-provided randombytes() symbol for APIs that
 * generate keys/nonces. iHere firmware V1 only uses TweetNaCl for Ed25519
 * signature verification, so this symbol is present solely to satisfy the
 * linker. Do not use TweetNaCl key-generation APIs in firmware. Fail closed
 * if a future caller accidentally reaches one, never generate predictable keys.
 */
#include <stdlib.h>
void randombytes(unsigned char *x, unsigned long long xlen) {
  (void)x;
  (void)xlen;
  abort();
}
