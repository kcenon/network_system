// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Zero-Downtime TLS Certificate Rotation Test Suite (Wave 1-C: ROT-01 .. ROT-05)
//   ROT-01: Hot-swap Cert A -> Cert B without dropping established sessions; new sessions get B
//   ROT-02: Invalid cert/key/missing file/mismatched pair rejected with active context rollback
//   ROT-03: Concurrent handshake storm during repeated A <-> B rotations (ASan/UBSan/TSan safe)
//   ROT-04: Plaintext server rejects reload_tls with error_code::operation_not_supported
//   ROT-05: Multi-generation sequential rotation A -> B -> C with all prior sessions kept alive

#include <kcenon/network/network_system.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
    #include <winsock2.h>
    #include <ws2tcpip.h>
#else
    #include <arpa/inet.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <unistd.h>
#endif

using namespace kcenon::network;
using namespace std::chrono_literals;

namespace {

template <typename Pred>
bool wait_until(Pred&& pred, std::chrono::milliseconds timeout = 5000ms) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (pred())
            return true;
        std::this_thread::sleep_for(5ms);
    }
    return pred();
}

struct temp_cert_files {
    std::string cert_path;
    std::string key_path;

    temp_cert_files() = default;
    temp_cert_files(const temp_cert_files&) = delete;
    temp_cert_files& operator=(const temp_cert_files&) = delete;
    temp_cert_files(temp_cert_files&& o) noexcept
        : cert_path(std::move(o.cert_path)), key_path(std::move(o.key_path)) {
        o.cert_path.clear();
        o.key_path.clear();
    }

    ~temp_cert_files() {
        if (!cert_path.empty())
            std::remove(cert_path.c_str());
        if (!key_path.empty())
            std::remove(key_path.c_str());
    }
};

std::atomic<std::uint64_t> g_file_seq{0};

std::string temp_file_path(const std::string& tag) {
    const auto seq = g_file_seq.fetch_add(1, std::memory_order_relaxed);
    const auto ts = std::chrono::steady_clock::now().time_since_epoch().count();
#if defined(_WIN32)
    return "kcenon_rot_" + tag + "_" + std::to_string(ts) + "_" + std::to_string(seq) + ".pem";
#else
    return "/tmp/kcenon_rot_" + tag + "_" + std::to_string(ts) + "_" + std::to_string(seq) + ".pem";
#endif
}

temp_cert_files generate_localhost_cert(long serial_number, const std::string& tag) {
    EVP_PKEY* pkey = ::EVP_RSA_gen(2048);
    assert(pkey != nullptr);

    X509* x509 = ::X509_new();
    assert(x509 != nullptr);
    ::X509_set_version(x509, 2);
    ::ASN1_INTEGER_set(::X509_get_serialNumber(x509), serial_number);
    ::X509_gmtime_adj(::X509_get_notBefore(x509), -60);
    ::X509_gmtime_adj(::X509_get_notAfter(x509), 3600);
    ::X509_set_pubkey(x509, pkey);

    X509_NAME* name = ::X509_NAME_new();
    assert(name != nullptr);
    ::X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC,
                                 reinterpret_cast<const unsigned char*>("localhost"), -1, -1, 0);
    assert(::X509_set_subject_name(x509, name) == 1);
    assert(::X509_set_issuer_name(x509, name) == 1);
    ::X509_NAME_free(name);

    X509V3_CTX ctx{};
    X509V3_set_ctx_nodb(&ctx);
    ::X509V3_set_ctx(&ctx, x509, x509, nullptr, nullptr, 0);
    X509_EXTENSION* san =
        ::X509V3_EXT_conf_nid(nullptr, &ctx, NID_subject_alt_name, "DNS:localhost,IP:127.0.0.1");
    assert(san != nullptr);
    ::X509_add_ext(x509, san, -1);
    ::X509_EXTENSION_free(san);

    assert(::X509_sign(x509, pkey, ::EVP_sha256()) != 0);

    temp_cert_files files;
    files.cert_path = temp_file_path(tag + "_cert");
    files.key_path = temp_file_path(tag + "_key");

    FILE* cf = std::fopen(files.cert_path.c_str(), "wb");
    assert(cf != nullptr);
    assert(::PEM_write_X509(cf, x509) == 1);
    std::fclose(cf);

    FILE* kf = std::fopen(files.key_path.c_str(), "wb");
    assert(kf != nullptr);
    assert(::PEM_write_PrivateKey(kf, pkey, nullptr, nullptr, 0, nullptr, nullptr) == 1);
    std::fclose(kf);

    ::X509_free(x509);
    ::EVP_PKEY_free(pkey);
    return files;
}

struct temp_ca {
    EVP_PKEY* pkey{nullptr};
    X509* cert{nullptr};
    std::string cert_path;

    ~temp_ca() {
        if (cert)
            ::X509_free(cert);
        if (pkey)
            ::EVP_PKEY_free(pkey);
        if (!cert_path.empty())
            std::remove(cert_path.c_str());
    }
};

temp_ca generate_root_ca(const std::string& tag) {
    temp_ca ca;
    ca.pkey = ::EVP_RSA_gen(2048);
    assert(ca.pkey != nullptr);

    ca.cert = ::X509_new();
    assert(ca.cert != nullptr);
    ::X509_set_version(ca.cert, 2);
    ::ASN1_INTEGER_set(::X509_get_serialNumber(ca.cert), 1);
    ::X509_gmtime_adj(::X509_get_notBefore(ca.cert), -60);
    ::X509_gmtime_adj(::X509_get_notAfter(ca.cert), 7200);
    ::X509_set_pubkey(ca.cert, ca.pkey);

    X509_NAME* name = ::X509_NAME_new();
    assert(name != nullptr);
    ::X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC,
                                 reinterpret_cast<const unsigned char*>("Kcenon-Test-Root-CA"), -1,
                                 -1, 0);
    assert(::X509_set_subject_name(ca.cert, name) == 1);
    assert(::X509_set_issuer_name(ca.cert, name) == 1);
    ::X509_NAME_free(name);

    X509V3_CTX ctx{};
    X509V3_set_ctx_nodb(&ctx);
    ::X509V3_set_ctx(&ctx, ca.cert, ca.cert, nullptr, nullptr, 0);
    X509_EXTENSION* bc =
        ::X509V3_EXT_conf_nid(nullptr, &ctx, NID_basic_constraints, "critical,CA:TRUE");
    assert(bc != nullptr);
    ::X509_add_ext(ca.cert, bc, -1);
    ::X509_EXTENSION_free(bc);

    assert(::X509_sign(ca.cert, ca.pkey, ::EVP_sha256()) != 0);

    ca.cert_path = temp_file_path(tag + "_ca");
    FILE* f = std::fopen(ca.cert_path.c_str(), "wb");
    assert(f != nullptr);
    assert(::PEM_write_X509(f, ca.cert) == 1);
    std::fclose(f);
    return ca;
}

temp_cert_files generate_signed_leaf_cert(const temp_ca& ca, long serial_number,
                                          const std::string& tag) {
    EVP_PKEY* pkey = ::EVP_RSA_gen(2048);
    assert(pkey != nullptr);

    X509* x509 = ::X509_new();
    assert(x509 != nullptr);
    ::X509_set_version(x509, 2);
    ::ASN1_INTEGER_set(::X509_get_serialNumber(x509), serial_number);
    ::X509_gmtime_adj(::X509_get_notBefore(x509), -60);
    ::X509_gmtime_adj(::X509_get_notAfter(x509), 3600);
    ::X509_set_pubkey(x509, pkey);

    X509_NAME* name = ::X509_NAME_new();
    assert(name != nullptr);
    ::X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC,
                                 reinterpret_cast<const unsigned char*>("localhost"), -1, -1, 0);
    assert(::X509_set_subject_name(x509, name) == 1);
    assert(::X509_set_issuer_name(x509, ::X509_get_subject_name(ca.cert)) == 1);
    ::X509_NAME_free(name);

    X509V3_CTX ctx{};
    X509V3_set_ctx_nodb(&ctx);
    ::X509V3_set_ctx(&ctx, ca.cert, x509, nullptr, nullptr, 0);
    X509_EXTENSION* san =
        ::X509V3_EXT_conf_nid(nullptr, &ctx, NID_subject_alt_name, "DNS:localhost,IP:127.0.0.1");
    assert(san != nullptr);
    ::X509_add_ext(x509, san, -1);
    ::X509_EXTENSION_free(san);

    assert(::X509_sign(x509, ca.pkey, ::EVP_sha256()) != 0);

    temp_cert_files files;
    files.cert_path = temp_file_path(tag + "_cert");
    files.key_path = temp_file_path(tag + "_key");

    FILE* cf = std::fopen(files.cert_path.c_str(), "wb");
    assert(cf != nullptr);
    assert(::PEM_write_X509(cf, x509) == 1);
    std::fclose(cf);

    FILE* kf = std::fopen(files.key_path.c_str(), "wb");
    assert(kf != nullptr);
    assert(::PEM_write_PrivateKey(kf, pkey, nullptr, nullptr, 0, nullptr, nullptr) == 1);
    std::fclose(kf);

    ::X509_free(x509);
    ::EVP_PKEY_free(pkey);
    return files;
}

// Connect via raw OpenSSL client, verify server certificate against ca_path, and return its serial.
long probe_server_cert_serial(std::uint16_t port, const std::string& ca_path) {
    SSL_CTX* ctx = ::SSL_CTX_new(::TLS_client_method());
    assert(ctx != nullptr);
    ::SSL_CTX_set_min_proto_version(ctx, TLS1_3_VERSION);
    ::SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, nullptr);
    assert(::SSL_CTX_load_verify_locations(ctx, ca_path.c_str(), nullptr) == 1);

#if defined(_WIN32)
    SOCKET fd = ::socket(AF_INET, SOCK_STREAM, 0);
    assert(fd != INVALID_SOCKET);
#else
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    assert(fd >= 0);
#endif
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    int rc = ::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    assert(rc == 0);

    SSL* ssl = ::SSL_new(ctx);
    assert(ssl != nullptr);
    ::SSL_set_tlsext_host_name(ssl, "localhost");
    ::SSL_set_fd(ssl, static_cast<int>(fd));
    int hs = ::SSL_connect(ssl);
    long serial = -1;
    if (hs == 1) {
        X509* peer = ::SSL_get1_peer_certificate(ssl);
        if (peer) {
            serial = ::ASN1_INTEGER_get(::X509_get0_serialNumber(peer));
            ::X509_free(peer);
        }
        ::SSL_shutdown(ssl);
    }
    ::SSL_free(ssl);
#if defined(_WIN32)
    ::closesocket(fd);
#else
    ::close(fd);
#endif
    ::SSL_CTX_free(ctx);
    return serial;
}

bool verify_echo(const std::shared_ptr<interfaces::i_protocol_client>& cli,
                 const std::string& payload, std::chrono::milliseconds timeout = 4000ms) {
    if (!wait_until([&]() { return cli->is_connected(); }, timeout))
        return false;

    struct echo_state {
        std::mutex mu;
        std::string rx;
        std::string expected;
        std::atomic<bool> done{false};
    };
    auto state = std::make_shared<echo_state>();
    state->expected = payload;

    cli->set_receive_callback([state](const std::vector<std::uint8_t>& data) {
        std::lock_guard<std::mutex> lk(state->mu);
        state->rx.append(reinterpret_cast<const char*>(data.data()), data.size());
        if (state->rx == state->expected) {
            state->done.store(true, std::memory_order_release);
        }
    });
    auto sr = cli->send(std::vector<std::uint8_t>(payload.begin(), payload.end()));
    if (sr.is_err()) {
        cli->set_receive_callback(nullptr);
        return false;
    }
    const bool ok =
        wait_until([state]() { return state->done.load(std::memory_order_acquire); }, timeout);
    cli->set_receive_callback(nullptr);
    return ok;
}

std::shared_ptr<interfaces::i_protocol_client> connect_tls_client(const std::string& id,
                                                                  std::uint16_t port,
                                                                  const std::string& ca_path,
                                                                  execution_env& env) {
    tls_policy_config cpol{};
    cpol.profile = tls_profile::messaging_tls13;
    cpol.ca_bundle_path = ca_path;
    cpol.server_name = "localhost";
    auto cres = facade::tcp_facade::create_client_secure(id, transport_security::tls_strict(cpol),
                                                         nullptr, nullptr, &env);
    assert(cres.is_ok());
    auto cli = std::move(cres.value());
    assert(cli->start("127.0.0.1", port).is_ok());
    assert(wait_until([&]() { return cli->is_connected(); }));
    return cli;
}

// ---------------------------------------------------------------------------
// ROT-01: Zero-downtime hot swap A -> B
// ---------------------------------------------------------------------------
void test_rot01_zero_downtime_hot_swap() {
    constexpr std::uint16_t k_port = 19701;
    auto cert_a = generate_localhost_cert(101, "rot01_a");
    auto cert_b = generate_localhost_cert(202, "rot01_b");

    execution_env env(execution_env_options{1, 2, 64});

    tls_policy_config pol_a{};
    pol_a.profile = tls_profile::messaging_tls13;
    pol_a.cert_chain_path = cert_a.cert_path;
    pol_a.private_key_path = cert_a.key_path;

    auto srv_res = facade::tcp_facade::create_server_secure("rot01_srv", "127.0.0.1", k_port,
                                                            transport_security::tls_strict(pol_a),
                                                            nullptr, nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());
    srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });
    assert(srv->start(k_port).is_ok());

    // Verify initial cert is A (serial 101)
    assert(probe_server_cert_serial(k_port, cert_a.cert_path) == 101);

    // Establish pre-rotation client and confirm echo
    auto conn_before = connect_tls_client("rot01_before", k_port, cert_a.cert_path, env);
    assert(verify_echo(conn_before, "before-rotation-ping"));

    // Rotate to Cert B without stopping server
    tls_policy_config pol_b{};
    pol_b.profile = tls_profile::messaging_tls13;
    pol_b.cert_chain_path = cert_b.cert_path;
    pol_b.private_key_path = cert_b.key_path;
    assert(srv->reload_tls(pol_b).is_ok());

    // Existing session MUST remain alive and operational
    assert(conn_before->is_connected());
    assert(verify_echo(conn_before, "after-rotation-existing-session-ok"));

    // New sessions MUST receive Cert B (serial 202)
    assert(probe_server_cert_serial(k_port, cert_b.cert_path) == 202);
    auto conn_after = connect_tls_client("rot01_after", k_port, cert_b.cert_path, env);
    assert(verify_echo(conn_after, "new-session-on-cert-b-ok"));

    assert(conn_before->stop().is_ok());
    assert(conn_after->stop().is_ok());
    assert(srv->stop().is_ok());
    std::cout << "[PASS] ROT-01: zero-downtime hot swap A(101) -> B(202)\n";
}

// ---------------------------------------------------------------------------
// ROT-02: Invalid cert/key pre-validation rollback
// ---------------------------------------------------------------------------
void test_rot02_invalid_reload_rollback() {
    constexpr std::uint16_t k_port = 19702;
    auto cert_a = generate_localhost_cert(101, "rot02_a");
    auto cert_b = generate_localhost_cert(202, "rot02_b");
    const std::string corrupt_path = temp_file_path("rot02_corrupt");
    {
        std::ofstream f(corrupt_path, std::ios::binary);
        f << "-----BEGIN CERTIFICATE-----\nNOT_VALID_BASE64\n-----END CERTIFICATE-----\n";
    }

    execution_env env(execution_env_options{1, 2, 64});
    tls_policy_config pol_a{};
    pol_a.profile = tls_profile::messaging_tls13;
    pol_a.cert_chain_path = cert_a.cert_path;
    pol_a.private_key_path = cert_a.key_path;

    auto srv_res = facade::tcp_facade::create_server_secure("rot02_srv", "127.0.0.1", k_port,
                                                            transport_security::tls_strict(pol_a),
                                                            nullptr, nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());
    srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });
    assert(srv->start(k_port).is_ok());

    // (a) Missing file path -> must fail
    tls_policy_config bad_missing = pol_a;
    bad_missing.cert_chain_path = "/nonexistent/path/missing.pem";
    assert(srv->reload_tls(bad_missing).is_err());

    // (b) Corrupt PEM -> must fail
    tls_policy_config bad_corrupt = pol_a;
    bad_corrupt.cert_chain_path = corrupt_path;
    assert(srv->reload_tls(bad_corrupt).is_err());

    // (c) Mismatched cert A + key B -> must fail
    tls_policy_config bad_mismatch = pol_a;
    bad_mismatch.cert_chain_path = cert_a.cert_path;
    bad_mismatch.private_key_path = cert_b.key_path;
    assert(srv->reload_tls(bad_mismatch).is_err());

    // Active context MUST still be Cert A (serial 101) and fully healthy
    assert(probe_server_cert_serial(k_port, cert_a.cert_path) == 101);
    auto cli = connect_tls_client("rot02_cli", k_port, cert_a.cert_path, env);
    assert(verify_echo(cli, "rollback-preserved-cert-a"));

    assert(cli->stop().is_ok());
    assert(srv->stop().is_ok());
    std::remove(corrupt_path.c_str());
    std::cout << "[PASS] ROT-02: invalid cert/key pre-validation rollback\n";
}

// ---------------------------------------------------------------------------
// ROT-03: Concurrent handshake storm during repeated A <-> B rotations
// ---------------------------------------------------------------------------
void test_rot03_concurrent_storm_during_rotation() {
    constexpr std::uint16_t k_port = 19703;
    auto ca = generate_root_ca("rot03");
    auto cert_a = generate_signed_leaf_cert(ca, 101, "rot03_a");
    auto cert_b = generate_signed_leaf_cert(ca, 202, "rot03_b");
    const std::string& bundle = ca.cert_path;

    execution_env env(execution_env_options{2, 4, 128});

    tls_policy_config pol_a{};
    pol_a.profile = tls_profile::messaging_tls13;
    pol_a.cert_chain_path = cert_a.cert_path;
    pol_a.private_key_path = cert_a.key_path;

    tls_policy_config pol_b{};
    pol_b.profile = tls_profile::messaging_tls13;
    pol_b.cert_chain_path = cert_b.cert_path;
    pol_b.private_key_path = cert_b.key_path;

    auto srv_res = facade::tcp_facade::create_server_secure("rot03_srv", "127.0.0.1", k_port,
                                                            transport_security::tls_strict(pol_a),
                                                            nullptr, nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());
    srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });
    assert(srv->start(k_port).is_ok());

    std::atomic<bool> stop_workers{false};
    std::atomic<int> successes{0};
    std::atomic<int> failures{0};
    std::atomic<bool> saw_a{false};
    std::atomic<bool> saw_b{false};

    std::vector<std::thread> workers;
    for (int t = 0; t < 4; ++t) {
        workers.emplace_back([&]() {
            while (!stop_workers.load(std::memory_order_acquire)) {
                long serial = probe_server_cert_serial(k_port, bundle);
                if (serial == 101) {
                    saw_a.store(true, std::memory_order_relaxed);
                    successes.fetch_add(1, std::memory_order_relaxed);
                } else if (serial == 202) {
                    saw_b.store(true, std::memory_order_relaxed);
                    successes.fetch_add(1, std::memory_order_relaxed);
                } else {
                    failures.fetch_add(1, std::memory_order_relaxed);
                }
            }
        });
    }

    // Perform 10 alternating hot rotations under live concurrent TLS handshakes
    for (int i = 0; i < 10; ++i) {
        std::this_thread::sleep_for(25ms);
        assert(srv->reload_tls((i % 2 == 0) ? pol_b : pol_a).is_ok());
    }

    stop_workers.store(true, std::memory_order_release);
    for (auto& w : workers) {
        w.join();
    }

    assert(failures.load(std::memory_order_relaxed) == 0);
    assert(successes.load(std::memory_order_relaxed) >= 10);
    assert(saw_a.load(std::memory_order_relaxed) && saw_b.load(std::memory_order_relaxed));

    assert(srv->stop().is_ok());
    std::cout << "[PASS] ROT-03: concurrent handshake storm during 10 rotations ("
              << successes.load() << " handshakes, 0 failures)\n";
}

// ---------------------------------------------------------------------------
// ROT-04: Plaintext server rejects reload_tls
// ---------------------------------------------------------------------------
void test_rot04_plaintext_server_rejects_reload() {
    constexpr std::uint16_t k_port = 19704;
    execution_env env(execution_env_options{1, 2, 32});

    auto srv_res = facade::tcp_facade::create_server_secure("rot04_plain", "127.0.0.1", k_port,
                                                            transport_security::plaintext(),
                                                            nullptr, nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());
    assert(srv->start(k_port).is_ok());

    tls_policy_config dummy{};
    auto r = srv->reload_tls(dummy);
    assert(r.is_err() && r.error().code == error_code::operation_not_supported);

    assert(srv->stop().is_ok());
    std::cout << "[PASS] ROT-04: plaintext server rejects reload_tls (operation_not_supported)\n";
}

// ---------------------------------------------------------------------------
// ROT-05: Multi-generation sequential rotation A(101) -> B(202) -> C(303)
// ---------------------------------------------------------------------------
void test_rot05_multi_generation_rotation() {
    constexpr std::uint16_t k_port = 19705;
    auto cert_a = generate_localhost_cert(101, "rot05_a");
    auto cert_b = generate_localhost_cert(202, "rot05_b");
    auto cert_c = generate_localhost_cert(303, "rot05_c");

    execution_env env(execution_env_options{1, 2, 64});

    auto make_pol = [](const temp_cert_files& f) {
        tls_policy_config p{};
        p.profile = tls_profile::messaging_tls13;
        p.cert_chain_path = f.cert_path;
        p.private_key_path = f.key_path;
        return p;
    };

    auto srv_res = facade::tcp_facade::create_server_secure(
        "rot05_srv", "127.0.0.1", k_port, transport_security::tls_strict(make_pol(cert_a)), nullptr,
        nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());
    srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });
    assert(srv->start(k_port).is_ok());

    auto cli_a = connect_tls_client("rot05_cli_a", k_port, cert_a.cert_path, env);
    assert(verify_echo(cli_a, "gen-a-initial"));

    assert(srv->reload_tls(make_pol(cert_b)).is_ok());
    assert(probe_server_cert_serial(k_port, cert_b.cert_path) == 202);
    auto cli_b = connect_tls_client("rot05_cli_b", k_port, cert_b.cert_path, env);
    assert(verify_echo(cli_b, "gen-b-initial"));

    assert(srv->reload_tls(make_pol(cert_c)).is_ok());
    assert(probe_server_cert_serial(k_port, cert_c.cert_path) == 303);
    auto cli_c = connect_tls_client("rot05_cli_c", k_port, cert_c.cert_path, env);
    assert(verify_echo(cli_c, "gen-c-initial"));

    // All three generations' sessions must still be alive and echoing cleanly
    assert(verify_echo(cli_a, "gen-a-still-alive"));
    assert(verify_echo(cli_b, "gen-b-still-alive"));
    assert(verify_echo(cli_c, "gen-c-still-alive"));

    assert(cli_a->stop().is_ok());
    assert(cli_b->stop().is_ok());
    assert(cli_c->stop().is_ok());
    assert(srv->stop().is_ok());
    std::cout << "[PASS] ROT-05: multi-generation A(101) -> B(202) -> C(303) all sessions alive\n";
}

// ROT-06: Reloaded certificate policy persists across server stop() / start() restart
void test_rot06_reload_persists_across_restart() {
    constexpr std::uint16_t k_port = 19706;
    auto cert_a = generate_localhost_cert(101, "rot06_a");
    auto cert_b = generate_localhost_cert(202, "rot06_b");

    execution_env env(execution_env_options{1, 2, 64});

    auto make_pol = [](const temp_cert_files& f) {
        tls_policy_config p{};
        p.profile = tls_profile::messaging_tls13;
        p.cert_chain_path = f.cert_path;
        p.private_key_path = f.key_path;
        return p;
    };

    auto srv_res = facade::tcp_facade::create_server_secure(
        "rot06_srv", "127.0.0.1", k_port, transport_security::tls_strict(make_pol(cert_a)), nullptr,
        nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());
    assert(srv->start(k_port).is_ok());
    assert(probe_server_cert_serial(k_port, cert_a.cert_path) == 101);

    assert(srv->reload_tls(make_pol(cert_b)).is_ok());
    assert(probe_server_cert_serial(k_port, cert_b.cert_path) == 202);

    // Stop and restart: the server must keep serving cert B (202), not revert to A (101)
    assert(srv->stop().is_ok());
    assert(srv->start(k_port).is_ok());
    assert(probe_server_cert_serial(k_port, cert_b.cert_path) == 202);
    assert(srv->stop().is_ok());
    std::cout << "[PASS] ROT-06: reloaded cert B(202) persists across stop/start restart\n";
}

// ROT-07: Concurrent reload_tls calls from multiple threads are serialized safely
void test_rot07_concurrent_reloads_serialized() {
    constexpr std::uint16_t k_port = 19707;
    auto cert_a = generate_localhost_cert(101, "rot07_a");
    auto cert_b = generate_localhost_cert(202, "rot07_b");

    execution_env env(execution_env_options{1, 2, 64});

    auto make_pol = [](const temp_cert_files& f) {
        tls_policy_config p{};
        p.profile = tls_profile::messaging_tls13;
        p.cert_chain_path = f.cert_path;
        p.private_key_path = f.key_path;
        return p;
    };

    const auto pol_a = make_pol(cert_a);
    const auto pol_b = make_pol(cert_b);

    auto srv_res = facade::tcp_facade::create_server_secure(
        "rot07_srv", "127.0.0.1", k_port, transport_security::tls_strict(pol_a), nullptr, nullptr,
        &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());
    assert(srv->start(k_port).is_ok());

    std::atomic<int> failures{0};
    std::vector<std::thread> reloaders;
    for (int t = 0; t < 4; ++t) {
        reloaders.emplace_back([&, t]() {
            for (int i = 0; i < 8; ++i) {
                const auto& pol = ((t + i) % 2 == 0) ? pol_b : pol_a;
                if (srv->reload_tls(pol).is_err()) {
                    failures.fetch_add(1);
                }
            }
        });
    }
    for (auto& th : reloaders) {
        th.join();
    }
    assert(failures.load() == 0);

    // Final reload to B must deterministically serve 202
    assert(srv->reload_tls(pol_b).is_ok());
    assert(probe_server_cert_serial(k_port, cert_b.cert_path) == 202);
    assert(srv->stop().is_ok());
    std::cout << "[PASS] ROT-07: concurrent multi-thread reloads serialized cleanly\n";
}

}  // namespace

int main() {
#if defined(_WIN32)
    WSADATA wsa{};
    assert(::WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
#endif
    test_rot01_zero_downtime_hot_swap();
    test_rot02_invalid_reload_rollback();
    test_rot03_concurrent_storm_during_rotation();
    test_rot04_plaintext_server_rejects_reload();
    test_rot05_multi_generation_rotation();
    test_rot06_reload_persists_across_restart();
    test_rot07_concurrent_reloads_serialized();
    std::cout << "[PASS] All TLS certificate rotation tests passed (7/7)\n";
#if defined(_WIN32)
    ::WSACleanup();
#endif
    return 0;
}
