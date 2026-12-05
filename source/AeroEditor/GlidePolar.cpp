#include "GlidePolar.h"
#include "EditorHost.h"
#include "WindTunnel.h"

#include "Aeroplane.h"
#include "AeroplanePhysics.h"
#include "EntityManager.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace
{
//======================================================================================================================
/// A steady glide at one speed, with the controls as they are: the angle of attack where the lift balances the weight
/// across the flight path, which is tilted down by the glide angle that the drag gives
struct Glide
{
    bool  mFound = false;
    float mAlpha = 0.0f;
    float mCL = 0.0f;
    float mCD = 0.0f;
    float mCM = 0.0f;
    std::string mProblem;
};

//======================================================================================================================
Glide SolveGlide(Aeroplane& aeroplane, float speed, float area, float chord, float weight, float alphaGuess,
    int firstSettle, int settle)
{
    Glide glide;
    const float q = 0.5f * aeroplane.GetAirDensity() * speed * speed;

    // The secant method on the angle of attack, updating the glide angle (and so the lift needed) as it goes
    float a0 = alphaGuess;
    WindTunnelPoint p0 = MeasureWindTunnelPoint(aeroplane, a0, speed, area, chord, firstSettle);
    float a1 = alphaGuess + 1.0f;
    WindTunnelPoint p1 = MeasureWindTunnelPoint(aeroplane, a1, speed, area, chord, settle);
    for (int i = 0 ; i != 10 ; ++i)
    {
        float gamma = p1.mCL > 0.0f ? atanf(std::max(p1.mCD, 0.0f) / p1.mCL) : 0.0f;
        float requiredCL = weight * cosf(gamma) / (q * area);
        if (fabsf(p1.mCL - requiredCL) < 1e-3f)
        {
            glide.mFound = true;
            glide.mAlpha = p1.mAlpha;
            glide.mCL = p1.mCL;
            glide.mCD = p1.mCD;
            glide.mCM = p1.mCM;
            return glide;
        }
        float slope = (p1.mCL - p0.mCL) / (a1 - a0);
        if (slope < 0.005f)
        {
            // Past the top of the lift curve, or close to it
            glide.mProblem = "Stalls";
            return glide;
        }
        float next = a1 + (requiredCL - p1.mCL) / slope;
        next = ClampToRange(next, a1 - 4.0f, a1 + 4.0f);
        if (next > 30.0f || next < -15.0f)
        {
            glide.mProblem = next > 30.0f ? "Stalls" : "Too fast";
            return glide;
        }
        a0 = a1;
        p0 = p1;
        a1 = next;
        p1 = MeasureWindTunnelPoint(aeroplane, a1, speed, area, chord, settle);
    }
    glide.mProblem = "Couldn't find a steady glide";
    return glide;
}

//======================================================================================================================
/// The lowest point of a parabola through three points, for refining the best of a set of samples
bool ParabolaPeak(float x0, float y0, float x1, float y1, float x2, float y2, float& x, float& y)
{
    float d = (x0 - x1) * (x0 - x2) * (x1 - x2);
    if (fabsf(d) < 1e-9f)
        return false;
    float a = (x2 * (y1 - y0) + x1 * (y0 - y2) + x0 * (y2 - y1)) / d;
    float b = (x2 * x2 * (y0 - y1) + x1 * x1 * (y2 - y0) + x0 * x0 * (y1 - y2)) / d;
    float c = (x1 * x2 * (x1 - x2) * y0 + x2 * x0 * (x2 - x0) * y1 + x0 * x1 * (x0 - x1) * y2) / d;
    if (fabsf(a) < 1e-9f)
        return false;
    x = -b / (2.0f * a);
    if (x < std::min(x0, x2) || x > std::max(x0, x2))
        return false;
    y = (a * x + b) * x + c;
    return true;
}
}

//======================================================================================================================
GlidePolarResult RunGlidePolar(Aeroplane& aeroplane, EditorController& controller, const GlidePolarSettings& settings)
{
    StandardAir standardAir(aeroplane);
    const auto startTime = std::chrono::steady_clock::now();
    GlidePolarResult result;
    result.mSettings = settings;
    AeroplanePhysics* physics = aeroplane.GetPhysics();
    if (!physics || settings.mArea <= 0.0f || settings.mChord <= 0.0f)
    {
        result.mProblem = "There's no main wing to work with. Tick its surfaces in the Summary panel.";
        return result;
    }
    if (settings.mMinSpeed <= 0.0f || settings.mMaxSpeed <= settings.mMinSpeed || settings.mNumSpeeds < 2)
    {
        result.mProblem = "The range of speeds isn't usable";
        return result;
    }
    const float weight = physics->GetMass() * EntityManager::GetInstance().GetDynamicsWorld().getGravity().length();

    // The controls stay as they are, so flaps and the like count. Only the elevator is changed, when trimming, as
    // that's what sets the speed.
    float controls[Controller::MAX_CHANNELS];
    for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
        controls[i] = controller.GetControl((Controller::Channel) i);

    // From fast to slow, starting each speed from the last one's answer, as they change smoothly
    float alpha = 0.0f;
    float elevator = controls[Controller::CHANNEL_ELEVATOR];
    bool stalled = false;
    std::vector<GlidePoint> points;
    for (int s = settings.mNumSpeeds - 1 ; s >= 0 ; --s)
    {
        GlidePoint point;
        point.mSpeed = settings.mMinSpeed + (settings.mMaxSpeed - settings.mMinSpeed) * s / (settings.mNumSpeeds - 1);
        if (stalled)
        {
            point.mProblem = "Stalls";
            points.push_back(point);
            continue;
        }

        Glide glide;
        if (!settings.mTrim)
        {
            glide = SolveGlide(aeroplane, point.mSpeed, settings.mArea, settings.mChord, weight, alpha, settings.mNewSpeedSettleSteps,
                settings.mSettleSteps);
        }
        else
        {
            // The secant method on the elevator, so the pitching moment is zero in the glide
            float e0 = elevator;
            controller.SetControl(Controller::CHANNEL_ELEVATOR, e0);
            Glide g0 = SolveGlide(aeroplane, point.mSpeed, settings.mArea, settings.mChord, weight, alpha, settings.mNewSpeedSettleSteps,
                settings.mSettleSteps);
            glide = g0;
            if (g0.mFound && fabsf(g0.mCM) > 2e-4f)
            {
                float e1 = ClampToRange(e0 + (g0.mCM > 0.0f ? 0.05f : -0.05f), -1.0f, 1.0f);
                controller.SetControl(Controller::CHANNEL_ELEVATOR, e1);
                Glide g1 = SolveGlide(aeroplane, point.mSpeed, settings.mArea, settings.mChord, weight, g0.mAlpha,
                    settings.mNewElevatorSettleSteps, settings.mSettleSteps);
                for (int i = 0 ; i != 8 && g1.mFound && fabsf(g1.mCM) > 2e-4f ; ++i)
                {
                    float slope = (g1.mCM - g0.mCM) / (e1 - e0);
                    if (fabsf(slope) < 1e-6f)
                    {
                        g1.mFound = false;
                        g1.mProblem = "The elevator (channel 1) doesn't change the trim";
                        break;
                    }
                    float next = ClampToRange(e1 - g1.mCM / slope, -1.0f, 1.0f);
                    if (next == e1)
                    {
                        g1.mFound = false;
                        g1.mProblem = "Not enough elevator to trim";
                        break;
                    }
                    e0 = e1;
                    g0 = g1;
                    e1 = next;
                    controller.SetControl(Controller::CHANNEL_ELEVATOR, e1);
                    g1 = SolveGlide(aeroplane, point.mSpeed, settings.mArea, settings.mChord, weight, g0.mAlpha,
                    settings.mNewElevatorSettleSteps, settings.mSettleSteps);
                }
                if (g1.mFound && fabsf(g1.mCM) > 2e-4f)
                {
                    g1.mFound = false;
                    g1.mProblem = "Couldn't trim";
                }
                glide = g1;
                if (glide.mFound)
                    elevator = e1;
            }
        }

        if (!glide.mFound)
        {
            point.mProblem = glide.mProblem;
            stalled = glide.mProblem == "Stalls";
        }
        else
        {
            const float gamma = atanf(std::max(glide.mCD, 0.0f) / glide.mCL);
            point.mFound = true;
            point.mAlpha = glide.mAlpha;
            point.mSink = point.mSpeed * sinf(gamma);
            point.mLD = glide.mCD > 0.0f ? glide.mCL / glide.mCD : 0.0f;
            point.mElevator = elevator;
            alpha = glide.mAlpha;
        }
        points.push_back(point);
    }
    std::reverse(points.begin(), points.end());
    result.mPoints = points;

    // Put the controls back
    for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
        controller.SetControl((Controller::Channel) i, controls[i]);

    // The minimum sink and the best glide, refined between the samples
    int minSink = -1, bestGlide = -1;
    for (int i = 0 ; i != (int) points.size() ; ++i)
    {
        if (!points[i].mFound)
            continue;
        if (minSink < 0 || points[i].mSink < points[minSink].mSink)
            minSink = i;
        if (bestGlide < 0 || points[i].mLD > points[bestGlide].mLD)
            bestGlide = i;
    }
    auto found = [&points](int i) {return i >= 0 && i < (int) points.size() && points[i].mFound;};
    if (minSink >= 0)
    {
        result.mHasMinSink = true;
        result.mMinSinkSpeed = points[minSink].mSpeed;
        result.mMinSink = points[minSink].mSink;
        float x, y;
        if (found(minSink - 1) && found(minSink + 1) && ParabolaPeak(points[minSink - 1].mSpeed,
            points[minSink - 1].mSink, points[minSink].mSpeed, points[minSink].mSink, points[minSink + 1].mSpeed,
            points[minSink + 1].mSink, x, y))
        {
            result.mMinSinkSpeed = x;
            result.mMinSink = y;
        }
    }
    if (bestGlide >= 0)
    {
        result.mHasBestGlide = true;
        result.mBestGlideSpeed = points[bestGlide].mSpeed;
        result.mBestLD = points[bestGlide].mLD;
        float x, y;
        if (found(bestGlide - 1) && found(bestGlide + 1) && ParabolaPeak(points[bestGlide - 1].mSpeed,
            points[bestGlide - 1].mLD, points[bestGlide].mSpeed, points[bestGlide].mLD, points[bestGlide + 1].mSpeed,
            points[bestGlide + 1].mLD, x, y))
        {
            result.mBestGlideSpeed = x;
            result.mBestLD = y;
        }
    }
    if (minSink < 0)
        result.mProblem = "It couldn't glide steadily at any of these speeds";
    result.mMilliseconds = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - startTime).count();
    return result;
}
