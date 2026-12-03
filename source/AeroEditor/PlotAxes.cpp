#include "PlotAxes.h"

#include "implot_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace
{
//======================================================================================================================
/// The next nice step (1, 2 or 5 times a power of ten) at or above the value
double NiceStepAtLeast(double value)
{
    const double power = std::pow(10.0, std::floor(std::log10(value)));
    const double steps[] = {1.0, 2.0, 5.0, 10.0};
    for (double step : steps)
    {
        if (step * power >= value * (1.0 - 1e-9))
            return step * power;
    }
    return 10.0 * power;
}

//======================================================================================================================
/// The next nice step above this one
double NextNiceStep(double step)
{
    return NiceStepAtLeast(step * 1.001);
}
}

//======================================================================================================================
void PlotRange::Add(double value)
{
    if (!std::isfinite(value))
        return;
    mMin = std::min(mMin, value);
    mMax = std::max(mMax, value);
}

//======================================================================================================================
void PlotRange::Add(const std::vector<float>& values)
{
    for (float value : values)
        Add(value);
}

//======================================================================================================================
void SetupRoundedAxis(ImAxis axis, const PlotRange& range, float spacing, bool room)
{
    double lo = range.IsEmpty() ? 0.0 : range.mMin;
    double hi = range.IsEmpty() ? 1.0 : range.mMax;
    if (hi - lo < 1e-9)
    {
        // A flat line, in the middle
        double half = std::max(std::fabs(lo) * 0.1, 0.5);
        lo -= half;
        hi += half;
    }
    // A little room, so the line doesn't run along the edge
    if (room)
    {
        const double extra = (hi - lo) * 0.02;
        lo -= extra;
        hi += extra;
    }

    // How many ticks fit, from the graph's size when it was last drawn
    const ImRect& rect = GImPlot->CurrentPlot->PlotRect;
    float pixels = axis < ImAxis_Y1 ? rect.GetWidth() : rect.GetHeight();
    if (pixels < 1.0f)
        pixels = 200.0f;
    const int most = std::max(1, (int) (pixels / std::max(spacing, 1.0f)));

    // The smallest nice step that fits, after rounding out to whole ticks
    double step = NiceStepAtLeast((hi - lo) / most);
    long long first = 0, last = 0;
    for (int i = 0 ; i != 20 ; ++i, step = NextNiceStep(step))
    {
        first = (long long) std::floor(lo / step + 1e-9);
        last = std::max(first + 1, (long long) std::ceil(hi / step - 1e-9));
        if (last - first <= most)
            break;
    }
    ImPlot::SetupAxisLimits(axis, first * step, last * step, ImPlotCond_Always);

    // Labelled with as many decimal places as the step needs, all the same
    const int decimals = std::max(0, (int) -std::floor(std::log10(step) + 1e-9));
    std::vector<double> values;
    std::vector<std::string> labels;
    for (long long i = first ; i <= last ; ++i)
    {
        char text[32];
        snprintf(text, sizeof(text), "%.*f", decimals, i == 0 ? 0.0 : i * step);
        values.push_back(i * step);
        labels.push_back(text);
    }
    std::vector<const char*> pointers;
    for (const std::string& label : labels)
        pointers.push_back(label.c_str());
    ImPlot::SetupAxisTicks(axis, values.data(), (int) values.size(), pointers.data(), false);
}
