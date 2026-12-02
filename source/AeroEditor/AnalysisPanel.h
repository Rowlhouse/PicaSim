#ifndef ANALYSISPANEL_H
#define ANALYSISPANEL_H

#include "WindTunnel.h"
#include "Controller.h"

class Aeroplane;
class EditorController;
class SummaryPanel;

//======================================================================================================================
/// The wind tunnel: graphs of the whole aeroplane's CL, CD, CM and L/D against the angle of attack, with the static
/// margin, neutral point and trim. It can run again after each edit or control change, and show the previous run for
/// comparison.
class AnalysisPanel
{
public:
    /// Shows the panel. changeCount is the document's, so it can run again after edits. Returns true if it ran the
    /// wind tunnel this frame, which moves the aeroplane, so the caller can put it back.
    bool Draw(Aeroplane* aeroplane, const SummaryPanel& summary, int changeCount, const EditorController& controller);

    /// Forgets the results, for when another aeroplane is opened
    void Reset();

private:
    void Run(Aeroplane& aeroplane, const SummaryPanel& summary);
    void DrawResults(const Aeroplane& aeroplane);

    WindTunnelSettings mSettings;
    bool  mSettingsSet = false;     ///< The airspeed has been set from the aeroplane
    bool  mAutoRun = true;
    bool  mShowPrevious = true;
    int   mRunChangeCount = -1;     ///< The document's change count when it last ran
    float mRunControls[Controller::MAX_CHANNELS] = {};
    bool  mHasResult = false;
    bool  mHasPrevious = false;
    WindTunnelResult mResult;
    WindTunnelResult mPrevious;
};

#endif
