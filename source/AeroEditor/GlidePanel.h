#ifndef GLIDEPANEL_H
#define GLIDEPANEL_H

#include "GlidePolar.h"
#include "Controller.h"

#include "imgui.h"

class Aeroplane;
class EditorController;
class SummaryPanel;

//======================================================================================================================
/// The glide polar: sink rate and glide ratio against airspeed, with the minimum sink and the best glide, and the
/// elevator it takes to trim at each speed
class GlidePanel
{
public:
    /// Shows the panel. Returns true if it worked out the polar this frame, which moves the aeroplane, so the caller
    /// can put it back.
    bool Draw(Aeroplane* aeroplane, const SummaryPanel& summary, int changeCount, EditorController& controller);

    /// Forgets the results, for when another aeroplane is opened
    void Reset();

    bool ReadSetting(const char* line);
    void WriteSettings(ImGuiTextBuffer& buffer) const;
    void ResetOptions();

private:
    void DrawResults();

    GlidePolarSettings mSettings;
    bool mSettingsSet = false;      ///< The speeds have been set from the aeroplane
    bool mAutoRun = true;           ///< Run again after each change, which takes a moment
    bool mLiveUpdate = true;        ///< Run (quickly) while sliders and manipulators are being moved too
    bool mMoving = false;           ///< Live updates are running while something is being moved
    bool mResultIsQuick = false;    ///< The result is from a quick run, so needs a full one
    bool mRunRequested = true;
    int  mRunChangeCount = -1;
    float mRunControls[Controller::MAX_CHANNELS] = {}; ///< The controls when it last ran
    bool mHasResult = false;
    GlidePolarResult mResult;
};

#endif
