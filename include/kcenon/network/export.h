// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Symbol visibility export macro (ADR-046 section 1)
#if defined(_WIN32) || defined(__CYGWIN__)
    #if defined(KCENON_NETWORK_SHARED)
        #if defined(KCENON_NETWORK_BUILDING)
            #define KCENON_NETWORK_API __declspec(dllexport)
        #else
            #define KCENON_NETWORK_API __declspec(dllimport)
        #endif
    #else
        #define KCENON_NETWORK_API
    #endif
#else
    #if defined(__GNUC__) || defined(__clang__)
        #define KCENON_NETWORK_API __attribute__((visibility("default")))
    #else
        #define KCENON_NETWORK_API
    #endif
#endif
