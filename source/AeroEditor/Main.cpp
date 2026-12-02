// AeroEditor is a standalone editor for PicaSim aeroplanes. Run it from the data directory, like PicaSim.
//
// It also has some checks that run without showing anything:
//   AeroEditor --fly <aeroplane settings file> [more files...]
//     Flies each aeroplane from level flight with PicaSim's own aeroplane code, printing where it goes.
//   AeroEditor --check-parts [aeroplane settings files...]
//     Checks that the editor places and rotates wings as PicaSim does, for the given or all supplied aeroplanes.
//   AeroEditor --wind-tunnel <aeroplane settings file> [more files...]
//     Prints the wind tunnel curves, static margin and trim for each aeroplane, with the controls centred.
//   AeroEditor --test
//     Checks that editing files keeps them readable and unchanged apart from the edits.

#include "EditorApp.h"
#include "EditorHost.h"
#include "Tests.h"
#include "AeroDocument.h"
#include "Placement.h"
#include "SummaryPanel.h"
#include "WindTunnel.h"
#include "Wing.h"
#include "Aeroplane.h"
#include "AeroplanePhysics.h"
#include "ShaderManager.h"

#include "../Platform/Window.h"
#include "../Platform/Input.h"
#include "../Platform/FontRenderer.h"
#include "../Framework/Graphics.h"

#include <SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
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
    std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "--test")
        return RunXmlTests();
    if (mode == "--problems")
        return ReportProblems();

    const bool fly = mode == "--fly" || mode == "--check-parts" || mode == "--wind-tunnel";
    const bool checkParts = mode == "--check-parts";
    const bool windTunnel = mode == "--wind-tunnel";
    std::vector<std::string> settingsFiles;
    std::string fileToOpen;
    std::string selectName;
    std::string focusWindow;
    std::string screenshotFile;
    bool setView = false;
    std::string theme;
    float viewYaw = 0.0f, viewPitch = 0.0f;
    std::vector<std::pair<int, float>> controls;
    bool usageError = false;
    if (fly)
    {
        for (int i = 2 ; i < argc ; ++i)
            settingsFiles.push_back(argv[i]);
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
                screenshotFile = argv[++i];
            else if (arg[0] != '-' && fileToOpen.empty())
                fileToOpen = arg;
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
               "  AeroEditor --test\n"
               "  AeroEditor --problems\n"
               "Run it from the data directory. --screenshot saves a picture of the window and quits.\n");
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
