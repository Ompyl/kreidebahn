// The few functions the game needs from wolfSSL 5.8.0 (GPL, https://www.wolfssl.com), all with opaque types.
// The library is the one that comes with USB Loader GX. Its full headers depend on the options it was
// built with, which are not known, so they are not used here.
#pragma once
extern "C"
{
struct WOLFSSL;
struct WOLFSSL_CTX;
struct WOLFSSL_METHOD;
struct ecc_key;
typedef int (*WOLFSSL_IO)(WOLFSSL *, char *, int, void *);

int wolfSSL_Init();
WOLFSSL_METHOD *wolfTLSv1_2_client_method();
WOLFSSL_CTX *wolfSSL_CTX_new(WOLFSSL_METHOD *);
void wolfSSL_CTX_free(WOLFSSL_CTX *);
void wolfSSL_CTX_set_verify(WOLFSSL_CTX *, int mode, void *callback);
void wolfSSL_CTX_SetIORecv(WOLFSSL_CTX *, WOLFSSL_IO);
void wolfSSL_CTX_SetIOSend(WOLFSSL_CTX *, WOLFSSL_IO);
int wolfSSL_CTX_UseSNI(WOLFSSL_CTX *, unsigned char type, const void *name, unsigned short size);
WOLFSSL *wolfSSL_new(WOLFSSL_CTX *);
void wolfSSL_free(WOLFSSL *);
void wolfSSL_SetIOReadCtx(WOLFSSL *, void *);
void wolfSSL_SetIOWriteCtx(WOLFSSL *, void *);
int wolfSSL_connect(WOLFSSL *);
int wolfSSL_read(WOLFSSL *, void *, int);
int wolfSSL_write(WOLFSSL *, const void *, int);
int wolfSSL_get_error(WOLFSSL *, int);

ecc_key *wc_ecc_key_new(void *heap);
void wc_ecc_key_free(ecc_key *);
int wc_ecc_import_x963(const unsigned char *in, unsigned size, ecc_key *);
int wc_ecc_verify_hash(const unsigned char *sig, unsigned sigSize, const unsigned char *hash, unsigned hashSize, int *good, ecc_key *);
}
enum
{
	WOLFSSL_SUCCESS = 1, WOLFSSL_VERIFY_NONE = 0, WOLFSSL_ERROR_WANT_READ = 2, WOLFSSL_ERROR_WANT_WRITE = 3,
	WOLFSSL_CBIO_ERR_GENERAL = -1, WOLFSSL_CBIO_ERR_WANT_READ = -2, WOLFSSL_CBIO_ERR_WANT_WRITE = -2, WOLFSSL_CBIO_ERR_CONN_CLOSE = -5
};
