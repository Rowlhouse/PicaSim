#include "AnalysisPanel.h"
#include "EditorHost.h"
#include "SummaryPanel.h"

#include "Aeroplane.h"
#include "AeroplanePhysics.h"

#include "imgui.h"
#include "implot.h"

#include <algorithm>
#include <vector>

namespace
{
//======================================================================================================================
/// One curve from the results, against the angle of attack
void PlotCurve(const char* label, const WindTunnelResult& result, float WindTunnelPoint::*value, bool previous)
{
    std::vector<float> xs, ys;
    for (const WindTunnelPoint& p : result.mPoints)
    {
        xs.push_back(p.mAlpha);
        ys.push_back(p.*value);
    }
    ImPlotSpec spec;
    if (previous)
    {
        spec.LineColor = ImVec4(0.6f, 0.6f, 0.6f, 0.6f);
        spec.Flags = ImPlotItemFlags_NoLegend;
    }
    else
    {
        spec.LineWeight = 2.0f;
    }
    ImPlot::PlotLine(previous ? "##previous" : label, xs.data(), ys.data(), (int) xs.size(), spec);
}

//======================================================================================================================
void PlotLD(const WindTunnelResult& result, bool previous)
{
    std::vector<float> xs, ys;
    for (const WindTunnelPoint& p : result.mPoints)
    {
        xs.push_back(p.mAlpha);
        ys.push_back(p.mCD != 0.0f ? p.mCL / p.mCD : 0.0f);
    }
    ImPlotSpec spec;
    if (previous)
    {
        spec.LineColor = ImVec4(0.6f, 0.6f, 0.6f, 0.6f);
        spec.Flags = ImPlotItemFlags_NoLegend;
    }
    else
    {
        spec.LineWeight = 2.0f;
    }
    ImPlot::PlotLine(previous ? "##previous" : "L/D", xs.data(), ys.data(), (int) xs.size(), spec);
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
void AnalysisPanel::Reset()
{
    mSettingsSet = false;
    mHasResult = false;
    mHasPrevious = false;
    mRunChangeCount = -1;
}

//======================================================================================================================
void AnalysisPanel::Run(Aeroplane& aeroplane, const SummaryPanel& summary)
{
    SummaryPanel::Layout layout = summary.GetLayout(aeroplane);
    mSettings.mArea = layout.mWingArea;
    mSettings.mChord = layout.mMeanChord;
    if (mHasResult)
    {
        mPrevious = mResult;
        mHasPrevious = true;
    }
    mResult = RunWindTunnel(aeroplane, mSettings);
    mHasResult = true;
}

//======================================================================================================================
bool AnalysisPanel::Draw(Aeroplane* aeroplane, const SummaryPanel& summary, int changeCount,
    const EditorController& controller)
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
        run = true;
    ImGui::SameLine();
    ImGui::SetNextItemWidth(width * 1.6f);
    float range[2] = {mSettings.mMinAlpha, mSettings.mMaxAlpha};
    if (ImGui::InputFloat2("Angles (\xc2\xb0)", range, "%.0f"))
    {
        mSettings.mMinAlpha = std::max(range[0], -90.0f);
        mSettings.mMaxAlpha = std::min(std::max(range[1], mSettings.mMinAlpha + 1.0f), 90.0f);
        run = true;
    }
    if (ImGui::Button("Run"))
        run = true;
    ImGui::SameLine();
    ImGui::Checkbox("Run after each change", &mAutoRun);
    ImGui::SetItemTooltip("Runs the wind tunnel again whenever the aeroplane or the controls change");
    ImGui::SameLine();
    ImGui::Checkbox("Show the previous run", &mShowPrevious);
    ImGui::SetItemTooltip("Draws the run before this one in grey, to show what an edit changed");

    float controls[Controller::MAX_CHANNELS];
    bool controlsChanged = false;
    for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
    {
        controls[i] = controller.GetControl((Controller::Channel) i);
        controlsChanged = controlsChanged || controls[i] != mRunControls[i];
    }
    // Run again after an edit or a control change, but not while a slider or manipulator is being dragged, as it
    // would run every frame
    if (!mHasResult)
        run = true;
    else if (mAutoRun && (changeCount != mRunChangeCount || controlsChanged) &&
        !ImGui::IsMouseDown(ImGuiMouseButton_Left))
        run = true;

    if (run)
    {
        Run(*aeroplane, summary);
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
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.3f, 1.0f), "%s", mResult.mProblem.c_str());
        return;
    }

    // The numbers
    char text[256];
    if (ImGui::BeginTable("numbers", 2, ImGuiTableFlags_SizingStretchProp))
    {
        if (mResult.mHasStaticMargin)
        {
            const AeroplanePhysics& physics = *aeroplane.GetPhysics();
            const Transform& tm = physics.GetTransform();
            const Vector3 com = tm.TransposeRotateVec(physics.GetCoMTransform().GetTrans() - tm.GetTrans());
            const float margin = mResult.mStaticMargin;
            snprintf(text, sizeof(text), "%.0f%% of the mean chord%s", margin * 100.0f,
                margin < 0.0f ? " (unstable)" : (margin < 0.03f ? " (only just stable)" :
                (margin > 0.3f ? " (very stable, may need a lot of elevator)" : "")));
            Row("Static margin", text, "How far the neutral point is behind the centre of mass. Positive is stable: "
                "the nose drops if the aeroplane is disturbed nose up. Gliders are often 5 to 15%.");
            snprintf(text, sizeof(text), "x = %.3f m", com.x - margin * mSettings.mChord);
            Row("Neutral point", text, "With the centre of mass here, the aeroplane would be neutrally stable in "
                "pitch. Measured in the aeroplane's axes, from the same origin as the parts.");
        }
        else
        {
            Row("Static margin", "Couldn't be found from these angles", nullptr);
        }
        if (mResult.mHasTrim)
        {
            snprintf(text, sizeof(text), "%.1f\xc2\xb0, CL %.2f, L/D %.1f", mResult.mTrimAlpha, mResult.mTrimCL,
                mResult.mTrimLD);
            Row("Trims at", text, "The angle of attack where the pitching moment is zero, with the controls as "
                "they are");
            if (mResult.mTrimSpeed > 0.0f)
            {
                snprintf(text, sizeof(text), "%.1f m/s (%.0f km/h)", mResult.mTrimSpeed, mResult.mTrimSpeed * 3.6f);
                Row("Trim speed", text, "The airspeed at which the lift at the trim angle holds up the aeroplane's "
                    "weight, roughly the speed it will glide at");
            }
        }
        else
        {
            Row("Trims at", "Doesn't trim between these angles", "The pitching moment doesn't go from nose up to "
                "nose down in this range. Try more angles, or move the elevator in the Controls panel.");
        }
        ImGui::EndTable();
    }

    // The graphs
    const bool previous = mShowPrevious && mHasPrevious && mPrevious.mProblem.empty();
    ImVec2 size = ImGui::GetContentRegionAvail();
    size.y = std::max(size.y, ImGui::GetFontSize() * 20.0f);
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
                ImPlot::SetupAxes("Angle of attack (\xc2\xb0)", graph.mLabel, ImPlotAxisFlags_AutoFit,
                    ImPlotAxisFlags_AutoFit);
                if (previous)
                    PlotCurve(graph.mLabel, mPrevious, graph.mValue, true);
                PlotCurve(graph.mLabel, mResult, graph.mValue, false);
                if (graph.mValue == &WindTunnelPoint::mCM)
                {
                    double zero = 0.0;
                    ImPlot::PlotInfLines("##zero", &zero, 1, ImPlotSpec(ImPlotProp_Flags,
                        (ImPlotItemFlags) ImPlotInfLinesFlags_Horizontal, ImPlotProp_LineColor,
                        ImVec4(1.0f, 1.0f, 1.0f, 0.3f)));
                }
                if (mResult.mHasTrim)
                {
                    double trim = mResult.mTrimAlpha;
                    ImPlot::PlotInfLines("##trim", &trim, 1, ImPlotSpec(ImPlotProp_LineColor,
                        ImVec4(1.0f, 0.8f, 0.2f, 0.5f)));
                }
                ImPlot::EndPlot();
            }
        }
        if (ImPlot::BeginPlot("Lift / drag", ImVec2(), ImPlotFlags_NoLegend))
        {
            ImPlot::SetupAxes("Angle of attack (\xc2\xb0)", "L/D", ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_AutoFit);
            if (previous)
                PlotLD(mPrevious, true);
            PlotLD(mResult, false);
            if (mResult.mHasTrim)
            {
                double trim = mResult.mTrimAlpha;
                ImPlot::PlotInfLines("##trim", &trim, 1, ImPlotSpec(ImPlotProp_LineColor,
                    ImVec4(1.0f, 0.8f, 0.2f, 0.5f)));
            }
            ImPlot::EndPlot();
        }
        ImPlot::EndSubplots();
    }
}
