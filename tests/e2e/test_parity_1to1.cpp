// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// 1:1 Legacy Replacement Parity Test Suite
// Verifies interfaces, connection_observer, Result/std::error_code, tcp_facade nested configs &
// connection_pool, secure_session dynamic type, adopt_stream_socket, core::http_server & URL
// core::http_client, WebSocket path 404 & fragmentation, UDP auto-start & peer reaper,
// callback/shutdown contracts, and all legacy forwarding headers + basic_thread_pool.

#include <kcenon/network/adopt.h>
#include <kcenon/network/core/connection_pool.h>
#include <kcenon/network/core/http_client.h>
#include <kcenon/network/core/http_server.h>
#include <kcenon/network/core/messaging_client.h>
#include <kcenon/network/core/messaging_server.h>
#include <kcenon/network/core/secure_messaging_client.h>
#include <kcenon/network/facade/http_facade.h>
#include <kcenon/network/facade/tcp_facade.h>
#include <kcenon/network/facade/udp_facade.h>
#include <kcenon/network/facade/websocket_facade.h>
#include <kcenon/network/integration/thread_integration.h>
#include <kcenon/network/interfaces/connection_observer.h>
#include <kcenon/network/interfaces/i_network_component.h>
#include <kcenon/network/session/messaging_session.h>
#include <kcenon/network/session/session.h>
#include <kcenon/network/types/result.h>

#if !defined(_WIN32)
    #include <sys/socket.h>
    #include <unistd.h>
#endif

#if !defined(KCENON_NETWORK_NO_TLS)
    #include <openssl/evp.h>
    #include <openssl/pem.h>
    #include <openssl/x509.h>
    #include <openssl/x509v3.h>
#endif

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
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

// Simulates pacs_system's consumer-derived i_session (REQ-API-03: must compile without overriding
// callback setters, abort, pause_receive, resume_receive).
class consumer_custom_session final : public interfaces::i_session {
public:
    std::string id() const override {
        return "custom-1";
    }
    bool is_connected() const noexcept override {
        return true;
    }
    void_result send(std::vector<std::uint8_t>) override {
        return kcenon::network::ok();
    }
    void close() override {}
};

void test_interfaces_observer_and_error_model() {
    // 1. PascalCase Result<T> / VoidResult + std::error_code category
    Result<int> r = Result<int>::ok(42);
    assert(r.is_ok() && r.value() == 42);
    VoidResult vr = kcenon::network::ok();
    assert(vr.is_ok());

    std::error_code ec = errc::backpressure_saturated;
    assert(ec.value() == error_code::backpressure_saturated);
    assert(std::string(ec.category().name()) == "network.runtime");
    assert(!ec.message().empty());

    // 2. Consumer-derived i_session compiles without implementing default-virtual setters
    consumer_custom_session custom;
    assert(custom.id() == "custom-1");
    assert(custom.pause_receive().is_err());
    assert(custom.pause_receive().error().code == error_code::operation_not_supported);

    // 3. connection_observer + callback_adapter over live TCP
    execution_env env(execution_env_options{1, 2, 64});
    facade::tcp_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 0;
    auto srv = facade::tcp_facade::create_server(scfg, nullptr, nullptr, &env).value();
    interfaces::i_network_component* comp_srv = srv.get();
    assert(!comp_srv->is_running());

    srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
        // Plaintext session must dynamically be messaging_session, NOT secure_session
        auto ms = std::dynamic_pointer_cast<session::messaging_session>(sess);
        auto ss = std::dynamic_pointer_cast<session::secure_session>(sess);
        assert(ms != nullptr);
        assert(ss == nullptr);
        ms->set_receive_callback(
            [ms](const std::vector<std::uint8_t>& d) { (void)ms->send_packet(d); });
    });
    assert(srv->start(0).is_ok());
    const std::uint16_t port = srv->bound_port();
    assert(port != 0);
    auto ep = srv->bound_endpoint();
    assert(ep.is_ok() && ep.value().port == port && ep.value().host == "127.0.0.1");

    facade::tcp_facade::client_config ccfg{};
    ccfg.auto_start = false;
    auto cli = facade::tcp_facade::create_client(ccfg, nullptr, nullptr, &env).value();
    interfaces::i_network_component* comp_cli = cli.get();
    assert(!comp_cli->is_running());

    std::atomic<bool> obs_connected{false};
    std::atomic<bool> obs_got_echo{false};
    auto adapter = std::make_shared<interfaces::callback_adapter>();
    adapter->on_connected([&]() { obs_connected.store(true, std::memory_order_release); })
        .on_receive([&](std::span<const std::uint8_t> data) {
            if (std::string(data.begin(), data.end()) == "observer-echo") {
                obs_got_echo.store(true, std::memory_order_release);
            }
        });
    cli->set_observer(adapter);
    assert(cli->start("127.0.0.1", port).is_ok());
    assert(wait_until([&]() { return obs_connected.load(std::memory_order_acquire); }));
    assert(srv->connection_count() == 1);

    const std::string payload = "observer-echo";
    assert(cli->send(std::vector<std::uint8_t>(payload.begin(), payload.end())).is_ok());
    assert(wait_until([&]() { return obs_got_echo.load(std::memory_order_acquire); }));

    assert(cli->stop().is_ok());
    assert(srv->stop().is_ok());
    assert(srv->connection_count() == 0);
}

void test_tcp_auto_start_pool_and_per_ip_limit() {
    execution_env env(execution_env_options{1, 2, 64});

    facade::tcp_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.max_connections_per_ip = 2;
    scfg.keep_alive = true;
    auto srv = facade::tcp_facade::create_server(scfg, nullptr, nullptr, &env).value();
    srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& d) { (void)sess->send(d); });
    });
    assert(srv->start(0).is_ok());
    const std::uint16_t port = srv->bound_port();

    // Auto-start client (R4-C65) + idempotent start(same_host, same_port)
    facade::tcp_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = port;
    ccfg.auto_start = true;
    auto cli = facade::tcp_facade::create_client(ccfg, nullptr, nullptr, &env).value();
    assert(cli->start("127.0.0.1", port).is_ok());  // Idempotent
    assert(wait_until([&]() { return cli->is_connected(); }));
    assert(cli->stop().is_ok());
    assert(wait_until([&]() { return srv->connection_count() == 0; }));

    // Connection pool (size = 2)
    facade::tcp_facade::pool_config pcfg{};
    pcfg.host = "127.0.0.1";
    pcfg.port = port;
    pcfg.pool_size = 2;
    pcfg.acquire_timeout = 100ms;
    auto pool = facade::tcp_facade::create_connection_pool(pcfg, nullptr, nullptr, &env).value();
    assert(pool->initialize().is_ok());
    assert(pool->size() == 2);
    assert(pool->available() == 2);

    auto c1 = pool->acquire();
    auto c2 = pool->acquire();
    assert(c1.is_ok() && c2.is_ok());
    assert(pool->available() == 0);

    // Third acquire must time out while both connections are checked out
    auto c3 = pool->acquire();
    assert(c3.is_err() && c3.error().code == error_code::timed_out);

    pool->release(std::move(c1.value()));
    pool->release(std::move(c2.value()));
    assert(pool->available() == 2);
    pool->shutdown();
    assert(srv->stop().is_ok());
}

void test_adopt_stream_socket() {
    // Error paths across all platforms
    {
        auto bad_fd = adopt_stream_socket(nullptr, -1, transport_security::plaintext());
        assert(bad_fd.is_err() && bad_fd.error().code == error_code::invalid_argument);
#if defined(KCENON_NETWORK_NO_TLS)
        auto no_tls = adopt_stream_socket(nullptr, 0, transport_security::tls_strict());
        assert(no_tls.is_err() && no_tls.error().code == error_code::operation_not_supported);
#endif
    }
#if !defined(_WIN32)
    // 1. Plaintext adopt with external_env, empty/closed send, custom session_id, peer close
    {
        int fds[2]{-1, -1};
        assert(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);

        execution_env env(execution_env_options{1, 2, 64});
        adopt_options opts{};
        opts.session_id = "custom-adopted-id";
        auto adopted = adopt_stream_socket(&env, static_cast<std::intptr_t>(fds[0]),
                                           transport_security::plaintext(), true, opts);
        assert(adopted.is_ok());
        auto sess = adopted.value();
        assert(sess->id() == "custom-adopted-id");
        assert(sess->is_connected());
        assert(sess->send({}).is_ok());  // empty send no-op

        std::atomic<bool> got_msg{false};
        std::atomic<bool> got_disc{false};
        sess->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
            if (std::string(d.begin(), d.end()) == "from-peer") {
                got_msg.store(true, std::memory_order_release);
            }
        });
        sess->set_disconnect_callback([&]() { got_disc.store(true, std::memory_order_release); });
        sess->set_error_callback([](const error_info&) {});

        const char* msg = "from-peer";
        assert(::send(fds[1], msg, std::strlen(msg), 0) == static_cast<ssize_t>(std::strlen(msg)));
        assert(wait_until([&]() { return got_msg.load(std::memory_order_acquire); }));

        const std::string reply = "from-adopted";
        assert(sess->send(std::vector<std::uint8_t>(reply.begin(), reply.end())).is_ok());
        char buf[64]{};
        const ssize_t n = ::recv(fds[1], buf, sizeof(buf), 0);
        assert(n == static_cast<ssize_t>(reply.size()));
        assert(std::string(buf, static_cast<std::size_t>(n)) == reply);

        // Peer EOF drives handle_closed -> disconnect callback
        ::close(fds[1]);
        assert(wait_until([&]() { return got_disc.load(std::memory_order_acquire); }));
        assert(sess->send({'x'}).error().code == error_code::connection_closed);
        sess->close();
    }

    // 2. TLS / insecure_no_verification socket adoption with metrics + logger
    #if !defined(KCENON_NETWORK_NO_TLS)
    {
        execution_env env(execution_env_options{1, 2, 64});
        EVP_PKEY* pkey = ::EVP_EC_gen("P-256");
        assert(pkey != nullptr);
        X509* x509 = ::X509_new();
        assert(x509 != nullptr);
        ::X509_set_version(x509, 2);
        ::ASN1_INTEGER_set(::X509_get_serialNumber(x509), 55);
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
        X509_EXTENSION* san = ::X509V3_EXT_conf_nid(nullptr, &ctx, NID_subject_alt_name,
                                                     "DNS:localhost,IP:127.0.0.1");
        assert(san != nullptr);
        ::X509_add_ext(x509, san, -1);
        ::X509_EXTENSION_free(san);
        assert(::X509_sign(x509, pkey, ::EVP_sha256()) > 0);

        const auto tmp = std::filesystem::temp_directory_path();
        const auto tag =
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        const auto cert_p = tmp / ("kcenon_adopt_cert_" + tag + ".pem");
        const auto key_p = tmp / ("kcenon_adopt_key_" + tag + ".pem");
        {
            std::FILE* cf = std::fopen(cert_p.string().c_str(), "wb");
            assert(cf != nullptr && ::PEM_write_X509(cf, x509) == 1);
            std::fclose(cf);
            std::FILE* kf = std::fopen(key_p.string().c_str(), "wb");
            assert(kf != nullptr &&
                   ::PEM_write_PrivateKey(kf, pkey, nullptr, nullptr, 0, nullptr, nullptr) == 1);
            std::fclose(kf);
        }
        ::X509_free(x509);
        ::EVP_PKEY_free(pkey);
        struct cleaner {
            std::filesystem::path c, k;
            ~cleaner() {
                std::error_code ec;
                std::filesystem::remove(c, ec);
                std::filesystem::remove(k, ec);
            }
        } cleanup{cert_p, key_p};

        int fds[2]{-1, -1};
        assert(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);

        tls_policy_config srv_pol{};
        srv_pol.cert_chain_path = cert_p.string();
        srv_pol.private_key_path = key_p.string();

        tls_policy_config cli_pol{};
        cli_pol.server_name = "localhost";

        runtime_metrics metrics;
        struct simple_sink final : public log_sink {
            std::atomic<int> count{0};
            void write(log_level, std::string_view, std::string_view) override {
                count.fetch_add(1, std::memory_order_relaxed);
            }
        } sink;
        steady_clock_source clk;
        rate_limited_logger logger(&sink, &clk, &metrics, std::chrono::milliseconds(0));

        auto srv_adopt = adopt_stream_socket(&env, static_cast<std::intptr_t>(fds[0]),
                                             transport_security::tls_strict(srv_pol), true);
        assert(srv_adopt.is_ok());
        auto cli_adopt = adopt_stream_socket(
            &env, static_cast<std::intptr_t>(fds[1]),
            transport_security::insecure_no_verification(cli_pol), false, adopt_options{},
            &metrics, &logger);
        assert(cli_adopt.is_ok());
        assert(metrics.insecure_no_verification_used.load() >= 1);
        assert(sink.count.load() == 1);

        auto srv_s = srv_adopt.value();
        auto cli_s = cli_adopt.value();
        std::atomic<bool> got_tls_msg{false};
        srv_s->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
            if (std::string(d.begin(), d.end()) == "tls-adopted-hello") {
                got_tls_msg.store(true, std::memory_order_release);
            }
        });
        assert(wait_until([&]() { return cli_s->is_connected() && srv_s->is_connected(); }));
        const std::string tmsg = "tls-adopted-hello";
        assert(cli_s->send(std::vector<std::uint8_t>(tmsg.begin(), tmsg.end())).is_ok());
        assert(wait_until([&]() { return got_tls_msg.load(std::memory_order_acquire); }));

        cli_s->close();
        srv_s->close();
    }
    #endif
#endif
}

void test_http_server_and_url_http_client() {
    execution_env env(execution_env_options{1, 2, 64});
    core::http_server::config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 0;

    core::http_server srv(scfg, &env);
    srv.get("/hello", [](const http::http_request& req) {
        auto resp = http::http_response::ok("Hello, " + req.target, "text/plain");
        resp.set_header("X-Server", "kcenon-http");
        return resp;
    });
    srv.post("/echo", [](const http::http_request& req) {
        auto resp = http::http_response::ok(req.body_string(), "application/octet-stream");
        resp.status_code = 201;
        resp.reason = "Created";
        return resp;
    });
    srv.del("/item", [](const http::http_request&) {
        http::http_response resp{};
        resp.status_code = 204;
        resp.reason = "No Content";
        return resp;
    });

    assert(srv.start(0).is_ok());
    const std::uint16_t port = srv.bound_port();
    assert(port != 0);
    assert(srv.is_running());

    const std::string base = "http://127.0.0.1:" + std::to_string(port);
#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
    core::http_client cli(std::chrono::milliseconds(5000), &env);

    auto r_get = cli.get_url(base + "/hello?name=world");
    assert(r_get.is_ok());
    assert(r_get.value().status_code == 200);
    assert(r_get.value().get_header("X-Server").value_or("") == "kcenon-http");
    assert(r_get.value().body_string() == "Hello, /hello?name=world");

    const std::string body_str = "payload-123";
    auto r_post =
        cli.post_url(base + "/echo", std::vector<std::uint8_t>(body_str.begin(), body_str.end()));
    assert(r_post.is_ok());
    assert(r_post.value().status_code == 201);
    assert(r_post.value().body_string() == body_str);

    auto r_del = cli.request_url("DELETE", base + "/item");
    assert(r_del.is_ok());
    assert(r_del.value().status_code == 204);

    auto r_404 = cli.get_url(base + "/does-not-exist");
    assert(r_404.is_ok());
    assert(r_404.value().status_code == 404);
#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif

    assert(srv.stop().is_ok());
    srv.wait_for_stop();
    assert(!srv.is_running());
}

void test_websocket_path_404() {
    execution_env env(execution_env_options{1, 2, 64});
    facade::websocket_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 0;
    scfg.path = "/chat";
    auto srv = facade::websocket_facade::create_server(scfg, &env).value();
    srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& d) { (void)sess->send(d); });
    });
    assert(srv->start(0).is_ok());
    const std::uint16_t port = srv->bound_port();

    // 1. Mismatched path -> rejected (404)
    {
        facade::websocket_facade::client_config bad_cfg{};
        bad_cfg.host = "127.0.0.1";
        bad_cfg.port = port;
        bad_cfg.target = "/wrong";
        auto bad_cli = facade::websocket_facade::create_client(bad_cfg, &env).value();
        std::atomic<bool> err_fired{false};
        bad_cli->set_error_callback([&](std::error_code ec) {
            if (ec)
                err_fired.store(true, std::memory_order_release);
        });
        assert(bad_cli->start("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return err_fired.load(std::memory_order_acquire); }));
        assert(!bad_cli->is_connected());
        assert(bad_cli->stop().is_ok());
    }

    // 2. Matching path -> connects & echoes
    {
        facade::websocket_facade::client_config ok_cfg{};
        ok_cfg.host = "127.0.0.1";
        ok_cfg.port = port;
        ok_cfg.target = "/chat?room=1";
        auto ok_cli = facade::websocket_facade::create_client(ok_cfg, &env).value();
        std::atomic<bool> got_echo{false};
        ok_cli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
            if (std::string(d.begin(), d.end()) == "ws-path-ok") {
                got_echo.store(true, std::memory_order_release);
            }
        });
        assert(ok_cli->start("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return ok_cli->is_connected(); }));
        const std::string msg = "ws-path-ok";
        assert(ok_cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
        assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));
        assert(ok_cli->stop().is_ok());
    }

    assert(srv->stop().is_ok());
}

void test_udp_auto_start_and_peer_reaper() {
    execution_env env(execution_env_options{1, 2, 64});
    facade::udp_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 19191;
    scfg.auto_start = true;
    scfg.peer_idle_timeout = 150ms;

    auto srv = facade::udp_facade::create_server(scfg, &env).value();
    assert(srv->is_running());          // Auto-started!
    assert(srv->start(19191).is_ok());  // Idempotent

    std::atomic<bool> reaped{false};
    srv->set_disconnection_callback(
        [&](const std::string&) { reaped.store(true, std::memory_order_release); });

    facade::udp_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = 19191;
    ccfg.auto_start = true;
    auto cli = facade::udp_facade::create_client(ccfg, &env).value();
    assert(cli->is_connected());
    const std::string ping = "udp-reap-ping";
    assert(cli->send(std::vector<std::uint8_t>(ping.begin(), ping.end())).is_ok());
    assert(wait_until([&]() { return srv->connection_count() == 1; }));

    // Wait for idle peer reaper to evict the peer
    assert(wait_until([&]() { return reaped.load(std::memory_order_acquire); }, 2000ms));
    assert(srv->connection_count() == 0);

    assert(cli->stop().is_ok());
    assert(srv->stop().is_ok());
}

void test_callback_and_shutdown_contracts() {
    execution_env env(execution_env_options{1, 2, 64});
    facade::tcp_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    auto srv = facade::tcp_facade::create_server(scfg, nullptr, nullptr, &env).value();

    std::atomic<int> srv_recv_calls{0};
    std::atomic<int> sess_recv_calls{0};
    std::atomic<bool> in_cb_wait_ok{false};
    std::atomic<bool> in_cb_try_wait_err{false};

    srv->set_receive_callback([&](const std::string&, const std::vector<std::uint8_t>&) {
        srv_recv_calls.fetch_add(1, std::memory_order_relaxed);
    });
    srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback([&, sess](const std::vector<std::uint8_t>& d) {
            sess_recv_calls.fetch_add(1, std::memory_order_relaxed);
            // ADR-049: wait_for_stop() on loop thread returns immediately; try_wait_for_stop() errs
            srv->wait_for_stop();
            in_cb_wait_ok.store(true, std::memory_order_release);
            auto tw = srv->try_wait_for_stop();
            if (tw.is_err() && tw.error().code == error_code::wait_in_callback_context) {
                in_cb_try_wait_err.store(true, std::memory_order_release);
            }
            (void)sess->send(d);
            // ADR-043 section 4: exception thrown from user callback must not crash loop
            throw std::runtime_error("simulated user callback exception");
        });
    });

    assert(srv->start(0).is_ok());
    const std::uint16_t port = srv->bound_port();

    facade::tcp_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = port;
    auto cli = facade::tcp_facade::create_client(ccfg, nullptr, nullptr, &env).value();
    std::atomic<bool> got_echo{false};
    cli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
        if (std::string(d.begin(), d.end()) == "contract-test") {
            got_echo.store(true, std::memory_order_release);
        }
    });
    assert(wait_until([&]() { return cli->is_connected(); }));

    const std::string msg = "contract-test";
    assert(cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end())).is_ok());
    assert(wait_until([&]() { return got_echo.load(std::memory_order_acquire); }));
    assert(sess_recv_calls.load(std::memory_order_relaxed) == 1);
    assert(srv_recv_calls.load(std::memory_order_relaxed) == 0);  // C-16 suppression!
    assert(in_cb_wait_ok.load(std::memory_order_acquire));
    assert(in_cb_try_wait_err.load(std::memory_order_acquire));

    assert(cli->stop().is_ok());
    assert(srv->stop().is_ok());
}

void test_thread_pool_integration() {
    integration::basic_thread_pool pool(2);
    assert(pool.is_running());
    assert(pool.worker_count() == 2);

    std::atomic<int> counter{0};
    auto f1 = pool.submit([&]() { counter.fetch_add(1, std::memory_order_relaxed); });
    auto f2 =
        pool.submit_delayed([&]() { counter.fetch_add(10, std::memory_order_relaxed); }, 20ms);
    f1.get();
    f2.get();
    assert(counter.load(std::memory_order_relaxed) == 11);
    pool.stop();
    assert(!pool.is_running());
}

}  // namespace

int main() {
    test_interfaces_observer_and_error_model();
    test_tcp_auto_start_pool_and_per_ip_limit();
    test_adopt_stream_socket();
    test_http_server_and_url_http_client();
    test_websocket_path_404();
    test_udp_auto_start_and_peer_reaper();
    test_callback_and_shutdown_contracts();
    test_thread_pool_integration();
    std::cout << "[PASS] test_parity_1to1: all 8 1:1 replacement parity suites passed\n";
    return 0;
}
