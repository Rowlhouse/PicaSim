#include "Trim.h"
#include "Placement.h"
#include "WindTunnel.h"

#include "Aeroplane.h"
#include "AeroplanePhysics.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <set>

namespace
{
//======================================================================================================================
std::string Lower(const std::string& s)
{
    std::string lower = s;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {return (char) tolower(c);});
    return lower;
}

//======================================================================================================================
/// The elements and attributes that the request changes, with their current values. For the tail, each source
/// element is only changed once (a mirrored copy follows its source).
std::vector<TrimSolution::Change> GetTargets(const XmlText& xml, const TrimRequest& request)
{
    std::vector<TrimSolution::Change> targets;
    if (request.mMethod == TRIM_TAIL_INCIDENCE)
    {
        std::set<int> sources;
        for (int element : request.mTail)
        {
            std::string attribute = GetIncidenceAttribute(xml, element);
            bool flipped;
            int source = GetValueSource(xml, element, attribute, flipped);
            if (!sources.insert(source).second)
                continue;
            float value = GetEffectiveFloat(xml, element, attribute, 0.0f);
            targets.push_back({element, attribute, value, value});
        }
    }
    else if (request.mBallast >= 0)
    {
        const char* attribute = request.mMethod == TRIM_BALLAST_MASS ? "mass" : "positionX";
        float value = GetEffectiveFloat(xml, request.mBallast, attribute, 0.0f);
        targets.push_back({request.mBallast, attribute, value, value});
    }
    return targets;
}

//======================================================================================================================
/// The text with the change made: the value for the ballast, or the change in angle for the tail
XmlText WithChange(const XmlText& xml, const TrimRequest& request, const std::vector<TrimSolution::Change>& targets,
    float p)
{
    XmlText changed = xml;
    for (const TrimSolution::Change& target : targets)
    {
        float value = request.mMethod == TRIM_TAIL_INCIDENCE ? target.mBefore + p : p;
        SetEffectiveFloat(changed, target.mElement, target.mAttribute, value);
    }
    return changed;
}

//======================================================================================================================
struct Evaluation
{
    bool  mOK = false;
    float mCM = 0.0f;
    float mAlpha = 0.0f;
    float mLD = 0.0f;
    float mMass = 0.0f;
    Vector3 mCoM = Vector3(0, 0, 0);
    bool  mHasStaticMargin = false;
    float mStaticMargin = 0.0f;
    std::string mProblem;
};

//======================================================================================================================
Evaluation Evaluate(const XmlText& xml, const TrimRequest& request, const std::vector<TrimSolution::Change>& targets,
    float p, const BuildAeroplaneFunction& build, bool measureStaticMargin = false)
{
    Evaluation e;
    XmlText changed = WithChange(xml, request, targets, p);
    Aeroplane* aeroplane = build(changed.GetText());
    if (!aeroplane || !aeroplane->GetPhysics())
    {
        e.mProblem = "The aeroplane couldn't be built";
        return e;
    }
    const AeroplanePhysics& physics = *aeroplane->GetPhysics();
    const Transform& tm = physics.GetTransform();
    e.mMass = physics.GetMass();
    e.mCoM = tm.TransposeRotateVec(physics.GetCoMTransform().GetTrans() - tm.GetTrans());
    TrimPoint point = MeasureTrimPoint(*aeroplane, request.mSpeed, request.mArea, request.mChord);
    if (!point.mFound)
    {
        e.mProblem = point.mProblem;
        return e;
    }
    e.mOK = true;
    e.mCM = point.mCM;
    e.mAlpha = point.mAlpha;
    e.mLD = point.mCD != 0.0f ? point.mCL / point.mCD : 0.0f;
    if (measureStaticMargin)
        e.mHasStaticMargin = MeasureStaticMargin(*aeroplane, request.mSpeed, point.mAlpha, request.mArea,
            request.mChord, e.mStaticMargin);
    return e;
}
}

//======================================================================================================================
bool IsBallastName(const std::string& name)
{
    std::string lower = Lower(name);
    return lower == "nose weight" || lower == "noseweight" || lower == "cg_ballast" || lower == "ballast";
}

//======================================================================================================================
std::vector<int> FindBallastShapes(const XmlText& xml)
{
    std::vector<int> named, others;
    for (int i = 0 ; i != xml.GetNumElements() ; ++i)
    {
        const XmlText::Element& e = xml.GetElement(i);
        if (e.mName != "Shape")
            continue;
        const std::string* name = e.GetAttribute("name");
        if (name && IsBallastName(*name))
            named.push_back(i);
        else if (GetEffectiveFloat(xml, i, "collide", 1.0f) == 0.0f)
            others.push_back(i);
    }
    named.insert(named.end(), others.begin(), others.end());
    return named;
}

//======================================================================================================================
std::string GetIncidenceAttribute(const XmlText& xml, int element)
{
    bool angled = GetEffectiveFloat(xml, element, "rotationX", 0.0f) != 0.0f ||
        GetEffectiveFloat(xml, element, "rotationZ", 0.0f) != 0.0f;
    return angled ? "pitch" : "rotationY";
}

//======================================================================================================================
TrimSolution SolveTrim(const XmlText& xml, const TrimRequest& request, const BuildAeroplaneFunction& build)
{
    TrimSolution solution;
    std::vector<TrimSolution::Change> targets = GetTargets(xml, request);
    if (targets.empty())
    {
        solution.mProblem = request.mMethod == TRIM_TAIL_INCIDENCE ? "Choose the tailplane surfaces to change" :
            "Choose a ballast Shape, or add one";
        return solution;
    }

    // The unknown, p: the ballast's mass or position, or the change in the tail's angle
    float p0 = request.mMethod == TRIM_TAIL_INCIDENCE ? 0.0f : targets[0].mBefore;
    Evaluation e0 = Evaluate(xml, request, targets, p0, build);
    if (!e0.mOK)
    {
        solution.mProblem = e0.mProblem;
        return solution;
    }
    solution.mMassBefore = e0.mMass;
    solution.mCoMBefore = e0.mCoM;

    // A first step in the right sort of size, then the secant method
    float step;
    if (request.mMethod == TRIM_BALLAST_MASS)
        step = std::max(0.02f * e0.mMass, 0.002f);
    else if (request.mMethod == TRIM_BALLAST_POSITION)
        step = std::max(0.25f * request.mChord, 0.01f);
    else
        step = 0.5f;
    if (request.mMethod == TRIM_BALLAST_POSITION && targets[0].mBefore == 0.0f &&
        GetEffectiveFloat(xml, request.mBallast, "mass", 0.0f) <= 0.0f)
    {
        solution.mProblem = "The ballast has no mass, so moving it changes nothing. Change its mass instead.";
        return solution;
    }

    float p1 = p0 + step;
    Evaluation e1 = Evaluate(xml, request, targets, p1, build);
    const float tolerance = 2e-4f;
    int iterations = 2;
    bool clampedAtZero = false;
    float wanted = p1;
    while (e1.mOK && fabsf(e1.mCM) > tolerance && iterations < 16)
    {
        float slope = (e1.mCM - e0.mCM) / (p1 - p0);
        if (fabsf(slope) < 1e-9f)
        {
            solution.mProblem = "This change doesn't affect the trim";
            return solution;
        }
        // Don't jump too far at once, as the aerodynamics aren't straight lines
        float next = p1 - e1.mCM / slope;
        float maxJump = 10.0f * fabsf(step);
        next = ClampToRange(next, p1 - maxJump, p1 + maxJump);
        wanted = next;
        if (request.mMethod == TRIM_BALLAST_MASS && next < 0.0f)
        {
            if (clampedAtZero)
                break;
            next = 0.0f;
            clampedAtZero = true;
        }
        p0 = p1;
        e0 = e1;
        p1 = next;
        e1 = Evaluate(xml, request, targets, p1, build);
        ++iterations;
    }
    solution.mIterations = iterations;

    if (!e1.mOK)
    {
        solution.mProblem = e1.mProblem;
        return solution;
    }
    if (request.mMethod == TRIM_BALLAST_MASS && clampedAtZero && fabsf(e1.mCM) > tolerance)
    {
        char text[256];
        snprintf(text, sizeof(text), "It's nose heavy for this speed even with no ballast: it would need %.0f g "
            "less. Move the ballast back, trim with the tail, or choose a slower speed.", -wanted * 1000.0f);
        solution.mProblem = text;
        return solution;
    }
    if (fabsf(e1.mCM) > tolerance)
    {
        solution.mProblem = "Couldn't find a trim. Try a different speed, or the other method.";
        return solution;
    }

    // How stable it is once trimmed, as a nearly neutral aeroplane is hard to fly and its trim speed is vague
    Evaluation final = Evaluate(xml, request, targets, p1, build, true);
    solution.mHasStaticMargin = final.mHasStaticMargin;
    solution.mStaticMargin = final.mStaticMargin;

    solution.mFound = true;
    solution.mMassAfter = e1.mMass;
    solution.mCoMAfter = e1.mCoM;
    solution.mTrimAlpha = e1.mAlpha;
    solution.mLD = e1.mLD;
    for (TrimSolution::Change change : targets)
    {
        change.mAfter = request.mMethod == TRIM_TAIL_INCIDENCE ? change.mBefore + p1 : p1;
        solution.mChanges.push_back(change);
    }
    return solution;
}

//======================================================================================================================
void ApplyTrim(XmlText& xml, const TrimSolution& solution)
{
    for (const TrimSolution::Change& change : solution.mChanges)
        SetEffectiveFloat(xml, change.mElement, change.mAttribute, change.mAfter);
}
