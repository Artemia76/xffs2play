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

// Test of CTrajectory: turns and climbs of a peer, datagrams lost, late or with an inaccurate time

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "sim/trajectory.h"

using namespace xffs2play;

namespace
{
    const double PI = 3.14159265358979323846, SPEED = 120, METRES_PER_DEGREE = 111120, LATITUDE = 45;
    const double EAST_DEGREE = METRES_PER_DEGREE * std::cos(LATITUDE * PI / 180);

    steady_clock::time_point At(double pMs)
    {
        return steady_clock::time_point(duration_cast<steady_clock::duration>(duration<double, std::milli>(pMs)));
    }
    datetime Wall(double pMs) { return datetime(milliseconds(1700000000000LL + std::llround(pMs))); }

    struct State { double North = 0, East = 0, Up = 0, Climb = 0, Heading = 0, Bank = 0; };

    /// Real flight, one state per millisecond (metres, degrees)
    std::vector<State> Flight(int pDuration)
    {
        const double banks[] = { 0, 35, -35, 0, 20, -45 };
        const double climbs[] = { 0, 8, -8, 0 };
        std::vector<State> states;
        State s;
        for (int time = 0; time < pDuration; time++)
        {
            states.push_back(s);
            s.Bank += std::clamp((banks[(time / 4000) % 6] - s.Bank) * 2, -15.0, 15.0) * 0.001;
            s.Climb += (climbs[(time / 5000) % 4] - s.Climb) * 0.001;
            s.Heading += 9.81 * std::tan(s.Bank * PI / 180) / SPEED * 180 / PI * 0.001;
            s.North += SPEED * std::cos(s.Heading * PI / 180) * 0.001;
            s.East += SPEED * std::sin(s.Heading * PI / 180) * 0.001;
            s.Up += s.Climb * 0.001;
        }
        return states;
    }

    State StateAt(const std::vector<State>& pFlight, double pMs)
    {
        const size_t i = static_cast<size_t>(pMs);
        const double part = pMs - static_cast<double>(i);
        const auto mix = [&](double State::* f) { return pFlight[i].*f + (pFlight[i + 1].*f - pFlight[i].*f) * part; };
        return { mix(&State::North), mix(&State::East), mix(&State::Up), mix(&State::Climb), mix(&State::Heading), mix(&State::Bank) };
    }

    double Percentile99(std::vector<double> pValues)
    {
        std::sort(pValues.begin(), pValues.end());
        return pValues[pValues.size() * 99 / 100];
    }

    /// Mean error [m], jump of speed [m/s] and error of bank [degrees] exceeded by 1 % of the frames: below the limits?
    bool Manoeuvre(const char* pName, int pInterval, double pLoss, double pJitter, double pMaxError, double pMaxJump, double pMaxBank)
    {
        const int duration = 60000;
        const double frame = 1000.0 / 60;
        const std::vector<State> flight = Flight(duration + 1000);
        uint32_t seed = 1;
        const auto random = [&]() { seed = seed * 1103515245u + 12345u; return ((seed >> 16) & 0x7fff) / 32768.0; };
        struct Datagram { double Arrival, Stamp; State Real; };
        std::vector<Datagram> datagrams;
        for (int sent = 0; sent < duration; sent += pInterval)
        {
            const double lost = random(), net = random(), stamp = random();
            if (lost >= pLoss) datagrams.push_back({ sent + 40 + net * pJitter, sent + (stamp - 0.5) * 16, flight[static_cast<size_t>(sent)] });
        }
        std::stable_sort(datagrams.begin(), datagrams.end(), [](const Datagram& a, const Datagram& b) { return a.Arrival < b.Arrival; });

        CTrajectory trajectory;
        trajectory.setClockOffset(timespan(0));
        std::vector<double> jumps, banks;
        double sum = 0, last[3][3] = {};
        size_t next = 0;
        bool started = false;
        for (double time = frame; time < duration; time += frame)
        {
            for (; next < datagrams.size() && datagrams[next].Arrival <= time; next++)
            {
                const State& real = datagrams[next].Real;
                TrajectoryPoint point;
                point.Latitude = LATITUDE + real.North / METRES_PER_DEGREE;
                point.Longitude = 2 + real.East / EAST_DEGREE;
                point.Altitude = 3000 + real.Up / 0.3048;
                point.Heading = std::fmod(real.Heading + 3600, 360.0);
                point.Bank = real.Bank;
                point.GroundSpeed = SPEED * 3600 / 1852;
                point.VerticalSpeed = real.Climb / 0.3048 * 60;
                if (trajectory.addPoint(Wall(datagrams[next].Stamp), point, At(time)) != CTrajectory::Result::ACCEPTED) continue;
                if (!started) trajectory.start(point, At(time));
                started = true;
                trajectory.retarget(Wall(time), At(time));
            }
            if (!started) continue;
            const TrajectoryPoint shown = trajectory.advance(At(time));
            const State real = StateAt(flight, time);
            const double error[3] = { (shown.Latitude - LATITUDE) * METRES_PER_DEGREE - real.North,
                                      (shown.Longitude - 2) * EAST_DEGREE - real.East, (shown.Altitude - 3000) * 0.3048 - real.Up };
            double jump[3];
            for (int i = 0; i < 3; i++)
            {
                last[0][i] = last[1][i];
                last[1][i] = last[2][i];
                last[2][i] = error[i];
                jump[i] = (last[2][i] - 2 * last[1][i] + last[0][i]) / frame * 1000;
            }
            if (time < 3000) continue;
            sum += std::hypot(error[0], error[1], error[2]);
            jumps.push_back(std::hypot(jump[0], jump[1], jump[2]));
            banks.push_back(std::fabs(shown.Bank - real.Bank));
        }
        const double mean = sum / static_cast<double>(jumps.size()), jump = Percentile99(jumps), bank = Percentile99(banks);
        const bool ok = mean < pMaxError && jump < pMaxJump && bank < pMaxBank;
        std::printf("%s: %s, mean error %.2f m, speed jump %.2f m/s, bank error %.2f degrees\n", ok ? "OK" : "FAILED", pName, mean, jump, bank);
        return ok;
    }

    bool Check(const char* pName, bool pResult)
    {
        std::printf("%s: %s\n", pResult ? "OK" : "FAILED", pName);
        return pResult;
    }

    /// The altitude given on the ground is left without jump after the take-off, then the data stop
    bool GroundAndSilence()
    {
        CTrajectory trajectory;
        trajectory.setClockOffset(timespan(0));
        TrajectoryPoint point;
        point.Latitude = LATITUDE;
        point.Altitude = 110;
        double previous = 100;
        bool smooth = true;
        for (int time = 0; time <= 4000; time += 20)
        {
            if (time % 200 == 0)
            {
                point.Latitude = LATITUDE + 0.05 * time / METRES_PER_DEGREE;
                trajectory.addPoint(Wall(time), point, At(time));
                if (time == 0) trajectory.start(point, At(time));
                trajectory.retarget(Wall(time), At(time));
            }
            double altitude = trajectory.advance(At(time)).Altitude;
            if (time < 2000) trajectory.setAltitude(altitude = 100);
            smooth = smooth && altitude >= previous - 0.001 && altitude - previous < 0.8;
            previous = altitude;
        }
        bool ok = Check("take-off", smooth && std::fabs(previous - 110) < 0.1);
        ok &= Check("same time ignored", trajectory.addPoint(Wall(4000), point, At(4010)) == CTrajectory::Result::LATE);
        const double moving = trajectory.advance(At(7000)).Latitude, stopped = trajectory.advance(At(9500)).Latitude;
        ok &= Check("silence", moving > point.Latitude && stopped > moving
                               && std::fabs(trajectory.advance(At(20000)).Latitude - stopped) < 1e-7);
        return ok;
    }
}

int main()
{
    bool ok = true;
    ok &= Manoeuvre("200 ms", 200, 0, 5, 0.45, 1, 5.5);
    ok &= Manoeuvre("100 ms", 100, 0, 5, 0.35, 1, 3);
    ok &= Manoeuvre("50 ms", 50, 0, 5, 0.3, 1, 1.7);
    ok &= Manoeuvre("200 ms, 10 % lost", 200, 0.1, 30, 0.5, 1, 7);
    ok &= Manoeuvre("50 ms, 10 % lost", 50, 0.1, 30, 0.35, 1, 2.2);
    ok &= GroundAndSilence();
    return ok ? 0 : 1;
}
