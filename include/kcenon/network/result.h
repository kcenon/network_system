// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Error and Result vocabulary (ADR-048, REQ-API-11)
// In integrated builds, delegates directly to kcenon::common::Result/VoidResult/error_info.
// When building standalone unit/PV suites without external common_system installed,
// provides an ABI-identical lightweight vocabulary inside kcenon::common.

#include <kcenon/network/version.h>

#include <cstdint>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <variant>

#if __has_include(<kcenon/common/patterns/result.h>)
    #include <kcenon/common/patterns/result.h>
#else
namespace kcenon::common {

struct error_info {
    int code{0};
    std::string message{};
    std::string module{"network_system"};

    bool operator==(const error_info& other) const noexcept = default;
};

template <typename T>
class Result {
public:
    static Result ok(T value) {
        return Result(std::move(value));
    }
    static Result err(error_info e) {
        return Result(std::move(e));
    }
    static Result err(int code, std::string msg, std::string mod = "network_system") {
        return Result(error_info{code, std::move(msg), std::move(mod)});
    }

    [[nodiscard]] bool is_ok() const noexcept {
        return std::holds_alternative<T>(storage_);
    }
    [[nodiscard]] bool is_err() const noexcept {
        return std::holds_alternative<error_info>(storage_);
    }
    [[nodiscard]] explicit operator bool() const noexcept {
        return is_ok();
    }

    [[nodiscard]] const T& value() const& {
        return std::get<T>(storage_);
    }
    [[nodiscard]] T& value() & {
        return std::get<T>(storage_);
    }
    [[nodiscard]] T&& value() && {
        return std::get<T>(std::move(storage_));
    }

    [[nodiscard]] const error_info& error() const& {
        return std::get<error_info>(storage_);
    }

private:
    explicit Result(T v) : storage_(std::move(v)) {}
    explicit Result(error_info e) : storage_(std::move(e)) {}

    std::variant<T, error_info> storage_;
};

class VoidResult {
public:
    static VoidResult ok() noexcept {
        return VoidResult(std::nullopt);
    }
    static VoidResult err(error_info e) {
        return VoidResult(std::move(e));
    }
    static VoidResult err(int code, std::string msg, std::string mod = "network_system") {
        return VoidResult(error_info{code, std::move(msg), std::move(mod)});
    }

    [[nodiscard]] bool is_ok() const noexcept {
        return !error_.has_value();
    }
    [[nodiscard]] bool is_err() const noexcept {
        return error_.has_value();
    }
    [[nodiscard]] explicit operator bool() const noexcept {
        return is_ok();
    }

    [[nodiscard]] const error_info& error() const& {
        return *error_;
    }

private:
    explicit VoidResult(std::optional<error_info> e) : error_(std::move(e)) {}
    std::optional<error_info> error_;
};

inline VoidResult ok() noexcept {
    return VoidResult::ok();
}

}  // namespace kcenon::common
#endif

namespace kcenon::network {
inline namespace abi {

template <typename T>
using result = kcenon::common::Result<T>;
using void_result = kcenon::common::VoidResult;
using error_info = kcenon::common::error_info;

// PascalCase aliases matching legacy network_system & REQ-API-11
template <typename T>
using Result = kcenon::common::Result<T>;
using VoidResult = kcenon::common::VoidResult;

[[nodiscard]] inline void_result ok() {
    return kcenon::common::ok();
}

struct endpoint_info {
    std::string host{};
    std::uint16_t port{0};

    bool operator==(const endpoint_info& other) const noexcept = default;
};

// Standard error codes aligned with ADR-048 (including 5 proposed common_system additions)
namespace error_code {
inline constexpr int ok = 0;
inline constexpr int invalid_argument = -600;
inline constexpr int invalid_state = -601;
inline constexpr int operation_not_supported = -602;
inline constexpr int connection_closed = -603;
inline constexpr int connection_refused = -604;
inline constexpr int timed_out = -605;
inline constexpr int cancelled = -606;
inline constexpr int backpressure_saturated = -607;  // ADR-006 / ADR-048
inline constexpr int env_shutting_down = -608;       // ADR-009 / ADR-048
inline constexpr int tls_handshake_failed = -609;    // ADR-020 / ADR-048
inline constexpr int tls_policy_rejected = -610;     // ADR-022 / ADR-048
inline constexpr int protocol_violation = -611;      // ADR-024 / ADR-048
inline constexpr int resource_exhausted = -612;
inline constexpr int name_resolution_failed = -613;
inline constexpr int io_error = -614;
inline constexpr int entropy_unavailable = -615;       // ADR-027
inline constexpr int wait_in_callback_context = -616;  // ADR-049
inline constexpr int not_connected = -617;
inline constexpr int already_connected = -618;
inline constexpr int message_too_large = -642;
inline constexpr int server_not_started = -660;
inline constexpr int server_already_running = -661;
inline constexpr int bind_failed = -662;

// Compatibility aliases
inline constexpr int send_queue_full = backpressure_saturated;
inline constexpr int secure_transport_unavailable = operation_not_supported;
}  // namespace error_code

// Dedicated std::error_code enum & category (ADR-048 section 1, REQ-API-12)
enum class errc : int {
    ok = 0,
    invalid_argument = error_code::invalid_argument,
    invalid_state = error_code::invalid_state,
    operation_not_supported = error_code::operation_not_supported,
    connection_closed = error_code::connection_closed,
    connection_refused = error_code::connection_refused,
    timed_out = error_code::timed_out,
    cancelled = error_code::cancelled,
    backpressure_saturated = error_code::backpressure_saturated,
    env_shutting_down = error_code::env_shutting_down,
    tls_handshake_failed = error_code::tls_handshake_failed,
    tls_policy_rejected = error_code::tls_policy_rejected,
    protocol_violation = error_code::protocol_violation,
    resource_exhausted = error_code::resource_exhausted,
    name_resolution_failed = error_code::name_resolution_failed,
    io_error = error_code::io_error,
    entropy_unavailable = error_code::entropy_unavailable,
    wait_in_callback_context = error_code::wait_in_callback_context,
    not_connected = error_code::not_connected,
    already_connected = error_code::already_connected,
    message_too_large = error_code::message_too_large,
    server_not_started = error_code::server_not_started,
    server_already_running = error_code::server_already_running,
    bind_failed = error_code::bind_failed,
};

inline const std::error_category& network_category() noexcept {
    class category_impl final : public std::error_category {
    public:
        const char* name() const noexcept override {
            return "network.runtime";
        }
        std::string message(int ev) const override {
            switch (ev) {
                case error_code::ok:
                    return "success";
                case error_code::invalid_argument:
                    return "invalid argument";
                case error_code::invalid_state:
                    return "invalid state";
                case error_code::operation_not_supported:
                    return "operation not supported";
                case error_code::connection_closed:
                    return "connection closed";
                case error_code::connection_refused:
                    return "connection refused";
                case error_code::timed_out:
                    return "timed out";
                case error_code::cancelled:
                    return "cancelled";
                case error_code::backpressure_saturated:
                    return "send backpressure saturated";
                case error_code::env_shutting_down:
                    return "execution environment shutting down";
                case error_code::tls_handshake_failed:
                    return "TLS handshake failed";
                case error_code::tls_policy_rejected:
                    return "TLS policy rejected";
                case error_code::protocol_violation:
                    return "protocol violation";
                case error_code::resource_exhausted:
                    return "resource exhausted";
                case error_code::name_resolution_failed:
                    return "name resolution failed";
                case error_code::io_error:
                    return "I/O error";
                case error_code::entropy_unavailable:
                    return "entropy unavailable";
                case error_code::wait_in_callback_context:
                    return "wait called in callback context";
                case error_code::not_connected:
                    return "not connected";
                case error_code::already_connected:
                    return "already connected";
                case error_code::message_too_large:
                    return "message too large";
                case error_code::server_not_started:
                    return "server not started";
                case error_code::server_already_running:
                    return "server already running";
                case error_code::bind_failed:
                    return "bind failed";
                default:
                    return "network error (" + std::to_string(ev) + ")";
            }
        }
    };
    static const category_impl instance{};
    return instance;
}

inline std::error_code make_error_code(errc e) noexcept {
    return std::error_code(static_cast<int>(e), network_category());
}

inline std::error_code to_std_error_code(int code) noexcept {
    return std::error_code(code, network_category());
}

inline std::error_code to_std_error_code(const error_info& info) noexcept {
    return std::error_code(info.code, network_category());
}

}  // namespace abi
}  // namespace kcenon::network

namespace std {
template <>
struct is_error_code_enum<kcenon::network::abi::errc> : std::true_type {};
}  // namespace std
