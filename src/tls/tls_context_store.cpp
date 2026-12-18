// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "tls/tls_context_store.h"

#include <openssl/x509v3.h>

#include <cstring>
#include <fstream>
#include <iterator>

#include "tls/ossl_compat.h"

namespace kcenon::network::tls_internal {

namespace {

int snapshot_alpn_select_cb(SSL*, const unsigned char** out, unsigned char* outlen,
                            const unsigned char* in, unsigned int inlen, void* arg) {
    const auto* server_wire = static_cast<const std::vector<std::uint8_t>*>(arg);
    if (!server_wire || server_wire->empty()) {
        return SSL_TLSEXT_ERR_NOACK;
    }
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

int snapshot_ocsp_cb(SSL* s, void* arg) {
    const auto* staple = static_cast<const std::vector<std::uint8_t>*>(arg);
    if (!staple || staple->empty()) {
        return SSL_TLSEXT_ERR_NOACK;
    }
    auto* copy = static_cast<unsigned char*>(::OPENSSL_malloc(staple->size()));
    if (!copy) {
        return SSL_TLSEXT_ERR_ALERT_FATAL;
    }
    std::memcpy(copy, staple->data(), staple->size());
    if (::SSL_set_tlsext_status_ocsp_resp(s, copy, static_cast<long>(staple->size())) != 1) {
        ::OPENSSL_free(copy);
        return SSL_TLSEXT_ERR_ALERT_FATAL;
    }
    return SSL_TLSEXT_ERR_OK;
}

}  // namespace

tls_context_snapshot::~tls_context_snapshot() {
    if (ctx) {
        ::SSL_CTX_free(ctx);
        ctx = nullptr;
    }
}

result<std::shared_ptr<tls_context_snapshot>> tls_context_store::build_server_snapshot(
    const transport_security& sec, std::uint64_t gen, runtime_metrics* metrics,
    const std::string& pem_cert, const std::string& pem_key, const std::string& pem_ca) {
    if (sec.mode == transport_mode::plaintext) {
        return result<std::shared_ptr<tls_context_snapshot>>::err(
            error_code::tls_policy_rejected, "cannot build TLS context snapshot in plaintext mode");
    }
    if (sec.tls.reject_keylog_env && is_keylog_env_set()) {
        return result<std::shared_ptr<tls_context_snapshot>>::err(
            error_code::tls_policy_rejected, "SSLKEYLOGFILE is set and rejected by TLS policy");
    }

    auto snap = std::make_shared<tls_context_snapshot>();
    snap->security = sec;
    snap->generation = gen;
    snap->ctx = ::SSL_CTX_new(::TLS_server_method());
    if (!snap->ctx) {
        return result<std::shared_ptr<tls_context_snapshot>>::err(error_code::tls_handshake_failed,
                                                                  "SSL_CTX_new failed");
    }

    apply_baseline_ctx_options(snap->ctx);

    const int min_ver =
        (sec.tls.profile == tls_profile::messaging_tls13) ? TLS1_3_VERSION : TLS1_2_VERSION;
    if (::SSL_CTX_set_min_proto_version(snap->ctx, min_ver) != 1) {
        return result<std::shared_ptr<tls_context_snapshot>>::err(error_code::tls_policy_rejected,
                                                                  "failed to set min TLS version");
    }

    // Load CA store for optional mTLS client certificate verification
    auto load_ca = [&]() -> void_result {
        if (!pem_ca.empty()) {
            BIO* ca_bio = ::BIO_new_mem_buf(pem_ca.data(), static_cast<int>(pem_ca.size()));
            if (!ca_bio) {
                return void_result::err(error_code::tls_policy_rejected, "failed to allocate CA BIO");
            }
            X509_STORE* store = ::SSL_CTX_get_cert_store(snap->ctx);
            int loaded = 0;
            while (X509* ca_cert = ::PEM_read_bio_X509(ca_bio, nullptr, nullptr, nullptr)) {
                ::X509_STORE_add_cert(store, ca_cert);
                ::X509_free(ca_cert);
                ++loaded;
            }
            ::ERR_clear_error();
            ::BIO_free(ca_bio);
            if (loaded == 0) {
                return void_result::err(error_code::tls_policy_rejected, "invalid PEM CA");
            }
        } else if (!sec.tls.ca_bundle_path.empty()) {
            if (::SSL_CTX_load_verify_locations(snap->ctx, sec.tls.ca_bundle_path.c_str(),
                                                nullptr) != 1) {
                return void_result::err(error_code::tls_policy_rejected,
                                        "failed to load CA bundle");
            }
        }
        return kcenon::network::ok();
    };

    if (sec.mode == transport_mode::insecure_no_verification) {
        if (metrics) {
            metrics->insecure_no_verification_used.fetch_add(1, std::memory_order_relaxed);
        }
        ::SSL_CTX_set_verify(snap->ctx, SSL_VERIFY_NONE, nullptr);
    } else if (!pem_ca.empty() || !sec.tls.ca_bundle_path.empty()) {
        if (auto r = load_ca(); r.is_err()) {
            return result<std::shared_ptr<tls_context_snapshot>>::err(r.error().code,
                                                                      r.error().message);
        }
        ::SSL_CTX_set_verify(snap->ctx, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT, nullptr);
    }

    // Load & pre-validate server certificate chain and private key
    if (!pem_cert.empty() && !pem_key.empty()) {
        BIO* cbio = ::BIO_new_mem_buf(pem_cert.data(), static_cast<int>(pem_cert.size()));
        X509* cert = cbio ? ::PEM_read_bio_X509(cbio, nullptr, nullptr, nullptr) : nullptr;
        BIO* kbio = ::BIO_new_mem_buf(pem_key.data(), static_cast<int>(pem_key.size()));
        EVP_PKEY* pkey = kbio ? ::PEM_read_bio_PrivateKey(kbio, nullptr, nullptr, nullptr) : nullptr;
        if (kbio) {
            ::BIO_free(kbio);
        }
        if (!cert || !pkey || ::SSL_CTX_use_certificate(snap->ctx, cert) != 1 ||
            ::SSL_CTX_use_PrivateKey(snap->ctx, pkey) != 1 ||
            ::SSL_CTX_check_private_key(snap->ctx) != 1) {
            if (cbio)
                ::BIO_free(cbio);
            if (cert)
                ::X509_free(cert);
            if (pkey)
                ::EVP_PKEY_free(pkey);
            ::ERR_clear_error();
            return result<std::shared_ptr<tls_context_snapshot>>::err(
                error_code::tls_policy_rejected, "invalid PEM cert/key");
        }
        // Load any intermediate certificates present in the PEM chain
        while (cbio) {
            X509* chain_cert = ::PEM_read_bio_X509(cbio, nullptr, nullptr, nullptr);
            if (!chain_cert) {
                break;
            }
            if (::SSL_CTX_add1_chain_cert(snap->ctx, chain_cert) != 1) {
                ::X509_free(chain_cert);
                ::BIO_free(cbio);
                ::X509_free(cert);
                ::EVP_PKEY_free(pkey);
                ::ERR_clear_error();
                return result<std::shared_ptr<tls_context_snapshot>>::err(
                    error_code::tls_policy_rejected, "failed to add intermediate PEM cert");
            }
            ::X509_free(chain_cert);
        }
        ::ERR_clear_error();
        if (cbio) {
            ::BIO_free(cbio);
        }
        ::X509_free(cert);
        ::EVP_PKEY_free(pkey);
    } else if (!sec.tls.cert_chain_path.empty() && !sec.tls.private_key_path.empty()) {
        if (::SSL_CTX_use_certificate_chain_file(snap->ctx, sec.tls.cert_chain_path.c_str()) != 1 ||
            ::SSL_CTX_use_PrivateKey_file(snap->ctx, sec.tls.private_key_path.c_str(),
                                          SSL_FILETYPE_PEM) != 1 ||
            ::SSL_CTX_check_private_key(snap->ctx) != 1) {
            ::ERR_clear_error();
            return result<std::shared_ptr<tls_context_snapshot>>::err(
                error_code::tls_policy_rejected, "failed to load cert_chain_path/private_key_path");
        }
    } else {
        return result<std::shared_ptr<tls_context_snapshot>>::err(
            error_code::tls_policy_rejected,
            "server TLS requires cert_chain_path/private_key_path or PEM");
    }

    // Optional OCSP stapling response
    if (!sec.tls.ocsp_response_der.empty()) {
        snap->server_ocsp_staple = sec.tls.ocsp_response_der;
    } else if (!sec.tls.ocsp_response_path.empty()) {
        std::ifstream f(sec.tls.ocsp_response_path, std::ios::binary);
        if (!f) {
            return result<std::shared_ptr<tls_context_snapshot>>::err(
                error_code::tls_policy_rejected, "failed to open ocsp_response_path");
        }
        snap->server_ocsp_staple.assign(std::istreambuf_iterator<char>(f),
                                        std::istreambuf_iterator<char>());
        if (snap->server_ocsp_staple.empty()) {
            return result<std::shared_ptr<tls_context_snapshot>>::err(
                error_code::tls_policy_rejected, "empty OCSP response file");
        }
    }
    if (!snap->server_ocsp_staple.empty()) {
        ::SSL_CTX_set_tlsext_status_cb(snap->ctx, &snapshot_ocsp_cb);
        ::SSL_CTX_set_tlsext_status_arg(snap->ctx, &snap->server_ocsp_staple);
    }

    // Optional CRL checking
    if (sec.mode == transport_mode::tls_verified) {
        X509_STORE* store = ::SSL_CTX_get_cert_store(snap->ctx);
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
                return result<std::shared_ptr<tls_context_snapshot>>::err(r.error().code,
                                                                          r.error().message);
            }
        }
        if (!sec.tls.crl_path.empty()) {
            BIO* crl_bio = ::BIO_new_file(sec.tls.crl_path.c_str(), "r");
            if (!crl_bio) {
                return result<std::shared_ptr<tls_context_snapshot>>::err(
                    error_code::tls_policy_rejected, "failed to open crl_path");
            }
            auto r = load_crls_from_bio(crl_bio);
            ::BIO_free(crl_bio);
            if (r.is_err()) {
                return result<std::shared_ptr<tls_context_snapshot>>::err(r.error().code,
                                                                          r.error().message);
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
    }

    // Optional ALPN wire list
    if (!sec.tls.alpn_protocols.empty()) {
        for (const auto& proto : sec.tls.alpn_protocols) {
            if (proto.empty() || proto.size() > 255) {
                return result<std::shared_ptr<tls_context_snapshot>>::err(
                    error_code::invalid_argument, "invalid ALPN protocol length");
            }
            snap->alpn_wire.push_back(static_cast<std::uint8_t>(proto.size()));
            snap->alpn_wire.insert(snap->alpn_wire.end(), proto.begin(), proto.end());
        }
        ::SSL_CTX_set_alpn_select_cb(snap->ctx, &snapshot_alpn_select_cb, &snap->alpn_wire);
    }

    return result<std::shared_ptr<tls_context_snapshot>>::ok(std::move(snap));
}

void_result tls_context_store::load_initial(const transport_security& sec, runtime_metrics* metrics,
                                            const std::string& pem_cert, const std::string& pem_key,
                                            const std::string& pem_ca) {
    const std::uint64_t next_gen = generation_.load(std::memory_order_acquire) + 1;
    auto built = build_server_snapshot(sec, next_gen, metrics, pem_cert, pem_key, pem_ca);
    if (built.is_err()) {
        return void_result::err(built.error().code, built.error().message);
    }
    {
        std::lock_guard<std::mutex> lk(mu_);
        current_ = std::move(built.value());
        generation_.store(next_gen, std::memory_order_release);
    }
    return kcenon::network::ok();
}

void_result tls_context_store::reload(const tls_policy_config& new_policy, runtime_metrics* metrics,
                                      const std::string& pem_cert, const std::string& pem_key,
                                      const std::string& pem_ca) {
    // Serialize concurrent reloads to prevent lost updates and duplicate generations,
    // while keeping mu_ free during SSL_CTX build so active accepts never block.
    std::lock_guard<std::mutex> reload_lk(reload_mu_);

    transport_security next_sec{};
    std::uint64_t next_gen{0};
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!current_) {
            return void_result::err(error_code::invalid_state,
                                    "TLS context store is not initialized");
        }
        next_sec = current_->security;
        next_gen = generation_.load(std::memory_order_acquire) + 1;
    }
    next_sec.tls = new_policy;

    // Build & pre-validate off mu_ so active accepts are never blocked
    auto built = build_server_snapshot(next_sec, next_gen, metrics, pem_cert, pem_key, pem_ca);
    if (built.is_err()) {
        return void_result::err(built.error().code, built.error().message);
    }

    {
        std::lock_guard<std::mutex> lk(mu_);
        current_ = std::move(built.value());
        generation_.store(next_gen, std::memory_order_release);
    }
    return kcenon::network::ok();
}

std::shared_ptr<const tls_context_snapshot> tls_context_store::current() const {
    std::lock_guard<std::mutex> lk(mu_);
    return current_;
}

}  // namespace kcenon::network::tls_internal
