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

#include "sim/aircraft.h"
#include "tools/geo.h"

#include <cstdio>

namespace xffs2play
{
    XPLMDataRef CAircraft::s_UserLatitude = nullptr;
    XPLMDataRef CAircraft::s_UserLongitude = nullptr;

    ///
    /// Create the XPMP2 aircraft; it stays hidden until the first position arrives
    ///
    CAircraft::CAircraft(uint32_t pObjectID, const std::string& pCallSign, const AIResol& pAircraft) :
        XPMP2::Aircraft(),
        m_ObjectID(pObjectID),
        m_CallSign(pCallSign),
        m_CGHeight(pAircraft.cgheight()),
        m_Log(CLogger::Instance()),
        m_GearAnim(milliseconds(5000)),
        m_FlapsAnim(milliseconds(5000)),
        m_SpoilersAnim(milliseconds(5000))
    {
        if (s_UserLatitude == nullptr)
        {
            s_UserLatitude = XPLMFindDataRef("sim/flightmodel/position/latitude");
            s_UserLongitude = XPLMFindDataRef("sim/flightmodel/position/longitude");
        }
        m_TerrRef = XPLMCreateProbe(xplm_ProbeY);
        m_TerrData.structSize = sizeof(XPLMProbeInfo_t);
        m_Trajectory.setClockOffset(timespan(0));

        // Throws std::runtime_error if no CSL model at all is available
        Create(pAircraft.model(), pAircraft.airline(), "", 0, "", nullptr, pCallSign);
        SetVisible(false);
        std::snprintf(acInfoTexts.flightNum, sizeof(acInfoTexts.flightNum), "%s", pCallSign.c_str());
        std::snprintf(acInfoTexts.icaoAcType, sizeof(acInfoTexts.icaoAcType), "%s", acIcaoType.c_str());
        label = m_CallSign;
        m_Log->Log(_("Aircraft ") + m_CallSign + _(" created with CSL model ") + GetModelName()
                   + _(" (ICAO ") + acIcaoType + _(", airline ") + acIcaoAirline + _(")"), LEVEL_INFO);
    }

    CAircraft::~CAircraft()
    {
        XPLMDestroyProbe(m_TerrRef);
#ifdef XFFS_DEBUG
        m_Log->Log(_("CAircraft: destruction of plane ") + std::to_string(m_ObjectID), LEVEL_DEBUG);
#endif
    }

    ///
    /// Label color sent by the client (CALLSIGN_COLOR)
    ///
    void CAircraft::SetLabelColor(const Color& pColor)
    {
        float rgb[3];
        pColor.getFloat(rgb);
        colLabel[0] = rgb[0];
        colLabel[1] = rgb[1];
        colLabel[2] = rgb[2];
        colLabel[3] = 1.0f;
    }

    ///
    /// Called by XPMP2 on every flight loop: move the aircraft and update its configuration
    ///
    void CAircraft::UpdatePosition(float /*pElapsedSinceLastCall*/, int /*pFlCounter*/)
    {
        if (!m_Spawned) return;

        // No model could be loaded at all: XPMP2 would crash when drawing the aircraft
        if (GetModel() == nullptr)
        {
            if (IsVisible())
            {
                m_Log->Log(_("Aircraft ") + m_CallSign + _(" hidden: no CSL model could be loaded"), LEVEL_ERROR);
                SetVisible(false);
                bClampToGround = false;
            }
            return;
        }

        // Discrete states are taken as received
        m_AIData.CopyConfigurationFrom(m_Data);
        const TrajectoryPoint& point = m_Trajectory.advance(steady_clock::now());
        m_AIData.Altitude = point.Altitude;
        m_AIData.Latitude = point.Latitude;
        m_AIData.Longitude = point.Longitude;
        m_AIData.Heading = point.Heading;
        m_AIData.Pitch = point.Pitch;
        m_AIData.Bank = point.Bank;

        double altitude = m_AIData.Altitude;
        if (m_Data.OnGround && !DisableAltCorrection)
        {
            altitude = GroundCorrectedAltitude();
            m_AIData.Altitude = altitude;
            // After the take-off, the altitude of the peer is reached progressively
            m_Trajectory.setAltitude(altitude);
        }
        SetLocation(m_AIData.Latitude, m_AIData.Longitude, altitude);
        SetOnGrnd(m_Data.OnGround);
        bClampToGround = m_Data.OnGround;
        SetHeading(static_cast<float>(m_AIData.Heading));
        SetPitch(static_cast<float>(-m_AIData.Pitch));
        SetRoll(static_cast<float>(-m_AIData.Bank));

        SetGearRatio(static_cast<float>(m_GearAnim.getStage(static_cast<double>(m_AIData.GearPos))));
        SetFlapRatio(static_cast<float>(m_FlapsAnim.getStage(static_cast<double>(m_AIData.FlapsIndex) / 3.0)));
        const float spoilers = static_cast<float>(m_SpoilersAnim.getStage(m_AIData.SpoilerPos / 100.0));
        SetSpoilerRatio(spoilers);
        SetSpeedbrakeRatio(spoilers);
        SetThrustRatio(m_AIData.StateEng1 > 0 ? static_cast<float>(m_AIData.ThrottleEng1) * 0.009f + 0.1f : 0.0f);
        SetYokePitchRatio(static_cast<float>(m_AIData.ElevatorPos));
        SetYokeRollRatio(static_cast<float>(m_AIData.AileronPos));
        SetYokeHeadingRatio(static_cast<float>(m_AIData.RudderPos));
        SetLightsBeacon(m_AIData.BeaconLight != 0);
        SetLightsLanding(m_AIData.LandingLight != 0);
        SetLightsNav(m_AIData.NavLight != 0);
        SetLightsStrobe(m_AIData.StrobeLight != 0);
        SetLightsTaxi(m_AIData.TaxiLight != 0);

        // Peers are always shown on TCAS unless their transponder is explicitly in standby
        acRadar.code = m_AIData.Squawk;
        acRadar.mode = (m_AIData.SquawkMode == xpmpTransponderMode_Standby) ? xpmpTransponderMode_Standby
                     : (m_AIData.SquawkMode >= xpmpTransponderMode_ModeA && m_AIData.SquawkMode <= xpmpTransponderMode_ModeS_TARA)
                         ? static_cast<XPMPTransponderMode>(m_AIData.SquawkMode)
                         : xpmpTransponderMode_ModeC;

        m_Distance = Distance(XPLMGetDatad(s_UserLatitude), XPLMGetDatad(s_UserLongitude),
                              m_AIData.Latitude, m_AIData.Longitude, 'N');
        UpdateLabel();
    }

    ///
    /// Altitude [ft] of the aircraft resting on the terrain below it
    ///
    double CAircraft::GroundCorrectedAltitude()
    {
        double x, y, z;
        XPLMWorldToLocal(m_AIData.Latitude, m_AIData.Longitude, m_AIData.Altitude * 0.3048, &x, &y, &z);
        if (XPLMProbeTerrainXYZ(m_TerrRef, static_cast<float>(x), 0, static_cast<float>(z), &m_TerrData) != xplm_ProbeHitTerrain)
            return m_AIData.Altitude;
        double gndLat, gndLon, gndAlt;
        XPLMLocalToWorld(x, m_TerrData.locationY, z, &gndLat, &gndLon, &gndAlt);
        return gndAlt / 0.3048 + m_CGHeight + 0.5;
    }

    ///
    /// Label drawn by XPMP2: callsign and distance from the user aircraft
    ///
    void CAircraft::UpdateLabel()
    {
        char buffer[64];
        std::snprintf(buffer, sizeof(buffer), "%s  %.1f NM", m_CallSign.c_str(), m_Distance);
        label = buffer;
    }

    ///
    /// Network update: store the new state and predict the trajectory from it.
    /// The times are at the local clock: FFS2Play has already corrected them.
    ///
    void CAircraft::FromAirData(const AirData& pAirData)
    {
        CAircraftState state;
        state.FromAirData(pAirData);
        TrajectoryPoint point;
        point.Altitude = state.Altitude;
        point.Latitude = state.Latitude;
        point.Longitude = state.Longitude;
        point.Heading = state.Heading;
        point.Pitch = state.Pitch;
        point.Bank = state.Bank;
        point.GroundSpeed = pAirData.gndspeed();
        point.VerticalSpeed = state.Vario;

        const steady_clock::time_point now = steady_clock::now();
        const CTrajectory::Result result = m_Trajectory.addPoint(state.TimeStamp, point, now);
        if (result == CTrajectory::Result::LATE) return;
        // Clock of this computer set back: FFS2Play and the plugin still share it
        if (result == CTrajectory::Result::RESTARTED) m_Trajectory.setClockOffset(timespan(0));
        m_Data = state;
        // First position: show the aircraft where it is
        if (!m_Spawned)
        {
            m_AIData = m_Data;
            m_Trajectory.start(point, now);
            m_Spawned = true;
            SetVisible(true);
        }
        m_Trajectory.retarget(Now(), now);
    }
}
