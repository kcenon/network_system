// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Sans-I/O RFC 7541 HPACK Encoder & Decoder (ADR-028)
// Zero OS / OpenSSL / external library dependencies.

#include <kcenon/network/export.h>
#include <kcenon/network/result.h>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kcenon::network::http2_internal {

using header_list_t = std::vector<std::pair<std::string, std::string>>;

class KCENON_NETWORK_API hpack_codec {
public:
    explicit hpack_codec(std::size_t max_dynamic_table_bytes = 4096,
                         std::size_t max_header_list_bytes = 65536)
        : max_table_bytes_(max_dynamic_table_bytes)
        , max_header_list_bytes_(max_header_list_bytes) {}

    [[nodiscard]] std::vector<std::uint8_t> encode(const header_list_t& headers);
    [[nodiscard]] result<header_list_t> decode(std::span<const std::uint8_t> block);

    void set_max_table_size(std::size_t max_bytes);

private:
    struct table_entry {
        std::string name;
        std::string value;
        [[nodiscard]] std::size_t entry_size() const noexcept {
            return name.size() + value.size() + 32;  // RFC 7541 section 4.1
        }
    };

    void insert_dynamic(std::string name, std::string value);
    [[nodiscard]] bool lookup_view(std::size_t index, std::string_view& name,
                                   std::string_view& value) const noexcept;
    [[nodiscard]] bool lookup_name(std::size_t index, std::string& name) const;

    std::size_t max_table_bytes_{4096};
    std::size_t max_header_list_bytes_{65536};
    std::size_t current_table_bytes_{0};
    std::deque<table_entry> dynamic_table_{};
};

}  // namespace kcenon::network::http2_internal
