#ifndef ANALYSISPANEL_H
#define ANALYSISPANEL_H

#include "WindTunnel.h"
#include "Controller.h"

#include "imgui.h"

class Aeroplane;
class EditorController;
class SummaryPanel;

//======================================================================================================================
/// The wind tunnel: graphs of the whole aeroplane's CL, CD, CM and L/D against the angle of attack, with the static
/// margin, neutral point and trim. It can run again after each edit or control change, and draw the aeroplane with
/// its controls centred alongside, to show what the controls do.
class AnalysisPanel
{
public:
    /// Shows the panel. changeCount is the document's, so it can run again after edits. Returns true if it ran the
    /// wind tunnel this frame, which moves the aeroplane, so the caller can put it back.
    bool Draw(Aeroplane* aeroplane, const SummaryPanel& summary, int changeCount, EditorController& controller);

    /// Forgets the results, for when another aeroplane is opened
    void Reset();

    /// The options (running after changes, live updates and showing centred controls), saved between runs
    bool ReadSetting(const char* line);
    void WriteSettings(ImGuiTextBuffer& buffer) const;
    void ResetOptions();

private:
    /// A quick run uses fewer angles and settles for less time, for updating while something is being moved. It also
    /// measures the aeroplane with its controls centred, if that's needed and out of date.
    void Run(Aeroplane& aeroplane, const SummaryPanel& summary, EditorController& controller, bool quick,
        int changeCount);
    void DrawResults(const Aeroplane& aeroplane);
    bool NeedsReference(bool quick, int changeCount) const;

    WindTunnelSettings mSettings;
    bool  mSettingsSet = false;     ///< The airspeed has been set from the aeroplane
    bool  mAutoRun = true;
    bool  mLiveUpdate = true;       ///< Run (quickly) while sliders and manipulators are being moved too
    bool  mShowCentred = true;      ///< Draw the aeroplane with its controls centred too, when they aren't
    bool  mMoving = false;          ///< Live updates are running while something is being moved
    int   mRunChangeCount = -1;     ///< The document's change count when it last ran
    float mRunControls[Controller::MAX_CHANNELS] = {};

    bool  mHasResult = false;
    bool  mResultIsQuick = false;   ///< The result is from a quick run, so needs a full one
    bool  mResultCentred = false;   ///< The controls were all centred for the result
    WindTunnelResult mResult;

    /// The aeroplane with its controls centred. It only needs measuring again when the aeroplane or the settings
    /// change, not the controls.
    bool  mHasReference = false;
    bool  mReferenceIsQuick = false;
    bool  mReferenceStale = true;   ///< The settings have changed since it was measured
    int   mReferenceChangeCount = -1;
    WindTunnelResult mReference;
};

#endif
