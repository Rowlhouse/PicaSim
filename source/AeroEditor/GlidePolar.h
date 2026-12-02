#ifndef GLIDEPOLAR_H
#define GLIDEPOLAR_H

#include <string>
#include <vector>

class Aeroplane;
class EditorController;

//======================================================================================================================
/// The glide polar: how fast the aeroplane sinks, and its glide ratio, at each airspeed in a steady glide, with the
/// controls as they are (so flaps count). It uses PicaSim's own aerodynamics, as the wind tunnel does.
struct GlidePoint
{
    float mSpeed = 0.0f;      ///< Airspeed, m/s
    bool  mFound = false;     ///< False if it can't glide steadily at this speed (it would stall, or can't trim)
    float mSink = 0.0f;       ///< m/s, downwards
    float mLD = 0.0f;         ///< The glide ratio
    float mAlpha = 0.0f;      ///< Angle of attack, degrees
    float mElevator = 0.0f;   ///< The elevator (channel 1) that trims it, if trimming
    std::string mProblem;
};

struct GlidePolarSettings
{
    float mMinSpeed = 5.0f;   ///< m/s
    float mMaxSpeed = 25.0f;
    int   mNumSpeeds = 21;
    bool  mTrim = true;       ///< Move the elevator to trim at each speed, rather than leaving it as it is
    float mArea = 0.0f;       ///< The reference area and chord, for the coefficients used along the way
    float mChord = 0.0f;
    int   mSettleSteps = 40;      ///< Physics steps to let things settle at each angle
    int   mNewSpeedSettleSteps = 120; ///< And at the first angle for each speed
    int   mNewElevatorSettleSteps = 60; ///< And after moving the elevator
};

struct GlidePolarResult
{
    GlidePolarSettings mSettings;
    std::vector<GlidePoint> mPoints;   ///< In order of speed
    bool  mHasMinSink = false;
    float mMinSinkSpeed = 0.0f;
    float mMinSink = 0.0f;
    bool  mHasBestGlide = false;
    float mBestGlideSpeed = 0.0f;
    float mBestLD = 0.0f;
    float mMilliseconds = 0.0f;
    std::string mProblem;
};

/// Works out the glide polar, with the controls as they are, apart from the elevator when trimming, which is moved
/// at each speed. The elevator is put back afterwards, but the aeroplane is left wherever the measurement put it.
GlidePolarResult RunGlidePolar(Aeroplane& aeroplane, EditorController& controller, const GlidePolarSettings& settings);

#endif
