#ifndef SUMMARYPANEL_H
#define SUMMARYPANEL_H

#include "Framework.h"

#include <map>
#include <string>
#include <vector>

class Aeroplane;

//======================================================================================================================
/// Shows what follows from the aeroplane's parts: mass, centre of mass, inertia, size and the wing. These come
/// from PicaSim's own physics for the aeroplane, so they match the game.
class SummaryPanel
{
public:
    void Draw(const Aeroplane* aeroplane);

    /// A lifting surface, in the aeroplane's axes
    struct Surface
    {
        std::string mName;
        Vector3 mCentre;
        Vector3 mEnd0, mEnd1; ///< The two ends of the span
        float mArea;
        float mChord;
        bool mHorizontal;
        bool mVertical;
        bool mFuselage;       ///< Named as part of the fuselage, such as FuselageVertical
        bool mMainWing;
    };

    /// The main wing (as guessed, or as ticked by the user), tailplane and fin
    struct Layout
    {
        std::vector<Surface> mSurfaces;
        bool  mAnyWing = false;
        float mWingArea = 0.0f;
        float mSpan = 0.0f;
        float mMeanChord = 0.0f;
        float mWingX = 0.0f;   ///< The area-weighted middle of the main wing's chord
        float mTailArea = 0.0f;
        float mTailX = 0.0f;
        float mFinArea = 0.0f;
        float mFinX = 0.0f;
    };
    Layout GetLayout(const Aeroplane& aeroplane) const;

    /// The centre of mass as the panel shows it: its position, and where it is relative to the main wing's centre
    static std::string DescribeCentreOfMass(const Vector3& com);
    static std::string DescribeCentreOfMassFromWing(float comX, float wingX, float meanChord);

private:
    /// Which surfaces the user has said are, or aren't, part of the main wing, by name. Surfaces not in here use a
    /// guess.
    std::map<std::string, bool> mMainWingChoices;
};

#endif
