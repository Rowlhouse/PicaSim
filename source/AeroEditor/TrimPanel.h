#ifndef TRIMPANEL_H
#define TRIMPANEL_H

#include "Trim.h"

#include <set>
#include <string>

class AeroDocument;
class Aeroplane;
class EditorController;
class SummaryPanel;

//======================================================================================================================
/// Trims the aeroplane to fly at a chosen speed with its controls centred, by changing the ballast's mass or position,
/// or the tailplane's angle. The change is shown first, and only made (as one edit that can be undone) when asked.
class TrimPanel
{
public:
    /// Shows the panel. build rebuilds the live aeroplane from some text. Returns true if it did that while finding a
    /// trim, so the caller needs to rebuild it from the document.
    bool Draw(AeroDocument& document, Aeroplane* aeroplane, const SummaryPanel& summary, EditorController& controller,
        const BuildAeroplaneFunction& build, int& selected);

    /// Forgets the choices and results, for when another aeroplane is opened
    void Reset();

    /// Finds a trim when next drawn, as if the button had been pressed, for screenshots
    void RequestFind(float speed, TrimMethod method) {mFindSpeed = speed; mFindMethod = method; mFindRequested = true;}

private:
    void ChooseDefaults(const AeroDocument& document, Aeroplane& aeroplane, const SummaryPanel& summary);
    void AddBallast(AeroDocument& document, Aeroplane& aeroplane, const SummaryPanel& summary);
    void DrawSolution(AeroDocument& document, const Aeroplane& aeroplane, const SummaryPanel& summary);

    bool  mDefaultsChosen = false;
    TrimMethod mMethod = TRIM_BALLAST_MASS;
    float mSpeed = 10.0f;
    int   mBallast = -1;                 ///< The ballast Shape element
    std::set<std::string> mTail;         ///< The names of the tailplane surfaces to change

    bool  mFindRequested = false;
    float mFindSpeed = 0.0f;
    TrimMethod mFindMethod = TRIM_BALLAST_MASS;

    bool  mHasSolution = false;
    unsigned mSolutionChangeCount = 0;   ///< The document's change count when it was found
    TrimSolution mSolution;
};

#endif
