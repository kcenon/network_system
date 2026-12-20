// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Comprehensive End-to-End Facade Test Suite
// Verifies real OS loopback networking across ALL public facades:
//   1. execution_env blocking worker pool + system_resolver + bounded_resolver + reaper
//   2. tcp_facade (multi-client plaintext echo + clean shutdown)
//   3. tcp_facade TLS 1.3 (real cert/key files, full tls_verified echo + D5
//   secure_messaging_client)
//   4. udp_facade (real datagram server <-> client delivery)
//   5. http_facade (real HTTP/1.1 chunked response decoding over TCP)
//   6. websocket_facade (real RFC 6455 upgrade + bidirectional frames + close)

#include <kcenon/network/grpc/grpc_gzip.h>
#include <kcenon/network/network_system.h>

#if defined(KCENON_NETWORK_HAS_THREAD_SYSTEM)
    #include <kcenon/thread/core/callback_job.h>
    #include <kcenon/thread/core/thread_pool.h>
#endif

#if !defined(KCENON_NETWORK_NO_TLS)
    #include <openssl/evp.h>
    #include <openssl/pem.h>
    #include <openssl/rsa.h>
    #include <openssl/x509.h>
    #include <openssl/x509v3.h>
#endif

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

using namespace kcenon::network;
using namespace std::chrono_literals;

namespace {

template <typename Pred>
bool wait_until(Pred&& pred, std::chrono::milliseconds timeout = 3000ms) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (pred())
            return true;
        std::this_thread::sleep_for(5ms);
    }
    return pred();
}

#if !defined(KCENON_NETWORK_NO_TLS)
struct temp_cert_files {
    std::string cert_path;
    std::string key_path;

    ~temp_cert_files() {
        if (!cert_path.empty())
            std::remove(cert_path.c_str());
        if (!key_path.empty())
            std::remove(key_path.c_str());
    }
};

temp_cert_files generate_self_signed_localhost_cert() {
    EVP_PKEY* pkey = ::EVP_RSA_gen(2048);
    assert(pkey != nullptr);

    X509* x509 = ::X509_new();
    assert(x509 != nullptr);
    ::X509_set_version(x509, 2);
    ::ASN1_INTEGER_set(::X509_get_serialNumber(x509), 42);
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
    files.cert_path = "/tmp/kcenon_e2e_cert_" +
                      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
                      ".pem";
    files.key_path = "/tmp/kcenon_e2e_key_" +
                     std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
                     ".pem";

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
#endif

void test_env_resolver_and_reaper() {
    execution_env env(execution_env_options{1, 2, 64});
    system_resolver sys_res(env.handle());
    bounded_resolver bounded(&sys_res, 8);

    std::atomic<bool> resolved{false};
    std::size_t addr_count = 0;
    auto st = bounded.resolve("127.0.0.1", 8080, [&](result<std::vector<resolved_endpoint>> r) {
        assert(r.is_ok());
        addr_count = r.value().size();
        resolved.store(true, std::memory_order_release);
    });
    assert(st.is_ok());
    assert(wait_until([&]() { return resolved.load(std::memory_order_acquire); }));
    assert(addr_count >= 1);
    assert(bounded.in_flight() == 0);

    std::atomic<bool> reaped{false};
    assert(
        env.handle().defer_reap([&]() { reaped.store(true, std::memory_order_release); }).is_ok());
    assert(wait_until([&]() { return reaped.load(std::memory_order_acquire); }));

    env.shutdown();
    assert(!env.handle().is_open());
    assert(env.handle().post_blocking([]() {}).is_err());
}

void test_tcp_facade_multi_client_echo() {
    execution_env env(execution_env_options{1, 2, 64});

    auto srv_res = facade::tcp_facade::create_server_secure(
        "e2e_tcp_srv", "127.0.0.1", 19101, transport_security::plaintext(), nullptr, nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());

    std::atomic<int> accepted{0};
    srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
        accepted.fetch_add(1, std::memory_order_relaxed);
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });
    assert(srv->start(19101).is_ok());

    constexpr int k_clients = 3;
    std::vector<std::shared_ptr<interfaces::i_protocol_client>> clients;
    std::vector<std::string> echoed(k_clients);
    std::mutex rx_mu;
    std::atomic<int> done_count{0};

    for (int i = 0; i < k_clients; ++i) {
        auto cres = facade::tcp_facade::create_client_secure("e2e_cli_" + std::to_string(i),
                                                             transport_security::plaintext(),
                                                             nullptr, nullptr, &env);
        assert(cres.is_ok());
        auto cli = std::move(cres.value());
        cli->set_receive_callback([&, i](const std::vector<std::uint8_t>& data) {
            std::lock_guard<std::mutex> lk(rx_mu);
            echoed[i].append(reinterpret_cast<const char*>(data.data()), data.size());
            if (echoed[i] == ("hello-tcp-" + std::to_string(i))) {
                done_count.fetch_add(1, std::memory_order_relaxed);
            }
        });
        assert(cli->start("127.0.0.1", 19101).is_ok());
        clients.push_back(std::move(cli));
    }

    assert(wait_until([&]() {
        for (const auto& c : clients) {
            if (!c->is_connected())
                return false;
        }
        return true;
    }));

    for (int i = 0; i < k_clients; ++i) {
        const std::string msg = "hello-tcp-" + std::to_string(i);
        assert(clients[i]->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
    }

    assert(wait_until([&]() { return done_count.load(std::memory_order_relaxed) == k_clients; }));
    assert(accepted.load(std::memory_order_relaxed) == k_clients);

    for (auto& c : clients) {
        assert(c->stop().is_ok());
    }
    assert(srv->stop().is_ok());
}

#if !defined(KCENON_NETWORK_NO_TLS)
void test_tcp_facade_tls13_echo() {
    auto certs = generate_self_signed_localhost_cert();
    execution_env env(execution_env_options{1, 2, 64});

    tls_policy_config srv_pol{};
    srv_pol.profile = tls_profile::messaging_tls13;
    srv_pol.cert_chain_path = certs.cert_path;
    srv_pol.private_key_path = certs.key_path;

    auto srv_res = facade::tcp_facade::create_server_secure("e2e_tls_srv", "127.0.0.1", 19102,
                                                            transport_security::tls_strict(srv_pol),
                                                            nullptr, nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());

    srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });
    assert(srv->start(19102).is_ok());

    tls_policy_config cli_pol{};
    cli_pol.profile = tls_profile::messaging_tls13;
    cli_pol.ca_bundle_path = certs.cert_path;
    cli_pol.server_name = "localhost";

    auto cli_res = facade::tcp_facade::create_client_secure(
        "e2e_tls_cli", transport_security::tls_strict(cli_pol), nullptr, nullptr, &env);
    assert(cli_res.is_ok());
    auto cli = std::move(cli_res.value());

    std::string echoed;
    std::mutex rx_mu;
    std::atomic<bool> got_echo{false};
    cli->set_receive_callback([&](const std::vector<std::uint8_t>& data) {
        std::lock_guard<std::mutex> lk(rx_mu);
        echoed.append(reinterpret_cast<const char*>(data.data()), data.size());
        if (echoed == "tls13-facade-secret-echo") {
            got_echo.store(true, std::memory_order_release);
        }
    });

    assert(cli->start("127.0.0.1", 19102).is_ok());
    assert(wait_until([&]() { return cli->is_connected(); }));

    const std::string payload = "tls13-facade-secret-echo";
    assert(cli->send(std::vector<std::uint8_t>(payload.begin(), payload.end())).is_ok());
    assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));

    assert(cli->stop().is_ok());
    assert(srv->stop().is_ok());
}
#endif

void test_udp_facade_e2e() {
    execution_env env(execution_env_options{1, 2, 64});

    facade::udp_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 19103;
    scfg.server_id = "e2e_udp_srv";
    auto srv_res = facade::udp_facade::create_server(scfg, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());

    std::string rx_msg;
    std::mutex rx_mu;
    std::atomic<bool> got_dgram{false};
    srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback([&, sess](const std::vector<std::uint8_t>& data) {
            std::string s(data.begin(), data.end());
            {
                std::lock_guard<std::mutex> lk(rx_mu);
                rx_msg = s;
                if (rx_msg == "udp-facade-e2e-payload") {
                    got_dgram.store(true, std::memory_order_release);
                }
            }
            const std::string reply = "reply:" + s;
            (void)sess->send(std::vector<std::uint8_t>(reply.begin(), reply.end()));
        });
    });
    srv->set_receive_callback(
        [&](const std::string& peer_id, const std::vector<std::uint8_t>& data) {
            assert(!peer_id.empty());
            std::lock_guard<std::mutex> lk(rx_mu);
            rx_msg.assign(data.begin(), data.end());
            if (rx_msg == "udp-facade-e2e-payload") {
                got_dgram.store(true, std::memory_order_release);
            }
        });
    assert(srv->start(19103).is_ok());
    assert(srv->bound_port() == 19103);

    facade::udp_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = 19103;
    auto cli_res = facade::udp_facade::create_client(ccfg, &env);
    assert(cli_res.is_ok());
    auto cli = std::move(cli_res.value());

    std::string cli_reply;
    std::atomic<bool> got_reply{false};
    cli->set_receive_callback([&](const std::vector<std::uint8_t>& data) {
        std::lock_guard<std::mutex> lk(rx_mu);
        cli_reply.assign(data.begin(), data.end());
        if (cli_reply == "reply:udp-facade-e2e-payload") {
            got_reply.store(true, std::memory_order_release);
        }
    });
    assert(cli->start("127.0.0.1", 19103).is_ok());

    const std::string msg = "udp-facade-e2e-payload";
    assert(cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
    assert(wait_until([&]() { return got_dgram.load(std::memory_order_acquire); }));
    assert(wait_until([&]() { return got_reply.load(std::memory_order_acquire); }));

    assert(cli->stop().is_ok());
    assert(srv->stop().is_ok());
}

void test_http_facade_chunked_e2e() {
    execution_env env(execution_env_options{1, 2, 64});

    // Mock HTTP/1.1 server built directly on tcp_facade
    auto srv_res = facade::tcp_facade::create_server_secure("e2e_http_srv", "127.0.0.1", 19104,
                                                            transport_security::plaintext(),
                                                            nullptr, nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());

    srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
        auto acc = std::make_shared<std::string>();
        auto replied = std::make_shared<bool>(false);
        sess->set_receive_callback([sess, acc, replied](const std::vector<std::uint8_t>& data) {
            acc->append(reinterpret_cast<const char*>(data.data()), data.size());
            if (!*replied && acc->find("\r\n\r\n") != std::string::npos) {
                *replied = true;
                const std::string resp =
                    "HTTP/1.1 200 OK\r\n"
                    "Transfer-Encoding: chunked\r\n"
                    "Content-Type: text/plain\r\n\r\n"
                    "6\r\nkcenon\r\n"
                    "c\r\n-v2-http-e2e\r\n"
                    "0\r\n\r\n";
                (void)sess->send(std::vector<std::uint8_t>(resp.begin(), resp.end()));
            }
        });
    });
    assert(srv->start(19104).is_ok());

    facade::http_facade::client_config hcfg{};
    hcfg.host = "127.0.0.1";
    hcfg.port = 19104;
    auto cli_res = facade::http_facade::create_client(hcfg, &env);
    assert(cli_res.is_ok());
    auto cli = std::move(cli_res.value());

    std::string body;
    std::mutex rx_mu;
    std::atomic<bool> got_body{false};
    cli->set_receive_callback([&](const std::vector<std::uint8_t>& data) {
        std::lock_guard<std::mutex> lk(rx_mu);
        body.assign(data.begin(), data.end());
        got_body.store(true, std::memory_order_release);
    });

    assert(cli->start("127.0.0.1", 19104).is_ok());
    assert(wait_until([&]() { return cli->is_connected(); }));

    const std::string req = "GET /e2e HTTP/1.1\r\nHost: localhost\r\n\r\n";
    assert(cli->send(std::vector<std::uint8_t>(req.begin(), req.end())).is_ok());
    assert(wait_until([&]() { return got_body.load(std::memory_order_acquire); }));
    assert(body == "kcenon-v2-http-e2e");

    assert(cli->stop().is_ok());
    assert(srv->stop().is_ok());
}

void test_websocket_facade_e2e() {
    execution_env env(execution_env_options{1, 2, 64});

    facade::websocket_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 19105;
    scfg.path = "/ws-e2e";
    auto srv_res = facade::websocket_facade::create_server(scfg, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());

    srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });
    assert(srv->start(19105).is_ok());

    facade::websocket_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = 19105;
    ccfg.target = "/ws-e2e";
    auto cli_res = facade::websocket_facade::create_client(ccfg, &env);
    assert(cli_res.is_ok());
    auto cli = std::move(cli_res.value());

    std::string echoed;
    std::mutex rx_mu;
    std::atomic<bool> got_echo{false};
    cli->set_receive_callback([&](const std::vector<std::uint8_t>& data) {
        std::lock_guard<std::mutex> lk(rx_mu);
        echoed.assign(data.begin(), data.end());
        if (echoed == "ws-facade-bidirectional-ok") {
            got_echo.store(true, std::memory_order_release);
        }
    });

    assert(cli->start("127.0.0.1", 19105).is_ok());
    assert(wait_until([&]() { return cli->is_connected(); }));

    const std::string msg = "ws-facade-bidirectional-ok";
    assert(cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
    assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));

    assert(cli->stop().is_ok());
    assert(srv->stop().is_ok());
}

#if !defined(KCENON_NETWORK_NO_TLS)
void test_https_and_wss_tls13_e2e() {
    auto certs = generate_self_signed_localhost_cert();
    execution_env env(execution_env_options{1, 2, 64});

    // 1. HTTPS (HTTP/1.1 over TLS 1.3)
    {
        tls_policy_config srv_pol{};
        srv_pol.profile = tls_profile::messaging_tls13;
        srv_pol.cert_chain_path = certs.cert_path;
        srv_pol.private_key_path = certs.key_path;

        auto srv = facade::tcp_facade::create_server_secure("e2e_https_srv", "127.0.0.1", 19106,
                                                            transport_security::tls_strict(srv_pol),
                                                            nullptr, nullptr, &env)
                       .value();
        srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            auto acc = std::make_shared<std::string>();
            auto replied = std::make_shared<bool>(false);
            sess->set_receive_callback([sess, acc, replied](const std::vector<std::uint8_t>& data) {
                acc->append(reinterpret_cast<const char*>(data.data()), data.size());
                if (!*replied && acc->find("\r\n\r\n") != std::string::npos) {
                    *replied = true;
                    const std::string resp =
                        "HTTP/1.1 200 OK\r\n"
                        "Content-Length: 17\r\n\r\n"
                        "https-tls13-ok-v2";
                    (void)sess->send(std::vector<std::uint8_t>(resp.begin(), resp.end()));
                }
            });
        });
        assert(srv->start(19106).is_ok());
        assert(srv->bound_port() == 19106);

        tls_policy_config cli_pol{};
        cli_pol.profile = tls_profile::messaging_tls13;
        cli_pol.ca_bundle_path = certs.cert_path;
        cli_pol.server_name = "localhost";

        facade::http_facade::client_config hcfg{};
        hcfg.host = "127.0.0.1";
        hcfg.port = 19106;
        hcfg.use_tls = true;
        hcfg.explicit_security = true;
        hcfg.transport_sec = transport_security::tls_strict(cli_pol);
        auto hcli = facade::http_facade::create_client(hcfg, &env).value();

        std::string body;
        std::mutex mu;
        std::atomic<bool> got_body{false};
        hcli->set_receive_callback([&](const std::vector<std::uint8_t>& data) {
            std::lock_guard<std::mutex> lk(mu);
            body.assign(data.begin(), data.end());
            got_body.store(true, std::memory_order_release);
        });
        assert(hcli->start("127.0.0.1", 19106).is_ok());
        assert(wait_until([&]() { return hcli->is_connected(); }));

        const std::string req = "GET /secure HTTP/1.1\r\nHost: localhost\r\n\r\n";
        assert(hcli->send(std::vector<std::uint8_t>(req.begin(), req.end())).is_ok());
        assert(wait_until([&]() { return got_body.load(std::memory_order_acquire); }));
        assert(body == "https-tls13-ok-v2");

        assert(hcli->stop().is_ok());
        assert(srv->stop().is_ok());
        assert(srv->try_wait_for_stop(1000ms));
    }

    // 2. WSS (WebSocket over TLS 1.3)
    {
        tls_policy_config srv_pol{};
        srv_pol.profile = tls_profile::messaging_tls13;
        srv_pol.cert_chain_path = certs.cert_path;
        srv_pol.private_key_path = certs.key_path;

        facade::websocket_facade::server_config scfg{};
        scfg.bind_address = "127.0.0.1";
        scfg.port = 19107;
        scfg.path = "/wss-e2e";
        scfg.use_tls = true;
        scfg.explicit_security = true;
        scfg.transport_sec = transport_security::tls_strict(srv_pol);
        auto wsrv = facade::websocket_facade::create_server(scfg, &env).value();
        wsrv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
        });
        assert(wsrv->start(19107).is_ok());
        assert(wsrv->bound_port() == 19107);

        tls_policy_config cli_pol{};
        cli_pol.profile = tls_profile::messaging_tls13;
        cli_pol.ca_bundle_path = certs.cert_path;
        cli_pol.server_name = "localhost";

        facade::websocket_facade::client_config ccfg{};
        ccfg.host = "127.0.0.1";
        ccfg.port = 19107;
        ccfg.target = "/wss-e2e";
        ccfg.use_tls = true;
        ccfg.explicit_security = true;
        ccfg.transport_sec = transport_security::tls_strict(cli_pol);
        auto wcli = facade::websocket_facade::create_client(ccfg, &env).value();

        std::string echoed;
        std::mutex mu;
        std::atomic<bool> got_echo{false};
        wcli->set_receive_callback([&](const std::vector<std::uint8_t>& data) {
            std::lock_guard<std::mutex> lk(mu);
            echoed.assign(data.begin(), data.end());
            if (echoed == "wss-tls13-encrypted-frame") {
                got_echo.store(true, std::memory_order_release);
            }
        });
        assert(wcli->start("127.0.0.1", 19107).is_ok());
        assert(wait_until([&]() { return wcli->is_connected(); }));

        const std::string msg = "wss-tls13-encrypted-frame";
        assert(wcli->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
        assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));

        assert(wcli->stop().is_ok());
        assert(wsrv->stop().is_ok());
    }
}
#endif

void test_large_stream_and_d5_adapters() {
    execution_env env(execution_env_options{1, 2, 64});

    // 1. 256 KiB multi-chunk streaming echo over TCP
    {
        auto srv = facade::tcp_facade::create_server_secure("e2e_stream_srv", "127.0.0.1", 19108,
                                                            transport_security::plaintext(),
                                                            nullptr, nullptr, &env)
                       .value();
        srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
        });
        assert(srv->start(19108).is_ok());

        auto cli = facade::tcp_facade::create_client_secure(
                       "e2e_stream_cli", transport_security::plaintext(), nullptr, nullptr, &env)
                       .value();
        constexpr std::size_t k_total = 256 * 1024;
        std::vector<std::uint8_t> expected(k_total);
        for (std::size_t i = 0; i < k_total; ++i) {
            expected[i] = static_cast<std::uint8_t>((i * 31 + 7) & 0xFF);
        }

        std::vector<std::uint8_t> received;
        received.reserve(k_total);
        std::mutex mu;
        std::atomic<std::size_t> rx_count{0};
        cli->set_receive_callback([&](const std::vector<std::uint8_t>& chunk) {
            std::lock_guard<std::mutex> lk(mu);
            received.insert(received.end(), chunk.begin(), chunk.end());
            rx_count.store(received.size(), std::memory_order_release);
        });

        assert(cli->start("127.0.0.1", 19108).is_ok());
        assert(wait_until([&]() { return cli->is_connected(); }));
        assert(cli->send(expected).is_ok());
        assert(wait_until([&]() { return rx_count.load(std::memory_order_acquire) == k_total; },
                          5000ms));
        assert(received == expected);

        assert(cli->stop().is_ok());
        assert(srv->stop().is_ok());
    }

    // 2. D5 legacy concrete adapters: messaging_udp_server/client & http_client
#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
    {
        core::messaging_udp_server usrv("d5_udp_srv", "127.0.0.1", &env);
        usrv.set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
        });
        assert(usrv.start_server(19109).is_ok());
        assert(usrv.bound_port() == 19109);

        core::messaging_udp_client ucli("d5_udp_cli", &env);
        std::atomic<bool> got_echo{false};
        ucli.set_receive_callback([&](const std::vector<std::uint8_t>& data) {
            if (std::string(data.begin(), data.end()) == "d5-udp-ok") {
                got_echo.store(true, std::memory_order_release);
            }
        });
        assert(ucli.start_client("127.0.0.1", 19109).is_ok());
        const std::string p = "d5-udp-ok";
        assert(ucli.send_packet(std::vector<std::uint8_t>(p.begin(), p.end())).is_ok());
        assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));
        assert(ucli.stop_client().is_ok());
        assert(usrv.stop_server().is_ok());
    }
    {
        auto srv = facade::tcp_facade::create_server_secure("d5_http_srv", "127.0.0.1", 19110,
                                                            transport_security::plaintext(),
                                                            nullptr, nullptr, &env)
                       .value();
        srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            auto acc = std::make_shared<std::string>();
            auto replied = std::make_shared<bool>(false);
            sess->set_receive_callback([sess, acc, replied](const std::vector<std::uint8_t>& data) {
                acc->append(reinterpret_cast<const char*>(data.data()), data.size());
                if (!*replied && acc->find("\r\n\r\n") != std::string::npos) {
                    *replied = true;
                    const std::string resp =
                        "HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\nd5-http-ok";
                    (void)sess->send(std::vector<std::uint8_t>(resp.begin(), resp.end()));
                }
            });
        });
        assert(srv->start(19110).is_ok());

        core::http_client hcli(false, &env);
        std::string body;
        std::mutex mu;
        std::atomic<bool> done{false};
        hcli.set_receive_callback([&](const std::vector<std::uint8_t>& data) {
            std::lock_guard<std::mutex> lk(mu);
            body.assign(data.begin(), data.end());
            done.store(true, std::memory_order_release);
        });
        assert(hcli.connect("127.0.0.1", 19110).is_ok());
        assert(wait_until([&]() { return hcli.is_connected(); }));
        assert(hcli.get("/status").is_ok());
        assert(wait_until([&]() { return done.load(std::memory_order_acquire); }));
        assert(body == "d5-http-ok");
        assert(hcli.stop().is_ok());
        assert(srv->stop().is_ok());
    }
#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif
}

#if !defined(KCENON_NETWORK_NO_TLS)
void test_tls_hostname_verification_and_mtls() {
    auto certs = generate_self_signed_localhost_cert();
    execution_env env(execution_env_options{1, 2, 64});

    // 1. Server with standard TLS 1.3; test IP SAN match AND hostname mismatch rejection (R2-C79 /
    // REQ-TLS-15)
    {
        tls_policy_config srv_pol{};
        srv_pol.profile = tls_profile::messaging_tls13;
        srv_pol.cert_chain_path = certs.cert_path;
        srv_pol.private_key_path = certs.key_path;

        auto srv = facade::tcp_facade::create_server_secure("e2e_host_srv", "127.0.0.1", 0,
                                                            transport_security::tls_strict(srv_pol),
                                                            nullptr, nullptr, &env)
                       .value();
        srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
        });
        assert(srv->start(0).is_ok());
        const std::uint16_t port = srv->bound_port();
        assert(port != 0);

        // 1a. Mismatched server_name MUST fail handshake even when CA trusts the cert
        {
            tls_policy_config bad_pol{};
            bad_pol.profile = tls_profile::messaging_tls13;
            bad_pol.ca_bundle_path = certs.cert_path;
            bad_pol.server_name = "wrong.example.com";

            auto cli = facade::tcp_facade::create_client_secure(
                           "e2e_bad_host_cli", transport_security::tls_strict(bad_pol), nullptr,
                           nullptr, &env)
                           .value();
            std::atomic<bool> connected{false};
            std::atomic<bool> failed{false};
            cli->set_connected_callback(
                [&]() { connected.store(true, std::memory_order_release); });
            cli->set_error_callback(
                [&](const error_info&) { failed.store(true, std::memory_order_release); });
            cli->set_disconnected_callback(
                [&]() { failed.store(true, std::memory_order_release); });

            assert(cli->start("127.0.0.1", port).is_ok());
            assert(wait_until([&]() { return failed.load(std::memory_order_acquire); }));
            assert(!connected.load(std::memory_order_acquire));
            assert(cli->stop().is_ok());
        }

        // 1b. Matching IP literal ("127.0.0.1" in IP SAN) MUST succeed
        {
            tls_policy_config ip_pol{};
            ip_pol.profile = tls_profile::messaging_tls13;
            ip_pol.ca_bundle_path = certs.cert_path;
            ip_pol.server_name = "127.0.0.1";

            auto cli = facade::tcp_facade::create_client_secure(
                           "e2e_ip_san_cli", transport_security::tls_strict(ip_pol), nullptr,
                           nullptr, &env)
                           .value();
            std::atomic<bool> got_echo{false};
            cli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
                if (std::string(d.begin(), d.end()) == "ip-san-ok") {
                    got_echo.store(true, std::memory_order_release);
                }
            });
            assert(cli->start("127.0.0.1", port).is_ok());
            assert(wait_until([&]() { return cli->is_connected(); }));
            const std::string msg = "ip-san-ok";
            assert(cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
            assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));
            assert(cli->stop().is_ok());
        }

        assert(srv->stop().is_ok());
    }

    // 2. Mutual TLS (mTLS): server requires client cert verified by ca_bundle_path
    {
        tls_policy_config mtls_srv_pol{};
        mtls_srv_pol.profile = tls_profile::messaging_tls13;
        mtls_srv_pol.cert_chain_path = certs.cert_path;
        mtls_srv_pol.private_key_path = certs.key_path;
        mtls_srv_pol.ca_bundle_path = certs.cert_path;

        auto srv = facade::tcp_facade::create_server_secure(
                       "e2e_mtls_srv", "127.0.0.1", 0, transport_security::tls_strict(mtls_srv_pol),
                       nullptr, nullptr, &env)
                       .value();
        srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
        });
        assert(srv->start(0).is_ok());
        const std::uint16_t port = srv->bound_port();
        assert(port != 0);

        // 2a. Client WITHOUT client cert -> server rejects
        {
            tls_policy_config no_cert_pol{};
            no_cert_pol.profile = tls_profile::messaging_tls13;
            no_cert_pol.ca_bundle_path = certs.cert_path;
            no_cert_pol.server_name = "localhost";

            auto cli = facade::tcp_facade::create_client_secure(
                           "e2e_mtls_nocert_cli", transport_security::tls_strict(no_cert_pol),
                           nullptr, nullptr, &env)
                           .value();
            std::atomic<bool> failed{false};
            cli->set_error_callback(
                [&](const error_info&) { failed.store(true, std::memory_order_release); });
            cli->set_disconnected_callback(
                [&]() { failed.store(true, std::memory_order_release); });
            assert(cli->start("127.0.0.1", port).is_ok());
            assert(wait_until([&]() { return failed.load(std::memory_order_acquire); }));
            assert(cli->stop().is_ok());
        }

        // 2b. Client WITH valid client cert+key -> mTLS handshake succeeds and echoes
        {
            tls_policy_config mtls_cli_pol{};
            mtls_cli_pol.profile = tls_profile::messaging_tls13;
            mtls_cli_pol.ca_bundle_path = certs.cert_path;
            mtls_cli_pol.cert_chain_path = certs.cert_path;
            mtls_cli_pol.private_key_path = certs.key_path;
            mtls_cli_pol.server_name = "localhost";

            auto cli = facade::tcp_facade::create_client_secure(
                           "e2e_mtls_ok_cli", transport_security::tls_strict(mtls_cli_pol), nullptr,
                           nullptr, &env)
                           .value();
            std::atomic<bool> got_echo{false};
            cli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
                if (std::string(d.begin(), d.end()) == "mtls-verified-ok") {
                    got_echo.store(true, std::memory_order_release);
                }
            });
            assert(cli->start("127.0.0.1", port).is_ok());
            assert(wait_until([&]() { return cli->is_connected(); }));
            const std::string msg = "mtls-verified-ok";
            assert(cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
            assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));
            assert(cli->stop().is_ok());
        }

        assert(srv->stop().is_ok());
    }

    // 3. SC-74 metrics counter on WSS client with explicit insecure_no_verification
    {
        runtime_metrics metrics{};
        tls_policy_config srv_pol{};
        srv_pol.profile = tls_profile::messaging_tls13;
        srv_pol.cert_chain_path = certs.cert_path;
        srv_pol.private_key_path = certs.key_path;

        facade::websocket_facade::server_config scfg{};
        scfg.bind_address = "127.0.0.1";
        scfg.port = 0;
        scfg.use_tls = true;
        scfg.explicit_security = true;
        scfg.transport_sec = transport_security::tls_strict(srv_pol);
        auto wsrv = facade::websocket_facade::create_server(scfg, &env, &metrics).value();
        assert(wsrv->start(0).is_ok());
        const std::uint16_t port = wsrv->bound_port();
        assert(port != 0);

        facade::websocket_facade::client_config ccfg{};
        ccfg.use_tls = true;
        ccfg.explicit_security = true;
        ccfg.transport_sec = transport_security::insecure_no_verification();
        auto wcli = facade::websocket_facade::create_client(ccfg, &env, &metrics).value();
        assert(wcli->start("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return wcli->is_connected(); }));
        assert(metrics.insecure_no_verification_used.load(std::memory_order_relaxed) >= 1);
        assert(wcli->stop().is_ok());
        assert(wsrv->stop().is_ok());
    }
}
#endif

void test_ipv6_and_dns_localhost_e2e() {
    execution_env env(execution_env_options{1, 2, 64});

    // 1. DNS "localhost" TCP echo (bind "localhost" so getaddrinfo matches client's primary family)
    {
        auto srv = facade::tcp_facade::create_server_secure("e2e_dns_tcp_srv", "localhost", 0,
                                                            transport_security::plaintext(),
                                                            nullptr, nullptr, &env)
                       .value();
        srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
        });
        assert(srv->start(0).is_ok());
        const std::uint16_t port = srv->bound_port();
        assert(port != 0);

        auto cli = facade::tcp_facade::create_client_secure(
                       "e2e_dns_tcp_cli", transport_security::plaintext(), nullptr, nullptr, &env)
                       .value();
        std::atomic<bool> got_echo{false};
        cli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
            if (std::string(d.begin(), d.end()) == "dns-localhost-ok") {
                got_echo.store(true, std::memory_order_release);
            }
        });
        assert(cli->start("localhost", port).is_ok());
        assert(wait_until([&]() { return cli->is_connected(); }));
        const std::string msg = "dns-localhost-ok";
        assert(cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
        assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));
        assert(cli->stop().is_ok());
        assert(srv->stop().is_ok());
    }

    // 2. IPv6 loopback ("::1") TCP & UDP echo (best-effort skip if ::1 unavailable in sandbox)
    {
        auto srv6 =
            facade::tcp_facade::create_server_secure(
                "e2e_v6_tcp_srv", "::1", 0, transport_security::plaintext(), nullptr, nullptr, &env)
                .value();
        srv6->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
        });
        if (srv6->start(0).is_ok()) {
            const std::uint16_t port = srv6->bound_port();
            assert(port != 0);
            auto cli6 =
                facade::tcp_facade::create_client_secure(
                    "e2e_v6_tcp_cli", transport_security::plaintext(), nullptr, nullptr, &env)
                    .value();
            std::atomic<bool> got_echo{false};
            cli6->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
                if (std::string(d.begin(), d.end()) == "ipv6-tcp-ok") {
                    got_echo.store(true, std::memory_order_release);
                }
            });
            assert(cli6->start("::1", port).is_ok());
            assert(wait_until([&]() { return cli6->is_connected(); }));
            const std::string msg = "ipv6-tcp-ok";
            assert(cli6->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
            assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));
            assert(cli6->stop().is_ok());
            assert(srv6->stop().is_ok());
        }
    }
    {
        facade::udp_facade::server_config ucfg{};
        ucfg.bind_address = "::1";
        ucfg.port = 0;
        auto usrv6 = facade::udp_facade::create_server(ucfg, &env).value();
        usrv6->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
        });
        if (usrv6->start(0).is_ok()) {
            const std::uint16_t port = usrv6->bound_port();
            assert(port != 0);
            facade::udp_facade::client_config ccfg{};
            auto ucli6 = facade::udp_facade::create_client(ccfg, &env).value();
            std::atomic<bool> got_echo{false};
            ucli6->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
                if (std::string(d.begin(), d.end()) == "ipv6-udp-ok") {
                    got_echo.store(true, std::memory_order_release);
                }
            });
            assert(ucli6->start("::1", port).is_ok());
            const std::string msg = "ipv6-udp-ok";
            assert(ucli6->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
            assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));
            assert(ucli6->stop().is_ok());
            assert(usrv6->stop().is_ok());
        }
    }
}

void test_external_executor_and_d5_ws_adapters() {
    // 1. Custom external executor injection into execution_env (thread_system-style submit_fn)
    std::atomic<int> submitted_tasks{0};
    std::mutex pool_mu;
    std::vector<std::thread> pool_threads;
    {
        execution_env_options ext_opts{};
        ext_opts.external_submit = [&](std::function<void()> fn) {
            submitted_tasks.fetch_add(1, std::memory_order_relaxed);
            std::lock_guard<std::mutex> lk(pool_mu);
            pool_threads.emplace_back(std::move(fn));
        };
        execution_env custom_env(std::move(ext_opts));

        auto srv = facade::tcp_facade::create_server_secure("ext_exec_srv", "127.0.0.1", 0,
                                                            transport_security::plaintext(),
                                                            nullptr, nullptr, &custom_env)
                       .value();
        srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
        });
        assert(srv->start(0).is_ok());
        const std::uint16_t port = srv->bound_port();
        assert(port != 0);

        auto cli =
            facade::tcp_facade::create_client_secure(
                "ext_exec_cli", transport_security::plaintext(), nullptr, nullptr, &custom_env)
                .value();
        std::atomic<bool> got_echo{false};
        cli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
            if (std::string(d.begin(), d.end()) == "ext-executor-ok") {
                got_echo.store(true, std::memory_order_release);
            }
        });
        assert(cli->start("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return cli->is_connected(); }));
        const std::string msg = "ext-executor-ok";
        assert(cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
        assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));
        assert(cli->stop().is_ok());
        assert(srv->stop().is_ok());
        assert(submitted_tasks.load(std::memory_order_relaxed) >= 2);
        custom_env.shutdown();
    }
    for (auto& t : pool_threads) {
        if (t.joinable())
            t.join();
    }

#if defined(KCENON_NETWORK_HAS_THREAD_SYSTEM)
    // 1b. Real thread_system::thread_pool injection via make_callable_job() into execution_env
    {
        auto pool = std::make_shared<kcenon::thread::thread_pool>("net_facade_e2e_pool");
        std::vector<std::unique_ptr<kcenon::thread::thread_worker>> workers;
        for (int i = 0; i < 2; ++i) {
            workers.push_back(std::make_unique<kcenon::thread::thread_worker>());
        }
        assert(pool->enqueue_batch(std::move(workers)).is_ok());
        assert(pool->start().is_ok());

        std::atomic<int> tp_submitted{0};
        execution_env_options tp_opts{};
        tp_opts.external_submit = [pool, &tp_submitted](std::function<void()> fn) {
            tp_submitted.fetch_add(1, std::memory_order_relaxed);
            auto job = kcenon::thread::make_callable_job(
                [fn = std::move(fn)]() mutable -> kcenon::common::VoidResult {
                    if (fn) {
                        fn();
                    }
                    return kcenon::common::ok();
                },
                "network_loop");
            assert(pool->enqueue(std::move(job)).is_ok());
        };

        {
            execution_env tp_env(std::move(tp_opts));
            auto srv = facade::tcp_facade::create_server_secure("tp_exec_srv", "127.0.0.1", 0,
                                                                transport_security::plaintext(),
                                                                nullptr, nullptr, &tp_env)
                           .value();
            srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
                sess->set_receive_callback(
                    [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
            });
            assert(srv->start(0).is_ok());
            const std::uint16_t port = srv->bound_port();
            assert(port != 0);

            auto cli =
                facade::tcp_facade::create_client_secure(
                    "tp_exec_cli", transport_security::plaintext(), nullptr, nullptr, &tp_env)
                    .value();
            std::atomic<bool> got_echo{false};
            cli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
                if (std::string(d.begin(), d.end()) == "thread-pool-ok") {
                    got_echo.store(true, std::memory_order_release);
                }
            });
            assert(cli->start("127.0.0.1", port).is_ok());
            assert(wait_until([&]() { return cli->is_connected(); }));
            const std::string msg = "thread-pool-ok";
            assert(cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
            assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));
            assert(cli->stop().is_ok());
            assert(srv->stop().is_ok());
            assert(tp_submitted.load(std::memory_order_relaxed) >= 2);
            tp_env.shutdown();
        }
        assert(pool->stop(false).is_ok());
    }
#endif

    // 2. D5 messaging_ws_server & messaging_ws_client + bound_port + try_wait_for_stop
    execution_env env(execution_env_options{1, 2, 64});
#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
    {
        core::messaging_ws_server wsrv("127.0.0.1", false, &env);
        wsrv.set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
        });
        assert(wsrv.start_server(0).is_ok());
        const std::uint16_t port = wsrv.bound_port();
        assert(port != 0);

        core::messaging_ws_client wcli("/d5-ws", false, &env);
        std::atomic<bool> got_echo{false};
        wcli.set_receive_callback([&](const std::vector<std::uint8_t>& d) {
            if (std::string(d.begin(), d.end()) == "d5-ws-ok") {
                got_echo.store(true, std::memory_order_release);
            }
        });
        assert(wcli.start_client("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return wcli.is_connected(); }));
        const std::string msg = "d5-ws-ok";
        assert(wcli.send_packet(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
        assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));
        assert(wcli.stop_client().is_ok());
        assert(wcli.try_wait_for_stop(2000ms));
        assert(wsrv.stop_server().is_ok());
        assert(wsrv.try_wait_for_stop(2000ms));
    }
#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif
}

void test_observability_and_shutdown_parity() {
    execution_env env(execution_env_options{1, 2, 64});

    // 1. UDP server + client metrics & try_wait_for_stop & D5 disconnection callback
    {
        runtime_metrics srv_metrics{};
        runtime_metrics cli_metrics{};
        std::atomic<bool> disc_fired{false};

#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
        core::messaging_udp_server usrv("obs_udp_srv", "127.0.0.1", &env, &srv_metrics);
        usrv.set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
        });
        usrv.set_disconnection_callback(
            [&](const std::string&) { disc_fired.store(true, std::memory_order_release); });
        assert(usrv.start_server(0).is_ok());
        const std::uint16_t port = usrv.bound_port();
        assert(port != 0);

        core::messaging_udp_client ucli("obs_udp_cli", &env, &cli_metrics);
        std::atomic<bool> got_echo{false};
        ucli.set_receive_callback([&](const std::vector<std::uint8_t>& d) {
            if (std::string(d.begin(), d.end()) == "udp-metrics-ok") {
                got_echo.store(true, std::memory_order_release);
            }
        });
        assert(ucli.start_client("127.0.0.1", port).is_ok());
        const std::string msg = "udp-metrics-ok";
        assert(ucli.send_packet(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
        assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));

        assert(ucli.stop_client().is_ok());
        assert(ucli.try_wait_for_stop(2000ms));
        assert(usrv.stop_server().is_ok());
        assert(usrv.try_wait_for_stop(2000ms));
#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif

        // ADR-043 section 6: explicit stop() suppresses disconnect notifications
        assert(!disc_fired.load(std::memory_order_acquire));
        assert(srv_metrics.connections_accepted.load(std::memory_order_relaxed) >= 1);
        assert(srv_metrics.connections_closed.load(std::memory_order_relaxed) >= 1);
        assert(srv_metrics.bytes_received.load(std::memory_order_relaxed) >= msg.size());
        assert(srv_metrics.bytes_sent.load(std::memory_order_relaxed) >= msg.size());
        assert(cli_metrics.bytes_sent.load(std::memory_order_relaxed) >= msg.size());
        assert(cli_metrics.bytes_received.load(std::memory_order_relaxed) >= msg.size());
        assert(cli_metrics.connections_closed.load(std::memory_order_relaxed) >= 1);
    }

    // 2. Plaintext WebSocket server + client metrics & try_wait_for_stop
    {
        runtime_metrics srv_metrics{};
        runtime_metrics cli_metrics{};

        facade::websocket_facade::server_config scfg{};
        scfg.bind_address = "127.0.0.1";
        scfg.port = 0;
        scfg.path = "/metrics";
        auto wsrv = facade::websocket_facade::create_server(scfg, &env, &srv_metrics).value();
        wsrv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
        });
        assert(wsrv->start(0).is_ok());
        const std::uint16_t port = wsrv->bound_port();
        assert(port != 0);

        facade::websocket_facade::client_config ccfg{};
        ccfg.target = "/metrics";
        auto wcli = facade::websocket_facade::create_client(ccfg, &env, &cli_metrics).value();
        std::atomic<bool> got_echo{false};
        wcli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
            if (std::string(d.begin(), d.end()) == "ws-metrics-ok") {
                got_echo.store(true, std::memory_order_release);
            }
        });
        assert(wcli->start("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return wcli->is_connected(); }));
        const std::string msg = "ws-metrics-ok";
        assert(wcli->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
        assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));
        assert(wcli->stop().is_ok());
        assert(wcli->try_wait_for_stop(2000ms));
        assert(wsrv->stop().is_ok());
        assert(wsrv->try_wait_for_stop(2000ms));

        assert(srv_metrics.connections_accepted.load(std::memory_order_relaxed) >= 1);
        assert(srv_metrics.bytes_received.load(std::memory_order_relaxed) >= msg.size());
        assert(srv_metrics.bytes_sent.load(std::memory_order_relaxed) >= msg.size());
        assert(cli_metrics.bytes_sent.load(std::memory_order_relaxed) >= msg.size());
        assert(cli_metrics.bytes_received.load(std::memory_order_relaxed) >= msg.size());
    }

    // 3. Plaintext HTTP client metrics & try_wait_for_stop
    {
        auto srv = facade::tcp_facade::create_server_secure("obs_http_srv", "127.0.0.1", 0,
                                                            transport_security::plaintext(),
                                                            nullptr, nullptr, &env)
                       .value();
        srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback([sess](const std::vector<std::uint8_t>&) {
                const std::string resp =
                    "HTTP/1.1 200 OK\r\nContent-Length: 7\r\nConnection: close\r\n\r\nmetrics";
                (void)sess->send(std::vector<std::uint8_t>(resp.begin(), resp.end()));
            });
        });
        assert(srv->start(0).is_ok());
        const std::uint16_t port = srv->bound_port();
        assert(port != 0);

        runtime_metrics http_metrics{};
        facade::http_facade::client_config hcfg{};
        auto hcli = facade::http_facade::create_client(hcfg, &env, &http_metrics).value();
        std::atomic<bool> got_body{false};
        hcli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
            if (std::string(d.begin(), d.end()) == "metrics") {
                got_body.store(true, std::memory_order_release);
            }
        });
        assert(hcli->start("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return hcli->is_connected(); }));
        const std::string req = "GET /m HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n";
        assert(hcli->send(std::vector<std::uint8_t>(req.begin(), req.end())).is_ok());
        assert(wait_until([&]() { return got_body.load(std::memory_order_acquire); }));
        assert(hcli->stop().is_ok());
        assert(hcli->try_wait_for_stop(2000ms));
        assert(srv->stop().is_ok());
        assert(srv->try_wait_for_stop(2000ms));

        assert(http_metrics.bytes_sent.load(std::memory_order_relaxed) >= req.size());
        assert(http_metrics.bytes_received.load(std::memory_order_relaxed) >= 7);
    }

#if !defined(KCENON_NETWORK_NO_TLS)
    // 4. SC-74 rate-limited warning log on HTTPS and WSS insecure_no_verification
    {
        struct counting_sink final : public log_sink {
            std::atomic<int> warns{0};
            void write(log_level lvl, std::string_view, std::string_view) override {
                if (lvl == log_level::warn) {
                    warns.fetch_add(1, std::memory_order_relaxed);
                }
            }
        };
        counting_sink sink{};
        steady_clock_source clk{};
        runtime_metrics metrics{};
        rate_limited_logger logger(&sink, &clk, &metrics, std::chrono::milliseconds(0));

        facade::http_facade::client_config hcfg{};
        hcfg.use_tls = true;
        hcfg.explicit_security = true;
        hcfg.transport_sec = transport_security::insecure_no_verification();
        auto hcli = facade::http_facade::create_client(hcfg, &env, &metrics, &logger);
        assert(hcli.is_ok());

        facade::websocket_facade::client_config wcfg{};
        wcfg.use_tls = true;
        wcfg.explicit_security = true;
        wcfg.transport_sec = transport_security::insecure_no_verification();
        auto wcli = facade::websocket_facade::create_client(wcfg, &env, &metrics, &logger);
        assert(wcli.is_ok());

        assert(sink.warns.load(std::memory_order_relaxed) >= 2);
    }
#endif
}

void test_consumer_edge_cases_and_keepalive() {
    execution_env env(execution_env_options{1, 2, 64});

    // 1. TCP: re-entrant session->close() inside on_receive (R4-C63) + callback rebind in
    // on_connection (R4-C62)
    //    + client reconnect after remote close and after explicit stop (R4-C66)
    {
        auto srv = facade::tcp_facade::create_server_secure("reentrant_tcp_srv", "127.0.0.1", 0,
                                                            transport_security::plaintext(),
                                                            nullptr, nullptr, &env)
                       .value();
        std::atomic<int> close_on_recv_count{0};
        srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback([&, sess](const std::vector<std::uint8_t>& data) {
                const std::string s(data.begin(), data.end());
                if (s == "CLOSE_ME") {
                    close_on_recv_count.fetch_add(1, std::memory_order_relaxed);
                    // Synchronous close inside receive callback on loop thread — must not UAF!
                    sess->close();
                } else {
                    (void)sess->send(data);
                }
            });
        });
        assert(srv->start(0).is_ok());
        const std::uint16_t port = srv->bound_port();
        assert(port != 0);

        auto cli = facade::tcp_facade::create_client_secure(
                       "reconnect_tcp_cli", transport_security::plaintext(), nullptr, nullptr, &env)
                       .value();
        std::atomic<int> disconnects{0};
        std::atomic<int> echoes{0};
        cli->set_disconnected_callback(
            [&]() { disconnects.fetch_add(1, std::memory_order_relaxed); });
        cli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
            if (std::string(d.begin(), d.end()) == "RECONNECTED_OK") {
                echoes.fetch_add(1, std::memory_order_relaxed);
            }
        });

        // First connection: trigger server-side re-entrant close inside on_receive
        assert(cli->start("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return cli->is_connected(); }));
        const std::string trigger = "CLOSE_ME";
        assert(cli->send(std::vector<std::uint8_t>(trigger.begin(), trigger.end())).is_ok());
        assert(wait_until([&]() { return disconnects.load(std::memory_order_relaxed) >= 1; }));
        assert(close_on_recv_count.load(std::memory_order_relaxed) == 1);

        // Reconnect on the SAME client instance after remote disconnect (R4-C66)
        assert(cli->start("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return cli->is_connected(); }));
        const std::string ok_msg = "RECONNECTED_OK";
        assert(cli->send(std::vector<std::uint8_t>(ok_msg.begin(), ok_msg.end())).is_ok());
        assert(wait_until([&]() { return echoes.load(std::memory_order_relaxed) == 1; }));

        // Explicit stop -> reconnect again on the SAME client instance
        assert(cli->stop().is_ok());
        assert(cli->start("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return cli->is_connected(); }));
        assert(cli->send(std::vector<std::uint8_t>(ok_msg.begin(), ok_msg.end())).is_ok());
        assert(wait_until([&]() { return echoes.load(std::memory_order_relaxed) == 2; }));

        assert(cli->stop().is_ok());
        assert(srv->stop().is_ok());
    }

    // 2. WebSocket: ping_interval keepalive (R4-C66), control-frame filtering,
    //    re-entrant ws_session->close() inside on_receive (R4-C63), and client reconnect
    {
        facade::websocket_facade::server_config scfg{};
        scfg.bind_address = "127.0.0.1";
        scfg.port = 0;
        scfg.path = "/keepalive";
        auto ws_srv = facade::websocket_facade::create_server(scfg, &env).value();
        std::atomic<int> srv_app_msgs{0};
        ws_srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback([&, sess](const std::vector<std::uint8_t>& data) {
                srv_app_msgs.fetch_add(1, std::memory_order_relaxed);
                const std::string s(data.begin(), data.end());
                if (s == "WS_CLOSE_ME") {
                    sess->close();
                } else {
                    (void)sess->send(data);
                }
            });
        });
        assert(ws_srv->start(0).is_ok());
        const std::uint16_t port = ws_srv->bound_port();
        assert(port != 0);

        facade::websocket_facade::client_config ccfg{};
        ccfg.target = "/keepalive";
        ccfg.ping_interval = std::chrono::milliseconds(20);
        auto ws_cli = facade::websocket_facade::create_client(ccfg, &env).value();

        std::atomic<int> cli_app_msgs{0};
        std::atomic<int> cli_disc{0};
        ws_cli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
            // Ping/Pong/Close control frames must NOT leak into application on_receive!
            assert(std::string(d.begin(), d.end()) == "ws-ping-safe");
            cli_app_msgs.fetch_add(1, std::memory_order_relaxed);
        });
        ws_cli->set_disconnected_callback(
            [&]() { cli_disc.fetch_add(1, std::memory_order_relaxed); });

        assert(ws_cli->start("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return ws_cli->is_connected(); }));

        // Let several keepalive ping/pong cycles run (~80ms => ~3-4 pings)
        std::this_thread::sleep_for(std::chrono::milliseconds(85));
        assert(ws_cli->is_connected());
        assert(cli_app_msgs.load(std::memory_order_relaxed) == 0);
        assert(srv_app_msgs.load(std::memory_order_relaxed) == 0);

        const std::string payload = "ws-ping-safe";
        assert(ws_cli->send(std::vector<std::uint8_t>(payload.begin(), payload.end())).is_ok());
        assert(wait_until([&]() { return cli_app_msgs.load(std::memory_order_relaxed) == 1; }));

        // Trigger server-side re-entrant close inside WS on_receive
        const std::string close_cmd = "WS_CLOSE_ME";
        assert(ws_cli->send(std::vector<std::uint8_t>(close_cmd.begin(), close_cmd.end())).is_ok());
        assert(wait_until([&]() { return cli_disc.load(std::memory_order_relaxed) >= 1; }));

        // Reconnect on the SAME WS client instance
        assert(ws_cli->start("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return ws_cli->is_connected(); }));
        assert(ws_cli->send(std::vector<std::uint8_t>(payload.begin(), payload.end())).is_ok());
        assert(wait_until([&]() { return cli_app_msgs.load(std::memory_order_relaxed) == 2; }));

        assert(ws_cli->stop().is_ok());
        assert(ws_srv->stop().is_ok());
    }

    // 3. D5 core::http_client verb parity: PUT, DELETE, HEAD, PATCH over live HTTP/1.1
    {
        auto srv = facade::tcp_facade::create_server_secure("http_verbs_srv", "127.0.0.1", 0,
                                                            transport_security::plaintext(),
                                                            nullptr, nullptr, &env)
                       .value();
        std::mutex seen_mu;
        std::vector<std::string> seen_methods;
        srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback([&, sess](const std::vector<std::uint8_t>& req_bytes) {
                std::string raw(req_bytes.begin(), req_bytes.end());
                const auto sp = raw.find(' ');
                std::string method = (sp != std::string::npos) ? raw.substr(0, sp) : "";
                {
                    std::lock_guard<std::mutex> lk(seen_mu);
                    seen_methods.push_back(method);
                }
                const std::string resp =
                    "HTTP/1.1 200 OK\r\n"
                    "Content-Length: 2\r\n"
                    "\r\n"
                    "OK";
                (void)sess->send(std::vector<std::uint8_t>(resp.begin(), resp.end()));
            });
        });
        assert(srv->start(0).is_ok());
        const std::uint16_t port = srv->bound_port();
        assert(port != 0);

#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
        core::http_client hcli(false, &env);
#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif
        std::atomic<int> responses{0};
        hcli.set_receive_callback([&](const std::vector<std::uint8_t>& body) {
            if (std::string(body.begin(), body.end()) == "OK") {
                responses.fetch_add(1, std::memory_order_relaxed);
            }
        });
        assert(hcli.connect("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return hcli.is_connected(); }));

        const std::vector<std::uint8_t> body{'a', 'b'};
        assert(hcli.put("/item/1", body).is_ok());
        assert(wait_until([&]() { return responses.load(std::memory_order_relaxed) == 1; }));
        assert(hcli.patch("/item/1", body).is_ok());
        assert(wait_until([&]() { return responses.load(std::memory_order_relaxed) == 2; }));
        assert(hcli.del("/item/1").is_ok());
        assert(wait_until([&]() { return responses.load(std::memory_order_relaxed) == 3; }));
        assert(hcli.head("/item/1").is_ok());
        assert(wait_until([&]() { return responses.load(std::memory_order_relaxed) == 4; }));

        assert(hcli.stop().is_ok());
        assert(hcli.try_wait_for_stop(2000ms));
        assert(srv->stop().is_ok());

        {
            std::lock_guard<std::mutex> lk(seen_mu);
            assert(seen_methods.size() == 4);
            assert(seen_methods[0] == "PUT");
            assert(seen_methods[1] == "PATCH");
            assert(seen_methods[2] == "DELETE");
            assert(seen_methods[3] == "HEAD");
        }
    }
}

void test_http_gzip_e2e() {
    execution_env env(execution_env_options{1, 2, 64});

    facade::http_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 0;
    scfg.enable_gzip_compression = true;
    scfg.gzip_min_bytes = 64;

    core::http_server srv(scfg, &env);
    std::string large_text;
    for (int i = 0; i < 120; ++i) {
        large_text += "kcenon-http-gzip-compression-test-line-" + std::to_string(i % 10) + "\n";
    }
    srv.route("GET", "/compressible", [large_text](const http::http_request&) {
        http::http_response r = http::http_response::ok(large_text, "text/plain");
        return r;
    });
    srv.route("POST", "/echo-body", [](const http::http_request& req) {
        http::http_response r{};
        r.status_code = 200;
        r.reason = "OK";
        r.body = req.body;
        return r;
    });

    assert(srv.start(0).is_ok());
    const std::uint16_t port = srv.bound_port();
    assert(port != 0);

    // 1. Auto gzip negotiation + decompression
    {
        facade::http_facade::client_config ccfg{};
        ccfg.host = "127.0.0.1";
        ccfg.port = port;
        ccfg.enable_gzip = true;

        http::http_request req{};
        req.method = "GET";
        req.target = "/compressible";
        auto resp = facade::http_facade::send_request(ccfg, req, &env);
        assert(resp.is_ok());
        assert(resp.value().status_code == 200);
        auto ce = resp.value().get_header("Content-Encoding");
        assert(ce.has_value() && *ce == "gzip");
        auto vary = resp.value().get_header("Vary");
        assert(vary.has_value());
        assert(resp.value().body_string() == large_text);
    }

    // 2. Verify wire payload is genuinely compressed (< 25% of original, starts with 0x1F 0x8B)
    {
        facade::http_facade::client_config ccfg{};
        ccfg.host = "127.0.0.1";
        ccfg.port = port;
        ccfg.enable_gzip = false;

        http::http_request req{};
        req.method = "GET";
        req.target = "/compressible";
        req.headers.emplace_back("Accept-Encoding", "deflate, gzip;q=0.8");
        auto resp = facade::http_facade::send_request(ccfg, req, &env);
        assert(resp.is_ok());
        assert(resp.value().status_code == 200);
        assert(resp.value().body.size() >= 18);
        assert(resp.value().body[0] == 0x1F && resp.value().body[1] == 0x8B);
        assert(resp.value().body.size() < large_text.size() / 4);
    }

    // 3. Compressed POST request body auto-decompressed by server
    {
        facade::http_facade::client_config ccfg{};
        ccfg.host = "127.0.0.1";
        ccfg.port = port;
        ccfg.enable_gzip = true;

        std::vector<std::uint8_t> raw_bytes(large_text.begin(), large_text.end());
        http::http_request req{};
        req.method = "POST";
        req.target = "/echo-body";
        req.headers.emplace_back("Content-Encoding", "gzip");
        req.body = grpc::gzip_compress(raw_bytes);
        auto resp = facade::http_facade::send_request(ccfg, req, &env);
        assert(resp.is_ok());
        assert(resp.value().status_code == 200);
        assert(resp.value().body_string() == large_text);
    }

    // 4. Corrupt gzip request body rejected with 400 Bad Request
    {
        facade::http_facade::client_config ccfg{};
        ccfg.host = "127.0.0.1";
        ccfg.port = port;
        ccfg.enable_gzip = false;

        http::http_request req{};
        req.method = "POST";
        req.target = "/echo-body";
        req.headers.emplace_back("Content-Encoding", "gzip");
        req.body = {0x1F, 0x8B, 0x08, 0x00, 0xDE, 0xAD, 0xBE, 0xEF};
        auto resp = facade::http_facade::send_request(ccfg, req, &env);
        assert(resp.is_ok());
        assert(resp.value().status_code == 400);
    }

    assert(srv.stop().is_ok());
    srv.wait_for_stop();

    // 5. RFC 9110 §9.3.2: HEAD response with non-zero Content-Length and 0 body bytes
    {
        facade::tcp_facade::server_config tcfg{};
        tcfg.bind_address = "127.0.0.1";
        tcfg.port = 0;
        auto tsrv_res = facade::tcp_facade::create_server(tcfg, nullptr, nullptr, &env);
        assert(tsrv_res.is_ok());
        auto tsrv = std::move(tsrv_res.value());
        tsrv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback([sess](const std::vector<std::uint8_t>&) {
                const std::string raw =
                    "HTTP/1.1 200 OK\r\n"
                    "Content-Length: 4096\r\n"
                    "Content-Encoding: gzip\r\n"
                    "ETag: \"head-ok\"\r\n"
                    "\r\n";
                std::vector<std::uint8_t> bytes(raw.begin(), raw.end());
                (void)sess->send(std::move(bytes));
            });
        });
        assert(tsrv->start(0).is_ok());
        const auto head_port = tsrv->bound_port();
        assert(head_port != 0);

        facade::http_facade::client_config ccfg{};
        ccfg.host = "127.0.0.1";
        ccfg.port = head_port;
        ccfg.enable_gzip = true;
        ccfg.timeout = std::chrono::milliseconds(3000);

        http::http_request req{};
        req.method = "HEAD";
        req.target = "/blob/metadata";
        auto resp = facade::http_facade::send_request(ccfg, req, &env);
        assert(resp.is_ok());
        assert(resp.value().status_code == 200);
        assert(resp.value().body.empty());
        auto cl = resp.value().get_header("Content-Length");
        assert(cl.has_value() && *cl == "4096");
        auto etag = resp.value().get_header("ETag");
        assert(etag.has_value() && *etag == "\"head-ok\"");

        assert(tsrv->stop().is_ok());
        tsrv->wait_for_stop();
    }
}

void test_websocket_deflate_and_subprotocol_e2e() {
    execution_env env(execution_env_options{1, 2, 64});

    facade::websocket_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 0;
    scfg.path = "/ws-deflate";
    scfg.subprotocols = {"kcenon.rpc.v1", "kcenon.stream.v1"};
    scfg.enable_permessage_deflate = true;
    scfg.deflate_min_bytes = 64;

    auto srv_res = facade::websocket_facade::create_server(scfg, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());

    srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });
    assert(srv->start(0).is_ok());
    const std::uint16_t port = srv->bound_port();
    assert(port != 0);

    facade::websocket_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = port;
    ccfg.target = "/ws-deflate";
    ccfg.subprotocols = {"kcenon.rpc.v1"};
    ccfg.enable_permessage_deflate = true;
    ccfg.deflate_min_bytes = 64;

    auto cli_res = facade::websocket_facade::create_client(ccfg, &env);
    assert(cli_res.is_ok());
    auto cli = std::move(cli_res.value());

    std::string big_msg;
    for (int i = 0; i < 100; ++i) {
        big_msg += "kcenon-ws-deflate-e2e-echo-message-block-";
    }
    std::string echoed;
    std::mutex rx_mu;
    std::atomic<bool> got_echo{false};
    cli->set_receive_callback([&](const std::vector<std::uint8_t>& data) {
        std::lock_guard<std::mutex> lk(rx_mu);
        echoed.assign(data.begin(), data.end());
        if (echoed == big_msg) {
            got_echo.store(true, std::memory_order_release);
        }
    });

    assert(cli->start("127.0.0.1", port).is_ok());
    assert(wait_until([&]() { return cli->is_connected(); }));

    assert(cli->send(std::vector<std::uint8_t>(big_msg.begin(), big_msg.end())).is_ok());
    assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));

    assert(cli->stop().is_ok());
    assert(srv->stop().is_ok());
}

}  // namespace

int main() {
    test_env_resolver_and_reaper();
    test_tcp_facade_multi_client_echo();
#if !defined(KCENON_NETWORK_NO_TLS)
    test_tcp_facade_tls13_echo();
#endif
    test_udp_facade_e2e();
    test_http_facade_chunked_e2e();
    test_http_gzip_e2e();
    test_websocket_facade_e2e();
    test_websocket_deflate_and_subprotocol_e2e();
#if !defined(KCENON_NETWORK_NO_TLS)
    test_https_and_wss_tls13_e2e();
    test_tls_hostname_verification_and_mtls();
#endif
    test_large_stream_and_d5_adapters();
    test_ipv6_and_dns_localhost_e2e();
    test_external_executor_and_d5_ws_adapters();
    test_observability_and_shutdown_parity();
    test_consumer_edge_cases_and_keepalive();
#if defined(KCENON_NETWORK_NO_TLS)
    std::cout
        << "PASS test_facade_e2e (No-TLS): resolver+reaper, TCP/IPv6/DNS & 256KiB stream, "
           "bidirectional UDP, HTTP/1.1 chunked+verbs, WebSocket+keepalive, re-entrant "
           "close+reconnect, external executor, observability+shutdown, D5 adapters verified\n";
#else
    std::cout
        << "PASS test_facade_e2e (TLS 1.3): resolver+reaper, TCP/TLS1.3/mTLS/SAN/IPv6/DNS/256KiB "
           "stream, bidirectional UDP, HTTP/HTTPS+verbs, WS/WSS+keepalive, re-entrant "
           "close+reconnect, external executor, observability+shutdown, D5 adapters verified\n";
#endif
    return 0;
}
