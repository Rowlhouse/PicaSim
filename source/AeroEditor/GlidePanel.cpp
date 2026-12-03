#include "GlidePanel.h"
#include "EditorHost.h"
#include "SummaryPanel.h"
#include "Theme.h"
#include "Icons.h"
#include "PlotAxes.h"

#include "Aeroplane.h"

#include "imgui.h"
#include "implot.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace
{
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
bool GlidePanel::ReadSetting(const char* line)
{
    int value;
    if (sscanf(line, "GlideRunAfterChanges=%d", &value) == 1)
        mAutoRun = value != 0;
    else if (sscanf(line, "GlideLiveUpdate=%d", &value) == 1)
        mLiveUpdate = value != 0;
    else if (sscanf(line, "GlideTrim=%d", &value) == 1)
        mSettings.mTrim = value != 0;
    else
        return false;
    return true;
}

//======================================================================================================================
void GlidePanel::WriteSettings(ImGuiTextBuffer& buffer) const
{
    buffer.appendf("GlideRunAfterChanges=%d\n", mAutoRun ? 1 : 0);
    buffer.appendf("GlideLiveUpdate=%d\n", mLiveUpdate ? 1 : 0);
    buffer.appendf("GlideTrim=%d\n", mSettings.mTrim ? 1 : 0);
}

//======================================================================================================================
void GlidePanel::ResetOptions()
{
    mAutoRun = true;
    mLiveUpdate = true;
    mSettings.mTrim = true;
}

//======================================================================================================================
void GlidePanel::Reset()
{
    mSettingsSet = false;
    mHasResult = false;
    mRunRequested = true;
    mRunChangeCount = -1;
}

//======================================================================================================================
bool GlidePanel::Draw(Aeroplane* aeroplane, const SummaryPanel& summary, int changeCount, EditorController& controller)
{
    if (!aeroplane || !aeroplane->GetPhysics())
    {
        ImGui::TextDisabled("Nothing open");
        return false;
    }
    if (!mSettingsSet)
    {
        // Around the launch speed, from well below the stall for most aeroplanes to quite fast
        float launch = std::max(aeroplane->GetAeroplaneSettings().mLaunchSpeed, 5.0f);
        mSettings.mMinSpeed = launch * 0.5f;
        mSettings.mMaxSpeed = launch * 3.0f;
        mSettingsSet = true;
    }

    bool run = mRunRequested;
    const float width = ImGui::GetFontSize() * 6.0f;
    ImGui::SetNextItemWidth(width * 1.6f);
    float range[2] = {mSettings.mMinSpeed, mSettings.mMaxSpeed};
    if (ImGui::InputFloat2("Speeds (m/s)", range, "%.1f"))
    {
        mSettings.mMinSpeed = std::max(range[0], 0.5f);
        mSettings.mMaxSpeed = std::max(range[1], mSettings.mMinSpeed + 1.0f);
        run = true;
    }
    ImGui::SameLine();
    if (ImGui::Checkbox("Trim with the elevator", &mSettings.mTrim))
        run = true;
    ImGui::SetItemTooltip("Moves the elevator (channel 1) at each speed so the aeroplane is trimmed there, which is "
        "how it really glides. The other controls, such as flaps, stay as they are in the Controls panel. Otherwise "
        "the elevator stays as it is too.");
    if (ImGui::Button(ICON_RUN " Run"))
        run = true;
    if (mHasResult)
        ImGui::SetItemTooltip("Works out the polar now. The last one took %.0f ms%s.", mResult.mMilliseconds,
            mResultIsQuick ? " (a quick one, while something was being moved)" : "");
    ImGui::SameLine();
    ImGui::Checkbox("Run after each change", &mAutoRun);
    ImGui::SetItemTooltip("Works out the polar again whenever the aeroplane or the controls change. It takes a "
        "moment.");
    ImGui::SameLine();
    ImGui::BeginDisabled(!mAutoRun);
    ImGui::Checkbox("Live update", &mLiveUpdate);
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("Also works it out while a control slider or the manipulator is being moved, with fewer "
        "speeds so it keeps up as well as it can. A full one follows when it's let go.");

    // Out of date if the aeroplane or the controls have changed (apart from the elevator when it's trimming, as it
    // sets that itself)
    float controls[Controller::MAX_CHANNELS];
    bool controlsChanged = false;
    for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
    {
        controls[i] = controller.GetControl((Controller::Channel) i);
        if (!(mSettings.mTrim && i == Controller::CHANNEL_ELEVATOR) && controls[i] != mRunControls[i])
            controlsChanged = true;
    }
    const bool outOfDate = mHasResult && (changeCount != mRunChangeCount || controlsChanged);
    // While something is being moved (with the mouse held down) only run quickly, and if live updates are on, then
    // do a full run when it's let go
    const bool mouseDown = ImGui::IsMouseDown(ImGuiMouseButton_Left);
    bool quick = false;
    if (!run && mAutoRun)
    {
        if (mouseDown && mLiveUpdate && outOfDate)
        {
            run = true;
            quick = true;
            mMoving = true;
        }
        else if (!mouseDown && (outOfDate || mResultIsQuick))
        {
            run = true;
        }
    }
    if (!mouseDown)
        mMoving = false;
    if (run)
    {
        SummaryPanel::Layout layout = summary.GetLayout(*aeroplane);
        mSettings.mArea = layout.mWingArea;
        mSettings.mChord = layout.mMeanChord;
        GlidePolarSettings settings = mSettings;
        if (quick)
        {
            // About a quarter of the work
            settings.mNumSpeeds = std::max((mSettings.mNumSpeeds + 1) / 2, 2);
            settings.mSettleSteps = 20;
            settings.mNewSpeedSettleSteps = 60;
            settings.mNewElevatorSettleSteps = 30;
        }
        mResult = RunGlidePolar(*aeroplane, controller, settings);
        mResultIsQuick = quick;
        mHasResult = true;
        mRunRequested = false;
        mRunChangeCount = changeCount;
        for (int i = 0 ; i != Controller::MAX_CHANNELS ; ++i)
            mRunControls[i] = controls[i];
    }

    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("A steady glide in still air at each speed, with the controls (such as flaps) as they are in "
        "the Controls panel.");
    ImGui::PopStyleColor();
    // Always a line here, so the graphs don't move
    if (!run && outOfDate)
        ImGui::TextColored(GetThemeColours().mWarning, "The aeroplane or the controls have changed. Press Run to "
            "update it.");
    else
        ImGui::TextDisabled("Up to date");
    DrawResults();
    return run;
}

//======================================================================================================================
void GlidePanel::DrawResults()
{
    if (!mHasResult)
        return;
    if (!mResult.mProblem.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, GetThemeColours().mWarning);
        ImGui::TextWrapped("%s", mResult.mProblem.c_str());
        ImGui::PopStyleColor();
        if (!mResult.mHasMinSink)
            return;
    }

    // The numbers, always in the same place
    char text[256];
    if (ImGui::BeginTable("numbers", 2, ImGuiTableFlags_SizingFixedFit))
    {
        ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("Minimum sink").x +
            ImGui::GetFontSize() * 2.0f);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
        snprintf(text, sizeof(text), "%.2f m/s at %.1f m/s (%.0f km/h)", mResult.mMinSink, mResult.mMinSinkSpeed,
            mResult.mMinSinkSpeed * 3.6f);
        Row("Minimum sink", mResult.mHasMinSink ? text : "None", "The slowest it can come down, for staying up "
            "longest, such as in lift");
        snprintf(text, sizeof(text), "%.1f at %.1f m/s (%.0f km/h)", mResult.mBestLD, mResult.mBestGlideSpeed,
            mResult.mBestGlideSpeed * 3.6f);
        Row("Best glide", mResult.mHasBestGlide ? text : "None", "The furthest it can glide for the height it "
            "loses, for getting somewhere");
        float stall = 0.0f;
        for (const GlidePoint& p : mResult.mPoints)
        {
            if (p.mFound)
                break;
            stall = p.mSpeed;
        }
        if (stall > 0.0f)
            snprintf(text, sizeof(text), "Between %.1f and %.1f m/s", stall,
                stall + (mResult.mSettings.mMaxSpeed - mResult.mSettings.mMinSpeed) /
                std::max(mResult.mSettings.mNumSpeeds - 1, 1));
        else
            snprintf(text, sizeof(text), "Below %.1f m/s", mResult.mSettings.mMinSpeed);
        Row("Stalls", text, "Below this it can't make enough lift to glide steadily");
        ImGui::EndTable();
    }

    // The curves, from the speeds where it glides steadily
    std::vector<float> speeds, sinks, ratios, elevators;
    for (const GlidePoint& p : mResult.mPoints)
    {
        if (!p.mFound)
            continue;
        speeds.push_back(p.mSpeed);
        sinks.push_back(-p.mSink);
        ratios.push_back(p.mLD);
        elevators.push_back(p.mElevator);
    }
    const ThemeColours& colours = GetThemeColours();
    ImPlotSpec line(ImPlotProp_LineColor, colours.mPlotLine, ImPlotProp_LineWeight, 2.0f);
    ImPlotSpec marker(ImPlotProp_Marker, ImPlotMarker_Circle, ImPlotProp_MarkerSize, 5.0f, ImPlotProp_LineColor,
        colours.mTrim, ImPlotProp_MarkerFillColor, colours.mTrim);

    const bool trim = mResult.mSettings.mTrim;
    ImVec2 size = ImGui::GetContentRegionAvail();
    size.y = std::max(size.y, ImGui::GetFontSize() * 20.0f);

    // Each axis covers a whole number of ticks, so the graphs don't jitter as the results change
    const int columns = trim ? 3 : 2;
    PlotRange speedRange;
    speedRange.Add(speeds);
    if (mResult.mHasBestGlide)
        speedRange.Add(0.0);   // The tangent starts at the origin
    const float fontSize = ImGui::GetFontSize();
    auto setupAxes = [&](const char* label, const PlotRange& range)
    {
        ImPlot::SetupAxes("Airspeed (m/s)", label);
        SetupRoundedAxis(ImAxis_X1, speedRange, fontSize * 3.5f);
        SetupRoundedAxis(ImAxis_Y1, range, fontSize * 1.2f);
    };
    if (ImPlot::BeginSubplots("##glide", 1, columns, size, ImPlotSubplotFlags_LinkAllX))
    {
        if (ImPlot::BeginPlot("Sink rate", ImVec2(), ImPlotFlags_NoLegend))
        {
            // Including the tangent from the origin
            PlotRange range;
            range.Add(sinks);
            if (mResult.mHasBestGlide)
                range.Add(0.0);
            setupAxes("Vertical speed (m/s)", range);
            ImPlot::PlotLine("Sink", speeds.data(), sinks.data(), (int) speeds.size(), line);
            if (mResult.mHasBestGlide)
            {
                // The tangent from the origin touches the polar at the best glide
                float x[2] = {0.0f, mResult.mBestGlideSpeed};
                float y[2] = {0.0f, -mResult.mBestGlideSpeed / std::max(mResult.mBestLD, 1e-3f)};
                ImPlot::PlotLine("##tangent", x, y, 2, ImPlotSpec(ImPlotProp_LineColor, colours.mPlotReference));
                ImPlot::PlotScatter("##best", &x[1], &y[1], 1, marker);
            }
            if (mResult.mHasMinSink)
            {
                float x = mResult.mMinSinkSpeed, y = -mResult.mMinSink;
                ImPlot::PlotScatter("##minsink", &x, &y, 1, marker);
            }
            ImPlot::EndPlot();
        }
        if (ImPlot::BeginPlot("Glide ratio", ImVec2(), ImPlotFlags_NoLegend))
        {
            PlotRange range;
            range.Add(ratios);
            setupAxes("L/D", range);
            ImPlot::PlotLine("L/D", speeds.data(), ratios.data(), (int) speeds.size(), line);
            if (mResult.mHasBestGlide)
            {
                float x = mResult.mBestGlideSpeed, y = mResult.mBestLD;
                ImPlot::PlotScatter("##best", &x, &y, 1, marker);
            }
            ImPlot::EndPlot();
        }
        if (trim)
        {
            if (ImPlot::BeginPlot("Elevator to trim", ImVec2(), ImPlotFlags_NoLegend))
            {
                PlotRange range;
                range.Add(elevators);
                setupAxes("Elevator", range);
                ImPlot::PlotLine("Elevator", speeds.data(), elevators.data(), (int) speeds.size(), line);
                double zero = 0.0;
                ImPlot::PlotInfLines("##zero", &zero, 1, ImPlotSpec(ImPlotProp_Flags,
                    (ImPlotItemFlags) ImPlotInfLinesFlags_Horizontal, ImPlotProp_LineColor, colours.mPlotZero));
                ImPlot::EndPlot();
            }
        }
        ImPlot::EndSubplots();
    }
}
