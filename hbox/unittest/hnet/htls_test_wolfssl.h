#ifndef HTLS_TEST_WOLFSSL_H
#define HTLS_TEST_WOLFSSL_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct htls_wolfssl_dtls13 htls_wolfssl_dtls13_t;

const uint8_t *htls_wolfssl_test_cert_der(size_t *length);

htls_wolfssl_dtls13_t *htls_wolfssl_dtls13_new(int fd,int server,const uint8_t *ca_der,size_t ca_length,const char *server_name);
int htls_wolfssl_dtls13_step(htls_wolfssl_dtls13_t *context,int *connected);
int htls_wolfssl_dtls13_write(htls_wolfssl_dtls13_t *context,const uint8_t *data,size_t length,size_t *written);
int htls_wolfssl_dtls13_read(htls_wolfssl_dtls13_t *context,uint8_t *data,size_t length,size_t *read_length);
const char *htls_wolfssl_dtls13_error(htls_wolfssl_dtls13_t *context);
void htls_wolfssl_dtls13_free(htls_wolfssl_dtls13_t *context);
void htls_wolfssl_dtls13_deinit(void);

#ifdef __cplusplus
}
#endif
#endif
