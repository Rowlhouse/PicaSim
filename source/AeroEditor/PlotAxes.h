#ifndef PLOTAXES_H
#define PLOTAXES_H

#include "implot.h"

#include <vector>

/// The smallest and largest of the values seen, for the range of a graph's axis
struct PlotRange
{
    double mMin = 1e30;
    double mMax = -1e30;

    void Add(double value);
    void Add(const std::vector<float>& values);
    bool IsEmpty() const {return mMin > mMax;}
};

/// Sets up a graph's axis to cover the range with a little room to spare, widened to a whole number of ticks. The
/// ticks are 1, 2 or 5 times a power of ten apart, as close together as they can be while staying at least spacing
/// pixels apart. As the axis only changes when the data passes a tick, the graph doesn't jitter as the data changes.
/// Without room, it isn't widened beyond the next tick, which suits a range the user chose. Call it after BeginPlot
/// and SetupAxes, and before plotting.
void SetupRoundedAxis(ImAxis axis, const PlotRange& range, float spacing, bool room = true);

#endif
