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
/// The attributes that mirror flips
bool MirrorFlips(const std::string& attribute)
{
    return attribute == "positionY" || attribute == "rotationX" || attribute == "rotationZ" ||
        attribute == "roll" || attribute == "yaw";
}
}

//======================================================================================================================
int GetValueSource(const XmlText& xml, int element, const std::string& attribute, bool& flipped)
{
    const XmlText::Element& e = xml.GetElement(element);
    flipped = e.mName == "Wing" && IsTrue(e.GetAttribute("mirror")) && MirrorFlips(attribute);
    if (e.GetAttribute(attribute))
        return element;

    const std::string* copy = e.GetAttribute("copy");
    if (copy && !copy->empty() && (e.mName == "Wing" || e.mName == "PropellerEngine"))
    {
        for (int i = 0 ; i != xml.GetNumElements() ; ++i)
        {
            const XmlText::Element& source = xml.GetElement(i);
            const std::string* name = source.GetAttribute("name");
            if (i != element && source.mName == e.mName && name && *name == *copy)
                return source.GetAttribute(attribute) ? i : element;
        }
    }
    return element;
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
