#include "WindTunnel.h"

#include "Aeroplane.h"
#include "AeroplanePhysics.h"
#include "Environment.h"
#include "EntityManager.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace
{
//======================================================================================================================
/// The aeroplane pitched nose up by alpha degrees, level otherwise
Transform PitchedUp(float alphaDegrees, const Vector3& position)
{
    float a = DegreesToRadians(alphaDegrees);
    Transform tm;
    tm.SetIdentity();
    tm.m[0][0] = cosf(a);  tm.m[0][1] = 0.0f; tm.m[0][2] = sinf(a);
    tm.m[1][0] = 0.0f;     tm.m[1][1] = 1.0f; tm.m[1][2] = 0.0f;
    tm.m[2][0] = -sinf(a); tm.m[2][1] = 0.0f; tm.m[2][2] = cosf(a);
    tm.SetTrans(position);
    return tm;
}
}

//======================================================================================================================
WindTunnelResult RunWindTunnel(Aeroplane& aeroplane, const WindTunnelSettings& settings)
{
    const auto startTime = std::chrono::steady_clock::now();
    WindTunnelResult result;
    result.mSettings = settings;
    AeroplanePhysics* physics = aeroplane.GetPhysics();
    if (!physics)
    {
        result.mProblem = "The aeroplane hasn't been built";
        return result;
    }
    if (settings.mArea <= 0.0f || settings.mChord <= 0.0f)
    {
        result.mProblem = "There's no main wing to measure the coefficients against. Tick its surfaces in the "
            "Summary panel.";
        return result;
    }
    if (settings.mAirspeed <= 0.0f || settings.mStep <= 0.0f || settings.mMaxAlpha < settings.mMinAlpha)
    {
        result.mProblem = "The airspeed and range of angles aren't usable";
        return result;
    }

    result.mDensity = aeroplane.GetAirDensity();
    result.mMass = physics->GetMass();

    // High enough that there's no ground effect (which fades out by about 0.76 of the span above the ground)
    const float size = physics->getAABBRadius() * 2.0f;
    const float terrainHeight = Environment::GetInstance().GetTerrain().GetTerrainHeightFast(0.0f, 0.0f, true);
    const Vector3 position(0.0f, 0.0f, terrainHeight + std::max(50.0f, size * 5.0f));

    // The physics runs in steps of this size in the game
    const float deltaTime = 1.0f / 240.0f;
    const float q = 0.5f * result.mDensity * settings.mAirspeed * settings.mAirspeed;

    bool first = true;
    for (float alpha = settings.mMinAlpha ; alpha <= settings.mMaxAlpha + 1e-3f ; alpha += settings.mStep)
    {
        const Transform tm = PitchedUp(alpha, position);
        // Move so the air goes past at the airspeed, whatever the wind is doing
        const Vector3 wind = Environment::GetInstance().GetWindAtPosition(position, Environment::WIND_TYPE_ALL);
        const Vector3 velocity = wind + Vector3(settings.mAirspeed, 0.0f, 0.0f);

        // Let the wash, servos and propellers settle, and keep the last forces
        const int numSteps = std::max(first ? settings.mFirstSettleSteps : settings.mSettleSteps, 1);
        first = false;
        Vector3 force(0, 0, 0), torque(0, 0, 0);
        for (int i = 0 ; i != numSteps ; ++i)
        {
            aeroplane.SetTransform(tm, velocity, Vector3(0, 0, 0));
            physics->ClearAppliedForces();
            physics->EntityUpdate(deltaTime, ENTITY_LEVEL_LOOP_PRE_PHYSICS);
            force = physics->GetAppliedForce();
            torque = physics->GetAppliedTorque();
        }
        physics->ClearAppliedForces();

        // The air comes from straight ahead along x, so lift is up and drag is backwards. The aeroplane's y axis
        // points left, so a nose up moment is a negative torque about it.
        WindTunnelPoint point;
        point.mAlpha = alpha;
        point.mLift = force.z;
        point.mDrag = -force.x;
        point.mMoment = -torque.Dot(tm.RowY());
        point.mCL = point.mLift / (q * settings.mArea);
        point.mCD = point.mDrag / (q * settings.mArea);
        point.mCM = point.mMoment / (q * settings.mArea * settings.mChord);
        result.mPoints.push_back(point);
    }

    // The static margin, from a straight line fitted to CM against CL where the flow is attached (around the middle
    // of the lift curve, well below the stall)
    const std::vector<WindTunnelPoint>& points = result.mPoints;
    size_t stall = 0;
    for (size_t i = 0 ; i != points.size() ; ++i)
    {
        if (points[i].mCL > points[stall].mCL)
            stall = i;
    }
    float sumX = 0.0f, sumY = 0.0f, sumXX = 0.0f, sumXY = 0.0f;
    int n = 0;
    for (size_t i = 0 ; i != points.size() ; ++i)
    {
        const WindTunnelPoint& p = points[i];
        if (p.mAlpha < -4.0f || p.mAlpha > 6.0f || p.mAlpha > points[stall].mAlpha - 3.0f)
            continue;
        sumX += p.mCL;
        sumY += p.mCM;
        sumXX += p.mCL * p.mCL;
        sumXY += p.mCL * p.mCM;
        ++n;
    }
    float denominator = n * sumXX - sumX * sumX;
    if (n >= 3 && fabsf(denominator) > 1e-6f)
    {
        float slope = (n * sumXY - sumX * sumY) / denominator;
        result.mHasStaticMargin = true;
        result.mStaticMargin = -slope;
    }

    // Trim: where CM goes from nose up to nose down
    const float gravity = EntityManager::GetInstance().GetDynamicsWorld().getGravity().length();
    for (size_t i = 1 ; i < points.size() ; ++i)
    {
        const WindTunnelPoint& a = points[i - 1];
        const WindTunnelPoint& b = points[i];
        if (a.mCM >= 0.0f && b.mCM < 0.0f)
        {
            float f = a.mCM / (a.mCM - b.mCM);
            result.mHasTrim = true;
            result.mTrimAlpha = a.mAlpha + f * (b.mAlpha - a.mAlpha);
            result.mTrimCL = a.mCL + f * (b.mCL - a.mCL);
            float cd = a.mCD + f * (b.mCD - a.mCD);
            result.mTrimLD = cd != 0.0f ? result.mTrimCL / cd : 0.0f;
            if (result.mTrimCL > 0.0f)
                result.mTrimSpeed = sqrtf(2.0f * result.mMass * gravity /
                    (result.mDensity * settings.mArea * result.mTrimCL));
            break;
        }
    }
    result.mMilliseconds = std::chrono::duration<float, std::milli>(
        std::chrono::steady_clock::now() - startTime).count();
    return result;
}
