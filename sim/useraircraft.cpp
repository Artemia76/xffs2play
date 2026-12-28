#include "sim/useraircraft.h"
#include "tools/simple_file_parser.h"

namespace xffs2play
{
    ///
    /// Default Constructor for User Aircraft
    /// This class give us data access on the player Aircraft
    ///
    CUserAircraft::CUserAircraft()
    {
        m_Log = CLogger::Instance();
        GroundSpeed = 0;
        TASSpeed = 0;
        m_XPModel = XPLMFindDataRef("sim/aircraft/view/acf_ICAO");
        m_XPType = XPLMFindDataRef("sim/aircraft/view/acf_author");
        m_XPAltitude = XPLMFindDataRef("sim/flightmodel/position/elevation");
        m_XPGroundAltitude = XPLMFindDataRef("sim/flightmodel/position/y_agl");
        m_XPHeading = XPLMFindDataRef("sim/flightmodel/position/psi");
        m_XPLongitude = XPLMFindDataRef("sim/flightmodel/position/longitude");
        m_XPLatitude= XPLMFindDataRef("sim/flightmodel/position/latitude");
        m_XPIASSpeed = XPLMFindDataRef("sim/flightmodel/position/indicated_airspeed2");
        m_XPGNDSpeed = XPLMFindDataRef("sim/flightmodel/position/groundspeed");
        m_XPTASSpeed = XPLMFindDataRef("sim/flightmodel/position/true_airspeed");
        m_XPPitch = XPLMFindDataRef("sim/flightmodel/position/true_theta");
        m_XPBank = XPLMFindDataRef("sim/flightmodel/position/true_phi");
        m_XPOnGround = XPLMFindDataRef("sim/flightmodel/failures/onground_any");
        m_XPSmoke = XPLMFindDataRef("sim/flightmodel/failures/smoking");
        m_XPThrottleEng = XPLMFindDataRef("sim/flightmodel/engine/ENGN_thro");
        m_XPStateEng = XPLMFindDataRef("sim/flightmodel/engine/ENGN_running");
        m_XPLandingLight = XPLMFindDataRef("sim/cockpit/electrical/landing_lights_on");
        m_XPBeaconLight = XPLMFindDataRef("sim/cockpit/electrical/beacon_lights_on");
        m_XPStrobeLight = XPLMFindDataRef("sim/cockpit/electrical/strobe_lights_on");
        m_XPNavLight = XPLMFindDataRef("sim/cockpit/electrical/nav_lights_on");
        m_XPTaxiLight = XPLMFindDataRef("sim/cockpit/electrical/taxi_light_on");
        m_XPGearPos = XPLMFindDataRef("sim/aircraft/parts/acf_gear_deploy");
		m_XPFlapsIndex = XPLMFindDataRef("sim/cockpit2/controls/flap_ratio");
        m_XPElevatorPos = XPLMFindDataRef("sim/cockpit2/controls/yoke_pitch_ratio");
        m_XPAileronPos = XPLMFindDataRef("sim/cockpit2/controls/yoke_roll_ratio");
        m_XPRudderPos = XPLMFindDataRef("sim/cockpit2/controls/yoke_heading_ratio");
        m_XPSpoilerPos = XPLMFindDataRef("sim/cockpit2/controls/speedbrake_ratio");
        m_XPSquawk = XPLMFindDataRef("sim/cockpit/radios/transponder_code");
        m_XPParkingBrake = XPLMFindDataRef("sim/cockpit2/controls/parking_brake_ratio");
        m_XPVariometer = XPLMFindDataRef("sim/cockpit2/gauges/indicators/vvi_fpm_pilot");
        m_XPSquawkMode = XPLMFindDataRef("sim/cockpit/radios/transponder_mode");
    }

    ///
    /// Desfault Destructor
    ///
    CUserAircraft::~CUserAircraft()
    {
    }

    ///
    /// Add Specific player data for protobuf datagram
    ///
    void CUserAircraft::ToAirData(AirData& pData) const
    {
        CAircraftState::ToAirData(pData);
        pData.set_tasspeed(TASSpeed);
        pData.set_gndspeed(GroundSpeed);
    }

    ///
    /// Get Specific data from protobuf for player aircraft
    ///
    void CUserAircraft::FromAirData(const AirData& pData)
    {
        CAircraftState::FromAirData(pData);
        TASSpeed = pData.tasspeed();
        GroundSpeed = pData.gndspeed();
    }

    ///
    /// Read a byte array dataref as a string; the result is always terminated
    ///
    std::string CUserAircraft::ReadString(XPLMDataRef pDataRef, int pMaxLength)
    {
        std::string buffer(static_cast<size_t>(pMaxLength), char(0));
        int copied = XPLMGetDatab(pDataRef, &buffer[0], 0, pMaxLength);
        if (copied < 0) copied = 0;
        buffer.resize(static_cast<size_t>(copied));
        return buffer.substr(0, buffer.find(char(0)));
    }

    ///
    /// Read Player Aicraft data from X-Plane
    ///
    void CUserAircraft::Update()
    {
        TimeStamp = Now();
        // Another aircraft is known by its file: some have no description at all (Robinson R22, RV-10...)
        // XPLMGetNthAircraftModel requires 256 and 512 bytes
        char FileName[256] = "", AircraftPath[512] = "";
        XPLMGetNthAircraftModel(0, FileName, AircraftPath);
        if (m_AircraftPath != AircraftPath)
        {
            ReadDataFromACF();
            m_AircraftPath = AircraftPath;
        }
        Model = ReadString(m_XPModel, 40);
        Type = ReadString(m_XPType, 500);
        Altitude = XPLMGetDatad(m_XPAltitude) * M_2_FEET;//Convert to feet
        GroundAltitude = Altitude - (XPLMGetDataf(m_XPGroundAltitude) * M_2_FEET);
        Heading = XPLMGetDataf(m_XPHeading);
        Longitude = XPLMGetDatad(m_XPLongitude);
        Latitude = XPLMGetDatad(m_XPLatitude);
        IASSpeed = XPLMGetDataf(m_XPIASSpeed);
        TASSpeed = XPLMGetDataf(m_XPTASSpeed)*1.94384;
        GroundSpeed = XPLMGetDataf(m_XPGNDSpeed)*1.94384;
        Pitch = -XPLMGetDataf(m_XPPitch);
        Bank = -XPLMGetDataf(m_XPBank);
        OnGround = static_cast<bool>(XPLMGetDatai(m_XPOnGround));
        float ParkingBrakeRatio = XPLMGetDataf(m_XPParkingBrake);
        ParkingBrakePos = ParkingBrakeRatio;
        if (ParkingBrakeRatio > 0.5) ParkingBrake =true;
        else ParkingBrake = false;
        Smoke =static_cast<bool>(XPLMGetDatai(m_XPSmoke));
        float _throttle[4];
        XPLMGetDatavf(m_XPThrottleEng, _throttle, 0, 4);
        ThrottleEng1 = static_cast<uint32_t>(_throttle[0] * 100);
        ThrottleEng2 = static_cast<uint32_t>(_throttle[1] * 100);
        ThrottleEng3 = static_cast<uint32_t>(_throttle[2] * 100);
        ThrottleEng4 = static_cast<uint32_t>(_throttle[3] * 100);
        int _stateEngine[4];
        XPLMGetDatavi(m_XPStateEng, _stateEngine, 0, 4);
        StateEng1 = static_cast<bool>(_stateEngine[0]);
        StateEng2 = static_cast<bool>(_stateEngine[1]);
        StateEng3 = static_cast<bool>(_stateEngine[2]);
        StateEng4 = static_cast<bool>(_stateEngine[3]);
        LandingLight = static_cast<bool>(XPLMGetDatai(m_XPLandingLight));
        BeaconLight = static_cast<bool>(XPLMGetDatai(m_XPBeaconLight));
        StrobeLight = static_cast<bool>(XPLMGetDatai(m_XPStrobeLight));
        NavLight = static_cast<bool>(XPLMGetDatai(m_XPNavLight));
        RecoLight = StrobeLight;
        TaxiLight = static_cast<bool>(XPLMGetDatai(m_XPTaxiLight));
        float plane_gear_deploy[5];
        XPLMGetDatavf(m_XPGearPos, plane_gear_deploy, 0, 5);
        GearPos = static_cast<bool>(plane_gear_deploy[0]);
        ElevatorPos = XPLMGetDataf(m_XPElevatorPos);
        AileronPos = XPLMGetDataf(m_XPAileronPos);
        RudderPos = XPLMGetDataf(m_XPRudderPos);
        SpoilerPos = XPLMGetDataf(m_XPSpoilerPos);
        Squawk = XPLMGetDatai(m_XPSquawk);
        Vario = XPLMGetDataf(m_XPVariometer);
		FlapsIndex = static_cast<int>(XPLMGetDataf(m_XPFlapsIndex)*3.0);
		SquawkMode = XPLMGetDatai(m_XPSquawkMode);
    }

    ///
    /// read Missing data directly on the model Aircraft file (ACF) used
    /// by the player
    ///
    void CUserAircraft::ReadDataFromACF()
    {
        int PlaneCount=0;
        std::string Desc;
        // XPLMGetNthAircraftModel requires 256 and 512 bytes
        char FileName[256], AircraftPath[512];
        XPLMCountAircraft(&PlaneCount, 0, 0);
        Title="";
        Desc="";
        Category="";
        if (PlaneCount > 0)
        {
            XPLMGetNthAircraftModel(0, FileName, AircraftPath);

#ifdef XFFS_DEBUG
            m_Log->Log(_("FileName=") + std::string(FileName) + _(" AircraftPath = ") + std::string(AircraftPath), LEVEL_DEBUG);
#endif
            simple_file_parser parser;
            parser.set_single_char_tokens(" ");
            if (parser.open(AircraftPath))
            {
#ifdef XFFS_DEBUG
                m_Log->Log(_("Loading ACF OK"), LEVEL_DEBUG);
#endif
                // The three keys sit in the header: stop reading the (large) file once found
                int Found = 0;
                while (!parser.eof() && (Found < 3))
                {
                    if (parser.get_next_line())
                    {
                        if (parser.get_num_tokens()>=3)
                        {
                            if (parser.get_token(1)=="acf/_name")
                            {
                                ++Found;
                                Title = parser.get_token(2);
                                for (int i=3; i<parser.get_num_tokens();i++)
                                {
                                    Title += _(" ") + parser.get_token(i);
                                }

#ifdef XFFS_DEBUG
                                m_Log->Log(_("Title = ") + Title, LEVEL_DEBUG);
#endif
                            }
                            if (parser.get_token(1)=="acf/_is_helicopter")
                            {
                                ++Found;
                                if (parser.get_token_uint(2) >0)
                                {
                                    Category = "Helicopter";
                                }
                                else
                                {
                                    Category = "Airplane";
                                }
                            }
                            if (parser.get_token(1)=="acf/_descrip")
                            {
                                ++Found;
                                Desc = parser.get_token(2);
                                for (int i=3; i<parser.get_num_tokens();i++)
                                {
                                    Desc += _(" ") + parser.get_token(i);
                                }
#ifdef XFFS_DEBUG
                                m_Log->Log(_("Description = ") + Desc, LEVEL_DEBUG);
#endif
                            }
                        }
                    }
                }
            }
            if (Title.length() < 3) Title = Desc;
        }
#ifdef XFFS_DEBUG
                                m_Log->Log(_("End of ACF scan"), LEVEL_DEBUG);
#endif
    }
}
