#include "Theme.h"
#include "ControlsPanel.h"
#include "EditorHost.h"
#include "Placement.h"
#include "XmlText.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <set>

namespace
{
//======================================================================================================================
/// The channel an attribute such as controlPerChannel3 or brakePerChannel6 refers to, or -1 if it isn't one.
/// controlExpPerChannelN only shapes a channel's effect, so it doesn't count as driving anything.
int GetAttributeChannel(const std::string& attribute)
{
    size_t length = attribute.size();
    if (length < 8 || !isdigit((unsigned char) attribute[length - 1]))
        return -1;
    if (attribute.compare(length - 8, 7, "Channel") != 0)
        return -1;
    if (attribute.compare(0, 20, "controlExpPerChannel") == 0)
        return -1;
    int channel = attribute[length - 1] - '0';
    return channel < ControlsPanel::NUM_CHANNELS ? channel : -1;
}

//======================================================================================================================
/// What kind of part an element is, in everyday words (a Wing element is any lifting surface, including a fin)
const char* GetPartKind(const std::string& elementName)
{
    if (elementName == "Wing")
        return "surface";
    if (elementName == "Fuselage")
        return "fuselage";
    if (elementName == "PropellerEngine")
        return "propeller";
    if (elementName == "JetEngine")
        return "jet";
    if (elementName == "Wheel")
        return "wheel";
    if (elementName == "Gyro")
        return "gyro";
    if (elementName == "Accelerometer")
        return "accelerometer";
    return elementName.c_str();
}

//======================================================================================================================
std::string GetPartName(const XmlText& xml, int element)
{
    const std::string* name = xml.GetElement(element).GetAttribute("name");
    return name && !name->empty() ? *name : "(no name)";
}

//======================================================================================================================
std::string Signed(float value, const char* units)
{
    char text[64];
    snprintf(text, sizeof(text), "%+.3g%s", value, units);
    return text;
}

//======================================================================================================================
/// What the setting does, in words, for the channel at +1
std::string DescribeEffect(const XmlText& xml, const ControlsPanel::Drive& drive)
{
    const std::string& elementName = xml.GetElement(drive.mElement).mName;
    const std::string& a = drive.mAttribute;
    float v = drive.mValue;
    auto startsWith = [&a](const char* prefix) {return a.compare(0, strlen(prefix), prefix) == 0;};

    if (a == "channelForMode")
        return "switches mode";
    if (elementName == "Wing")
    {
        float degrees = GetEffectiveFloat(xml, drive.mElement, "degreesPerControl", 0.0f);
        if (startsWith("controlPerChannel"))
            return degrees != 0.0f ? "moves " + Signed(v * degrees, "\xc2\xb0 at +1") : "moves (but degreesPerControl is 0)";
        if (startsWith("controlPerAbsChannel"))
            return "moves " + Signed(v * degrees, "\xc2\xb0 at \xc2\xb1" "1");
        if (startsWith("controlDifferentialPerChannel"))
            return "differential " + FormatNumber(v);
    }
    if (elementName == "PropellerEngine" || elementName == "JetEngine")
    {
        if (startsWith("controlPerChannel"))
            return v == 1.0f ? "throttle" : "throttle \xc3\x97" + FormatNumber(v);
        if (startsWith("pitchAnglePerChannel"))
            return "tilts thrust up " + Signed(v, "\xc2\xb0 at +1");
        if (startsWith("yawAnglePerChannel"))
            return "tilts thrust sideways " + Signed(v, "\xc2\xb0 at +1");
    }
    if (elementName == "Wheel")
    {
        if (startsWith("anglePerChannel"))
            return "steers " + Signed(v, "\xc2\xb0 at +1");
        if (startsWith("brakePerChannel"))
            return "brakes \xc3\x97" + FormatNumber(v);
        if (startsWith("retractionPerChannel"))
            return "retracts \xc3\x97" + FormatNumber(v);
    }
    if (elementName == "Gyro")
    {
        if (startsWith("rotationRatePerChannel"))
            return "asks for a rotation rate";
        if (startsWith("anglePerChannel"))
            return "asks for a tilt of " + Signed(v, "\xc2\xb0 at +1");
        if (startsWith("speedPerChannel"))
            return "asks for a speed";
        if (startsWith("passThroughPerChannel"))
            return "passes through";
        if (startsWith("heightRatePerChannel"))
            return "asks for a climb rate";
    }
    return a + " = " + FormatNumber(v);
}
}

//======================================================================================================================
const char* ControlsPanel::GetChannelName(int channel)
{
    static const char* names[NUM_CHANNELS] = {"0  Ailerons", "1  Elevator", "2  Rudder", "3  Throttle",
        "4  Look left/right", "5  Look up/down", "6  Auxiliary"};
    return channel >= 0 && channel < NUM_CHANNELS ? names[channel] : "";
}

//======================================================================================================================
void ControlsPanel::CentreAll(EditorController& controller)
{
    for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
        controller.SetControl((Controller::Channel) i, 0.0f);
}

//======================================================================================================================
std::vector<ControlsPanel::Drive> ControlsPanel::GetDrives(const XmlText& xml)
{
    std::vector<Drive> drives;
    for (int i = 0 ; i != xml.GetNumElements() ; ++i)
    {
        // Its own settings, and any it takes from what it copies
        std::vector<std::string> attributes;
        std::set<std::string> seen;
        int source = GetCopySource(xml, i);
        for (int e : {i, source})
        {
            if (e < 0)
                continue;
            for (const XmlText::Attribute& a : xml.GetElement(e).mAttributes)
            {
                if (seen.insert(a.mName).second)
                    attributes.push_back(a.mName);
            }
        }

        for (const std::string& attribute : attributes)
        {
            int channel = GetAttributeChannel(attribute);
            float value = 0.0f;
            if (channel >= 0)
            {
                value = GetEffectiveFloat(xml, i, attribute, 0.0f);
            }
            else if (attribute == "channelForMode")
            {
                // A channel that switches a gyro or variable pitch propeller's mode
                value = GetEffectiveFloat(xml, i, attribute, -1.0f);
                channel = (int) value;
                if (channel < 0 || channel >= NUM_CHANNELS)
                    continue;
            }
            if (channel < 0 || value == 0.0f)
                continue;
            drives.push_back({i, channel, attribute, value});
        }
    }
    return drives;
}

//======================================================================================================================
int ControlsPanel::Draw(EditorController& controller, const XmlText& xml)
{
    int clicked = -1;
    if (ImGui::Button("Centre all"))
        CentreAll(controller);
    ImGui::SetItemTooltip("Puts every channel back in the middle");

    const ImGuiStyle& style = ImGui::GetStyle();
    const float valueWidth = ImGui::CalcTextSize("-0.000").x + style.FramePadding.x * 2.0f;
    std::vector<Drive> drives = GetDrives(xml);
    for (int channel = 0 ; channel != NUM_CHANNELS ; ++channel)
    {
        ImGui::PushID(channel);
        Heading(GetChannelName(channel));

        // The slider, a box to type the value in, and a button to centre it
        Controller::Channel c = (Controller::Channel) channel;
        float value = controller.GetControl(c);
        float sliderWidth = ImGui::GetContentRegionAvail().x - valueWidth - ImGui::GetFrameHeight() -
            style.ItemSpacing.x * 2.0f;
        ImGui::SetNextItemWidth(std::max(sliderWidth, 50.0f));
        if (ImGui::SliderFloat("##slider", &value, -1.0f, 1.0f, "", ImGuiSliderFlags_NoInput))
            controller.SetControl(c, value);
        if (ImGui::IsItemActive() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            // Stop the drag, or it would move the slider back to the mouse straight away
            ImGui::ClearActiveID();
            controller.SetControl(c, 0.0f);
        }
        ImGui::SetItemTooltip("Drag to move the channel, or double click to centre it");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(valueWidth);
        value = controller.GetControl(c);
        if (ImGui::InputFloat("##value", &value, 0.0f, 0.0f, "%.2f"))
            controller.SetControl(c, ClampToRange(value, -1.0f, 1.0f));
        ImGui::SetItemTooltip("Type a value from -1 to 1");
        ImGui::SameLine();
        if (ImGui::Button("0", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
            controller.SetControl(c, 0.0f);
        ImGui::SetItemTooltip("Centre");

        // What it drives, with the effect at +1. The raw settings are in the tooltip.
        bool any = false;
        if (ImGui::BeginTable("drives", 3, ImGuiTableFlags_SizingStretchProp))
        {
            ImGui::TableSetupColumn("Part", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("Kind", ImGuiTableColumnFlags_WidthStretch, 0.7f);
            ImGui::TableSetupColumn("Effect", ImGuiTableColumnFlags_WidthStretch, 1.6f);
            for (size_t i = 0 ; i != drives.size() ; ++i)
            {
                const Drive& drive = drives[i];
                if (drive.mChannel != channel)
                    continue;
                any = true;
                const std::string& elementName = xml.GetElement(drive.mElement).mName;
                ImGui::PushID((int) i);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                if (ImGui::Selectable(GetPartName(xml, drive.mElement).c_str(), false,
                    ImGuiSelectableFlags_SpanAllColumns))
                    clicked = drive.mElement;
                if (ImGui::BeginItemTooltip())
                {
                    ImGui::Text("%s \"%s\" in the file", elementName.c_str(), GetPartName(xml, drive.mElement).c_str());
                    ImGui::TextDisabled("%s = %s", drive.mAttribute.c_str(), FormatNumber(drive.mValue).c_str());
                    if (elementName == "Wing")
                        ImGui::TextDisabled("degreesPerControl = %s", FormatNumber(
                            GetEffectiveFloat(xml, drive.mElement, "degreesPerControl", 0.0f)).c_str());
                    ImGui::TextDisabled("Click to select it");
                    ImGui::EndTooltip();
                }
                ImGui::TableNextColumn();
                ImGui::TextDisabled("%s", GetPartKind(elementName));
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(DescribeEffect(xml, drive).c_str());
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (!any)
            ImGui::TextDisabled("Nothing uses this channel");
        ImGui::PopID();
    }
    return clicked;
}
