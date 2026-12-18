// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

#include <kcenon/network/transport_security.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace kcenon_examples {

struct ephemeral_cert_pair {
    std::string cert_path;
    std::string key_path;

    ~ephemeral_cert_pair() {
        if (!cert_path.empty()) {
            std::remove(cert_path.c_str());
        }
        if (!key_path.empty()) {
            std::remove(key_path.c_str());
        }
    }
};

inline ephemeral_cert_pair generate_localhost_cert(const std::string& tag) {
    EVP_PKEY* pkey = ::EVP_RSA_gen(2048);
    if (!pkey) {
        throw std::runtime_error("EVP_RSA_gen failed");
    }

    X509* x509 = ::X509_new();
    if (!x509) {
        ::EVP_PKEY_free(pkey);
        throw std::runtime_error("X509_new failed");
    }

    ::X509_set_version(x509, 2);
    ::ASN1_INTEGER_set(::X509_get_serialNumber(x509), 1);
    ::X509_gmtime_adj(::X509_get_notBefore(x509), -60);
    ::X509_gmtime_adj(::X509_get_notAfter(x509), 3600);
    ::X509_set_pubkey(x509, pkey);

    X509_NAME* name = ::X509_NAME_new();
    ::X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC,
                                 reinterpret_cast<const unsigned char*>("localhost"), -1, -1, 0);
    ::X509_set_subject_name(x509, name);
    ::X509_set_issuer_name(x509, name);
    ::X509_NAME_free(name);

    X509V3_CTX ctx{};
    X509V3_set_ctx_nodb(&ctx);
    ::X509V3_set_ctx(&ctx, x509, x509, nullptr, nullptr, 0);
    X509_EXTENSION* san =
        ::X509V3_EXT_conf_nid(nullptr, &ctx, NID_subject_alt_name, "DNS:localhost,IP:127.0.0.1");
    if (san) {
        ::X509_add_ext(x509, san, -1);
        ::X509_EXTENSION_free(san);
    }

    ::X509_sign(x509, pkey, ::EVP_sha256());

    ephemeral_cert_pair files;
    const auto ts = std::chrono::steady_clock::now().time_since_epoch().count();
    files.cert_path = "/tmp/kcenon_ex_" + tag + "_cert_" + std::to_string(ts) + ".pem";
    files.key_path = "/tmp/kcenon_ex_" + tag + "_key_" + std::to_string(ts) + ".pem";

    if (FILE* cf = std::fopen(files.cert_path.c_str(), "wb")) {
        ::PEM_write_X509(cf, x509);
        std::fclose(cf);
    }
    if (FILE* kf = std::fopen(files.key_path.c_str(), "wb")) {
        ::PEM_write_PrivateKey(kf, pkey, nullptr, nullptr, 0, nullptr, nullptr);
        std::fclose(kf);
    }

    ::X509_free(x509);
    ::EVP_PKEY_free(pkey);
    return files;
}

inline kcenon::network::tls_policy_config make_server_policy(const ephemeral_cert_pair& certs) {
    kcenon::network::tls_policy_config pol{};
    pol.cert_chain_path = certs.cert_path;
    pol.private_key_path = certs.key_path;
    return pol;
}

inline kcenon::network::tls_policy_config make_client_policy(const ephemeral_cert_pair& certs) {
    kcenon::network::tls_policy_config pol{};
    pol.ca_bundle_path = certs.cert_path;
    pol.server_name = "localhost";
    return pol;
}

}  // namespace kcenon_examples
