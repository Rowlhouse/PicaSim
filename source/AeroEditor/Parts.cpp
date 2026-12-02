#include "Parts.h"
#include "XmlText.h"

#include "Aeroplane.h"
#include "AeroplanePhysics.h"
#include "Engine.h"
#include "Fuselage.h"
#include "Wing.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace
{
//======================================================================================================================
/// The index of the element of one of these kinds with this name, or -1
int FindNamedElement(const XmlText& xml, const std::vector<const char*>& kinds, const std::string& name)
{
    for (int i = 0 ; i != xml.GetNumElements() ; ++i)
    {
        const XmlText::Element& e = xml.GetElement(i);
        const std::string* n = e.GetAttribute("name");
        if (!n || *n != name)
            continue;
        for (const char* kind : kinds)
        {
            if (e.mName == kind)
                return i;
        }
    }
    return -1;
}

//======================================================================================================================
/// Thin parts are given some thickness, so they're easy to click on
Vector3 PickableHalfSize(const Vector3& extents)
{
    Vector3 half(fabsf(extents.x) * 0.5f, fabsf(extents.y) * 0.5f, fabsf(extents.z) * 0.5f);
    float minimum = std::max(std::max(half.x, half.y), half.z) * 0.04f;
    half.x = std::max(half.x, minimum);
    half.y = std::max(half.y, minimum);
    half.z = std::max(half.z, minimum);
    return half;
}
}

//======================================================================================================================
std::vector<PartBox> CollectParts(const Aeroplane& aeroplane, const XmlText& xml)
{
    std::vector<PartBox> parts;
    const AeroplanePhysics* physics = aeroplane.GetPhysics();
    if (!physics)
        return parts;
    const Transform& aeroplaneTM = physics->GetTransform();

    for (const Wing* wing : physics->GetWings())
    {
        PartBox part;
        part.mElement = FindNamedElement(xml, {"Wing"}, wing->GetName());
        if (part.mElement < 0)
            continue;
        part.mTM = wing->GetTMLocal() * aeroplaneTM;
        part.mHalfSize = PickableHalfSize(wing->GetExtents());
        parts.push_back(part);
    }

    // Fuselages aren't named in the physics, but are made in the order of their elements
    std::vector<int> fuselageElements;
    for (int i = 0 ; i != xml.GetNumElements() ; ++i)
    {
        if (xml.GetElement(i).mName == "Fuselage")
            fuselageElements.push_back(i);
    }
    const AeroplanePhysics::Fuselages& fuselages = physics->GetFuselages();
    if (fuselages.size() == fuselageElements.size())
    {
        for (size_t i = 0 ; i != fuselages.size() ; ++i)
        {
            PartBox part;
            part.mElement = fuselageElements[i];
            part.mTM = fuselages[i]->GetTMLocal() * aeroplaneTM;
            part.mHalfSize = PickableHalfSize(fuselages[i]->GetExtents());
            parts.push_back(part);
        }
    }

    // Engines, as a flat box around the propeller disc or the jet
    for (const Engine* engine : physics->GetEngines())
    {
        PartBox part;
        part.mElement = FindNamedElement(xml, {"PropellerEngine", "JetEngine"}, engine->GetName());
        if (part.mElement < 0)
            continue;
        part.mTM = engine->GetTM();
        float radius = std::max(engine->GetRadius(), 0.02f);
        part.mHalfSize = Vector3(radius * 0.2f, radius, radius);
        parts.push_back(part);
    }
    return parts;
}

//======================================================================================================================
int PickPart(const std::vector<PartBox>& parts, const Vector3& rayStart, const Vector3& rayDirection)
{
    int best = -1;
    float bestDistance = FLT_MAX;
    for (const PartBox& part : parts)
    {
        // The ray in the box's own axes
        Vector3 start = part.mTM.TransposeRotateVec(rayStart - part.mTM.GetTrans());
        Vector3 dir = part.mTM.TransposeRotateVec(rayDirection);
        float tMin = 0.0f, tMax = FLT_MAX;
        bool hit = true;
        for (int axis = 0 ; axis != 3 && hit ; ++axis)
        {
            float s = axis == 0 ? start.x : (axis == 1 ? start.y : start.z);
            float d = axis == 0 ? dir.x : (axis == 1 ? dir.y : dir.z);
            float h = axis == 0 ? part.mHalfSize.x : (axis == 1 ? part.mHalfSize.y : part.mHalfSize.z);
            if (fabsf(d) < 1e-9f)
            {
                hit = fabsf(s) <= h;
                continue;
            }
            float t0 = (-h - s) / d;
            float t1 = (h - s) / d;
            if (t0 > t1)
                std::swap(t0, t1);
            tMin = std::max(tMin, t0);
            tMax = std::min(tMax, t1);
            hit = tMin <= tMax;
        }
        if (hit && tMin < bestDistance)
        {
            bestDistance = tMin;
            best = part.mElement;
        }
    }
    return best;
}

//======================================================================================================================
void DrawPartOutlines(const std::vector<PartBox>& parts, int element, const Vector3& colour)
{
    DebugRenderer& debug = RenderManager::GetInstance().GetDebugRenderer();
    for (const PartBox& part : parts)
    {
        if (part.mElement != element)
            continue;
        Vector3 corners[8];
        for (int i = 0 ; i != 8 ; ++i)
        {
            Vector3 local((i & 1) ? part.mHalfSize.x : -part.mHalfSize.x,
                          (i & 2) ? part.mHalfSize.y : -part.mHalfSize.y,
                          (i & 4) ? part.mHalfSize.z : -part.mHalfSize.z);
            corners[i] = part.mTM.TransformVec(local);
        }
        // The edges join corners that differ in one axis
        for (int i = 0 ; i != 8 ; ++i)
        {
            for (int bit = 1 ; bit != 8 ; bit <<= 1)
            {
                if (!(i & bit))
                    debug.DrawLine(corners[i], corners[i | bit], colour);
            }
        }
    }
}
