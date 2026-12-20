// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "tls/tls_bio_engine.h"

#include <openssl/x509v3.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

#include "tls/ossl_compat.h"
#include "tls/tls_context_store.h"

namespace kcenon::network {

KCENON_NETWORK_API bool is_keylog_env_set() noexcept {
    const char* val = std::getenv("SSLKEYLOGFILE");
    return val != nullptr && val[0] != '\0';
}

}  // namespace kcenon::network

namespace kcenon::network::tls_internal {

struct tls_bio_engine::impl {
    std::shared_ptr<const tls_context_snapshot> shared_snap{};
    SSL_CTX* ctx{nullptr};
    SSL* ssl{nullptr};
    BIO* internal_bio{nullptr};
    BIO* network_bio{nullptr};
    tls_role role{tls_role::client};
    bool handshake_done{false};
    std::vector<std::uint8_t> alpn_wire{};
    std::vector<std::uint8_t> server_ocsp_staple{};
    std::vector<std::uint8_t> peer_ocsp_response{};
    bool require_ocsp_staple{false};

    static int server_ocsp_cb(SSL* s, void* arg) {
        const auto* self = static_cast<const impl*>(arg);
        if (!self || self->server_ocsp_staple.empty()) {
            return SSL_TLSEXT_ERR_NOACK;
        }
        auto* copy = static_cast<unsigned char*>(::OPENSSL_malloc(self->server_ocsp_staple.size()));
        if (!copy) {
            return SSL_TLSEXT_ERR_ALERT_FATAL;
        }
        std::memcpy(copy, self->server_ocsp_staple.data(), self->server_ocsp_staple.size());
        if (::SSL_set_tlsext_status_ocsp_resp(
                s, copy, static_cast<long>(self->server_ocsp_staple.size())) != 1) {
            ::OPENSSL_free(copy);
            return SSL_TLSEXT_ERR_ALERT_FATAL;
        }
        return SSL_TLSEXT_ERR_OK;
    }

    static int client_ocsp_cb(SSL* s, void* arg) {
        auto* self = static_cast<impl*>(arg);
        if (!self) {
            return 0;
        }
        const unsigned char* resp = nullptr;
        const long len = ::SSL_get_tlsext_status_ocsp_resp(s, &resp);
        if (resp && len > 0) {
            self->peer_ocsp_response.assign(resp, resp + static_cast<std::size_t>(len));
            return 1;
        }
        self->peer_ocsp_response.clear();
        return self->require_ocsp_staple ? 0 : 1;
    }

    static int alpn_select_cb(SSL*, const unsigned char** out, unsigned char* outlen,
                              const unsigned char* in, unsigned int inlen, void* arg) {
        const auto* server_wire = static_cast<const std::vector<std::uint8_t>*>(arg);
        if (!server_wire || server_wire->empty())
            return SSL_TLSEXT_ERR_NOACK;
        unsigned char* selected = nullptr;
        unsigned char selected_len = 0;
        if (::SSL_select_next_proto(&selected, &selected_len, server_wire->data(),
                                    static_cast<unsigned int>(server_wire->size()), in,
                                    inlen) == OPENSSL_NPN_NEGOTIATED) {
            *out = selected;
            *outlen = selected_len;
            return SSL_TLSEXT_ERR_OK;
        }
        return SSL_TLSEXT_ERR_NOACK;
    }

    ~impl() {
        if (ssl) {
            ::SSL_free(ssl);  // frees internal_bio attached via SSL_set_bio
            ssl = nullptr;
        }
        if (network_bio) {
            ::BIO_free(network_bio);
            network_bio = nullptr;
        }
        if (ctx) {
            ::SSL_CTX_free(ctx);
            ctx = nullptr;
        }
        shared_snap.reset();
    }

    void drain_network_bio_into(std::vector<std::uint8_t>& out) {
        while (true) {
            const std::size_t pending = ::BIO_ctrl_pending(network_bio);
            if (pending == 0) {
                break;
            }
            const std::size_t chunk = std::min<std::size_t>(pending, 1024U * 1024U);
            const std::size_t old_sz = out.size();
            out.resize(old_sz + chunk);
            int n = ::BIO_read(network_bio, out.data() + old_sz, static_cast<int>(chunk));
            if (n <= 0) {
                out.resize(old_sz);
                break;
            }
            if (static_cast<std::size_t>(n) < chunk) {
                out.resize(old_sz + static_cast<std::size_t>(n));
            }
        }
    }
};

tls_bio_engine::tls_bio_engine() : impl_(std::make_unique<impl>()) {}
tls_bio_engine::~tls_bio_engine() = default;

void_result tls_bio_engine::init(tls_role role, const transport_security& sec,
                                 runtime_metrics* metrics, const std::string& pem_cert,
                                 const std::string& pem_key, const std::string& pem_ca) {
    if (sec.mode == transport_mode::plaintext) {
        return void_result::err(error_code::tls_policy_rejected,
                                "cannot initialize TLS engine in plaintext mode");
    }
    // U-3 / TST-SEC-08: reject SSLKEYLOGFILE when policy demands it
    if (sec.tls.reject_keylog_env && is_keylog_env_set()) {
        return void_result::err(error_code::tls_policy_rejected,
                                "SSLKEYLOGFILE is set and rejected by TLS policy (U-3)");
    }

    impl_->role = role;
    const SSL_METHOD* method =
        (role == tls_role::server) ? ::TLS_server_method() : ::TLS_client_method();
    impl_->ctx = ::SSL_CTX_new(method);
    if (!impl_->ctx) {
        return void_result::err(error_code::tls_handshake_failed, "SSL_CTX_new failed");
    }

    apply_baseline_ctx_options(impl_->ctx);

    // U-4: enforce minimum TLS protocol version
    const int min_ver =
        (sec.tls.profile == tls_profile::messaging_tls13) ? TLS1_3_VERSION : TLS1_2_VERSION;
    if (::SSL_CTX_set_min_proto_version(impl_->ctx, min_ver) != 1) {
        return void_result::err(error_code::tls_policy_rejected, "failed to set min TLS version");
    }

    auto load_ca_store = [&](bool use_default_if_empty) -> void_result {
        if (!pem_ca.empty()) {
            BIO* ca_bio = ::BIO_new_mem_buf(pem_ca.data(), static_cast<int>(pem_ca.size()));
            X509* ca_cert = ::PEM_read_bio_X509(ca_bio, nullptr, nullptr, nullptr);
            ::BIO_free(ca_bio);
            if (!ca_cert) {
                return void_result::err(error_code::tls_policy_rejected, "invalid PEM CA");
            }
            X509_STORE* store = ::SSL_CTX_get_cert_store(impl_->ctx);
            ::X509_STORE_add_cert(store, ca_cert);
            ::X509_free(ca_cert);
        } else if (!sec.tls.ca_bundle_path.empty()) {
            if (::SSL_CTX_load_verify_locations(impl_->ctx, sec.tls.ca_bundle_path.c_str(),
                                                nullptr) != 1) {
                return void_result::err(error_code::tls_policy_rejected,
                                        "failed to load CA bundle");
            }
        } else if (use_default_if_empty) {
            ::SSL_CTX_set_default_verify_paths(impl_->ctx);
        }
        return kcenon::network::ok();
    };

    auto load_cert_and_key = [&](bool required) -> void_result {
        if (!pem_cert.empty() && !pem_key.empty()) {
            BIO* cbio = ::BIO_new_mem_buf(pem_cert.data(), static_cast<int>(pem_cert.size()));
            X509* cert = ::PEM_read_bio_X509(cbio, nullptr, nullptr, nullptr);
            ::BIO_free(cbio);
            BIO* kbio = ::BIO_new_mem_buf(pem_key.data(), static_cast<int>(pem_key.size()));
            EVP_PKEY* pkey = ::PEM_read_bio_PrivateKey(kbio, nullptr, nullptr, nullptr);
            ::BIO_free(kbio);
            if (!cert || !pkey || ::SSL_CTX_use_certificate(impl_->ctx, cert) != 1 ||
                ::SSL_CTX_use_PrivateKey(impl_->ctx, pkey) != 1 ||
                ::SSL_CTX_check_private_key(impl_->ctx) != 1) {
                if (cert)
                    ::X509_free(cert);
                if (pkey)
                    ::EVP_PKEY_free(pkey);
                return void_result::err(error_code::tls_policy_rejected, "invalid PEM cert/key");
            }
            ::X509_free(cert);
            ::EVP_PKEY_free(pkey);
            return kcenon::network::ok();
        }
        if (!sec.tls.cert_chain_path.empty() && !sec.tls.private_key_path.empty()) {
            if (::SSL_CTX_use_certificate_chain_file(impl_->ctx, sec.tls.cert_chain_path.c_str()) !=
                    1 ||
                ::SSL_CTX_use_PrivateKey_file(impl_->ctx, sec.tls.private_key_path.c_str(),
                                              SSL_FILETYPE_PEM) != 1 ||
                ::SSL_CTX_check_private_key(impl_->ctx) != 1) {
                return void_result::err(error_code::tls_policy_rejected,
                                        "failed to load cert_chain_path/private_key_path");
            }
            return kcenon::network::ok();
        }
        if (required) {
            return void_result::err(error_code::tls_policy_rejected,
                                    "server TLS requires cert_chain_path/private_key_path or PEM");
        }
        return kcenon::network::ok();
    };

    // Verification policy (ADR-022, SC-74, REQ-TLS-15)
    if (sec.mode == transport_mode::insecure_no_verification) {
        if (metrics) {
            metrics->insecure_no_verification_used.fetch_add(1, std::memory_order_relaxed);
        }
        ::SSL_CTX_set_verify(impl_->ctx, SSL_VERIFY_NONE, nullptr);
    } else if (role == tls_role::client) {
        ::SSL_CTX_set_verify(impl_->ctx, SSL_VERIFY_PEER, nullptr);
        if (auto r = load_ca_store(/*use_default_if_empty=*/true); r.is_err()) {
            return r;
        }
    } else if (role == tls_role::server && (!pem_ca.empty() || !sec.tls.ca_bundle_path.empty())) {
        // Mutual TLS (mTLS): require and verify client certificate against server CA store
        if (auto r = load_ca_store(/*use_default_if_empty=*/false); r.is_err()) {
            return r;
        }
        ::SSL_CTX_set_verify(impl_->ctx, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT,
                             nullptr);
    }

    if (role == tls_role::server) {
        if (auto r = load_cert_and_key(/*required=*/true); r.is_err()) {
            return r;
        }
        if (!sec.tls.ocsp_response_der.empty()) {
            impl_->server_ocsp_staple = sec.tls.ocsp_response_der;
        } else if (!sec.tls.ocsp_response_path.empty()) {
            std::ifstream f(sec.tls.ocsp_response_path, std::ios::binary);
            if (!f) {
                return void_result::err(error_code::tls_policy_rejected,
                                        "failed to open ocsp_response_path");
            }
            impl_->server_ocsp_staple.assign(std::istreambuf_iterator<char>(f),
                                             std::istreambuf_iterator<char>());
            if (impl_->server_ocsp_staple.empty()) {
                return void_result::err(error_code::tls_policy_rejected,
                                        "empty OCSP response file");
            }
        }
        if (!impl_->server_ocsp_staple.empty()) {
            ::SSL_CTX_set_tlsext_status_cb(impl_->ctx, &impl::server_ocsp_cb);
            ::SSL_CTX_set_tlsext_status_arg(impl_->ctx, impl_.get());
        }
    } else {
        // Optional client certificate for mTLS
        if (auto r = load_cert_and_key(/*required=*/false); r.is_err()) {
            return r;
        }
    }

    // CRL & OCSP revocation checking (RFC 5280 / RFC 6066)
    if (sec.mode == transport_mode::tls_verified) {
        X509_STORE* store = ::SSL_CTX_get_cert_store(impl_->ctx);
        auto load_crls_from_bio = [&](BIO* bio) -> void_result {
            std::size_t loaded = 0;
            while (true) {
                X509_CRL* crl = ::PEM_read_bio_X509_CRL(bio, nullptr, nullptr, nullptr);
                if (!crl) {
                    ::ERR_clear_error();
                    break;
                }
                ::X509_STORE_add_crl(store, crl);
                ::X509_CRL_free(crl);
                ++loaded;
            }
            if (loaded == 0) {
                return void_result::err(error_code::tls_policy_rejected,
                                        "invalid or empty PEM CRL");
            }
            return kcenon::network::ok();
        };

        if (!sec.tls.crl_pem.empty()) {
            BIO* crl_bio =
                ::BIO_new_mem_buf(sec.tls.crl_pem.data(), static_cast<int>(sec.tls.crl_pem.size()));
            auto r = load_crls_from_bio(crl_bio);
            ::BIO_free(crl_bio);
            if (r.is_err()) {
                return r;
            }
        }
        if (!sec.tls.crl_path.empty()) {
            BIO* crl_bio = ::BIO_new_file(sec.tls.crl_path.c_str(), "r");
            if (!crl_bio) {
                return void_result::err(error_code::tls_policy_rejected, "failed to open crl_path");
            }
            auto r = load_crls_from_bio(crl_bio);
            ::BIO_free(crl_bio);
            if (r.is_err()) {
                return r;
            }
        }

        const bool want_crl =
            (sec.tls.revocation == revocation_policy::crl_check ||
             sec.tls.revocation == revocation_policy::crl_check_all ||
             sec.tls.revocation == revocation_policy::crl_and_ocsp_staple_required ||
             !sec.tls.crl_pem.empty() || !sec.tls.crl_path.empty());
        if (want_crl) {
            unsigned long flags = X509_V_FLAG_CRL_CHECK;
            if (sec.tls.revocation == revocation_policy::crl_check_all) {
                flags |= X509_V_FLAG_CRL_CHECK_ALL;
            }
            ::X509_STORE_set_flags(store, flags);
        }

        if (role == tls_role::client) {
            impl_->require_ocsp_staple =
                (sec.tls.revocation == revocation_policy::ocsp_staple_required ||
                 sec.tls.revocation == revocation_policy::crl_and_ocsp_staple_required);
            ::SSL_CTX_set_tlsext_status_cb(impl_->ctx, &impl::client_ocsp_cb);
            ::SSL_CTX_set_tlsext_status_arg(impl_->ctx, impl_.get());
        }
    }

    // ALPN negotiation (ADR-028: HTTP/2 "h2", HTTP/1.1, custom protocols)
    if (!sec.tls.alpn_protocols.empty()) {
        impl_->alpn_wire.clear();
        for (const auto& proto : sec.tls.alpn_protocols) {
            if (proto.empty() || proto.size() > 255) {
                return void_result::err(error_code::invalid_argument,
                                        "invalid ALPN protocol length");
            }
            impl_->alpn_wire.push_back(static_cast<std::uint8_t>(proto.size()));
            impl_->alpn_wire.insert(impl_->alpn_wire.end(), proto.begin(), proto.end());
        }
        if (role == tls_role::client) {
            if (::SSL_CTX_set_alpn_protos(impl_->ctx, impl_->alpn_wire.data(),
                                          static_cast<unsigned int>(impl_->alpn_wire.size())) !=
                0) {
                return void_result::err(error_code::tls_policy_rejected,
                                        "SSL_CTX_set_alpn_protos failed");
            }
        } else {
            ::SSL_CTX_set_alpn_select_cb(impl_->ctx, &impl::alpn_select_cb, &impl_->alpn_wire);
        }
    }

    impl_->ssl = ::SSL_new(impl_->ctx);
    if (!impl_->ssl) {
        return void_result::err(error_code::tls_handshake_failed, "SSL_new failed");
    }

    if (role == tls_role::client && sec.mode == transport_mode::tls_verified) {
        ::SSL_set_tlsext_status_type(impl_->ssl, TLSEXT_STATUSTYPE_ocsp);
    }

    // SNI and peer hostname / IP SAN verification (REQ-TLS-15, ADR-022, R2-C79)
    if (role == tls_role::client && !sec.tls.server_name.empty()) {
        if (sec.mode == transport_mode::tls_verified) {
            X509_VERIFY_PARAM* param = ::SSL_get0_param(impl_->ssl);
            if (::X509_VERIFY_PARAM_set1_ip_asc(param, sec.tls.server_name.c_str()) == 1) {
                // IP literal: verify IP SAN (RFC 6066 §3 forbids IP literals in SNI)
            } else {
                ::ERR_clear_error();
                ::SSL_set_tlsext_host_name(impl_->ssl, sec.tls.server_name.c_str());
                ::X509_VERIFY_PARAM_set_hostflags(param, X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS);
                if (::X509_VERIFY_PARAM_set1_host(param, sec.tls.server_name.c_str(),
                                                  sec.tls.server_name.size()) != 1) {
                    return void_result::err(error_code::tls_policy_rejected,
                                            "failed to set TLS expected peer hostname");
                }
            }
        } else {
            ::SSL_set_tlsext_host_name(impl_->ssl, sec.tls.server_name.c_str());
        }
    }

    if (::BIO_new_bio_pair(&impl_->internal_bio, 0, &impl_->network_bio, 0) != 1) {
        return void_result::err(error_code::tls_handshake_failed, "BIO_new_bio_pair failed");
    }
    ::SSL_set_bio(impl_->ssl, impl_->internal_bio, impl_->internal_bio);
    if (role == tls_role::server) {
        ::SSL_set_accept_state(impl_->ssl);
    } else {
        ::SSL_set_connect_state(impl_->ssl);
    }
    return kcenon::network::ok();
}

void_result tls_bio_engine::init_from_snapshot(std::shared_ptr<const tls_context_snapshot> snap) {
    if (!snap || !snap->ctx) {
        return void_result::err(error_code::invalid_argument,
                                "valid tls_context_snapshot is required");
    }
    impl_->role = tls_role::server;
    impl_->shared_snap = std::move(snap);
    impl_->ssl = ::SSL_new(impl_->shared_snap->ctx);
    if (!impl_->ssl) {
        impl_->shared_snap.reset();
        return void_result::err(error_code::tls_handshake_failed, "SSL_new failed");
    }
    if (::BIO_new_bio_pair(&impl_->internal_bio, 0, &impl_->network_bio, 0) != 1) {
        ::SSL_free(impl_->ssl);
        impl_->ssl = nullptr;
        impl_->shared_snap.reset();
        return void_result::err(error_code::tls_handshake_failed, "BIO_new_bio_pair failed");
    }
    ::SSL_set_bio(impl_->ssl, impl_->internal_bio, impl_->internal_bio);
    ::SSL_set_accept_state(impl_->ssl);
    return kcenon::network::ok();
}

result<tls_step_output> tls_bio_engine::drive_handshake() {
    tls_step_output out{};
    if (!impl_->handshake_done) {
        int rc = ::SSL_do_handshake(impl_->ssl);
        if (rc == 1) {
            impl_->handshake_done = true;
        } else {
            int err = ::SSL_get_error(impl_->ssl, rc);
            if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE) {
                return result<tls_step_output>::err(error_code::tls_handshake_failed,
                                                    "TLS handshake failed");
            }
        }
    }
    impl_->drain_network_bio_into(out.ciphertext_to_send);
    out.handshake_complete = impl_->handshake_done;
    return result<tls_step_output>::ok(std::move(out));
}

result<tls_step_output> tls_bio_engine::feed_ciphertext(std::span<const std::uint8_t> in) {
    tls_step_output out{};
    std::size_t offset = 0;

    while (offset < in.size()) {
        int w = ::BIO_write(impl_->network_bio, in.data() + offset,
                            static_cast<int>(in.size() - offset));
        if (w <= 0) {
            break;
        }
        offset += static_cast<std::size_t>(w);

        if (!impl_->handshake_done) {
            int rc = ::SSL_do_handshake(impl_->ssl);
            if (rc == 1) {
                impl_->handshake_done = true;
            } else {
                int err = ::SSL_get_error(impl_->ssl, rc);
                if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE) {
                    return result<tls_step_output>::err(error_code::tls_handshake_failed,
                                                        "TLS handshake failed");
                }
            }
            impl_->drain_network_bio_into(out.ciphertext_to_send);
        }

        if (impl_->handshake_done) {
            if (out.plaintext_received.capacity() == 0) {
                out.plaintext_received.reserve(in.size() - offset + static_cast<std::size_t>(w));
            }
            while (true) {
                const int ssl_avail = ::SSL_pending(impl_->ssl);
                std::size_t read_chunk = 0;
                if (ssl_avail > 0) {
                    read_chunk = static_cast<std::size_t>(ssl_avail);
                } else {
                    const std::size_t bio_pend = ::BIO_ctrl_pending(impl_->internal_bio);
                    read_chunk = std::clamp<std::size_t>(bio_pend, 256U, 16384U);
                }
                const std::size_t old_sz = out.plaintext_received.size();
                out.plaintext_received.resize(old_sz + read_chunk);
                int r = ::SSL_read(impl_->ssl, out.plaintext_received.data() + old_sz,
                                   static_cast<int>(read_chunk));
                if (r > 0) {
                    out.plaintext_received.resize(old_sz + static_cast<std::size_t>(r));
                } else {
                    out.plaintext_received.resize(old_sz);
                    int err = ::SSL_get_error(impl_->ssl, r);
                    if (err == SSL_ERROR_ZERO_RETURN) {
                        out.peer_shutdown_received = true;
                        break;
                    }
                    if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
                        break;
                    }
                    return result<tls_step_output>::err(error_code::tls_handshake_failed,
                                                        "SSL_read error");
                }
            }
        }
    }

    impl_->drain_network_bio_into(out.ciphertext_to_send);
    out.handshake_complete = impl_->handshake_done;
    if ((::SSL_get_shutdown(impl_->ssl) & SSL_RECEIVED_SHUTDOWN) != 0) {
        out.peer_shutdown_received = true;
    }
    return result<tls_step_output>::ok(std::move(out));
}

result<std::vector<std::uint8_t>> tls_bio_engine::encrypt_plaintext(
    std::span<const std::uint8_t> plain) {
    if (!impl_->handshake_done) {
        return result<std::vector<std::uint8_t>>::err(error_code::invalid_state,
                                                      "handshake not complete");
    }
    std::vector<std::uint8_t> out;
    out.reserve(plain.size() + 64U);
    std::size_t offset = 0;
    while (offset < plain.size()) {
        int w =
            ::SSL_write(impl_->ssl, plain.data() + offset, static_cast<int>(plain.size() - offset));
        if (w > 0) {
            offset += static_cast<std::size_t>(w);
            impl_->drain_network_bio_into(out);
        } else {
            int err = ::SSL_get_error(impl_->ssl, w);
            if (err == SSL_ERROR_WANT_WRITE) {
                impl_->drain_network_bio_into(out);
                continue;
            }
            return result<std::vector<std::uint8_t>>::err(error_code::io_error, "SSL_write failed");
        }
    }
    return result<std::vector<std::uint8_t>>::ok(std::move(out));
}

result<std::vector<std::uint8_t>> tls_bio_engine::initiate_shutdown() {
    (void)::SSL_shutdown(impl_->ssl);
    std::vector<std::uint8_t> out;
    impl_->drain_network_bio_into(out);
    return result<std::vector<std::uint8_t>>::ok(std::move(out));
}

bool tls_bio_engine::is_handshake_complete() const noexcept {
    return impl_->handshake_done;
}

int tls_bio_engine::negotiated_protocol_version() const noexcept {
    return impl_->ssl ? ::SSL_version(impl_->ssl) : 0;
}

std::string tls_bio_engine::selected_alpn() const {
    if (!impl_->ssl)
        return {};
    const unsigned char* data = nullptr;
    unsigned int len = 0;
    ::SSL_get0_alpn_selected(impl_->ssl, &data, &len);
    if (!data || len == 0)
        return {};
    return std::string(reinterpret_cast<const char*>(data), len);
}

std::vector<std::uint8_t> tls_bio_engine::peer_ocsp_response() const {
    return impl_->peer_ocsp_response;
}

std::string tls_bio_engine::openssl_version_string() const {
    return openssl_runtime_version();
}

}  // namespace kcenon::network::tls_internal
