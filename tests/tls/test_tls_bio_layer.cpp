// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Stage 2 TLS BIO-pair & Security Policy tests (ISS-127..135)
// Covers: PV-20, PV-21, PV-22, PV-25, TST-SIM-20..24, TST-SEC-08, TST-SEC-10, SC-74
// Compiled and executed against BOTH OpenSSL 3.5 and OpenSSL 4.1!

#include <kcenon/network/observability.h>
#include <kcenon/network/transport_security.h>
#include <openssl/ec.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "tls/ossl_compat.h"
#include "tls/tls_bio_engine.h"

using namespace kcenon::network;
using namespace kcenon::network::tls_internal;

static std::pair<std::string, std::string> generate_ephemeral_cert_and_key() {
    EVP_PKEY* pkey = ::EVP_EC_gen("P-256");
    assert(pkey != nullptr);

    X509* x509 = ::X509_new();
    assert(x509 != nullptr);
    ::X509_set_version(x509, 2);
    ::ASN1_INTEGER_set(::X509_get_serialNumber(x509), 1);
    ::X509_gmtime_adj(::X509_get_notBefore(x509), 0);
    ::X509_gmtime_adj(::X509_get_notAfter(x509), 3600);
    ::X509_set_pubkey(x509, pkey);

    X509_NAME* name = ::X509_NAME_new();
    assert(name != nullptr);
    ::X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC,
                                 reinterpret_cast<const unsigned char*>("localhost"), -1, -1, 0);
    assert(::X509_set_subject_name(x509, name) == 1);
    assert(::X509_set_issuer_name(x509, name) == 1);
    ::X509_NAME_free(name);
    X509V3_CTX v3ctx{};
    X509V3_set_ctx_nodb(&v3ctx);
    ::X509V3_set_ctx(&v3ctx, x509, x509, nullptr, nullptr, 0);
    X509_EXTENSION* san =
        ::X509V3_EXT_conf_nid(nullptr, &v3ctx, NID_subject_alt_name, "DNS:localhost,IP:127.0.0.1");
    assert(san != nullptr);
    assert(::X509_add_ext(x509, san, -1) == 1);
    ::X509_EXTENSION_free(san);
    assert(::X509_sign(x509, pkey, ::EVP_sha256()) > 0);

    BIO* cbio = ::BIO_new(::BIO_s_mem());
    assert(::PEM_write_bio_X509(cbio, x509) == 1);
    char* cdata = nullptr;
    long clen = ::BIO_get_mem_data(cbio, &cdata);
    std::string pem_cert(cdata, static_cast<std::size_t>(clen));
    ::BIO_free(cbio);

    BIO* kbio = ::BIO_new(::BIO_s_mem());
    assert(::PEM_write_bio_PrivateKey(kbio, pkey, nullptr, nullptr, 0, nullptr, nullptr) == 1);
    char* kdata = nullptr;
    long klen = ::BIO_get_mem_data(kbio, &kdata);
    std::string pem_key(kdata, static_cast<std::size_t>(klen));
    ::BIO_free(kbio);

    ::X509_free(x509);
    ::EVP_PKEY_free(pkey);
    return {pem_cert, pem_key};
}

static void test_tls13_handshake_transfer_and_shutdown() {
    auto [cert_pem, key_pem] = generate_ephemeral_cert_and_key();

    tls_policy_config cfg{};
    cfg.profile = tls_profile::messaging_tls13;
    cfg.server_name = "localhost";

    tls_bio_engine client;
    tls_bio_engine server;
    assert(server
               .init(tls_role::server, transport_security::tls_strict(cfg), nullptr, cert_pem,
                     key_pem, {})
               .is_ok());
    assert(
        client
            .init(tls_role::client, transport_security::tls_strict(cfg), nullptr, {}, {}, cert_pem)
            .is_ok());

    // Drive handshake via memory BIO pair
    auto c2s = client.drive_handshake();
    assert(c2s.is_ok() && !c2s.value().ciphertext_to_send.empty());

    std::vector<std::uint8_t> to_server = std::move(c2s.value().ciphertext_to_send);
    std::vector<std::uint8_t> to_client;

    for (int round = 0;
         round < 10 && (!client.is_handshake_complete() || !server.is_handshake_complete());
         ++round) {
        if (!to_server.empty()) {
            auto r = server.feed_ciphertext(to_server);
            assert(r.is_ok());
            to_server.clear();
            auto& out = r.value().ciphertext_to_send;
            to_client.insert(to_client.end(), out.begin(), out.end());
        }
        if (!to_client.empty()) {
            auto r = client.feed_ciphertext(to_client);
            assert(r.is_ok());
            to_client.clear();
            auto& out = r.value().ciphertext_to_send;
            to_server.insert(to_server.end(), out.begin(), out.end());
        }
    }

    assert(client.is_handshake_complete());
    assert(server.is_handshake_complete());
    assert(client.negotiated_protocol_version() == TLS1_3_VERSION);
    assert(server.negotiated_protocol_version() == TLS1_3_VERSION);

    // Bidirectional encrypted application data
    const std::string msg = "hello-tls13-bio-pair-world";
    std::vector<std::uint8_t> plain(msg.begin(), msg.end());
    auto ct = client.encrypt_plaintext(plain);
    assert(ct.is_ok() && !ct.value().empty());

    auto srv_rx = server.feed_ciphertext(ct.value());
    assert(srv_rx.is_ok());
    std::string received(srv_rx.value().plaintext_received.begin(),
                         srv_rx.value().plaintext_received.end());
    assert(received == msg);

    // Bidirectional SSL_shutdown (PV-20, PV-21, TST-SIM-24)
    auto close_ct = client.initiate_shutdown();
    assert(close_ct.is_ok() && !close_ct.value().empty());
    auto srv_close = server.feed_ciphertext(close_ct.value());
    assert(srv_close.is_ok() && srv_close.value().peer_shutdown_received);

    std::cout << "PASS TLS 1.3 BIO-pair handshake, transfer, and shutdown on "
              << client.openssl_version_string() << "\n";
}

static void test_security_policies_and_zeroization() {
    // 1. SC-74 counter for insecure_no_verification
    runtime_metrics metrics;
    tls_bio_engine insecure_client;
    assert(insecure_client
               .init(tls_role::client, transport_security::insecure_no_verification(), &metrics)
               .is_ok());
    assert(metrics.insecure_no_verification_used.load() == 1);

    // 2. U-3 / TST-SEC-08: reject SSLKEYLOGFILE when set
    ::setenv("SSLKEYLOGFILE", "/tmp/forbidden_keylog.txt", 1);
    assert(is_keylog_env_set());
    tls_bio_engine guarded;
    auto rejected = guarded.init(tls_role::client, transport_security::tls_strict());
    assert(rejected.is_err() && rejected.error().code == error_code::tls_policy_rejected);
    ::unsetenv("SSLKEYLOGFILE");
    assert(!is_keylog_env_set());

    // 3. TST-SEC-10: secure_buffer explicit zeroization
    secure_buffer sb(std::vector<std::uint8_t>{0xDE, 0xAD, 0xBE, 0xEF});
    sb.wipe();
    for (std::size_t i = 0; i < sb.size(); ++i) {
        assert(sb.data()[i] == 0);
    }
    std::cout << "PASS TLS policies: SC-74 counter, SSLKEYLOGFILE guard (TST-SEC-08), "
                 "secure_buffer wipe (TST-SEC-10)\n";
}

static bool drive_bio_handshake(tls_bio_engine& client, tls_bio_engine& server) {
    auto c2s = client.drive_handshake();
    if (c2s.is_err())
        return false;
    std::vector<std::uint8_t> to_server = std::move(c2s.value().ciphertext_to_send);
    std::vector<std::uint8_t> to_client;
    for (int round = 0;
         round < 12 && (!client.is_handshake_complete() || !server.is_handshake_complete());
         ++round) {
        if (!to_server.empty()) {
            auto r = server.feed_ciphertext(to_server);
            if (r.is_err())
                return false;
            to_server.clear();
            auto& out = r.value().ciphertext_to_send;
            to_client.insert(to_client.end(), out.begin(), out.end());
        }
        if (!to_client.empty()) {
            auto r = client.feed_ciphertext(to_client);
            if (r.is_err())
                return false;
            to_client.clear();
            auto& out = r.value().ciphertext_to_send;
            to_server.insert(to_server.end(), out.begin(), out.end());
        }
    }
    return client.is_handshake_complete() && server.is_handshake_complete();
}

static std::string generate_crl_pem(const std::string& ca_cert_pem, const std::string& ca_key_pem,
                                    long revoked_serial) {
    BIO* cbio = ::BIO_new_mem_buf(ca_cert_pem.data(), static_cast<int>(ca_cert_pem.size()));
    X509* ca = ::PEM_read_bio_X509(cbio, nullptr, nullptr, nullptr);
    ::BIO_free(cbio);
    assert(ca != nullptr);

    BIO* kbio = ::BIO_new_mem_buf(ca_key_pem.data(), static_cast<int>(ca_key_pem.size()));
    EVP_PKEY* ca_key = ::PEM_read_bio_PrivateKey(kbio, nullptr, nullptr, nullptr);
    ::BIO_free(kbio);
    assert(ca_key != nullptr);

    X509_CRL* crl = ::X509_CRL_new();
    assert(crl != nullptr);
    assert(::X509_CRL_set_version(crl, 1) == 1);
    assert(::X509_CRL_set_issuer_name(crl, ::X509_get_subject_name(ca)) == 1);

    ASN1_TIME* last_upd = ::ASN1_TIME_new();
    ASN1_TIME* next_upd = ::ASN1_TIME_new();
    ::X509_gmtime_adj(last_upd, -60);
    ::X509_gmtime_adj(next_upd, 3600);
    assert(::X509_CRL_set1_lastUpdate(crl, last_upd) == 1);
    assert(::X509_CRL_set1_nextUpdate(crl, next_upd) == 1);
    ::ASN1_TIME_free(last_upd);
    ::ASN1_TIME_free(next_upd);

    if (revoked_serial > 0) {
        X509_REVOKED* rev = ::X509_REVOKED_new();
        ASN1_INTEGER* sn = ::ASN1_INTEGER_new();
        ::ASN1_INTEGER_set(sn, revoked_serial);
        assert(::X509_REVOKED_set_serialNumber(rev, sn) == 1);
        ::ASN1_INTEGER_free(sn);
        ASN1_TIME* rev_date = ::ASN1_TIME_new();
        ::X509_gmtime_adj(rev_date, -30);
        assert(::X509_REVOKED_set_revocationDate(rev, rev_date) == 1);
        ::ASN1_TIME_free(rev_date);
        assert(::X509_CRL_add0_revoked(crl, rev) == 1);
    }

    assert(::X509_CRL_sort(crl) == 1);
    assert(::X509_CRL_sign(crl, ca_key, ::EVP_sha256()) > 0);

    BIO* out_bio = ::BIO_new(::BIO_s_mem());
    assert(::PEM_write_bio_X509_CRL(out_bio, crl) == 1);
    char* data = nullptr;
    long len = ::BIO_get_mem_data(out_bio, &data);
    std::string pem(data, static_cast<std::size_t>(len));
    ::BIO_free(out_bio);
    ::X509_CRL_free(crl);
    ::EVP_PKEY_free(ca_key);
    ::X509_free(ca);
    return pem;
}

static std::pair<std::string, std::string> generate_leaf_signed_by_ca(
    const std::string& ca_cert_pem, const std::string& ca_key_pem, long serial) {
    BIO* cbio = ::BIO_new_mem_buf(ca_cert_pem.data(), static_cast<int>(ca_cert_pem.size()));
    X509* ca = ::PEM_read_bio_X509(cbio, nullptr, nullptr, nullptr);
    ::BIO_free(cbio);
    assert(ca != nullptr);

    BIO* kbio = ::BIO_new_mem_buf(ca_key_pem.data(), static_cast<int>(ca_key_pem.size()));
    EVP_PKEY* ca_key = ::PEM_read_bio_PrivateKey(kbio, nullptr, nullptr, nullptr);
    ::BIO_free(kbio);
    assert(ca_key != nullptr);

    EVP_PKEY* leaf_key = ::EVP_EC_gen("P-256");
    assert(leaf_key != nullptr);

    X509* leaf = ::X509_new();
    assert(leaf != nullptr);
    assert(::X509_set_version(leaf, 2) == 1);
    assert(::ASN1_INTEGER_set(::X509_get_serialNumber(leaf), serial) == 1);
    ::X509_gmtime_adj(::X509_getm_notBefore(leaf), -60);
    ::X509_gmtime_adj(::X509_getm_notAfter(leaf), 3600);
    assert(::X509_set_pubkey(leaf, leaf_key) == 1);

    X509_NAME* subj = const_cast<X509_NAME*>(::X509_get_subject_name(leaf));
    ::X509_NAME_add_entry_by_txt(subj, "CN", MBSTRING_ASC,
                                 reinterpret_cast<const unsigned char*>("localhost"), -1, -1, 0);
    assert(::X509_set_issuer_name(leaf, ::X509_get_subject_name(ca)) == 1);

    X509V3_CTX ctx{};
    X509V3_set_ctx_nodb(&ctx);
    ::X509V3_set_ctx(&ctx, ca, leaf, nullptr, nullptr, 0);
    X509_EXTENSION* ext =
        ::X509V3_EXT_conf_nid(nullptr, &ctx, NID_subject_alt_name, "DNS:localhost,IP:127.0.0.1");
    assert(ext != nullptr);
    assert(::X509_add_ext(leaf, ext, -1) == 1);
    ::X509_EXTENSION_free(ext);

    assert(::X509_sign(leaf, ca_key, ::EVP_sha256()) > 0);

    BIO* out_c = ::BIO_new(::BIO_s_mem());
    assert(::PEM_write_bio_X509(out_c, leaf) == 1);
    char* cdata = nullptr;
    long clen = ::BIO_get_mem_data(out_c, &cdata);
    std::string leaf_cert_pem(cdata, static_cast<std::size_t>(clen));
    ::BIO_free(out_c);

    BIO* out_k = ::BIO_new(::BIO_s_mem());
    assert(::PEM_write_bio_PrivateKey(out_k, leaf_key, nullptr, nullptr, 0, nullptr, nullptr) == 1);
    char* kdata = nullptr;
    long klen = ::BIO_get_mem_data(out_k, &kdata);
    std::string leaf_key_pem(kdata, static_cast<std::size_t>(klen));
    ::BIO_free(out_k);

    ::X509_free(leaf);
    ::EVP_PKEY_free(leaf_key);
    ::EVP_PKEY_free(ca_key);
    ::X509_free(ca);
    return {std::move(leaf_cert_pem), std::move(leaf_key_pem)};
}

static std::pair<std::string, std::string> generate_ca_cert_and_key() {
    EVP_PKEY* ca_key = ::EVP_EC_gen("P-256");
    assert(ca_key != nullptr);

    X509* ca = ::X509_new();
    assert(ca != nullptr);
    assert(::X509_set_version(ca, 2) == 1);
    assert(::ASN1_INTEGER_set(::X509_get_serialNumber(ca), 1) == 1);
    ::X509_gmtime_adj(::X509_getm_notBefore(ca), -60);
    ::X509_gmtime_adj(::X509_getm_notAfter(ca), 3600);
    assert(::X509_set_pubkey(ca, ca_key) == 1);

    X509_NAME* subj = const_cast<X509_NAME*>(::X509_get_subject_name(ca));
    ::X509_NAME_add_entry_by_txt(subj, "CN", MBSTRING_ASC,
                                 reinterpret_cast<const unsigned char*>("kcenon-test-ca"), -1, -1,
                                 0);
    assert(::X509_set_issuer_name(ca, subj) == 1);

    X509V3_CTX ctx{};
    X509V3_set_ctx_nodb(&ctx);
    ::X509V3_set_ctx(&ctx, ca, ca, nullptr, nullptr, 0);
    X509_EXTENSION* bc =
        ::X509V3_EXT_conf_nid(nullptr, &ctx, NID_basic_constraints, "critical,CA:TRUE");
    assert(bc != nullptr);
    assert(::X509_add_ext(ca, bc, -1) == 1);
    ::X509_EXTENSION_free(bc);

    X509_EXTENSION* ku =
        ::X509V3_EXT_conf_nid(nullptr, &ctx, NID_key_usage, "critical,keyCertSign,cRLSign");
    assert(ku != nullptr);
    assert(::X509_add_ext(ca, ku, -1) == 1);
    ::X509_EXTENSION_free(ku);

    assert(::X509_sign(ca, ca_key, ::EVP_sha256()) > 0);

    BIO* out_c = ::BIO_new(::BIO_s_mem());
    assert(::PEM_write_bio_X509(out_c, ca) == 1);
    char* cdata = nullptr;
    long clen = ::BIO_get_mem_data(out_c, &cdata);
    std::string ca_cert_pem(cdata, static_cast<std::size_t>(clen));
    ::BIO_free(out_c);

    BIO* out_k = ::BIO_new(::BIO_s_mem());
    assert(::PEM_write_bio_PrivateKey(out_k, ca_key, nullptr, nullptr, 0, nullptr, nullptr) == 1);
    char* kdata = nullptr;
    long klen = ::BIO_get_mem_data(out_k, &kdata);
    std::string ca_key_pem(kdata, static_cast<std::size_t>(klen));
    ::BIO_free(out_k);

    ::X509_free(ca);
    ::EVP_PKEY_free(ca_key);
    return {std::move(ca_cert_pem), std::move(ca_key_pem)};
}

static void test_tls_crl_revocation_check() {
    auto [ca_cert_pem, ca_key_pem] = generate_ca_cert_and_key();  // CA serial = 1
    auto [leaf_cert_pem, leaf_key_pem] =
        generate_leaf_signed_by_ca(ca_cert_pem, ca_key_pem, 2);  // leaf serial = 2

    // 1. Non-revoked serial (CRL revokes serial 99, leaf has serial 2) -> handshake succeeds
    const std::string crl_other = generate_crl_pem(ca_cert_pem, ca_key_pem, 99);
    {
        tls_policy_config srv_cfg{};
        srv_cfg.profile = tls_profile::messaging_tls13;

        tls_policy_config cli_cfg{};
        cli_cfg.profile = tls_profile::messaging_tls13;
        cli_cfg.server_name = "localhost";
        cli_cfg.revocation = revocation_policy::crl_check;
        cli_cfg.crl_pem = crl_other;

        tls_bio_engine server;
        tls_bio_engine client;
        assert(server
                   .init(tls_role::server, transport_security::tls_strict(srv_cfg), nullptr,
                         leaf_cert_pem, leaf_key_pem, {})
                   .is_ok());
        assert(client
                   .init(tls_role::client, transport_security::tls_strict(cli_cfg), nullptr, {}, {},
                         ca_cert_pem)
                   .is_ok());
        assert(drive_bio_handshake(client, server));
    }

    // 2. Revoked serial (CRL revokes leaf serial 2) -> handshake MUST fail
    const std::string crl_revoked = generate_crl_pem(ca_cert_pem, ca_key_pem, 2);
    {
        tls_policy_config srv_cfg{};
        srv_cfg.profile = tls_profile::messaging_tls13;

        tls_policy_config cli_cfg{};
        cli_cfg.profile = tls_profile::messaging_tls13;
        cli_cfg.server_name = "localhost";
        cli_cfg.revocation = revocation_policy::crl_check;
        cli_cfg.crl_pem = crl_revoked;

        tls_bio_engine server;
        tls_bio_engine client;
        assert(server
                   .init(tls_role::server, transport_security::tls_strict(srv_cfg), nullptr,
                         leaf_cert_pem, leaf_key_pem, {})
                   .is_ok());
        assert(client
                   .init(tls_role::client, transport_security::tls_strict(cli_cfg), nullptr, {}, {},
                         ca_cert_pem)
                   .is_ok());
        assert(!drive_bio_handshake(client, server));
    }

    std::cout << "PASS TLS CRL revocation verification (valid passes, revoked rejected)\n";
}

static void test_tls_ocsp_stapling() {
    auto [ca_cert_pem, ca_key_pem] = generate_ca_cert_and_key();
    auto [cert_pem, key_pem] = generate_leaf_signed_by_ca(ca_cert_pem, ca_key_pem, 2);
    // Minimal DER OCSPResponse (SEQUENCE { ENUMERATED 0 (successful) })
    const std::vector<std::uint8_t> sample_ocsp_der = {0x30, 0x03, 0x0A, 0x01, 0x00};

    // 1. Server staples OCSP response, client requires OCSP staple -> succeeds & captures bytes
    {
        tls_policy_config srv_cfg{};
        srv_cfg.profile = tls_profile::messaging_tls13;
        srv_cfg.ocsp_response_der = sample_ocsp_der;

        tls_policy_config cli_cfg{};
        cli_cfg.profile = tls_profile::messaging_tls13;
        cli_cfg.server_name = "localhost";
        cli_cfg.revocation = revocation_policy::ocsp_staple_required;

        tls_bio_engine server;
        tls_bio_engine client;
        assert(server
                   .init(tls_role::server, transport_security::tls_strict(srv_cfg), nullptr,
                         cert_pem, key_pem, {})
                   .is_ok());
        assert(client
                   .init(tls_role::client, transport_security::tls_strict(cli_cfg), nullptr, {}, {},
                         ca_cert_pem)
                   .is_ok());
        assert(drive_bio_handshake(client, server));
        assert(client.peer_ocsp_response() == sample_ocsp_der);
    }

    // 2. Server does NOT staple OCSP response, client requires OCSP staple -> handshake fails
    {
        tls_policy_config srv_cfg{};
        srv_cfg.profile = tls_profile::messaging_tls13;

        tls_policy_config cli_cfg{};
        cli_cfg.profile = tls_profile::messaging_tls13;
        cli_cfg.server_name = "localhost";
        cli_cfg.revocation = revocation_policy::ocsp_staple_required;

        tls_bio_engine server;
        tls_bio_engine client;
        assert(server
                   .init(tls_role::server, transport_security::tls_strict(srv_cfg), nullptr,
                         cert_pem, key_pem, {})
                   .is_ok());
        assert(client
                   .init(tls_role::client, transport_security::tls_strict(cli_cfg), nullptr, {}, {},
                         ca_cert_pem)
                   .is_ok());
        assert(!drive_bio_handshake(client, server));
    }

    std::cout << "PASS TLS OCSP stapling (stapled accepted & captured, missing staple rejected)\n";
}

static void test_tls_large_multi_record_bio_roundtrip() {
    auto [cert_pem, key_pem] = generate_ephemeral_cert_and_key();

    tls_policy_config cfg{};
    cfg.profile = tls_profile::messaging_tls13;
    cfg.server_name = "localhost";

    tls_bio_engine client;
    tls_bio_engine server;
    assert(server
               .init(tls_role::server, transport_security::tls_strict(cfg), nullptr, cert_pem,
                     key_pem, {})
               .is_ok());
    assert(client
               .init(tls_role::client, transport_security::tls_strict(cfg), nullptr, {}, {},
                     cert_pem)
               .is_ok());
    assert(drive_bio_handshake(client, server));

    // Exceeds a single 16KB TLS record and 16KB BIO read chunk to exercise multi-record drain.
    std::vector<std::uint8_t> large_plain(65659);
    for (std::size_t i = 0; i < large_plain.size(); ++i) {
        large_plain[i] = static_cast<std::uint8_t>((i * 131U + 17U) & 0xFFU);
    }

    auto ct_res = client.encrypt_plaintext(large_plain);
    assert(ct_res.is_ok() && ct_res.value().size() > large_plain.size());

    auto rx_res = server.feed_ciphertext(ct_res.value());
    assert(rx_res.is_ok() && rx_res.value().plaintext_received == large_plain);

    // Reverse direction delivered in fragmented chunks
    auto srv_ct = server.encrypt_plaintext(large_plain);
    assert(srv_ct.is_ok());
    std::vector<std::uint8_t> assembled;
    const auto& wire = srv_ct.value();
    for (std::size_t off = 0; off < wire.size(); off += 1337) {
        const std::size_t len = std::min<std::size_t>(1337, wire.size() - off);
        auto chunk = client.feed_ciphertext(std::span<const std::uint8_t>(wire.data() + off, len));
        assert(chunk.is_ok());
        assembled.insert(assembled.end(), chunk.value().plaintext_received.begin(),
                         chunk.value().plaintext_received.end());
    }
    assert(assembled == large_plain);
}

int main() {
    test_tls13_handshake_transfer_and_shutdown();
    test_security_policies_and_zeroization();
    test_tls_crl_revocation_check();
    test_tls_ocsp_stapling();
    test_tls_large_multi_record_bio_roundtrip();
    return 0;
}
