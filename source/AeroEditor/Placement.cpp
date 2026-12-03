#include "Placement.h"
#include "XmlText.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace
{
//======================================================================================================================
bool IsTrue(const std::string* value)
{
    return value && (*value == "1" || *value == "true");
}

//======================================================================================================================
/// The attributes that mirror flips, as in Wing::Init
bool MirrorFlips(const std::string& attribute)
{
    return attribute == "positionY" || attribute == "extentsY" || attribute == "rotationX" ||
        attribute == "rotationZ" || attribute == "shadowY" || attribute == "roll" || attribute == "yaw" ||
        attribute == "controlPerChannel0" || attribute == "controlPerChannel2";
}
}

//======================================================================================================================
int GetCopySource(const XmlText& xml, int element)
{
    const XmlText::Element& e = xml.GetElement(element);
    const std::string* copy = e.GetAttribute("copy");
    if (!copy || copy->empty() || (e.mName != "Wing" && e.mName != "PropellerEngine"))
        return -1;
    for (int i = 0 ; i != xml.GetNumElements() ; ++i)
    {
        const XmlText::Element& source = xml.GetElement(i);
        const std::string* name = source.GetAttribute("name");
        if (i != element && source.mName == e.mName && name && *name == *copy)
            return i;
    }
    return -1;
}

//======================================================================================================================
int GetValueSource(const XmlText& xml, int element, const std::string& attribute, bool& flipped)
{
    const XmlText::Element& e = xml.GetElement(element);
    flipped = e.mName == "Wing" && IsTrue(e.GetAttribute("mirror")) && MirrorFlips(attribute);
    if (e.GetAttribute(attribute))
        return element;
    // A value that neither gives comes from the copied element, so setting it there changes both, as setting one it
    // does give would
    int source = GetCopySource(xml, element);
    return source >= 0 ? source : element;
}

//======================================================================================================================
float GetEffectiveFloat(const XmlText& xml, int element, const std::string& attribute, float defaultValue)
{
    bool flipped;
    int source = GetValueSource(xml, element, attribute, flipped);
    const std::string* text = xml.GetElement(source).GetAttribute(attribute);
    float value = text ? (float) atof(text->c_str()) : defaultValue;
    return flipped ? -value : value;
}

//======================================================================================================================
bool SetEffectiveFloat(XmlText& xml, int element, const std::string& attribute, float value)
{
    bool flipped;
    int source = GetValueSource(xml, element, attribute, flipped);
    return xml.SetAttribute(source, attribute, FormatNumber(flipped ? -value : value));
}

//======================================================================================================================
std::string FormatNumber(float value)
{
    if (fabsf(value) < 0.00005f)
        value = 0.0f;
    char text[32];
    snprintf(text, sizeof(text), "%.4f", value);
    std::string s = text;
    // Keep one decimal place, as the supplied files do
    while (s.size() > 3 && s.back() == '0' && s[s.size() - 2] != '.')
        s.pop_back();
    return s;
}

//======================================================================================================================
Transform GetPartTransform(const XmlText& xml, int element, float scale)
{
    auto get = [&](const char* name) {return GetEffectiveFloat(xml, element, name, 0.0f);};
    Vector3 rotation(get("rotationX"), get("rotationY"), get("rotationZ"));
    float angle = DegreesToRadians(rotation.GetLength());
    btVector3 axis = angle > 0.0f ? Vector3ToBulletVector3(rotation.GetNormalised()) : btVector3(1, 0, 0);
    btMatrix3x3 basis(btQuaternion(axis, angle));
    float roll = get("roll"), pitch = get("pitch"), yaw = get("yaw");
    if (roll != 0.0f || pitch != 0.0f || yaw != 0.0f)
    {
        btMatrix3x3 euler;
        euler.setEulerZYX(DegreesToRadians(roll), DegreesToRadians(pitch), DegreesToRadians(yaw));
        basis = basis * euler;
    }
    Vector3 position(get("positionX"), get("positionY"), get("positionZ"));
    return BulletTransformToTransform(btTransform(basis, Vector3ToBulletVector3(position * scale)));
}

//======================================================================================================================
bool SetPartOrientation(XmlText& xml, int element, const Transform& orientation)
{
    auto get = [&](const char* name) {return GetEffectiveFloat(xml, element, name, 0.0f);};
    btMatrix3x3 euler;
    euler.setEulerZYX(DegreesToRadians(get("roll")), DegreesToRadians(get("pitch")), DegreesToRadians(get("yaw")));
    btMatrix3x3 rotation = TransformToBulletTransform(orientation).getBasis() * euler.transpose();
    btQuaternion q;
    rotation.getRotation(q);
    float angle = q.getAngle();
    Vector3 axisAngle(0, 0, 0);
    if (angle > 1e-6f)
    {
        // The shortest way round
        if (angle > PI)
            angle -= 2.0f * PI;
        axisAngle = BulletVector3ToVector3(q.getAxis()) * RadiansToDegrees(angle);
    }
    bool changed = SetEffectiveFloat(xml, element, "rotationX", axisAngle.x);
    changed = SetEffectiveFloat(xml, element, "rotationY", axisAngle.y) || changed;
    changed = SetEffectiveFloat(xml, element, "rotationZ", axisAngle.z) || changed;
    return changed;
}
