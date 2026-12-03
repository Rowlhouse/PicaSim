#include "TrimPanel.h"
#include "AeroDocument.h"
#include "EditorHost.h"
#include "Placement.h"
#include "SummaryPanel.h"
#include "Theme.h"
#include "Icons.h"

#include "Aeroplane.h"
#include "AeroplanePhysics.h"
#include "Fuselage.h"
#include "Wing.h"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
//======================================================================================================================
/// A label for a Shape, from its name, or where it is and what it weighs if it hasn't got one
std::string GetShapeLabel(const XmlText& xml, int element)
{
    const std::string* name = xml.GetElement(element).GetAttribute("name");
    char text[256];
    snprintf(text, sizeof(text), "%s (%s kg at x = %s m)", name && !name->empty() ? name->c_str() : "Shape",
        FormatNumber(GetEffectiveFloat(xml, element, "mass", 0.0f)).c_str(),
        FormatNumber(GetEffectiveFloat(xml, element, "positionX", 0.0f)).c_str());
    return text;
}

//======================================================================================================================
int FindWing(const XmlText& xml, const std::string& name)
{
    for (int i = 0 ; i != xml.GetNumElements() ; ++i)
    {
        const std::string* n = xml.GetElement(i).GetAttribute("name");
        if (xml.GetElement(i).mName == "Wing" && n && *n == name)
            return i;
    }
    return -1;
}

//======================================================================================================================
/// The centre of mass, in the aeroplane's axes
Vector3 GetCentreOfMass(const Aeroplane& aeroplane)
{
    const AeroplanePhysics& physics = *aeroplane.GetPhysics();
    const Transform& tm = physics.GetTransform();
    return tm.TransposeRotateVec(physics.GetCoMTransform().GetTrans() - tm.GetTrans());
}
}

//======================================================================================================================
void TrimPanel::Reset()
{
    mDefaultsChosen = false;
    mHasSolution = false;
    mBallast = -1;
    mTail.clear();
}

//======================================================================================================================
void TrimPanel::ChooseDefaults(const AeroDocument& document, Aeroplane& aeroplane, const SummaryPanel& summary)
{
    mSpeed = std::max(aeroplane.GetAeroplaneSettings().mLaunchSpeed, 5.0f);
    std::vector<int> ballast = FindBallastShapes(document.GetAeroplane());
    mBallast = ballast.empty() ? -1 : ballast[0];
    mMethod = mBallast >= 0 ? TRIM_BALLAST_MASS : TRIM_TAIL_INCIDENCE;

    // The tailplane: the horizontal surfaces behind the main wing
    mTail.clear();
    SummaryPanel::Layout layout = summary.GetLayout(aeroplane);
    for (const SummaryPanel::Surface& surface : layout.mSurfaces)
    {
        if (surface.mHorizontal && !surface.mMainWing && !surface.mFuselage && surface.mCentre.x < layout.mWingX)
            mTail.insert(surface.mName);
    }
    mDefaultsChosen = true;
}

//======================================================================================================================
void TrimPanel::AddBallast(AeroDocument& document, Aeroplane& aeroplane, const SummaryPanel& summary)
{
    // Most of the way from the centre of mass to the front of the parts, where the nose usually is
    const AeroplanePhysics& physics = *aeroplane.GetPhysics();
    const Vector3 com = GetCentreOfMass(aeroplane);
    float front = com.x;
    for (const Wing* wing : physics.GetWings())
        front = std::max(front, wing->GetTMLocal().GetTrans().x + fabsf(wing->GetExtents().x) * 0.5f);
    for (const Fuselage* fuselage : physics.GetFuselages())
        front = std::max(front, fuselage->GetTMLocal().GetTrans().x + fabsf(fuselage->GetExtents().x) * 0.5f);
    const float scale = aeroplane.GetAeroplaneSettings().mSizeScale;
    const float x = (com.x + 0.8f * (front - com.x)) / scale;
    const float size = std::max(summary.GetLayout(aeroplane).mMeanChord * 0.2f, 0.01f) / scale;

    XmlText& xml = document.GetAeroplane();
    document.BeginEdit();
    int physicsElement = xml.FindChild(-1, "Physics");
    if (physicsElement < 0)
        physicsElement = xml.AddElement(-1, "Physics", {});
    int geometry = xml.FindChild(physicsElement, "Geometry");
    if (geometry < 0)
        geometry = xml.AddElement(physicsElement, "Geometry", {});
    XmlText::AttributeValues attributes = {
        {"type", "box"}, {"name", "Ballast"}, {"mass", "0.0"},
        {"positionX", FormatNumber(x)}, {"positionY", "0.0"}, {"positionZ", FormatNumber(com.z / scale)},
        {"extentsX", FormatNumber(size)}, {"extentsY", FormatNumber(size)}, {"extentsZ", FormatNumber(size)},
        {"render", "true"}, {"collide", "false"}};
    mBallast = xml.AddElement(geometry, "Shape", attributes);
    document.EndEdit();
    mHasSolution = false;
}

//======================================================================================================================
bool TrimPanel::Draw(AeroDocument& document, Aeroplane* aeroplane, const SummaryPanel& summary,
    EditorController& controller, const BuildAeroplaneFunction& build, int& selected)
{
    if (!document.IsOpen() || !aeroplane || !aeroplane->GetPhysics())
    {
        ImGui::TextDisabled("Nothing open");
        return false;
    }
    if (!mDefaultsChosen)
        ChooseDefaults(document, *aeroplane, summary);
    bool find = false;
    if (mFindRequested)
    {
        mSpeed = mFindSpeed;
        mMethod = mFindMethod;
        mFindRequested = false;
        find = true;
    }
    XmlText& xml = document.GetAeroplane();
    if (mBallast >= xml.GetNumElements() || (mBallast >= 0 && xml.GetElement(mBallast).mName != "Shape"))
        mBallast = -1;
    // A solution is only good for the aeroplane it was found for
    if (mHasSolution && mSolutionChangeCount != document.GetChangeCount())
        mHasSolution = false;

    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("Finds the change that makes the aeroplane fly steadily at this speed with its controls "
        "centred, using PicaSim's own aerodynamics.");
    ImGui::PopStyleColor();

    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
    if (ImGui::InputFloat("Speed (m/s)", &mSpeed, 0.0f, 0.0f, "%.1f"))
    {
        mSpeed = ClampToRange(mSpeed, 1.0f, 200.0f);
        mHasSolution = false;
    }
    ImGui::SetItemTooltip("The airspeed to trim for. Gliders are usually trimmed for a little above their minimum "
        "sink speed, and powered aeroplanes for their cruise or launch speed.");

    // What to change
    int method = (int) mMethod;
    Heading("Change");
    bool changed = ImGui::RadioButton("Ballast mass", &method, TRIM_BALLAST_MASS);
    ImGui::SetItemTooltip("Changes how heavy the ballast is, where it is. More weight at the nose trims faster.");
    ImGui::SameLine();
    changed |= ImGui::RadioButton("Ballast position", &method, TRIM_BALLAST_POSITION);
    ImGui::SetItemTooltip("Moves the ballast forwards or back, keeping its weight. Further forward trims faster.");
    ImGui::SameLine();
    changed |= ImGui::RadioButton("Tailplane angle", &method, TRIM_TAIL_INCIDENCE);
    ImGui::SetItemTooltip("Changes the tailplane's angle (its incidence). Less angle trims faster.");
    mMethod = (TrimMethod) method;
    if (changed)
        mHasSolution = false;

    if (mMethod == TRIM_BALLAST_MASS || mMethod == TRIM_BALLAST_POSITION)
    {
        std::vector<int> shapes = FindBallastShapes(xml);
        std::string preview = mBallast >= 0 ? GetShapeLabel(xml, mBallast) : "None";
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 20.0f);
        if (ImGui::BeginCombo("Ballast", preview.c_str()))
        {
            for (int shape : shapes)
            {
                if (ImGui::Selectable(GetShapeLabel(xml, shape).c_str(), shape == mBallast))
                {
                    mBallast = shape;
                    mHasSolution = false;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("Shapes named as ballast (Nose weight, NoseWeight, cg_ballast or Ballast), then any "
            "others that don't collide");
        ImGui::SameLine();
        if (mBallast >= 0 && ImGui::SmallButton("Select"))
            selected = mBallast;
        bool named = false;
        for (int shape : shapes)
        {
            const std::string* name = xml.GetElement(shape).GetAttribute("name");
            named = named || (name && IsBallastName(*name));
        }
        if (!named)
        {
            if (ImGui::Button("Add a ballast Shape"))
            {
                AddBallast(document, *aeroplane, summary);
                selected = mBallast;
            }
            ImGui::SetItemTooltip("Adds a Shape named Ballast towards the nose, with no mass yet and not colliding, "
                "so trimming can change it. Move it to where the ballast would really go.");
        }
    }
    else
    {
        ImGui::TextDisabled("Tailplane surfaces to change (copies and mirrors follow the ones they copy):");
        SummaryPanel::Layout layout = summary.GetLayout(*aeroplane);
        for (const SummaryPanel::Surface& surface : layout.mSurfaces)
        {
            if (!surface.mHorizontal || surface.mMainWing || surface.mFuselage)
                continue;
            int element = FindWing(xml, surface.mName);
            if (element < 0)
                continue;
            bool ticked = mTail.count(surface.mName) != 0;
            ImGui::PushID(surface.mName.c_str());
            if (ImGui::Checkbox(surface.mName.c_str(), &ticked))
            {
                if (ticked)
                    mTail.insert(surface.mName);
                else
                    mTail.erase(surface.mName);
                mHasSolution = false;
            }
            ImGui::SameLine();
            ImGui::TextDisabled("changes %s", GetIncidenceAttribute(xml, element).c_str());
            ImGui::PopID();
        }
    }

    // Find it
    ImGui::Spacing();
    bool rebuilt = false;
    if (ImGui::Button(ICON_RUN " Find the trim") || find)
    {
        SummaryPanel::Layout layout = summary.GetLayout(*aeroplane);
        TrimRequest request;
        request.mMethod = mMethod;
        request.mSpeed = mSpeed;
        request.mBallast = mBallast;
        request.mArea = layout.mWingArea;
        request.mChord = layout.mMeanChord;
        for (const std::string& name : mTail)
        {
            int element = FindWing(xml, name);
            if (element >= 0)
                request.mTail.push_back(element);
        }

        // Trim is for the aeroplane flying hands off, so centre the controls while finding it
        float controls[Controller::MAX_CHANNELS];
        for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
        {
            controls[i] = controller.GetControl((Controller::Channel) i);
            controller.SetControl((Controller::Channel) i, 0.0f);
        }
        mSolution = SolveTrim(xml, request, build);
        for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
            controller.SetControl((Controller::Channel) i, controls[i]);
        mHasSolution = true;
        mSolutionChangeCount = document.GetChangeCount();
        rebuilt = true;
    }
    ImGui::SetItemTooltip("Works it out without changing anything yet. It may take a second or two.");

    if (mHasSolution)
        DrawSolution(document, *aeroplane, summary);
    return rebuilt;
}

//======================================================================================================================
void TrimPanel::DrawSolution(AeroDocument& document, const Aeroplane& aeroplane, const SummaryPanel& summary)
{
    Heading("Result");
    if (!mSolution.mFound)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, GetThemeColours().mWarning);
        ImGui::TextWrapped("%s", mSolution.mProblem.c_str());
        ImGui::PopStyleColor();
        return;
    }

    XmlText& xml = document.GetAeroplane();
    for (const TrimSolution::Change& change : mSolution.mChanges)
    {
        const std::string* name = xml.GetElement(change.mElement).GetAttribute("name");
        ImGui::BulletText("%s: %s from %s to %s", name && !name->empty() ? name->c_str() :
            xml.GetElement(change.mElement).mName.c_str(), change.mAttribute.c_str(),
            FormatNumber(change.mBefore).c_str(), FormatNumber(change.mAfter).c_str());
    }
    if (mSolution.mMassAfter != mSolution.mMassBefore)
        ImGui::BulletText("Total mass %.3f to %.3f kg", mSolution.mMassBefore, mSolution.mMassAfter);
    float moved = mSolution.mCoMAfter.x - mSolution.mCoMBefore.x;
    if (fabsf(moved) > 1e-5f)
        ImGui::BulletText("The centre of mass moves %.1f mm %s", fabsf(moved) * 1000.0f, moved > 0.0f ? "forwards" :
            "back");

    // Where the centre of mass is relative to the wing once trimmed, as the Summary panel gives it
    SummaryPanel::Layout layout = summary.GetLayout(aeroplane);
    if (layout.mAnyWing && layout.mMeanChord > 0.0f)
    {
        ImGui::BulletText("The centre of mass is then %s", SummaryPanel::DescribeCentreOfMassFromWing(
            mSolution.mCoMAfter.x, layout.mWingX, layout.mMeanChord).c_str());
        ImGui::SetItemTooltip("Measured from the area-weighted middle of the main wing's chord, as in the Summary "
            "panel");
    }
    ImGui::BulletText("It then trims at %.1f\xc2\xb0 with an L/D of %.1f", mSolution.mTrimAlpha, mSolution.mLD);
    if (mSolution.mHasStaticMargin)
    {
        float margin = mSolution.mStaticMargin;
        if (margin < 0.03f)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, GetThemeColours().mWarning);
            ImGui::BulletText("The static margin would be %.1f%%: %s", margin * 100.0f, margin < 0.0f ?
                "unstable in pitch, so it would be very hard to fly" : "only just stable, so it would be twitchy and "
                "its trim speed would wander");
            ImGui::PopStyleColor();
        }
        else
        {
            ImGui::BulletText("The static margin would be %.0f%%", margin * 100.0f);
        }
    }

    if (ImGui::Button("Apply"))
    {
        document.BeginEdit();
        ApplyTrim(xml, mSolution);
        document.EndEdit();
        mHasSolution = false;
    }
    ImGui::SetItemTooltip("Makes the change. It can be undone.");
}
