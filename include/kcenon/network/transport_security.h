// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public transport security configuration & secure_buffer (ADR-022, ADR-027, ADR-046, ADR-050)
// ZERO OpenSSL headers included (REQ-API-04).

#include <kcenon/network/export.h>
#include <kcenon/network/result.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace kcenon::network {
inline namespace abi {

enum class tls_profile : std::uint8_t {
    messaging_tls13 = 0,  // U-4: TLS 1.3 minimum for internal messaging
    standard_tls12 = 1,   // U-4: TLS 1.2 minimum for general HTTPS/WS
};

enum class revocation_policy : std::uint8_t {
    none = 0,  // U-2 default (AR-03 accepted)
    ocsp_staple_required = 1,
    crl_check = 2,                     // Verify leaf certificate against configured CRL(s)
    crl_check_all = 3,                 // Verify full certificate chain against configured CRL(s)
    crl_and_ocsp_staple_required = 4,  // Require both CRL verification and OCSP stapling
};

enum class transport_mode : std::uint8_t {
    plaintext = 0,
    tls_verified = 1,
    insecure_no_verification = 2,  // Explicit opt-in; triggers warn log + SC-74 counter
};

struct tls_policy_config {
    tls_profile profile{tls_profile::messaging_tls13};
    revocation_policy revocation{revocation_policy::none};
    bool verify_peer{true};
    bool reject_keylog_env{true};  // U-3: reject SSLKEYLOGFILE in release
    std::string server_name{};
    std::string ca_bundle_path{};
    std::string cert_chain_path{};
    std::string private_key_path{};
    std::string crl_path{};                         // Optional PEM CRL file path
    std::string crl_pem{};                          // Optional in-memory PEM CRL bundle
    std::vector<std::uint8_t> ocsp_response_der{};  // Server-side stapled DER OCSP response
    std::string ocsp_response_path{};               // Optional DER OCSP response file path
    std::vector<std::string> alpn_protocols{};      // e.g. {"h2", "http/1.1"} (ADR-028)
    std::uint32_t ticket_key_rotation_days{7};      // U-5 provisional 7 days
};

struct transport_security {
    transport_mode mode{transport_mode::tls_verified};
    tls_policy_config tls{};

    [[nodiscard]] static transport_security plaintext() noexcept {
        transport_security s{};
        s.mode = transport_mode::plaintext;
        return s;
    }

    [[nodiscard]] static transport_security tls_strict(tls_policy_config cfg = {}) {
        transport_security s{};
        s.mode = transport_mode::tls_verified;
        s.tls = std::move(cfg);
        s.tls.verify_peer = true;
        return s;
    }

    [[nodiscard]] static transport_security insecure_no_verification(tls_policy_config cfg = {}) {
        transport_security s{};
        s.mode = transport_mode::insecure_no_verification;
        s.tls = std::move(cfg);
        s.tls.verify_peer = false;
        return s;
    }
};

// Memory-cleansing buffer for private keys / ticket secrets (ADR-027, TST-SEC-10)
class KCENON_NETWORK_API secure_buffer {
public:
    secure_buffer() = default;
    explicit secure_buffer(std::size_t n) : data_(n, 0) {}
    explicit secure_buffer(std::vector<std::uint8_t> bytes) : data_(std::move(bytes)) {}

    ~secure_buffer() noexcept {
        wipe();
    }

    secure_buffer(const secure_buffer&) = delete;
    secure_buffer& operator=(const secure_buffer&) = delete;

    secure_buffer(secure_buffer&& other) noexcept : data_(std::move(other.data_)) {}
    secure_buffer& operator=(secure_buffer&& other) noexcept {
        if (this != &other) {
            wipe();
            data_ = std::move(other.data_);
        }
        return *this;
    }

    void wipe() noexcept {
        if (!data_.empty()) {
            volatile std::uint8_t* p = data_.data();
            for (std::size_t i = 0; i < data_.size(); ++i) {
                p[i] = 0;
            }
        }
    }

    [[nodiscard]] std::uint8_t* data() noexcept {
        return data_.data();
    }
    [[nodiscard]] const std::uint8_t* data() const noexcept {
        return data_.data();
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return data_.size();
    }
    [[nodiscard]] bool empty() const noexcept {
        return data_.empty();
    }

private:
    std::vector<std::uint8_t> data_;
};

// Checks whether SSLKEYLOGFILE is set in process environment (U-3, PV-27, TST-SEC-08)
KCENON_NETWORK_API bool is_keylog_env_set() noexcept;

}  // namespace abi
}  // namespace kcenon::network
