// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// OpenSSL 3.5 / 4.0 / 4.1 compatibility shim (ISS-127 / WBS-2.1 / ADR-021, PV-25)
// Private header: NEVER installed (REQ-API-04).

#include <openssl/bio.h>
#include <openssl/crypto.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/opensslv.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>

#include <cstddef>

// Enforce D3: OpenSSL 3.5 LTS+ minimum
#if !defined(OPENSSL_VERSION_NUMBER) || (OPENSSL_VERSION_NUMBER < 0x30500000L)
    #error "kcenon_network TLS requires OpenSSL 3.5 LTS or newer (D3, ADR-021)."
#endif

namespace kcenon::network::tls_internal {

inline const char* openssl_runtime_version() noexcept {
    return ::OpenSSL_version(OPENSSL_VERSION);
}

inline unsigned long openssl_runtime_version_num() noexcept {
    return ::OpenSSL_version_num();
}

inline void cleanse_memory(void* ptr, std::size_t len) noexcept {
    if (ptr && len > 0) {
        ::OPENSSL_cleanse(ptr, len);
    }
}

// Apply mandatory baseline hardening options (ADR-022):
// disable compression (CRIME) and client-initiated renegotiation.
inline void apply_baseline_ctx_options(SSL_CTX* ctx) noexcept {
    ::SSL_CTX_set_options(ctx, SSL_OP_NO_COMPRESSION | SSL_OP_NO_RENEGOTIATION);
}

}  // namespace kcenon::network::tls_internal
