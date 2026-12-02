#include "PartTemplates.h"
#include "Placement.h"

#include <cstdlib>

namespace
{
//======================================================================================================================
float GetDynamicsValue(const XmlText& xml, const char* attribute, float defaultValue)
{
    int physics = xml.FindChild(-1, "Physics");
    int dynamics = physics >= 0 ? xml.FindChild(physics, "Dynamics") : -1;
    const std::string* value = dynamics >= 0 ? xml.GetElement(dynamics).GetAttribute(attribute) : nullptr;
    float result = value ? (float) atof(value->c_str()) : 0.0f;
    return result > 0.0f ? result : defaultValue;
}

//======================================================================================================================
std::string Replace(std::string text, const std::string& from, const std::string& to)
{
    size_t pos = text.find(from);
    if (pos != std::string::npos)
        text.replace(pos, from.size(), to);
    return text;
}
}

//======================================================================================================================
XmlText::AttributeValues GetNewPartAttributes(const XmlText& xml, const std::string& type, const std::string& name)
{
    // Size things from the aeroplane, so a new part is roughly the right size whatever the model
    const float span = GetDynamicsValue(xml, "wingSpan", 1.5f);
    const float chord = GetDynamicsValue(xml, "wingChord", span / 7.0f);

    XmlText::AttributeValues a;
    auto add = [&a](const char* attribute, const std::string& value) {a.push_back(std::make_pair(attribute, value));};
    auto addNumber = [&a](const char* attribute, float value) {a.push_back(std::make_pair(attribute, FormatNumber(value)));};
    auto addVector = [&addNumber](const char* attribute, float x, float y, float z)
    {
        std::string base = attribute;
        addNumber((base + "X").c_str(), x);
        addNumber((base + "Y").c_str(), y);
        addNumber((base + "Z").c_str(), z);
    };

    if (type == "Shape" || type == "CrashShape")
        add("type", "box");
    if (!name.empty())
        add("name", name);

    if (type == "Wing")
    {
        // Half of a main wing, from the middle out to the left tip
        add("aerofoil", "SystemData/Aerofoils/SemiSymmetric/RG15");
        addNumber("numSections", 1);
        addNumber("mass", 0.05f * span);
        addVector("position", 0, 0, 0);
        addVector("extents", chord, span * 0.5f, chord * 0.05f);
        addNumber("wingAspectRatio", span / chord);
        addNumber("groundEffectSpan", span);
    }
    else if (type == "Fuselage")
    {
        addNumber("mass", 0);
        addVector("position", -0.15f * span, 0, 0);
        addVector("extents", 0.7f * span, 0.06f * span, 0.06f * span);
        addVector("CD", 0.1f, 1, 1);
    }
    else if (type == "PropellerEngine")
    {
        // A small electric motor at the nose, with a propeller about a tenth of the span across
        addVector("position", 0.25f * span, 0, 0);
        addNumber("numBlades", 2);
        addNumber("radius", 0.06f * span);
        addNumber("pitch", 0.08f * span);
        addNumber("bladeChord", 0.01f * span);
        addNumber("inertia", 0.0005f);
        addNumber("maxTorque", 0.5f);
        addNumber("maxRPM", 15000);
        addNumber("frictionTorque", 0.1f);
        addNumber("controlPerChannel3", 1);
        add("audioFile", "SystemData/Audio/Motor22050Mono.raw");
        addNumber("audioSampleRate", 22050);
        addNumber("audioRadius", 0.2f);
        addNumber("audioMinVolume", 0);
        addNumber("audioMaxVolume", 1);
        addNumber("audioMinFreqScale", 0.2f);
        addNumber("audioMaxFreqScale", 2);
        add("colourX", "0.5");
        add("colourY", "0.5");
        add("colourZ", "0.5");
        add("colourW", "0.1");
    }
    else if (type == "JetEngine")
    {
        addVector("position", -0.2f * span, 0, 0);
        addNumber("maxForce", 10);
        addNumber("maxSpeed", 50);
        addNumber("minSpeed", -1000);
        addNumber("controlPerChannel3", 1);
        add("audioFile", "SystemData/Audio/Motor22050Mono.raw");
        addNumber("audioSampleRate", 22050);
        addNumber("audioRadius", 0.2f);
        addNumber("audioMinVolume", 0);
        addNumber("audioMaxVolume", 1);
        addNumber("audioMinFreqScale", 2);
        addNumber("audioMaxFreqScale", 3);
    }
    else if (type == "Wheel")
    {
        // A main wheel under the wing, on the left
        addVector("position", 0.02f * span, 0.1f * span, 0);
        addVector("direction", 0, 0, -1);
        addVector("axle", 0, 1, 0);
        addNumber("suspensionRestLength", 0.1f * span);
        addNumber("wheelRadius", 0.025f * span);
        addNumber("suspensionStiffness", 100);
        addNumber("suspensionDampingRatio", 0.1f);
        addNumber("suspensionCompressionDampingRatio", 0.1f);
        addNumber("wheelFriction", 1);
        addNumber("rollInfluence", 1);
    }
    else if (type == "Shape")
    {
        addNumber("mass", 0);
        addVector("position", 0, 0, 0);
        addVector("extents", chord * 0.25f, chord * 0.25f, chord * 0.25f);
        addNumber("collide", 1);
        addNumber("render", 1);
    }
    else if (type == "CrashShape")
    {
        // Covering a propeller at the nose
        addVector("position", 0.25f * span, 0, 0);
        addVector("extents", 0.01f * span, 0.12f * span, 0.12f * span);
    }
    else if (type == "Gyro")
    {
        add("type", "axis");
        addVector("axis", 0, 0, 1);
    }
    else if (type == "Accelerometer")
    {
        addVector("axis", 0, 0, 1);
        addNumber("minAccel", -10);
        addNumber("maxAccel", 10);
        addNumber("minOutput", -1);
        addNumber("maxOutput", 1);
    }
    else if (type == "Model")
    {
        add("model3DS", "");
        addNumber("modelScale", 1);
        addNumber("cullBackFace", 0);
    }
    else if (type == "ControlSurface")
    {
        add("source", "");
        addNumber("angleMultiplier", 1);
        addVector("hingePoint1", 0, 0, 0);
        addVector("hingePoint2", 0, 0, 0);
    }
    else if (type == "AirFlow")
    {
        add("file", "SystemData/Audio/Glider22050Mono.raw");
        addNumber("sampleRate", 22050);
    }
    return a;
}

//======================================================================================================================
bool CanCopy(const std::string& type)
{
    return type == "Wing" || type == "PropellerEngine";
}

//======================================================================================================================
bool CanMirror(const std::string& type)
{
    return type == "Wing";
}

//======================================================================================================================
std::string GetMirroredName(const std::string& name)
{
    // Swap whichever comes first, so "LeftAileronRight" doesn't turn into nonsense
    size_t left = name.find("Left");
    size_t right = name.find("Right");
    if (left != std::string::npos && (right == std::string::npos || left < right))
        return Replace(name, "Left", "Right");
    if (right != std::string::npos)
        return Replace(name, "Right", "Left");
    return "";
}
