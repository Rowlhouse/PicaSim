#ifndef TRIM_H
#define TRIM_H

#include "XmlText.h"
#include "Framework.h"

#include <functional>
#include <string>
#include <vector>

class Aeroplane;

//======================================================================================================================
/// Trimming: changing one thing about the aeroplane so that, with the controls centred, it flies steadily at a target
/// speed. That's when the pitching moment is zero at the angle of attack where the lift holds up the weight.
enum TrimMethod
{
    TRIM_BALLAST_MASS,      ///< Change the ballast's mass, where it is
    TRIM_BALLAST_POSITION,  ///< Move the ballast forwards or back
    TRIM_TAIL_INCIDENCE     ///< Change the tailplane's angle
};

struct TrimRequest
{
    TrimMethod mMethod = TRIM_BALLAST_MASS;
    float mSpeed = 10.0f;            ///< m/s
    int   mBallast = -1;             ///< The ballast Shape element, for the ballast methods
    std::vector<int> mTail;          ///< The tailplane Wing elements, for the tail method
    float mArea = 0.0f;              ///< The reference area and chord for the coefficients
    float mChord = 0.0f;
};

struct TrimSolution
{
    bool mFound = false;
    std::string mProblem;

    /// What was changed, as the user would see it: one entry per element whose attribute changes
    struct Change
    {
        int   mElement;
        std::string mAttribute;
        float mBefore;
        float mAfter;
    };
    std::vector<Change> mChanges;

    float mMassBefore = 0.0f, mMassAfter = 0.0f;     ///< kg
    Vector3 mCoMBefore = Vector3(0, 0, 0);           ///< The centre of mass, in the aeroplane's axes
    Vector3 mCoMAfter = Vector3(0, 0, 0);
    float mTrimAlpha = 0.0f;                         ///< At the target speed, after the change
    float mLD = 0.0f;
    bool  mHasStaticMargin = false;                  ///< After the change, near the trim angle
    float mStaticMargin = 0.0f;
    int   mIterations = 0;
};

/// Builds (or rebuilds) an aeroplane from the text of an Aeroplane.xml, returning it, or null if it couldn't
typedef std::function<Aeroplane*(const std::string& aeroplaneText)> BuildAeroplaneFunction;

/// Finds the change that trims the aeroplane at the target speed, with the controls as they are (normally centred).
/// The aeroplane is rebuilt from changed copies of the text, so the document itself isn't changed.
TrimSolution SolveTrim(const XmlText& xml, const TrimRequest& request, const BuildAeroplaneFunction& build);

/// Applies a solution's changes to the text
void ApplyTrim(XmlText& xml, const TrimSolution& solution);

/// The Shapes that could be ballast: ones named as ballast first (Nose weight, NoseWeight, cg_ballast or Ballast),
/// then other Shapes that don't collide
std::vector<int> FindBallastShapes(const XmlText& xml);

/// Whether this Shape's name marks it as ballast
bool IsBallastName(const std::string& name);

/// The attribute that sets a tail surface's incidence: rotationY if that's its only rotation, otherwise pitch
std::string GetIncidenceAttribute(const XmlText& xml, int element);

#endif
