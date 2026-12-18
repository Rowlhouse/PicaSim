#include "WindTunnel.h"

#include "Aeroplane.h"
#include "AeroplanePhysics.h"
#include "Environment.h"
#include "EntityManager.h"

#include <algorithm>
#include <chrono>
#include <cmath>

//======================================================================================================================
StandardAir::StandardAir(Aeroplane& aeroplane)
{
    // Still air everywhere, whatever the settings say and whatever is blown past for the smoke
    Environment& environment = Environment::GetInstance();
    mHadUniformWind = environment.GetUniformWind(mUniformWind);
    const Vector3 still(0.0f, 0.0f, 0.0f);
    environment.SetUniformWind(&still);
    aeroplane.SetAirDensity(GetDensity());
}

//======================================================================================================================
StandardAir::~StandardAir()
{
    Environment::GetInstance().SetUniformWind(mHadUniformWind ? &mUniformWind : nullptr);
}

//======================================================================================================================
float StandardAir::GetDensity()
{
    return Environment::GetAirDensity(Vector3(0.0f, 0.0f, 0.0f));
}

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

//======================================================================================================================
/// High enough that there's no ground effect (which fades out by about 0.76 of the span above the ground)
Vector3 GetTunnelPosition(const AeroplanePhysics& physics)
{
    const float size = physics.getAABBRadius() * 2.0f;
    const float terrainHeight = Environment::GetInstance().GetTerrain().GetTerrainHeightFast(0.0f, 0.0f, true);
    return Vector3(0.0f, 0.0f, terrainHeight + std::max(50.0f, size * 5.0f));
}

//======================================================================================================================
/// Holds the aeroplane at this angle of attack in the airflow, lets the wash, servos and propellers settle for
/// numSteps physics steps, and measures the forces. With a height of zero or more, the aeroplane's origin is held
/// that far above the ground, rather than high enough to be clear of ground effect.
WindTunnelPoint MeasureAt(Aeroplane& aeroplane, float alpha, float airspeed, float area, float chord, int numSteps,
    float height = -1.0f)
{
    StandardAir standardAir(aeroplane);
    AeroplanePhysics* physics = aeroplane.GetPhysics();
    Vector3 position = GetTunnelPosition(*physics);
    if (height >= 0.0f)
        position.z = Environment::GetInstance().GetTerrain().GetTerrainHeightFast(0.0f, 0.0f, true) + height;
    // The physics runs in steps of this size in the game
    const float deltaTime = 1.0f / 240.0f;
    const float q = 0.5f * aeroplane.GetAirDensity() * airspeed * airspeed;

    const Transform tm = PitchedUp(alpha, position);
    // Move so the air goes past at the airspeed, whatever the wind is doing
    const Vector3 wind = Environment::GetInstance().GetWindAtPosition(position, Environment::WIND_TYPE_ALL);
    const Vector3 velocity = wind + Vector3(airspeed, 0.0f, 0.0f);

    Vector3 force(0, 0, 0), torque(0, 0, 0);
    for (int i = 0 ; i < std::max(numSteps, 1) ; ++i)
    {
        aeroplane.SetTransform(tm, velocity, Vector3(0, 0, 0));
        // The engines and wheels only follow the aeroplane after a physics step, which this doesn't take. Without
        // moving them too, their thrust and drag would act from wherever the aeroplane was before, and in its old
        // direction, which gives a pitching moment that depends on how far away that was.
        physics->UpdatePartsAfterMoving();
        physics->ClearAppliedForces();
        physics->EntityUpdate(deltaTime, ENTITY_LEVEL_LOOP_PRE_PHYSICS);
        force = physics->GetAppliedForce();
        torque = physics->GetAppliedTorque();
    }
    physics->ClearAppliedForces();

    // The air comes from straight ahead along x, so lift is up and drag is backwards. The aeroplane's y axis points
    // left, so a nose up moment is a negative torque about it.
    WindTunnelPoint point;
    point.mAlpha = alpha;
    point.mLift = force.z;
    point.mDrag = -force.x;
    point.mMoment = -torque.Dot(tm.RowY());
    point.mCL = point.mLift / (q * area);
    point.mCD = point.mDrag / (q * area);
    point.mCM = point.mMoment / (q * area * chord);
    return point;
}
}

//======================================================================================================================
WindTunnelPoint MeasureWindTunnelPoint(Aeroplane& aeroplane, float alpha, float airspeed, float area, float chord,
    int numSteps)
{
    return MeasureAt(aeroplane, alpha, airspeed, area, chord, numSteps);
}

//======================================================================================================================
WindTunnelPoint MeasureWindTunnelPointNearGround(Aeroplane& aeroplane, float alpha, float airspeed, float area,
    float chord, int numSteps, float height)
{
    return MeasureAt(aeroplane, alpha, airspeed, area, chord, numSteps, Maximum(height, 0.0f));
}

//======================================================================================================================
WindTunnelResult RunWindTunnel(Aeroplane& aeroplane, const WindTunnelSettings& settings)
{
    StandardAir standardAir(aeroplane);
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

    bool first = true;
    for (float alpha = settings.mMinAlpha ; alpha <= settings.mMaxAlpha + 1e-3f ; alpha += settings.mStep)
    {
        // Let the wash, servos and propellers settle (for longer at the start), and keep the last forces
        result.mPoints.push_back(MeasureAt(aeroplane, alpha, settings.mAirspeed, settings.mArea, settings.mChord,
            first ? settings.mFirstSettleSteps : settings.mSettleSteps));
        first = false;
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

//======================================================================================================================
TrimPoint MeasureTrimPoint(Aeroplane& aeroplane, float airspeed, float area, float chord)
{
    StandardAir standardAir(aeroplane);
    TrimPoint result;
    AeroplanePhysics* physics = aeroplane.GetPhysics();
    if (!physics || area <= 0.0f || chord <= 0.0f || airspeed <= 0.0f)
    {
        result.mProblem = "There's no aeroplane, main wing or airspeed to work with";
        return result;
    }
    // The lift coefficient that holds up the weight
    const float gravity = EntityManager::GetInstance().GetDynamicsWorld().getGravity().length();
    const float q = 0.5f * aeroplane.GetAirDensity() * airspeed * airspeed;
    const float requiredCL = physics->GetMass() * gravity / (q * area);

    // Find where the lift curve first reaches it, going up from a little below zero lift, then narrow it down
    const int settle = 40;
    WindTunnelPoint below = MeasureAt(aeroplane, -6.0f, airspeed, area, chord, 240);
    if (below.mCL > requiredCL)
    {
        result.mProblem = "Too fast: the lift is more than the weight even at -6\xc2\xb0";
        return result;
    }
    WindTunnelPoint above = below;
    bool bracketed = false;
    for (float alpha = -4.0f ; alpha <= 24.0f ; alpha += 2.0f)
    {
        WindTunnelPoint p = MeasureAt(aeroplane, alpha, airspeed, area, chord, settle);
        if (p.mCL >= requiredCL)
        {
            above = p;
            bracketed = true;
            break;
        }
        if (p.mCL < below.mCL - 0.05f)
            break; // past the stall
        below = p;
    }
    if (!bracketed)
    {
        result.mProblem = "Too slow: the aeroplane stalls before its lift holds up its weight";
        return result;
    }
    for (int i = 0 ; i != 10 ; ++i)
    {
        float f = (requiredCL - below.mCL) / std::max(above.mCL - below.mCL, 1e-6f);
        float alpha = below.mAlpha + ClampToRange(f, 0.1f, 0.9f) * (above.mAlpha - below.mAlpha);
        WindTunnelPoint p = MeasureAt(aeroplane, alpha, airspeed, area, chord, settle);
        if (p.mCL < requiredCL)
            below = p;
        else
            above = p;
        if (above.mAlpha - below.mAlpha < 0.01f)
            break;
    }
    float f = ClampToRange((requiredCL - below.mCL) / std::max(above.mCL - below.mCL, 1e-6f), 0.0f, 1.0f);
    result.mFound = true;
    result.mAlpha = below.mAlpha + f * (above.mAlpha - below.mAlpha);
    result.mCL = requiredCL;
    result.mCD = below.mCD + f * (above.mCD - below.mCD);
    result.mCM = below.mCM + f * (above.mCM - below.mCM);
    return result;
}

//======================================================================================================================
bool MeasureStaticMargin(Aeroplane& aeroplane, float airspeed, float alpha, float area, float chord, float& margin)
{
    StandardAir standardAir(aeroplane);
    if (!aeroplane.GetPhysics() || area <= 0.0f || chord <= 0.0f)
        return false;
    WindTunnelPoint a = MeasureAt(aeroplane, alpha - 1.5f, airspeed, area, chord, 120);
    WindTunnelPoint b = MeasureAt(aeroplane, alpha + 1.5f, airspeed, area, chord, 40);
    if (fabsf(b.mCL - a.mCL) < 1e-4f)
        return false;
    margin = -(b.mCM - a.mCM) / (b.mCL - a.mCL);
    return true;
}
