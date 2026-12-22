// AeroEditor is a standalone editor for PicaSim aeroplanes. Like PicaSim, it uses the data in the working directory,
// or beside the program if there's none there.
//
// It also has some checks that run without showing anything:
//   AeroEditor --fly <aeroplane settings file> [more files...]
//     Flies each aeroplane from level flight with PicaSim's own aeroplane code, printing where it goes.
//   AeroEditor --check-parts [aeroplane settings files...]
//     Checks that the editor places and rotates wings as PicaSim does, for the given or all supplied aeroplanes.
//   AeroEditor --wind-tunnel <aeroplane settings file> [more files...]
//     Prints the wind tunnel curves, static margin and trim for each aeroplane, with the controls centred.
//   AeroEditor --trim <aeroplane settings file> <speed> mass|position|tail
//     Trims the aeroplane at the speed by changing its ballast's mass or position, or its tailplane's angle, and
//     checks the result with the wind tunnel.
//   AeroEditor --glide-polar <aeroplane settings file> [more files...]
//     Prints the glide polar for each aeroplane, trimmed with the elevator at each speed.
//   AeroEditor --ground-effect <aeroplane settings file> [more files...]
//     Prints the forces and trim with the main wing at a range of heights above the ground.
//   AeroEditor --test
//     Checks that editing files keeps them readable and unchanged apart from the edits.

#include "EditorApp.h"
#include "EditorHost.h"
#include "Tests.h"
#include "AeroDocument.h"
#include "Placement.h"
#include "SummaryPanel.h"
#include "WindTunnel.h"
#include "Trim.h"
#include "GlidePolar.h"
#include "Wing.h"
#include "Aeroplane.h"
#include "AeroplanePhysics.h"
#include "Environment.h"
#include "EntityManager.h"
#include "ShaderManager.h"

#include "../Platform/Window.h"
#include "../Platform/Input.h"
#include "../Platform/FontRenderer.h"
#include "../Framework/Graphics.h"

#include <SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace
{
//======================================================================================================================
class SilentLoadingScreen : public LoadingScreenHelper
{
public:
    void Update(const char*) OVERRIDE {}
};

//======================================================================================================================
/// Flies the aeroplane from level flight at its launch speed, high above the ground, with the controls centred.
bool FlyAeroplane(EditorHost& host, EditorController& controller, const std::string& settingsFile)
{
    AeroplaneSettings as;
    if (!as.LoadFromFile(settingsFile))
    {
        printf("%s: failed to load\n", settingsFile.c_str());
        return false;
    }

    SilentLoadingScreen loadingScreen;
    Aeroplane aeroplane(controller);
    Vector3 launchPos(0, 0, 0);
    aeroplane.Init(as, &launchPos, &loadingScreen);
    aeroplane.Launch(launchPos);

    const float height = 300.0f;
    const float speed = Maximum(as.mLaunchSpeed, 5.0f);
    Transform tm;
    tm.SetIdentity();
    tm.SetTrans(Vector3(0, 0, height));
    aeroplane.SetTransform(tm, Vector3(speed, 0, 0), Vector3(0, 0, 0));

    printf("%s: mass %.3f kg, wing area %.4f m^2, launched at %.1f m/s\n", settingsFile.c_str(),
        aeroplane.GetPhysics()->GetMass(), aeroplane.GetPhysics()->GetTotalWingArea(), speed);
    printf("  time  height   speed  pitch\n");

    const float deltaTime = 1.0f / 60.0f;
    const int numSteps = 20 * 60;
    for (int i = 0 ; i <= numSteps ; ++i)
    {
        if (i % 120 == 0)
        {
            const Transform& t = aeroplane.GetTransform();
            float pitch = RadiansToDegrees(asinf(ClampToRange(t.RowX().z, -1.0f, 1.0f)));
            printf("  %4.1f  %6.1f  %6.2f  %5.1f\n", i * deltaTime, t.GetTrans().z,
                aeroplane.GetVelocity().GetLength(), pitch);
        }
        if (i != numSteps)
            host.Update(deltaTime);
    }

    aeroplane.Terminate();
    return true;
}

//======================================================================================================================
/// Prints the wind tunnel results for the aeroplane at its launch speed
bool WindTunnel(EditorController& controller, const std::string& settingsFile)
{
    AeroplaneSettings as;
    if (!as.LoadFromFile(settingsFile))
    {
        printf("%s: failed to load\n", settingsFile.c_str());
        return false;
    }
    SilentLoadingScreen loadingScreen;
    Aeroplane aeroplane(controller);
    Vector3 launchPos(0, 0, 0);
    aeroplane.Init(as, &launchPos, &loadingScreen);

    SummaryPanel summary;
    SummaryPanel::Layout layout = summary.GetLayout(aeroplane);
    WindTunnelSettings settings;
    settings.mAirspeed = Maximum(as.mLaunchSpeed, 5.0f);
    settings.mArea = layout.mWingArea;
    settings.mChord = layout.mMeanChord;
    WindTunnelResult result = RunWindTunnel(aeroplane, settings);
    printf("%s: %.1f m/s, area %.4f m^2, chord %.3f m, mass %.3f kg, took %.0f ms\n", settingsFile.c_str(),
        settings.mAirspeed, settings.mArea, settings.mChord, result.mMass, result.mMilliseconds);
    if (!result.mProblem.empty())
    {
        printf("  %s\n", result.mProblem.c_str());
    }
    else
    {
        printf("  alpha     CL      CD      CM    L/D\n");
        for (const WindTunnelPoint& p : result.mPoints)
            printf("  %5.1f  %6.3f  %6.3f  %6.3f  %5.1f\n", p.mAlpha, p.mCL, p.mCD, p.mCM,
                p.mCD != 0.0f ? p.mCL / p.mCD : 0.0f);
        if (result.mHasStaticMargin)
            printf("  static margin %.1f%%\n", result.mStaticMargin * 100.0f);
        if (result.mHasTrim)
            printf("  trims at alpha %.1f, CL %.3f, L/D %.1f, %.1f m/s\n", result.mTrimAlpha, result.mTrimCL,
                result.mTrimLD, result.mTrimSpeed);
        else
            printf("  doesn't trim in this range\n");
    }
    aeroplane.Terminate();
    return result.mProblem.empty();
}

//======================================================================================================================
/// Trims the aeroplane, then checks the result with the wind tunnel. Returns false if it couldn't.
bool TrimTest(EditorController& controller, const std::string& settingsFile, float speed, const std::string& method)
{
    AeroDocument document;
    std::string error;
    if (!document.Open(settingsFile, error))
    {
        printf("%s: %s\n", settingsFile.c_str(), error.c_str());
        return false;
    }
    AeroplaneSettings as;
    as.LoadFromFile(settingsFile);
    SilentLoadingScreen loadingScreen;
    Aeroplane aeroplane(controller);
    Vector3 launchPos(0, 0, 0);
    bool built = false;
    BuildAeroplaneFunction build = [&](const std::string& text) -> Aeroplane*
    {
        if (built)
            aeroplane.Terminate();
        aeroplane.Init(as, &launchPos, &loadingScreen, &text);
        built = true;
        return &aeroplane;
    };
    const XmlText& xml = document.GetAeroplane();
    build(xml.GetText());

    SummaryPanel summary;
    SummaryPanel::Layout layout = summary.GetLayout(aeroplane);
    TrimRequest request;
    request.mSpeed = speed;
    request.mArea = layout.mWingArea;
    request.mChord = layout.mMeanChord;
    if (method == "tail")
    {
        request.mMethod = TRIM_TAIL_INCIDENCE;
        for (const SummaryPanel::Surface& surface : layout.mSurfaces)
        {
            // The horizontal surfaces behind the main wing, as the Trim panel picks them
            if (!surface.mHorizontal || surface.mMainWing || surface.mFuselage || surface.mCentre.x > layout.mWingX)
                continue;
            for (int i = 0 ; i != xml.GetNumElements() ; ++i)
            {
                const std::string* name = xml.GetElement(i).GetAttribute("name");
                if (xml.GetElement(i).mName == "Wing" && name && *name == surface.mName)
                    request.mTail.push_back(i);
            }
        }
    }
    else
    {
        request.mMethod = method == "position" ? TRIM_BALLAST_POSITION : TRIM_BALLAST_MASS;
        std::vector<int> ballast = FindBallastShapes(xml);
        if (!ballast.empty())
            request.mBallast = ballast[0];
    }

    TrimSolution solution = SolveTrim(xml, request, build);
    printf("%s: trim at %.1f m/s by %s, %d tries\n", settingsFile.c_str(), speed, method.c_str(), solution.mIterations);
    bool ok = solution.mFound;
    if (!solution.mFound)
    {
        printf("  %s\n", solution.mProblem.c_str());
    }
    else
    {
        for (const TrimSolution::Change& change : solution.mChanges)
        {
            const std::string* name = xml.GetElement(change.mElement).GetAttribute("name");
            printf("  %s %s: %s %.4f -> %.4f\n", xml.GetElement(change.mElement).mName.c_str(),
                name ? name->c_str() : "", change.mAttribute.c_str(), change.mBefore, change.mAfter);
        }
        printf("  mass %.3f -> %.3f kg, centre of mass x %.4f -> %.4f m, trims at %.2f deg, L/D %.1f\n",
            solution.mMassBefore, solution.mMassAfter, solution.mCoMBefore.x, solution.mCoMAfter.x, solution.mTrimAlpha,
            solution.mLD);
        if (solution.mHasStaticMargin)
            printf("  static margin once trimmed %.1f%%\n", solution.mStaticMargin * 100.0f);

        // Check with the wind tunnel
        XmlText trimmed = xml;
        ApplyTrim(trimmed, solution);
        build(trimmed.GetText());
        WindTunnelSettings settings;
        settings.mAirspeed = speed;
        settings.mArea = request.mArea;
        settings.mChord = request.mChord;
        settings.mMinAlpha = -6.0f;
        settings.mMaxAlpha = 16.0f;
        settings.mStep = 0.5f;
        WindTunnelResult check = RunWindTunnel(aeroplane, settings);
        if (check.mHasTrim)
            printf("  wind tunnel: trims at %.2f deg, %.2f m/s\n", check.mTrimAlpha, check.mTrimSpeed);
        else
            printf("  wind tunnel: doesn't trim\n");
        // A nearly neutral aeroplane can trim at more than one angle, so only expect a match if it's stable
        bool nearlyNeutral = !solution.mHasStaticMargin || solution.mStaticMargin < 0.03f;
        ok = nearlyNeutral || (check.mHasTrim && fabsf(check.mTrimSpeed - speed) < 0.05f * speed);
    }
    aeroplane.Terminate();
    return ok;
}

//======================================================================================================================
/// Prints the glide polar, trimmed with the elevator, from half to three times the launch speed
bool GlidePolarTest(EditorController& controller, const std::string& settingsFile)
{
    AeroplaneSettings as;
    if (!as.LoadFromFile(settingsFile))
    {
        printf("%s: failed to load\n", settingsFile.c_str());
        return false;
    }
    SilentLoadingScreen loadingScreen;
    Aeroplane aeroplane(controller);
    Vector3 launchPos(0, 0, 0);
    aeroplane.Init(as, &launchPos, &loadingScreen);

    SummaryPanel summary;
    SummaryPanel::Layout layout = summary.GetLayout(aeroplane);
    GlidePolarSettings settings;
    float launch = Maximum(as.mLaunchSpeed, 5.0f);
    settings.mMinSpeed = launch * 0.5f;
    settings.mMaxSpeed = launch * 3.0f;
    settings.mArea = layout.mWingArea;
    settings.mChord = layout.mMeanChord;
    GlidePolarResult result = RunGlidePolar(aeroplane, controller, settings);
    printf("%s: took %.0f ms\n", settingsFile.c_str(), result.mMilliseconds);
    printf("  speed   sink    L/D  alpha  elevator\n");
    for (const GlidePoint& p : result.mPoints)
    {
        if (p.mFound)
            printf("  %5.1f  %5.2f  %5.1f  %5.1f  %6.3f\n", p.mSpeed, p.mSink, p.mLD, p.mAlpha, p.mElevator);
        else
            printf("  %5.1f  %s\n", p.mSpeed, p.mProblem.c_str());
    }
    if (result.mHasMinSink)
        printf("  minimum sink %.2f m/s at %.1f m/s\n", result.mMinSink, result.mMinSinkSpeed);
    if (result.mHasBestGlide)
        printf("  best glide %.1f at %.1f m/s\n", result.mBestLD, result.mBestGlideSpeed);
    if (!result.mProblem.empty())
        printf("  %s\n", result.mProblem.c_str());

    // And the quick version that the panel uses while something is being moved
    GlidePolarSettings quick = settings;
    quick.mNumSpeeds = (settings.mNumSpeeds + 1) / 2;
    quick.mSettleSteps = 20;
    quick.mNewSpeedSettleSteps = 60;
    quick.mNewElevatorSettleSteps = 30;
    GlidePolarResult quickResult = RunGlidePolar(aeroplane, controller, quick);
    printf("  quick: minimum sink %.2f m/s at %.1f m/s, best glide %.1f at %.1f m/s, took %.0f ms\n",
        quickResult.mMinSink, quickResult.mMinSinkSpeed, quickResult.mBestLD, quickResult.mBestGlideSpeed,
        quickResult.mMilliseconds);
    aeroplane.Terminate();
    return result.mProblem.empty();
}

//======================================================================================================================
/// Prints the lift, drag and pitching moment, and where the aeroplane trims, with its main wing at a range of heights
/// above the ground, to show the ground effect
bool GroundEffectTest(EditorController& controller, const std::string& settingsFile)
{
    AeroplaneSettings as;
    if (!as.LoadFromFile(settingsFile))
    {
        printf("%s: failed to load\n", settingsFile.c_str());
        return false;
    }
    SilentLoadingScreen loadingScreen;
    Aeroplane aeroplane(controller);
    Vector3 launchPos(0, 0, 0);
    aeroplane.Init(as, &launchPos, &loadingScreen);
    AeroplanePhysics* physics = aeroplane.GetPhysics();

    // The main wing is the one with the biggest span for ground effect
    float span = 0.0f;
    for (const Wing* wing : physics->GetWings())
        span = Maximum(span, wing->GetGroundEffectSpan());
    if (span <= 0.0f)
    {
        printf("%s: no wing has ground effect\n", settingsFile.c_str());
        aeroplane.Terminate();
        return false;
    }
    SummaryPanel summary;
    SummaryPanel::Layout layout = summary.GetLayout(aeroplane);
    // Somewhere near flying speed, as the drag of the fuselage and a windmilling propeller grow at low speeds
    const float airspeed = Maximum(as.mLaunchSpeed, 12.0f);
    const float area = layout.mWingArea;
    const float chord = layout.mMeanChord;

    // How far the main wing is above the aeroplane's origin, from where it ends up when the origin is held level
    auto GetWingHeight = [&]()
    {
        const Terrain& terrain = Environment::GetInstance().GetTerrain();
        float sum = 0.0f;
        int n = 0;
        for (const Wing* wing : physics->GetWings())
        {
            if (wing->GetGroundEffectSpan() != span)
                continue;
            Vector3 pos = (wing->GetTMLocal() * physics->GetTransform()).GetTrans();
            sum += pos.z - terrain.GetTerrainHeightFast(pos.x, pos.y, true);
            ++n;
        }
        return sum / n;
    };
    const float testHeight = 10.0f;
    MeasureWindTunnelPointNearGround(aeroplane, 0.0f, airspeed, area, chord, 1, testHeight);
    const float wingAboveOrigin = GetWingHeight() - testHeight;

    printf("%s: %.1f m/s, span %.2f m, main wing %.3f m above the origin\n", settingsFile.c_str(), airspeed, span,
        wingAboveOrigin);
    printf("   h/b  height |  at 2 deg: CL      CD      CM   |  trim: alpha     CL      CD    L/D  speed\n");
    const float heightRatios[] = {-1.0f, 0.75f, 0.5f, 0.3f, 0.2f, 0.15f, 0.1f, 0.07f, 0.05f};
    for (float ratio : heightRatios)
    {
        // Negative means high enough to be clear of the ground
        const float wingHeight = ratio < 0.0f ? 100.0f : ratio * span;
        const float height = wingHeight - wingAboveOrigin;
        WindTunnelPoint fixed = MeasureWindTunnelPointNearGround(aeroplane, 2.0f, airspeed, area, chord, 240, height);

        // Trim: where CM goes from nose up to nose down
        bool trimmed = false;
        WindTunnelPoint trim = fixed;
        WindTunnelPoint last = MeasureWindTunnelPointNearGround(aeroplane, -4.0f, airspeed, area, chord, 240, height);
        for (float alpha = -3.75f ; alpha <= 12.0f && !trimmed ; alpha += 0.25f)
        {
            WindTunnelPoint p = MeasureWindTunnelPointNearGround(aeroplane, alpha, airspeed, area, chord, 40, height);
            if (last.mCM >= 0.0f && p.mCM < 0.0f)
            {
                float f = last.mCM / (last.mCM - p.mCM);
                trim.mAlpha = last.mAlpha + f * (p.mAlpha - last.mAlpha);
                trim.mCL = last.mCL + f * (p.mCL - last.mCL);
                trim.mCD = last.mCD + f * (p.mCD - last.mCD);
                trimmed = true;
            }
            last = p;
        }

        char label[32];
        if (ratio < 0.0f)
            snprintf(label, sizeof(label), "  free  ");
        else
            snprintf(label, sizeof(label), "%5.2f  %5.2f ", ratio, wingHeight);
        printf("  %s |  %12.3f  %6.4f  %6.3f |", label, fixed.mCL, fixed.mCD, fixed.mCM);
        if (trimmed)
        {
            const float gravity = EntityManager::GetInstance().GetDynamicsWorld().getGravity().length();
            float speed = trim.mCL > 0.0f ?
                sqrtf(2.0f * physics->GetMass() * gravity / (aeroplane.GetAirDensity() * area * trim.mCL)) : 0.0f;
            printf("  %10.2f  %6.3f  %6.4f  %5.1f  %5.2f\n", trim.mAlpha, trim.mCL, trim.mCD,
                trim.mCD != 0.0f ? trim.mCL / trim.mCD : 0.0f, speed);
        }
        else
        {
            printf("  doesn't trim\n");
        }
    }
    aeroplane.Terminate();
    return true;
}

//======================================================================================================================
float RotationDifference(const Transform& a, const Transform& b)
{
    return std::max(std::max((a.RowX() - b.RowX()).GetLength(), (a.RowY() - b.RowY()).GetLength()),
        (a.RowZ() - b.RowZ()).GetLength());
}

//======================================================================================================================
/// Checks the editor's idea of each wing's position and orientation against PicaSim's physics, and that rotating it
/// and reading it back gives the same orientation. Returns the number of failures.
int CheckParts(EditorController& controller, const std::string& settingsFile)
{
    AeroDocument document;
    std::string error;
    if (!document.Open(settingsFile, error))
    {
        printf("FAIL %s: %s\n", settingsFile.c_str(), error.c_str());
        return 1;
    }
    AeroplaneSettings as;
    as.LoadFromFile(settingsFile);
    SilentLoadingScreen loadingScreen;
    Aeroplane aeroplane(controller);
    Vector3 launchPos(0, 0, 0);
    aeroplane.Init(as, &launchPos, &loadingScreen, &document.GetAeroplane().GetText());

    const XmlText& xml = document.GetAeroplane();
    int failures = 0;
    int checked = 0;
    for (const Wing* wing : aeroplane.GetPhysics()->GetWings())
    {
        int element = -1;
        for (int i = 0 ; i != xml.GetNumElements() && element < 0 ; ++i)
        {
            const std::string* name = xml.GetElement(i).GetAttribute("name");
            if (xml.GetElement(i).mName == "Wing" && name && *name == wing->GetName())
                element = i;
        }
        if (element < 0)
            continue;
        ++checked;
        Transform mine = GetPartTransform(xml, element, as.mSizeScale);
        const Transform& physics = wing->GetTMLocal();
        // The physics puts the wing's transform at the middle of the span
        // using the span as PicaSim applies it, which mirroring flips (GetExtents gives it without the flip)
        float span = GetEffectiveFloat(xml, element, "extentsY", 1.0f) * as.mSizeScale;
        Vector3 physicsPosition = physics.GetTrans() - physics.RowY() * (span * 0.5f);
        float rotationError = RotationDifference(mine, physics);
        float positionError = (mine.GetTrans() - physicsPosition).GetLength();
        // PicaSim turns roll, pitch and yaw into an angle and axis in single precision, which loses accuracy for very
        // small angles (Spirit26's pitch of 0.1 degrees comes out about 0.14 degrees out), so allow 0.3 degrees
        if (rotationError > 5e-3f || positionError > 1e-3f)
        {
            printf("FAIL %s: %s is placed differently (rotation %.4f, position %.4f)\n", settingsFile.c_str(),
                wing->GetName().c_str(), rotationError, positionError);
            ++failures;
        }

        // Rotate it by 10 degrees about each axis in turn, and read it back
        for (int axis = 0 ; axis != 3 ; ++axis)
        {
            XmlText edited = xml;
            Transform turn;
            if (axis == 0)
                turn.SetRotX(DegreesToRadians(10.0f));
            else if (axis == 1)
                turn.SetRotY(DegreesToRadians(10.0f));
            else
                turn.SetRotZ(DegreesToRadians(10.0f));
            Transform target = turn * mine;
            SetPartOrientation(edited, element, target);
            Transform result = GetPartTransform(edited, element, as.mSizeScale);
            float error = RotationDifference(result, target);
            if (error > 2e-3f)
            {
                printf("FAIL %s: rotating %s about axis %d reads back wrongly (%.4f)\n", settingsFile.c_str(),
                    wing->GetName().c_str(), axis, error);
                ++failures;
            }
        }
    }
    printf("%s: %d wings checked, %d failures\n", settingsFile.c_str(), checked, failures);
    aeroplane.Terminate();
    return failures;
}
}

//======================================================================================================================
int main(int argc, char* argv[])
{
    // Files given as arguments are relative to where the program was started, if that isn't the data directory
    std::error_code error;
    const std::filesystem::path startDirectory = std::filesystem::current_path(error);
    const bool changedDirectory = FileSystem::FindDataDirectory();
    FileSystem::RepairUserFileNames();
    auto fromStartDirectory = [&](const std::string& path) -> std::string
    {
        if (!changedDirectory)
            return path;
        try
        {
            return (startDirectory / path).string();
        }
        catch (const std::system_error&)
        {
            // The directory's name has characters that aren't in the system's code page
            return path;
        }
    };
    // Supplied files can still be given relative to the data directory
    auto findArgument = [&](const std::string& path)
    {
        const std::string fromStart = fromStartDirectory(path);
        return FileSystem::Exists(fromStart) ? fromStart : path;
    };

    std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "--test")
        return RunXmlTests();
    if (mode == "--problems")
        return ReportProblems();
    const bool trim = mode == "--trim";
    if (trim && argc != 5)
    {
        printf("Usage: AeroEditor --trim <aeroplane settings file> <speed> mass|position|tail\n");
        return 1;
    }

    const bool glidePolar = mode == "--glide-polar";
    const bool groundEffect = mode == "--ground-effect";
    const bool fly = mode == "--fly" || mode == "--check-parts" || mode == "--wind-tunnel" || trim || glidePolar ||
        groundEffect;
    const bool checkParts = mode == "--check-parts";
    const bool windTunnel = mode == "--wind-tunnel";
    std::vector<std::string> settingsFiles;
    std::string fileToOpen;
    std::string selectName;
    std::string focusWindow;
    std::string screenshotFile;
    bool setView = false;
    std::string theme;
    float trimSpeed = 0.0f;
    std::string trimMethod;
    float viewYaw = 0.0f, viewPitch = 0.0f;
    std::vector<std::pair<int, float>> controls;
    bool usageError = false;
    if (fly)
    {
        for (int i = 2 ; i < (trim ? 3 : argc) ; ++i)
            settingsFiles.push_back(findArgument(argv[i]));
        if (checkParts && settingsFiles.empty())
        {
            for (const std::string& file : FileSystem::ListDirectory("SystemSettings/Aeroplane"))
            {
                if (file.size() > 4 && file.compare(file.size() - 4, 4, ".xml") == 0)
                    settingsFiles.push_back("SystemSettings/Aeroplane/" + file);
            }
        }
        usageError = settingsFiles.empty();
    }
    else
    {
        for (int i = 1 ; i < argc ; ++i)
        {
            std::string arg = argv[i];
            if (arg == "--select" && i + 1 < argc)
                selectName = argv[++i];
            else if (arg == "--focus" && i + 1 < argc)
                focusWindow = argv[++i];
            else if (arg == "--find-trim" && i + 2 < argc)
            {
                trimSpeed = (float) atof(argv[++i]);
                trimMethod = argv[++i];
            }
            else if (arg == "--theme" && i + 1 < argc)
            {
                theme = argv[++i];
            }
            else if (arg == "--view" && i + 2 < argc)
            {
                setView = true;
                viewYaw = (float) atof(argv[++i]);
                viewPitch = (float) atof(argv[++i]);
            }
            else if (arg == "--control" && i + 2 < argc)
            {
                int channel = atoi(argv[++i]);
                controls.push_back(std::make_pair(channel, (float) atof(argv[++i])));
            }
            else if (arg == "--screenshot" && i + 1 < argc)
                screenshotFile = fromStartDirectory(argv[++i]);
            else if (arg[0] != '-' && fileToOpen.empty())
                fileToOpen = findArgument(arg);
            else
                usageError = true;
        }
    }
    if (usageError)
    {
        printf("Usage:\n"
               "  AeroEditor [aeroplane settings file or Aeroplane.xml]\n"
               "             [--select <name>] [--focus <panel>] [--view <yaw> <pitch>]\n"
               "             [--control <channel> <value>] [--screenshot <file.png>]\n"
               "  AeroEditor --fly <aeroplane settings file> [more files...]\n"
               "  AeroEditor --wind-tunnel <aeroplane settings file> [more files...]\n"
               "  AeroEditor --trim <aeroplane settings file> <speed> mass|position|tail\n"
               "  AeroEditor --glide-polar <aeroplane settings file> [more files...]\n"
               "  AeroEditor --ground-effect <aeroplane settings file> [more files...]\n"
               "  AeroEditor --test\n"
               "  AeroEditor --problems\n"
               "Files are relative to the working directory or the data directory. --screenshot saves a picture of the\n"
               "window and quits.\n");
        return 1;
    }

#ifdef _WIN32
    // A failed assert prints its message and ends the run, rather than waiting on a dialog
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif

    // Keep PicaSim's own log intact
    SetTraceFileName("AeroEditorTrace.txt");

    // The aeroplane code needs an OpenGL context, even when nothing is shown
    Window window;
    gWindow = &window;
    if (!window.Init(fly ? 640 : 1600, fly ? 360 : 950, "AeroEditor", false, 0))
    {
        printf("Failed to create the window\n");
        gWindow = nullptr;
        return 1;
    }
    if (fly)
    {
        SDL_HideWindow(window.GetSDLWindow());
    }
    else
    {
        // Fit the window to the screen
        SDL_Rect bounds;
        if (SDL_GetDisplayUsableBounds(0, &bounds) == 0)
        {
            int width = std::min(1600, bounds.w * 9 / 10);
            int height = std::min(950, bounds.h * 9 / 10);
            window.Resize(width, height);
            SDL_SetWindowPosition(window.GetSDLWindow(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
    }

    Input input;
    gInput = &input;
    input.Init();

    FontRenderer fontRenderer;
    gFontRenderer = &fontRenderer;

    eglInit();
    AudioManager::Init();

    int result = 0;
    {
        SilentLoadingScreen loadingScreen;
        ShaderManager::Init(&loadingScreen);

        EditorHost host;
        Options& options = host.GetSettings().mOptions;
        options.mOutsideAeroplaneVolume = 0.0f;
        options.mInsideAeroplaneVolume = 0.0f;
        options.mVariometerVolume = 0.0f;

        if (!fly)
        {
            if (host.Init())
            {
                {
                    EditorApp app(host);
                    app.SetTestOptions(selectName, focusWindow, screenshotFile);
                    if (setView)
                        app.SetTestView(viewYaw, viewPitch);
                    app.SetTestTheme(theme);
                    if (trimSpeed > 0.0f)
                        app.SetTestTrim(trimSpeed, trimMethod == "tail" ? TRIM_TAIL_INCIDENCE :
                            (trimMethod == "position" ? TRIM_BALLAST_POSITION : TRIM_BALLAST_MASS));
                    for (const auto& control : controls)
                        app.SetTestControl(control.first, control.second);
                    result = app.Run(fileToOpen);
                }
                host.Terminate();
            }
            else
            {
                printf("Failed to start the environment\n");
                result = 1;
            }
        }
        else if (host.Init())
        {
            EditorController controller;
            int failures = 0;
            for (const std::string& file : settingsFiles)
            {
                if (checkParts)
                    failures += CheckParts(controller, file);
                else if (trim)
                {
                    if (!TrimTest(controller, file, (float) atof(argv[3]), argv[4]))
                        result = 1;
                }
                else if (glidePolar)
                {
                    if (!GlidePolarTest(controller, file))
                        result = 1;
                }
                else if (groundEffect)
                {
                    if (!GroundEffectTest(controller, file))
                        result = 1;
                }
                else if (windTunnel)
                {
                    if (!WindTunnel(controller, file))
                        result = 1;
                }
                else if (!FlyAeroplane(host, controller, file))
                    result = 1;
            }
            if (checkParts)
            {
                printf("%d failures\n", failures);
                result = failures == 0 ? 0 : 1;
            }
            host.Terminate();
        }
        else
        {
            printf("Failed to start the environment\n");
            result = 1;
        }

        ShaderManager::Terminate();
    }

    AudioManager::Terminate();
    gFontRenderer = nullptr;
    gInput = nullptr;
    gWindow = nullptr;
    return result;
}
