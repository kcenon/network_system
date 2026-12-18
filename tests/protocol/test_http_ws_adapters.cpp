#if defined(_WIN32)
    #include <iostream>
int main() {
    std::cout << "[SKIP] POSIX socketpair test skipped on Windows (IOCP covered by E2E suites)\n";
    return 0;
}
#else
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// End-to-end HTTP/1.1 & WebSocket transport adapter tests (ISS-139, 144, 152, 153)
// Exercises real socketpair + kqueue + event_loop + stream_conn + http_client_adapter +
// ws_stream_adapter.

    #include <fcntl.h>
    #include <kcenon/network/facade/http_facade.h>
    #include <kcenon/network/facade/websocket_facade.h>
    #include <sys/socket.h>
    #include <unistd.h>

    #include <cassert>
    #include <cstring>
    #include <iostream>
    #include <string>
    #include <vector>

    #include "backend/backend_factory.h"
    #include "core/event_loop.h"
    #include "fake_clock.h"
    #include "http/http_client_adapter.h"
    #include "transport/stream_conn.h"
    #include "ws/ws_stream_adapter.h"

using namespace kcenon::network;
using namespace kcenon::network::internal;
using namespace kcenon::network::http_internal;
using namespace kcenon::network::ws_internal;
using namespace kcenon::network::test_support;

static void make_nonblocking_pair(int sv[2]) {
    assert(::socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
    for (int i = 0; i < 2; ++i) {
        int fl = ::fcntl(sv[i], F_GETFL, 0);
        assert(::fcntl(sv[i], F_SETFL, fl | O_NONBLOCK) == 0);
    }
}

static void test_http_client_adapter_over_socket() {
    auto be = create_default_os_backend();
    fake_clock clk;
    event_loop loop(be.get(), &clk);

    int sv[2]{-1, -1};
    make_nonblocking_pair(sv);

    auto cli_conn = std::move(stream_conn::create(be.get(), &loop, sv[0], io_token{1, 1}).value());
    auto srv_conn = std::move(stream_conn::create(be.get(), &loop, sv[1], io_token{2, 1}).value());

    loop.set_completion_handler([&](const io_completion& c) {
        if (c.token == cli_conn->token())
            cli_conn->on_completion(c);
        else if (c.token == srv_conn->token())
            srv_conn->on_completion(c);
    });

    // Mock HTTP server replies with a chunked response when request arrives
    std::string req_rx;
    bool replied = false;
    srv_conn->set_recv_callback([&](const std::uint8_t* data, std::size_t n) {
        req_rx.append(reinterpret_cast<const char*>(data), n);
        if (!replied && req_rx.find("\r\n\r\n") != std::string::npos) {
            replied = true;
            const std::string raw_resp =
                "HTTP/1.1 200 OK\r\n"
                "Transfer-Encoding: chunked\r\n"
                "Content-Type: text/plain\r\n\r\n"
                "5\r\nhello\r\n"
                "6\r\n world\r\n"
                "0\r\n\r\n";
            assert(srv_conn->send(std::vector<std::uint8_t>(raw_resp.begin(), raw_resp.end()))
                       .is_ok());
        }
    });
    assert(srv_conn->start_read().is_ok());

    http_client_adapter adapter(cli_conn.get());
    http_request req{};
    req.method = "GET";
    req.target = "/health";
    req.headers = {{"Host", "example.test"}};

    bool got_resp = false;
    http_response resp{};
    assert(adapter
               .send_request(req,
                             [&](result<http_response> r) {
                                 assert(r.is_ok());
                                 resp = std::move(r.value());
                                 got_resp = true;
                             })
               .is_ok());

    for (int i = 0; i < 20 && !got_resp; ++i) {
        loop.run_once(std::chrono::milliseconds(20));
    }
    assert(got_resp);
    assert(resp.status_code == 200);
    std::string body(resp.body.begin(), resp.body.end());
    assert(body == "hello world");

    cli_conn->close();
    srv_conn->close();
    ::close(sv[0]);
    ::close(sv[1]);
}

static void test_ws_stream_adapter_handshake_ping_pong_close() {
    auto be = create_default_os_backend();
    fake_clock clk;
    event_loop loop(be.get(), &clk);

    int sv[2]{-1, -1};
    make_nonblocking_pair(sv);

    auto cli_conn = std::move(stream_conn::create(be.get(), &loop, sv[0], io_token{3, 1}).value());
    auto srv_conn = std::move(stream_conn::create(be.get(), &loop, sv[1], io_token{4, 1}).value());

    loop.set_completion_handler([&](const io_completion& c) {
        if (c.token == cli_conn->token())
            cli_conn->on_completion(c);
        else if (c.token == srv_conn->token())
            srv_conn->on_completion(c);
    });

    ws_stream_adapter client(cli_conn.get(), ws_role::client);
    ws_stream_adapter server(srv_conn.get(), ws_role::server);

    bool client_open = false;
    bool server_open = false;
    std::string server_rx_text;
    bool server_got_pong = false;
    bool client_closed = false;
    bool server_closed = false;

    client.set_open_callback([&]() { client_open = true; });
    server.set_open_callback([&]() { server_open = true; });
    client.set_close_callback([&](int) { client_closed = true; });
    server.set_close_callback([&](int) { server_closed = true; });

    server.set_message_callback([&](ws_opcode op, const std::vector<std::uint8_t>& p) {
        if (op == ws_opcode::text) {
            server_rx_text.assign(p.begin(), p.end());
        } else if (op == ws_opcode::pong) {
            server_got_pong = (std::string(p.begin(), p.end()) == "hb");
        }
    });

    assert(server.start_server_handshake().is_ok());
    assert(client.start_client_handshake("ws.example.test", "/chat", "dGhlIHNhbXBsZSBub25jZQ==")
               .is_ok());

    for (int i = 0; i < 20 && !(client_open && server_open); ++i) {
        loop.run_once(std::chrono::milliseconds(20));
    }
    assert(client_open && server_open);

    // Client sends masked UTF-8 text; Server sends Ping -> Client auto-replies Pong via control
    // budget
    assert(client.send_text("hello-websocket-adapter").is_ok());
    const std::vector<std::uint8_t> hb{'h', 'b'};
    assert(server.send_ping(hb).is_ok());

    for (int i = 0; i < 20 && (server_rx_text.empty() || !server_got_pong); ++i) {
        loop.run_once(std::chrono::milliseconds(20));
    }
    assert(server_rx_text == "hello-websocket-adapter");
    assert(server_got_pong);

    // Orderly close handshake
    assert(client.send_close(1000).is_ok());
    for (int i = 0; i < 20 && !(client_closed && server_closed); ++i) {
        loop.run_once(std::chrono::milliseconds(20));
    }
    assert(server_closed);

    cli_conn->close();
    srv_conn->close();
    ::close(sv[0]);
    ::close(sv[1]);
}

static void test_ws_subprotocol_and_permessage_deflate() {
    auto be = create_default_os_backend();
    fake_clock clk;
    event_loop loop(be.get(), &clk);

    int sv[2]{-1, -1};
    make_nonblocking_pair(sv);

    const io_token cli_tok{5, 1};
    const io_token srv_tok{6, 1};
    auto cli_conn = std::move(stream_conn::create(be.get(), &loop, sv[0], cli_tok).value());
    auto srv_conn = std::move(stream_conn::create(be.get(), &loop, sv[1], srv_tok).value());

    loop.set_completion_handler([&](const io_completion& c) {
        if (c.token == cli_tok)
            cli_conn->on_completion(c);
        else if (c.token == srv_tok)
            srv_conn->on_completion(c);
    });

    ws_stream_adapter client(cli_conn.get(), ws_role::client);
    ws_stream_adapter server(srv_conn.get(), ws_role::server);
    client.set_subprotocols({"chat.v2", "chat.v1"});
    server.set_subprotocols({"chat.v1", "metrics.v1"});
    client.set_enable_permessage_deflate(true, 64);
    server.set_enable_permessage_deflate(true, 64);

    bool client_open = false;
    bool server_open = false;
    std::string server_rx_text;
    std::vector<std::uint8_t> client_rx_bin;

    client.set_open_callback([&]() { client_open = true; });
    server.set_open_callback([&]() { server_open = true; });
    server.set_message_callback([&](ws_opcode op, const std::vector<std::uint8_t>& payload) {
        if (op == ws_opcode::text) {
            server_rx_text.assign(payload.begin(), payload.end());
        }
    });
    client.set_message_callback([&](ws_opcode op, const std::vector<std::uint8_t>& payload) {
        if (op == ws_opcode::binary) {
            client_rx_bin = payload;
        }
    });

    assert(server.start_server_handshake().is_ok());
    assert(client.start_client_handshake("localhost", "/chat", "dGhlIHNhbXBsZSBub25jZQ==").is_ok());

    for (int i = 0; i < 20 && !(client_open && server_open); ++i) {
        loop.run_once(std::chrono::milliseconds(20));
    }
    assert(client_open && server_open);
    assert(client.negotiated_subprotocol() == "chat.v1");
    assert(server.negotiated_subprotocol() == "chat.v1");
    assert(client.permessage_deflate_negotiated());
    assert(server.permessage_deflate_negotiated());

    std::string big_text;
    for (int i = 0; i < 64; ++i) {
        big_text += "kcenon-ws-permessage-deflate-rfc7692-payload-";
    }
    std::vector<std::uint8_t> big_bin(2048, 0xAB);
    assert(client.send_text(big_text).is_ok());
    assert(server.send_binary(big_bin).is_ok());

    for (int i = 0; i < 20 && (server_rx_text.empty() || client_rx_bin.empty()); ++i) {
        loop.run_once(std::chrono::milliseconds(20));
    }
    assert(server_rx_text == big_text);
    assert(client_rx_bin == big_bin);

    cli_conn->close();
    srv_conn->close();
    ::close(sv[0]);
    ::close(sv[1]);
}

static void test_http_and_ws_facades() {
    facade::http_facade::client_config bad_http{};
    bad_http.max_header_bytes = 0;
    assert(facade::http_facade::create_client(bad_http).is_err());

    facade::websocket_facade::server_config bad_ws{};
    bad_ws.max_connections = 0;
    assert(facade::websocket_facade::create_server(bad_ws).is_err());

    // Real loopback WebSocket server & HTTP client connect/lifecycle check
    facade::websocket_facade::server_config ok_ws{};
    ok_ws.bind_address = "127.0.0.1";
    ok_ws.port = 18080;
    auto wsrv = facade::websocket_facade::create_server(ok_ws);
    assert(wsrv.is_ok());
    assert(wsrv.value()->start(18080).is_ok());
    assert(wsrv.value()->is_running());

    facade::http_facade::client_config ok_http{};
    ok_http.host = "127.0.0.1";
    ok_http.port = 18080;
    auto hcli = facade::http_facade::create_client(ok_http);
    assert(hcli.is_ok());
    assert(hcli.value()->start("127.0.0.1", 18080).is_ok());
    assert(hcli.value()->stop().is_ok());
    assert(wsrv.value()->stop().is_ok());
}

int main() {
    test_http_client_adapter_over_socket();
    test_ws_stream_adapter_handshake_ping_pong_close();
    test_ws_subprotocol_and_permessage_deflate();
    test_http_and_ws_facades();
    std::cout << "PASS test_http_ws_adapters: HTTP/1.1 chunked over kqueue, WS "
                 "handshake+text+Ping/Pong+Close, http/ws facades\n";
    return 0;
}

#endif
