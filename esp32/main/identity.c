#include "identity.h"
#include "store.h"
#include "esp_log.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/ecp.h"
#include "mbedtls/entropy.h"
#include "mbedtls/oid.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

#define KEY_MAX     256
#define CERT_MAX    1024

static const char *TAG = "identity";
static mbedtls_entropy_context entropy;
static mbedtls_ctr_drbg_context drbg;
static mbedtls_pk_context key;
static mbedtls_x509_crt cert;
static mbedtls_ssl_config config;
static uint8_t fingerprint[32];
static int ready;

struct session {
    mbedtls_ssl_context ssl;
    int fd;
};

/*
 * What a server's certificate says of itself. Browsers built on Chrome refuse one with an empty list of extensions
 * outright, with no way past it.
 */
static int extensions(mbedtls_x509write_cert *w)
{
    static const mbedtls_x509_san_list name = {
        .node = { .type = MBEDTLS_X509_SAN_DNS_NAME,
                  .san.unstructured_name = { .p = (unsigned char *)"waveod.local", .len = 12 } },
    };
    mbedtls_asn1_sequence server = {
        .buf = { .tag = MBEDTLS_ASN1_OID, .p = (unsigned char *)MBEDTLS_OID_SERVER_AUTH,
                 .len = MBEDTLS_OID_SIZE(MBEDTLS_OID_SERVER_AUTH) },
    };
    return mbedtls_x509write_crt_set_basic_constraints(w, 0, -1) ||
           mbedtls_x509write_crt_set_key_usage(w, MBEDTLS_X509_KU_DIGITAL_SIGNATURE) ||
           mbedtls_x509write_crt_set_ext_key_usage(w, &server) ||
           mbedtls_x509write_crt_set_subject_alternative_name(w, &name);
}

/* a new P-256 key and a certificate for it, both as DER, into flash */
static int make(void)
{
    static uint8_t key_der[KEY_MAX], cert_der[CERT_MAX];
    mbedtls_pk_context k;
    mbedtls_x509write_cert w;
    uint8_t serial[16];
    int key_n = -1, cert_n = -1;
    mbedtls_pk_init(&k);
    mbedtls_x509write_crt_init(&w);
    if (!mbedtls_pk_setup(&k, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) &&
        !mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(k), mbedtls_ctr_drbg_random, &drbg) &&
        !mbedtls_ctr_drbg_random(&drbg, serial, sizeof serial)) {
        serial[0] = (serial[0] & 0x7F) | 0x40;              /* positive, no leading zero */
        mbedtls_x509write_crt_set_version(&w, MBEDTLS_X509_CRT_VERSION_3);
        mbedtls_x509write_crt_set_md_alg(&w, MBEDTLS_MD_SHA256);
        mbedtls_x509write_crt_set_subject_key(&w, &k);
        mbedtls_x509write_crt_set_issuer_key(&w, &k);
        /* the box has no clock: fixed dates that are always current to a device */
        if (!mbedtls_x509write_crt_set_serial_raw(&w, serial, sizeof serial) &&
            !mbedtls_x509write_crt_set_subject_name(&w, "CN=waveod box") &&
            !mbedtls_x509write_crt_set_issuer_name(&w, "CN=waveod box") &&
            !mbedtls_x509write_crt_set_validity(&w, "20250101000000", "20550101000000") && !extensions(&w)) {
            key_n = mbedtls_pk_write_key_der(&k, key_der, sizeof key_der);      /* written at the end */
            cert_n = mbedtls_x509write_crt_der(&w, cert_der, sizeof cert_der, mbedtls_ctr_drbg_random, &drbg);
        }
    }
    int rc = key_n > 0 && cert_n > 0 && !store_put("key", key_der + sizeof key_der - key_n, (size_t)key_n) &&
             !store_put("cert", cert_der + sizeof cert_der - cert_n, (size_t)cert_n) ? 0 : -1;
    mbedtls_x509write_crt_free(&w);
    mbedtls_pk_free(&k);
    memset(key_der, 0, sizeof key_der);
    return rc;
}

static int load(void)
{
    size_t key_n, cert_n;
    uint8_t *k = store_get("key", &key_n), *c = store_get("cert", &cert_n);
    int rc = -1;
    if (k && c && !mbedtls_pk_parse_key(&key, k, key_n, NULL, 0, mbedtls_ctr_drbg_random, &drbg) &&
        !mbedtls_x509_crt_parse_der(&cert, c, cert_n) &&
        /* one made without them is made again: devices paired with it pair once more */
        mbedtls_x509_crt_has_ext_type(&cert, MBEDTLS_X509_EXT_BASIC_CONSTRAINTS))
        rc = mbedtls_sha256(c, cert_n, fingerprint, 0);
    if (k)
        memset(k, 0, key_n);
    free(k);
    free(c);
    return rc;
}

int identity_start(void)
{
    if (ready)
        return 0;
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&drbg);
    mbedtls_pk_init(&key);
    mbedtls_x509_crt_init(&cert);
    mbedtls_ssl_config_init(&config);
    if (mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy, NULL, 0))
        return -1;
    if (load()) {
        ESP_LOGI(TAG, "making the key and certificate");
        mbedtls_pk_free(&key);
        mbedtls_x509_crt_free(&cert);
        mbedtls_pk_init(&key);
        mbedtls_x509_crt_init(&cert);
        if (make() || load()) {
            ESP_LOGE(TAG, "no key or certificate");
            return -1;
        }
    }
    if (mbedtls_ssl_config_defaults(&config, MBEDTLS_SSL_IS_SERVER, MBEDTLS_SSL_TRANSPORT_STREAM,
                                    MBEDTLS_SSL_PRESET_DEFAULT) ||
        mbedtls_ssl_conf_own_cert(&config, &cert, &key))
        return -1;
    mbedtls_ssl_conf_rng(&config, mbedtls_ctr_drbg_random, &drbg);
    mbedtls_ssl_conf_min_tls_version(&config, MBEDTLS_SSL_VERSION_TLS1_2);
    ready = 1;
    return 0;
}

const uint8_t *identity_fingerprint(void)
{
    return fingerprint;
}

/* ---------------------------------------------------------------- one connection */

static int bio_send(void *ctx, const unsigned char *buf, size_t n)
{
    ssize_t k = send(((struct session *)ctx)->fd, buf, n, 0);
    if (k >= 0)
        return (int)k;
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ? MBEDTLS_ERR_SSL_WANT_WRITE : -1;
}

static int bio_recv(void *ctx, unsigned char *buf, size_t n)
{
    ssize_t k = recv(((struct session *)ctx)->fd, buf, n, 0);
    if (k >= 0)
        return (int)k;
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ? MBEDTLS_ERR_SSL_WANT_READ : -1;
}

static void *session_open(void *ctx, int fd)
{
    struct session *s = calloc(1, sizeof *s);
    if (!s)
        return NULL;
    s->fd = fd;
    mbedtls_ssl_init(&s->ssl);
    if (mbedtls_ssl_setup(&s->ssl, &config)) {
        mbedtls_ssl_free(&s->ssl);
        free(s);
        return NULL;
    }
    mbedtls_ssl_set_bio(&s->ssl, s, bio_send, bio_recv, NULL);
    return s;
}

static int again(int r)
{
    return r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE;
}

static int session_handshake(void *p)
{
    int r = mbedtls_ssl_handshake(&((struct session *)p)->ssl);
    return !r ? 0 : again(r) ? 1 : -1;
}

static long session_read(void *p, void *buf, size_t n)
{
    int r = mbedtls_ssl_read(&((struct session *)p)->ssl, buf, n);
    return r > 0 ? r : again(r) ? 0 : -1;
}

static long session_write(void *p, const void *buf, size_t n)
{
    int r = mbedtls_ssl_write(&((struct session *)p)->ssl, buf, n);
    return r > 0 ? r : again(r) ? 0 : -1;
}

static void session_close(void *p)
{
    struct session *s = p;
    mbedtls_ssl_close_notify(&s->ssl);
    mbedtls_ssl_free(&s->ssl);
    free(s);
}

const struct wv_tls *identity_tls(void)
{
    static const struct wv_tls tls = { NULL, session_open, session_handshake, session_read, session_write,
                                       session_close };
    return &tls;
}
