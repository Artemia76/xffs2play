/****************************************************************************
**
** Copyright (C) 2018 FSFranceSimulateur team.
** Contact: https://github.com/Artemia76/xffs2play
**
** XFFS2Play is free software; you can redistribute it and/or modify
** it under the terms of the GNU General Public License as published by
** the Free Software Foundation; either version 3 of the License, or
** (at your option) any later version.
**
** XFFS2Play is distributed in the hope that it will be useful,
** but WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
** GNU General Public License for more details.
**
** The license is as published by the Free Software
** Foundation and appearing in the file LICENSE.GPL3
** included in the packaging of this software. Please review the following
** information to ensure the GNU General Public License requirements will
** be met: https://www.gnu.org/licenses/gpl-3.0.html.
****************************************************************************/

// Shutdown test of UDPServer, without X-Plane (the few XPLM functions of the logger are stubbed).
//  1. DISC sent just before the shutdown reaches the client.
//  2. The server stops while datagrams keep coming in: a datagram completed just before the
//     cancellation used to start a new receive, and the destructor waited for ever.

#include <asio.hpp>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "net/proto.h"
#include "net/udpserver.h"

XPLM_API void XPLMDebugString(const char*) {}
XPLM_API void XPLMRegisterFlightLoopCallback(XPLMFlightLoop_f, float, void*) {}
XPLM_API void XPLMUnregisterFlightLoopCallback(XPLMFlightLoop_f, void*) {}

using namespace xffs2play;
using asio::ip::udp;
using Clock = std::chrono::steady_clock;

namespace
{
    constexpr unsigned short PORT = 47555;      // not 47500: X-Plane may be running
    constexpr int CYCLES = 500;
    constexpr int SENDERS = 3;
    constexpr int HANG_SECONDS = 5;

    const udp::endpoint SERVER(asio::ip::address_v4::loopback(), PORT);

    std::atomic<int> g_Cycle{ 0 };
    std::atomic<Clock::rep> g_StopStarted{ 0 };  // 0: no shutdown in progress

    /// Destroy the server under the eye of the watchdog
    void Stop(std::unique_ptr<UDPServer>& pServer)
    {
        g_StopStarted = Clock::now().time_since_epoch().count();
        pServer.reset();
        g_StopStarted = 0;
    }

    /// A blocked join cannot be interrupted: report it and leave the process
    void Watchdog(const std::atomic<bool>& pDone)
    {
        while (!pDone)
        {
            const Clock::rep started = g_StopStarted;
            if (started != 0 &&
                Clock::now() - Clock::time_point(Clock::duration(started)) > std::chrono::seconds(HANG_SECONDS))
            {
                std::printf("FAILED: shutdown blocked at cycle %d\n", g_Cycle.load());
                std::fflush(stdout);
                std::_Exit(1);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }

    /// Wait for a datagram whose first byte is pCode
    bool WaitFor(udp::socket& pSocket, uint8_t pCode)
    {
        const auto limit = Clock::now() + std::chrono::seconds(2);
        while (Clock::now() < limit)
        {
            char data[64];
            std::error_code ec;
            const std::size_t size = pSocket.receive(asio::buffer(data), 0, ec);
            if (!ec && size > 0 && static_cast<uint8_t>(data[0]) == pCode) return true;
            if (ec) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return false;
    }

    bool TestDisc()
    {
        asio::io_context context;
        udp::socket client(context, udp::endpoint(asio::ip::address_v4::loopback(), 0));
        client.connect(SERVER);
        client.non_blocking(true);

        auto server = std::make_unique<UDPServer>(PORT);
        client.send(asio::buffer(std::string(5, static_cast<char>(PING))));
        if (!WaitFor(client, PONG)) { std::printf("FAILED: no PONG\n"); return false; }

        // The datagram is queued right after the PONG is posted
        ClientMessage message;
        const auto limit = Clock::now() + std::chrono::seconds(2);
        while (!server->PopMessage(message))
        {
            if (Clock::now() > limit) { std::printf("FAILED: PING not queued\n"); return false; }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        server->SendToClient(std::string(1, static_cast<char>(DISC)), message.second);
        Stop(server);
        if (!WaitFor(client, DISC)) { std::printf("FAILED: DISC lost at shutdown\n"); return false; }
        std::printf("OK: DISC received after the shutdown\n");
        return true;
    }

    bool TestStopUnderLoad()
    {
        std::atomic<bool> done{ false };
        std::vector<std::thread> senders;
        for (int i = 0; i < SENDERS; ++i)
        {
            senders.emplace_back([&done]()
            {
                asio::io_context context;
                udp::socket socket(context, udp::endpoint(asio::ip::address_v4::loopback(), 0));
                const std::string frame(5, static_cast<char>(DATA));
                std::error_code ec;  // errors are expected while the server is down
                while (!done) socket.send_to(asio::buffer(frame), SERVER, 0, ec);
            });
        }
        std::size_t received = 0;
        for (g_Cycle = 1; g_Cycle <= CYCLES; ++g_Cycle)
        {
            auto server = std::make_unique<UDPServer>(PORT);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            ClientMessage message;
            while (server->PopMessage(message)) ++received;
            Stop(server);
        }
        done = true;
        for (auto& sender : senders) sender.join();
        if (received == 0) { std::printf("FAILED: no datagram received, nothing tested\n"); return false; }
        std::printf("OK: %d shutdowns under load, %zu datagrams received\n", CYCLES, received);
        return true;
    }
}

int main()
{
    CLogger::Instance();    // created on the main thread, as in the plugin
    std::atomic<bool> done{ false };
    std::thread watchdog(Watchdog, std::cref(done));
    bool ok = false;
    try
    {
        ok = TestDisc() && TestStopUnderLoad();
    }
    catch (const std::exception& e)
    {
        std::printf("FAILED: %s\n", e.what());
    }
    done = true;
    watchdog.join();
    CLogger::Kill();
    return ok ? 0 : 1;
}
