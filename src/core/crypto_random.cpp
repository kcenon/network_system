// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/crypto_random.h>

#if defined(__APPLE__)
    #include <stdlib.h>
#elif defined(__linux__)
    #include <sys/random.h>

    #include <cerrno>
#elif defined(_WIN32)
    // clang-format off
    #include <windows.h>
    #include <bcrypt.h>
    // clang-format on
#endif

namespace kcenon::network {
inline namespace abi {

KCENON_NETWORK_API void_result crypto_random_bytes(std::span<std::uint8_t> out) noexcept {
    if (out.empty()) {
        return kcenon::network::ok();
    }
#if defined(__APPLE__)
    ::arc4random_buf(out.data(), out.size());
    return kcenon::network::ok();
#elif defined(__linux__)
    std::size_t done = 0;
    while (done < out.size()) {
        ssize_t n = ::getrandom(out.data() + done, out.size() - done, 0);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return void_result::err(error_code::entropy_unavailable, "getrandom failed");
        }
        done += static_cast<std::size_t>(n);
    }
    return kcenon::network::ok();
#elif defined(_WIN32)
    NTSTATUS st = ::BCryptGenRandom(nullptr, out.data(), static_cast<ULONG>(out.size()),
                                    BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (st != 0) {
        return void_result::err(error_code::entropy_unavailable, "BCryptGenRandom failed");
    }
    return kcenon::network::ok();
#else
    return void_result::err(error_code::entropy_unavailable, "unsupported platform RNG");
#endif
}

}  // namespace abi
}  // namespace kcenon::network
