#ifndef WINDTUNNEL_H
#define WINDTUNNEL_H

#include "Framework.h"

#include <string>
#include <vector>

class Aeroplane;

//======================================================================================================================
/// Measures the whole aeroplane's lift, drag and pitching moment with PicaSim's own force code, by holding it at
/// each angle of attack in still air, high above the ground, and reading the forces it applies. The controls stay as
/// they are (so the elevator, flaps and throttle can be set first), and gravity and the wheels aren't included.
struct WindTunnelPoint
{
    float mAlpha;   ///< Angle of attack, degrees
    float mLift;    ///< N, upwards across the airflow
    float mDrag;    ///< N, along the airflow (negative if there's more thrust than drag)
    float mMoment;  ///< N m about the centre of mass, nose up positive
    float mCL;
    float mCD;
    float mCM;
};

struct WindTunnelSettings
{
    float mAirspeed = 10.0f;   ///< m/s
    float mMinAlpha = -10.0f;  ///< degrees
    float mMaxAlpha = 20.0f;
    float mStep = 1.0f;
    float mArea = 0.0f;        ///< The reference area and chord for the coefficients
    float mChord = 0.0f;
    int   mFirstSettleSteps = 240; ///< Physics steps to let things settle at the first angle
    int   mSettleSteps = 40;       ///< And at each angle after that
};

struct WindTunnelResult
{
    WindTunnelSettings mSettings;
    std::vector<WindTunnelPoint> mPoints;
    float mDensity = 0.0f;
    float mMass = 0.0f;

    /// From the slope of CM against CL where the flow is attached: the distance from the centre of mass to the
    /// neutral point, as a fraction of the chord (positive is stable). Only valid if mHasStaticMargin.
    bool  mHasStaticMargin = false;
    float mStaticMargin = 0.0f;

    /// Where CM crosses zero going up (nose down if it's pitched up more), with the controls as they are. Only valid
    /// if mHasTrim. mTrimSpeed is the airspeed at which the lift there would hold up the aeroplane's weight.
    bool  mHasTrim = false;
    float mTrimAlpha = 0.0f;
    float mTrimCL = 0.0f;
    float mTrimSpeed = 0.0f;
    float mTrimLD = 0.0f;

    float mMilliseconds = 0.0f;  ///< How long the measurement took

    std::string mProblem;
};

/// While one of these exists, the aeroplane is in standard sea level air with no wind. All the measurements use it,
/// so they never depend on the scenery being shown, on how high the aeroplane is held above it, or on the air blown
/// past to show the smoke.
class StandardAir
{
public:
    explicit StandardAir(Aeroplane& aeroplane);
    ~StandardAir();
    StandardAir(const StandardAir&) = delete;
    StandardAir& operator=(const StandardAir&) = delete;

    /// The density of the air the measurements use
    static float GetDensity();

private:
    bool    mHadUniformWind;
    Vector3 mUniformWind;
};

/// Measures one angle of attack at one airspeed, letting the wash, servos and propellers settle for numSteps physics
/// steps first. The aeroplane is left wherever the measurement put it.
WindTunnelPoint MeasureWindTunnelPoint(Aeroplane& aeroplane, float alpha, float airspeed, float area, float chord,
    int numSteps);

/// The same, but with the aeroplane's origin held this far above the ground, so in ground effect if it's low enough
WindTunnelPoint MeasureWindTunnelPointNearGround(Aeroplane& aeroplane, float alpha, float airspeed, float area,
    float chord, int numSteps, float height);

/// Runs the measurement. The aeroplane is left wherever the measurement put it, so the caller needs to put it back.
WindTunnelResult RunWindTunnel(Aeroplane& aeroplane, const WindTunnelSettings& settings);

/// The pitching moment when the aeroplane is flying at an airspeed with its lift holding up its weight: the angle of
/// attack for that lift is found first. A trimmed aeroplane has no pitching moment there.
struct TrimPoint
{
    bool  mFound = false;
    float mAlpha = 0.0f;   ///< degrees
    float mCL = 0.0f;
    float mCD = 0.0f;
    float mCM = 0.0f;
    std::string mProblem;
};

/// Measures the trim point at this airspeed, with the controls as they are. area and chord are the reference for the
/// coefficients. The aeroplane is left wherever the measurement put it.
TrimPoint MeasureTrimPoint(Aeroplane& aeroplane, float airspeed, float area, float chord);

/// The static margin near this angle of attack, from the change in CM and CL either side of it, as a fraction of
/// the chord (positive is stable). Returns false if the lift doesn't change there.
bool MeasureStaticMargin(Aeroplane& aeroplane, float airspeed, float alpha, float area, float chord,
    float& margin);

#endif
