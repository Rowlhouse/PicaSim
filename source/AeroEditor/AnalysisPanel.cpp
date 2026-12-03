#include "AnalysisPanel.h"
#include "EditorHost.h"
#include "SummaryPanel.h"
#include "Theme.h"
#include "Icons.h"
#include "PlotAxes.h"

#include "Aeroplane.h"
#include "AeroplanePhysics.h"

#include "imgui.h"
#include "implot.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace
{
//======================================================================================================================
/// One curve from the results, against the angle of attack
void PlotCurve(const char* label, const WindTunnelResult& result, float WindTunnelPoint::*value, bool reference)
{
    std::vector<float> xs, ys;
    for (const WindTunnelPoint& p : result.mPoints)
    {
        xs.push_back(p.mAlpha);
        ys.push_back(p.*value);
    }
    ImPlotSpec spec;
    if (reference)
    {
        spec.LineColor = GetThemeColours().mPlotReference;
        spec.Flags = ImPlotItemFlags_NoLegend;
    }
    else
    {
        spec.LineWeight = 2.0f;
        spec.LineColor = GetThemeColours().mPlotLine;
    }
    ImPlot::PlotLine(reference ? "##centred" : label, xs.data(), ys.data(), (int) xs.size(), spec);
}

//======================================================================================================================
float GetLD(const WindTunnelPoint& p)
{
    return p.mCD != 0.0f ? p.mCL / p.mCD : 0.0f;
}

//======================================================================================================================
/// The range of one of the results' values, or of the lift / drag if value is null
void AddToRange(PlotRange& range, const WindTunnelResult& result, float WindTunnelPoint::*value)
{
    for (const WindTunnelPoint& p : result.mPoints)
        range.Add(value ? p.*value : GetLD(p));
}

//======================================================================================================================
void PlotLD(const WindTunnelResult& result, bool reference)
{
    std::vector<float> xs, ys;
    for (const WindTunnelPoint& p : result.mPoints)
    {
        xs.push_back(p.mAlpha);
        ys.push_back(GetLD(p));
    }
    ImPlotSpec spec;
    if (reference)
    {
        spec.LineColor = GetThemeColours().mPlotReference;
        spec.Flags = ImPlotItemFlags_NoLegend;
    }
    else
    {
        spec.LineWeight = 2.0f;
        spec.LineColor = GetThemeColours().mPlotLine;
    }
    ImPlot::PlotLine(reference ? "##centred" : "L/D", xs.data(), ys.data(), (int) xs.size(), spec);
}

//======================================================================================================================
void Row(const char* label, const char* text, const char* tooltip)
{
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(label);
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(text);
    if (tooltip)
        ImGui::SetItemTooltip("%s", tooltip);
}
}

//======================================================================================================================
bool AnalysisPanel::ReadSetting(const char* line)
{
    int value;
    if (sscanf(line, "AnalysisRunAfterChanges=%d", &value) == 1)
        mAutoRun = value != 0;
    else if (sscanf(line, "AnalysisLiveUpdate=%d", &value) == 1)
        mLiveUpdate = value != 0;
    else if (sscanf(line, "AnalysisShowCentredControls=%d", &value) == 1)
        mShowCentred = value != 0;
    else
        return false;
    return true;
}

//======================================================================================================================
void AnalysisPanel::WriteSettings(ImGuiTextBuffer& buffer) const
{
    buffer.appendf("AnalysisRunAfterChanges=%d\n", mAutoRun ? 1 : 0);
    buffer.appendf("AnalysisLiveUpdate=%d\n", mLiveUpdate ? 1 : 0);
    buffer.appendf("AnalysisShowCentredControls=%d\n", mShowCentred ? 1 : 0);
}

//======================================================================================================================
void AnalysisPanel::ResetOptions()
{
    mAutoRun = true;
    mLiveUpdate = true;
    mShowCentred = true;
}

//======================================================================================================================
void AnalysisPanel::Reset()
{
    mSettingsSet = false;
    mHasResult = false;
    mHasReference = false;
    mReferenceStale = true;
    mRunChangeCount = -1;
}

//======================================================================================================================
bool AnalysisPanel::NeedsReference(bool quick, int changeCount) const
{
    return !mHasReference || mReferenceStale || mReferenceChangeCount != changeCount || (mReferenceIsQuick && !quick);
}

//======================================================================================================================
void AnalysisPanel::Run(Aeroplane& aeroplane, const SummaryPanel& summary, EditorController& controller, bool quick,
    int changeCount)
{
    SummaryPanel::Layout layout = summary.GetLayout(aeroplane);
    mSettings.mArea = layout.mWingArea;
    mSettings.mChord = layout.mMeanChord;
    WindTunnelSettings settings = mSettings;
    if (quick)
    {
        // About a quarter of the work, which is enough to follow a slider
        settings.mStep = std::max(settings.mStep * 2.0f, 2.0f);
        settings.mFirstSettleSteps = 120;
        settings.mSettleSteps = 15;
    }

    float controls[Controller::MAX_CHANNELS];
    bool centred = true;
    for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
    {
        controls[i] = controller.GetControl((Controller::Channel) i);
        centred = centred && controls[i] == 0.0f;
    }

    // The aeroplane with its controls centred, measured first so the surfaces are left where the controls put them
    if (mShowCentred && !centred && NeedsReference(quick, changeCount))
    {
        for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
            controller.SetControl((Controller::Channel) i, 0.0f);
        mReference = RunWindTunnel(aeroplane, settings);
        for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
            controller.SetControl((Controller::Channel) i, controls[i]);
        mHasReference = true;
        mReferenceIsQuick = quick;
        mReferenceStale = false;
        mReferenceChangeCount = changeCount;
    }

    mResult = RunWindTunnel(aeroplane, settings);
    mResultIsQuick = quick;
    mResultCentred = centred;
    mHasResult = true;
    if (centred)
    {
        // That's the reference too
        mReference = mResult;
        mHasReference = true;
        mReferenceIsQuick = quick;
        mReferenceStale = false;
        mReferenceChangeCount = changeCount;
    }
}

//======================================================================================================================
bool AnalysisPanel::Draw(Aeroplane* aeroplane, const SummaryPanel& summary, int changeCount,
    EditorController& controller)
{
    if (!aeroplane || !aeroplane->GetPhysics())
    {
        ImGui::TextDisabled("Nothing open");
        return false;
    }
    if (!mSettingsSet)
    {
        mSettings.mAirspeed = std::max(aeroplane->GetAeroplaneSettings().mLaunchSpeed, 5.0f);
        mSettingsSet = true;
    }

    // The settings, and when to run. Changing them or pressing Run runs straight away.
    bool run = false;
    const float width = ImGui::GetFontSize() * 6.0f;
    ImGui::SetNextItemWidth(width);
    if (ImGui::InputFloat("Airspeed (m/s)", &mSettings.mAirspeed, 0.0f, 0.0f, "%.1f"))
    {
        run = true;
        mReferenceStale = true;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(width * 1.6f);
    float range[2] = {mSettings.mMinAlpha, mSettings.mMaxAlpha};
    if (ImGui::InputFloat2("Angles (\xc2\xb0)", range, "%.0f"))
    {
        mSettings.mMinAlpha = std::max(range[0], -90.0f);
        mSettings.mMaxAlpha = std::min(std::max(range[1], mSettings.mMinAlpha + 1.0f), 90.0f);
        run = true;
        mReferenceStale = true;
    }
    if (ImGui::Button(ICON_RUN " Run"))
    {
        run = true;
        mReferenceStale = true;
    }
    if (mHasResult)
        ImGui::SetItemTooltip("Runs the wind tunnel now. The last run took %.0f ms%s.", mResult.mMilliseconds,
            mResultIsQuick ? " (a quick one, while something was being moved)" : "");
    ImGui::SameLine();
    ImGui::Checkbox("Run after each change", &mAutoRun);
    ImGui::SetItemTooltip("Runs the wind tunnel again whenever the aeroplane or the controls change");
    ImGui::SameLine();
    ImGui::BeginDisabled(!mAutoRun);
    ImGui::Checkbox("Live update", &mLiveUpdate);
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("Also runs while a control slider or the manipulator is being moved, with fewer angles "
        "so it keeps up. A full run follows when it's let go.");
    ImGui::SameLine();
    bool showCentredChanged = ImGui::Checkbox("Show centred controls", &mShowCentred);
    ImGui::SetItemTooltip("When any of the controls aren't centred, also draws the aeroplane with them all centred, in "
        "grey, to show what the controls do");

    float controls[Controller::MAX_CHANNELS];
    bool controlsChanged = false;
    for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
    {
        controls[i] = controller.GetControl((Controller::Channel) i);
        controlsChanged = controlsChanged || controls[i] != mRunControls[i];
    }
    // Run again after an edit or a control change. While a slider or manipulator is being moved (with the mouse held
    // down), only run (quickly) if live updates are on, and do a full run when it's let go.
    const bool changed = changeCount != mRunChangeCount || controlsChanged;
    const bool mouseDown = ImGui::IsMouseDown(ImGuiMouseButton_Left);
    bool quick = false;
    if (!mHasResult)
    {
        run = true;
    }
    else if (!run && mAutoRun)
    {
        if (mouseDown && mLiveUpdate && changed)
        {
            run = true;
            quick = true;
            mMoving = true;
        }
        else if (!mouseDown && (changed || mResultIsQuick))
        {
            run = true;
        }
    }
    if (!mouseDown)
        mMoving = false;
    // Turning on the centred controls needs them measuring, if they're out of date
    if (showCentredChanged && mShowCentred && !mResultCentred && NeedsReference(mResultIsQuick, changeCount))
        run = true;

    if (run)
    {
        Run(*aeroplane, summary, controller, quick, changeCount);
        mRunChangeCount = changeCount;
        for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
            mRunControls[i] = controls[i];
    }

    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("The whole aeroplane in still air, with the controls as they are in the Controls panel. "
        "Coefficients use the main wing's area and mean chord (see the Summary panel).");
    ImGui::PopStyleColor();
    DrawResults(*aeroplane);
    return run;
}

//======================================================================================================================
void AnalysisPanel::DrawResults(const Aeroplane& aeroplane)
{
    if (!mHasResult)
        return;
    if (!mResult.mProblem.empty())
    {
        ImGui::TextColored(GetThemeColours().mWarning, "%s", mResult.mProblem.c_str());
        return;
    }

    // The numbers. Always the same rows, with the values in the same place, so nothing moves as the results change.
    char text[256];
    if (ImGui::BeginTable("numbers", 2, ImGuiTableFlags_SizingFixedFit))
    {
        ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("Static margin").x +
            ImGui::GetFontSize() * 2.0f);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);

        const char* marginTip = "How far the neutral point is behind the centre of mass. Positive is stable: the nose "
            "drops if the aeroplane is disturbed nose up. Gliders are often 5 to 15%.";
        const char* neutralTip = "With the centre of mass here, the aeroplane would be neutrally stable in pitch. "
            "Measured in the aeroplane's axes, from the same origin as the parts.";
        if (mResult.mHasStaticMargin)
        {
            const AeroplanePhysics& physics = *aeroplane.GetPhysics();
            const Transform& tm = physics.GetTransform();
            const Vector3 com = tm.TransposeRotateVec(physics.GetCoMTransform().GetTrans() - tm.GetTrans());
            const float margin = mResult.mStaticMargin;
            snprintf(text, sizeof(text), "%.0f%% of the mean chord%s", margin * 100.0f,
                margin < 0.0f ? " (unstable)" : (margin < 0.03f ? " (only just stable)" :
                (margin > 0.3f ? " (very stable, may need a lot of elevator)" : "")));
            Row("Static margin", text, marginTip);
            snprintf(text, sizeof(text), "x = %.3f m", com.x - margin * mSettings.mChord);
            Row("Neutral point", text, neutralTip);
        }
        else
        {
            Row("Static margin", "Couldn't be found, as the lift doesn't rise steadily between -4 and 6\xc2\xb0",
                marginTip);
            Row("Neutral point", "Couldn't be found, as there's no static margin", neutralTip);
        }

        const char* trimTip = "The angle of attack where the pitching moment is zero, with the controls as they are";
        const char* speedTip = "The airspeed at which the lift at the trim angle holds up the aeroplane's weight, "
            "roughly the speed it will glide at";
        if (mResult.mHasTrim)
        {
            snprintf(text, sizeof(text), "%.1f\xc2\xb0, CL %.2f, L/D %.1f", mResult.mTrimAlpha, mResult.mTrimCL,
                mResult.mTrimLD);
            Row("Trims at", text, trimTip);
            if (mResult.mTrimSpeed > 0.0f)
            {
                snprintf(text, sizeof(text), "%.1f m/s (%.0f km/h)", mResult.mTrimSpeed, mResult.mTrimSpeed * 3.6f);
                Row("Trim speed", text, speedTip);
            }
            else
            {
                Row("Trim speed", "None, as there's no lift at the trim angle", speedTip);
            }
        }
        else
        {
            Row("Trims at", "Doesn't trim between these angles. Try more angles, or move the elevator.", trimTip);
            Row("Trim speed", "None, as it doesn't trim", speedTip);
        }
        ImGui::EndTable();
    }

    // The graphs
    const bool reference = mShowCentred && mHasReference && !mResultCentred && mReference.mProblem.empty();
    ImVec2 size = ImGui::GetContentRegionAvail();
    size.y = std::max(size.y, ImGui::GetFontSize() * 20.0f);
    // Each axis covers a whole number of ticks, so it only changes when a curve passes one, and the graphs don't
    // jitter as the controls move
    PlotRange alphas;
    for (const WindTunnelPoint& p : mResult.mPoints)
        alphas.Add(p.mAlpha);
    const float fontSize = ImGui::GetFontSize();
    auto setupAxes = [&](const char* label, float WindTunnelPoint::*value)
    {
        PlotRange range;
        AddToRange(range, mResult, value);
        if (reference)
            AddToRange(range, mReference, value);
        ImPlot::SetupAxes("Angle of attack (\xc2\xb0)", label);
        SetupRoundedAxis(ImAxis_X1, alphas, fontSize * 3.5f, false);
        SetupRoundedAxis(ImAxis_Y1, range, fontSize * 1.2f);
    };
    if (ImPlot::BeginSubplots("##curves", 2, 2, size, ImPlotSubplotFlags_LinkAllX))
    {
        struct Graph
        {
            const char* mTitle;
            const char* mLabel;
            float WindTunnelPoint::*mValue;
        };
        const Graph graphs[3] = {
            {"Lift", "CL", &WindTunnelPoint::mCL},
            {"Drag", "CD", &WindTunnelPoint::mCD},
            {"Pitching moment", "CM", &WindTunnelPoint::mCM}};
        for (const Graph& graph : graphs)
        {
            if (ImPlot::BeginPlot(graph.mTitle, ImVec2(), ImPlotFlags_NoLegend))
            {
                setupAxes(graph.mLabel, graph.mValue);
                if (reference)
                    PlotCurve(graph.mLabel, mReference, graph.mValue, true);
                PlotCurve(graph.mLabel, mResult, graph.mValue, false);
                if (graph.mValue == &WindTunnelPoint::mCM)
                {
                    double zero = 0.0;
                    ImPlot::PlotInfLines("##zero", &zero, 1, ImPlotSpec(ImPlotProp_Flags,
                        (ImPlotItemFlags) ImPlotInfLinesFlags_Horizontal, ImPlotProp_LineColor,
                        GetThemeColours().mPlotZero));
                }
                if (reference && mReference.mHasTrim)
                {
                    double trim = mReference.mTrimAlpha;
                    ImPlot::PlotInfLines("##centredtrim", &trim, 1, ImPlotSpec(ImPlotProp_LineColor,
                        GetThemeColours().mPlotReference));
                }
                if (mResult.mHasTrim)
                {
                    double trim = mResult.mTrimAlpha;
                    ImPlot::PlotInfLines("##trim", &trim, 1, ImPlotSpec(ImPlotProp_LineColor,
                        GetThemeColours().mTrim));
                }
                ImPlot::EndPlot();
            }
        }
        if (ImPlot::BeginPlot("Lift / drag", ImVec2(), ImPlotFlags_NoLegend))
        {
            setupAxes("L/D", nullptr);
            if (reference)
                PlotLD(mReference, true);
            PlotLD(mResult, false);
            if (reference && mReference.mHasTrim)
            {
                double trim = mReference.mTrimAlpha;
                ImPlot::PlotInfLines("##centredtrim", &trim, 1, ImPlotSpec(ImPlotProp_LineColor,
                    GetThemeColours().mPlotReference));
            }
            if (mResult.mHasTrim)
            {
                double trim = mResult.mTrimAlpha;
                ImPlot::PlotInfLines("##trim", &trim, 1, ImPlotSpec(ImPlotProp_LineColor,
                    GetThemeColours().mTrim));
            }
            ImPlot::EndPlot();
        }
        ImPlot::EndSubplots();
    }
}
