#include "Theme.h"
#include "SummaryPanel.h"

#include "Aeroplane.h"
#include "AeroplanePhysics.h"
#include "Wing.h"

#include "imgui.h"

#include <algorithm>
#include <cstdarg>
#include <cctype>
#include <cmath>
#include <vector>

namespace
{
//======================================================================================================================
bool ContainsIgnoringCase(const std::string& s, const char* part)
{
    std::string lower = s;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {return (char) tolower(c);});
    return lower.find(part) != std::string::npos;
}

//======================================================================================================================
void Row(const char* label, const char* format, ...)
{
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(label);
    ImGui::TableNextColumn();
    va_list args;
    va_start(args, format);
    ImGui::TextV(format, args);
    va_end(args);
}
}

//======================================================================================================================
std::string SummaryPanel::DescribeCentreOfMass(const Vector3& com)
{
    // Without tiny values showing as -0.000
    auto tidy = [](float v) {return fabsf(v) < 0.0005f ? 0.0f : v;};
    char text[128];
    snprintf(text, sizeof(text), "x %.3f  y %.3f  z %.3f m", tidy(com.x), tidy(com.y), tidy(com.z));
    return text;
}

//======================================================================================================================
std::string SummaryPanel::DescribeCentreOfMassFromWing(float comX, float wingX, float meanChord)
{
    float behind = wingX - comX;
    char text[128];
    if (fabsf(behind) < 0.0005f)
        snprintf(text, sizeof(text), "at the wing's centre");
    else
        snprintf(text, sizeof(text), "%.3f m (%.0f%% of the mean chord) %s the wing's centre", fabsf(behind),
            meanChord > 0.0f ? 100.0f * fabsf(behind) / meanChord : 0.0f, behind > 0.0f ? "behind" : "ahead of");
    return text;
}

//======================================================================================================================
SummaryPanel::Layout SummaryPanel::GetLayout(const Aeroplane& aeroplane) const
{
    const AeroplanePhysics& physics = *aeroplane.GetPhysics();
    const Transform& tm = physics.GetTransform();
    const Vector3 com = tm.TransposeRotateVec(physics.GetCoMTransform().GetTrans() - tm.GetTrans());

    // The lifting surfaces, in the aeroplane's axes
    Layout layout;
    std::vector<Surface>& surfaces = layout.mSurfaces;
    for (const Wing* wing : physics.GetWings())
    {
        const Transform& w = wing->GetTMLocal();
        const Vector3& e = wing->GetExtents();
        Surface s;
        s.mName = wing->GetName();
        s.mCentre = w.GetTrans();
        s.mEnd0 = w.GetTrans() - w.RowY() * (e.y * 0.5f);
        s.mEnd1 = w.GetTrans() + w.RowY() * (e.y * 0.5f);
        s.mArea = fabsf(e.x * e.y);
        s.mChord = fabsf(e.x);
        s.mHorizontal = fabsf(w.RowZ().z) > 0.7f;
        s.mVertical = fabsf(w.RowZ().y) > 0.7f;
        s.mFuselage = ContainsIgnoringCase(s.mName, "fuselage");
        s.mMainWing = false;
        surfaces.push_back(s);
    }

    // Guess the main wing: the largest horizontal surface, and the others level with it
    const Surface* largest = nullptr;
    for (const Surface& s : surfaces)
    {
        if (s.mHorizontal && !s.mFuselage && (!largest || s.mArea > largest->mArea))
            largest = &s;
    }
    for (Surface& s : surfaces)
    {
        auto choice = mMainWingChoices.find(s.mName);
        if (choice != mMainWingChoices.end())
            s.mMainWing = choice->second;
        else
            s.mMainWing = largest && s.mHorizontal && !s.mFuselage &&
                fabsf(s.mCentre.x - largest->mCentre.x) < std::max(largest->mChord, s.mChord) * 0.75f;
    }

    // Main wing, tailplane and fin
    float wingArea = 0.0f, wingMinY = 0.0f, wingMaxY = 0.0f, wingX = 0.0f;
    float tailArea = 0.0f, tailX = 0.0f, finArea = 0.0f, finX = 0.0f;
    bool anyWing = false;
    for (const Surface& s : surfaces)
    {
        if (s.mMainWing)
        {
            if (!anyWing)
            {
                wingMinY = wingMaxY = s.mEnd0.y;
                anyWing = true;
            }
            wingMinY = std::min(wingMinY, std::min(s.mEnd0.y, s.mEnd1.y));
            wingMaxY = std::max(wingMaxY, std::max(s.mEnd0.y, s.mEnd1.y));
            wingArea += s.mArea;
            wingX += s.mArea * s.mCentre.x;
        }
        else if (!s.mFuselage && s.mCentre.x < com.x)
        {
            if (s.mHorizontal)
            {
                tailArea += s.mArea;
                tailX += s.mArea * s.mCentre.x;
            }
            else if (s.mVertical)
            {
                finArea += s.mArea;
                finX += s.mArea * s.mCentre.x;
            }
        }
    }
    layout.mAnyWing = anyWing;
    layout.mWingArea = wingArea;
    layout.mSpan = wingMaxY - wingMinY;
    layout.mMeanChord = layout.mSpan > 0.0f ? wingArea / layout.mSpan : 0.0f;
    layout.mWingX = wingArea > 0.0f ? wingX / wingArea : 0.0f;
    layout.mTailArea = tailArea;
    layout.mTailX = tailArea > 0.0f ? tailX / tailArea : 0.0f;
    layout.mFinArea = finArea;
    layout.mFinX = finArea > 0.0f ? finX / finArea : 0.0f;
    return layout;

}

//======================================================================================================================
void SummaryPanel::Draw(const Aeroplane* aeroplane)
{
    if (!aeroplane || !aeroplane->GetPhysics())
    {
        ImGui::TextDisabled("Nothing open");
        return;
    }
    const AeroplanePhysics& physics = *aeroplane->GetPhysics();
    const Transform& tm = physics.GetTransform();
    const Vector3 com = tm.TransposeRotateVec(physics.GetCoMTransform().GetTrans() - tm.GetTrans());
    const float mass = physics.GetMass();
    const Vector3 inertia = physics.GetInertiaLocal();
    Vector3 aabbMin, aabbMax;
    physics.getLocalAABB(aabbMin, aabbMax);
    const Vector3 size = aabbMax - aabbMin;

    Layout layout = GetLayout(*aeroplane);
    std::vector<Surface>& surfaces = layout.mSurfaces;
    const bool anyWing = layout.mAnyWing;
    const float wingArea = layout.mWingArea;
    const float span = layout.mSpan;
    const float wingX = layout.mWingX;
    const float tailArea = layout.mTailArea;
    const float tailX = layout.mTailX;
    const float finArea = layout.mFinArea;
    const float finX = layout.mFinX;

    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    Heading("Mass");
    // Labels in a column wide enough for the longest of them, so none are cut off
    float labelWidth = 0.0f;
    for (const char* label : {"Mass", "Centre of mass", "Inertia", "Equivalent box", "Size", "Area", "Span",
        "Mean chord", "Aspect ratio", "Wing loading", "Tail volume", "Fin volume"})
        labelWidth = std::max(labelWidth, ImGui::CalcTextSize(label).x);
    labelWidth += ImGui::GetStyle().CellPadding.x * 2.0f + ImGui::GetFontSize() * 0.5f;
    auto setupColumns = [labelWidth]()
    {
        ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, labelWidth);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
    };
    if (ImGui::BeginTable("massSummary", 2, flags))
    {
        setupColumns();
        Row("Mass", "%.3f kg", mass);
        Row("Centre of mass", "%s", DescribeCentreOfMass(com).c_str());
        Row("Inertia", "%.4f  %.4f  %.4f kg m\xc2\xb2", inertia.x, inertia.y, inertia.z);
        ImGui::SetItemTooltip("Moments of inertia about the principal axes through the centre of mass, which are "
            "usually close to the aeroplane's x, y and z axes");
        if (mass > 0.0f)
        {
            // A solid box with the same mass and inertia
            float a2 = 6.0f * (inertia.y + inertia.z - inertia.x) / mass;
            float b2 = 6.0f * (inertia.x + inertia.z - inertia.y) / mass;
            float c2 = 6.0f * (inertia.x + inertia.y - inertia.z) / mass;
            Row("Equivalent box", "%.2f x %.2f x %.2f m", sqrtf(std::max(a2, 0.0f)), sqrtf(std::max(b2, 0.0f)),
                sqrtf(std::max(c2, 0.0f)));
            ImGui::SetItemTooltip("The length (x), width (y) and height (z) of a solid box with the same mass and "
                "inertia");
        }
        Row("Size", "%.2f x %.2f x %.2f m", size.x, size.y, size.z);
        ImGui::SetItemTooltip("The length, span and height of the parts that collide");
        ImGui::EndTable();
    }

    Heading("Main wing");
    if (!anyWing)
    {
        ImGui::TextDisabled("Tick the surfaces that make up the main wing, below");
    }
    else if (ImGui::BeginTable("wingSummary", 2, flags))
    {
        setupColumns();
        float meanChord = span > 0.0f ? wingArea / span : 0.0f;
        Row("Area", "%.4f m\xc2\xb2 (%.1f dm\xc2\xb2)", wingArea, wingArea * 100.0f);
        Row("Span", "%.3f m", span);
        Row("Mean chord", "%.3f m", meanChord);
        Row("Aspect ratio", "%.1f", meanChord > 0.0f ? span / meanChord : 0.0f);
        Row("Wing loading", "%.2f kg/m\xc2\xb2 (%.1f g/dm\xc2\xb2)", mass / wingArea, mass * 10.0f / wingArea);
        Row("Centre of mass", "%s", DescribeCentreOfMassFromWing(com.x, wingX, meanChord).c_str());
        ImGui::SetItemTooltip("Measured from the area-weighted middle of the main wing's chord");
        if (tailArea > 0.0f && meanChord > 0.0f)
        {
            Row("Tail volume", "%.2f", tailArea * (com.x - tailX) / (wingArea * meanChord));
            ImGui::SetItemTooltip("Horizontal tail volume: the tailplane area times its distance behind the centre "
                "of mass, divided by the wing area and mean chord. Typically 0.35 to 0.8. Approximate.");
        }
        if (finArea > 0.0f && span > 0.0f)
        {
            Row("Fin volume", "%.3f", finArea * (com.x - finX) / (wingArea * span));
            ImGui::SetItemTooltip("Vertical tail volume: the fin area times its distance behind the centre of mass, "
                "divided by the wing area and span. Typically 0.02 to 0.05. Approximate.");
        }
        ImGui::EndTable();
    }

    Heading("Surfaces");
    if (ImGui::BeginTable("surfaceSummary", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV |
        ImGuiTableFlags_SizingFixedFit))
    {
        const float padding = ImGui::GetStyle().CellPadding.x * 2.0f;
        ImGui::TableSetupColumn("Main wing", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Area (m\xc2\xb2)", ImGuiTableColumnFlags_WidthFixed,
            ImGui::CalcTextSize("Area (m\xc2\xb2)").x + padding);
        ImGui::TableSetupColumn("Facing", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("sideways").x + padding);
        ImGui::TableHeadersRow();
        for (size_t i = 0 ; i != surfaces.size() ; ++i)
        {
            Surface& s = surfaces[i];
            ImGui::PushID((int) i);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            if (ImGui::Checkbox("##main", &s.mMainWing))
                mMainWingChoices[s.mName] = s.mMainWing;
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(s.mName.c_str());
            ImGui::TableNextColumn();
            ImGui::Text("%.4f", s.mArea);
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", s.mHorizontal ? "up" : (s.mVertical ? "sideways" : "angled"));
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
}
