// AeroEditor is a standalone editor for PicaSim aeroplanes. Run it from the data directory, like PicaSim.
//
// It also has some checks that run without showing anything:
//   AeroEditor --fly <aeroplane settings file> [more files...]
//     Flies each aeroplane from level flight with PicaSim's own aeroplane code, printing where it goes.
//   AeroEditor --test
//     Checks that editing files keeps them readable and unchanged apart from the edits.

#include "EditorApp.h"
#include "EditorHost.h"
#include "Tests.h"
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
}

//======================================================================================================================
int main(int argc, char* argv[])
{
    std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "--test")
        return RunXmlTests();
    if (mode == "--problems")
        return ReportProblems();

    const bool fly = mode == "--fly";
    std::vector<std::string> settingsFiles;
    std::string fileToOpen;
    std::string selectName;
    std::string focusWindow;
    std::string screenshotFile;
    bool usageError = false;
    if (fly)
    {
        for (int i = 2 ; i < argc ; ++i)
            settingsFiles.push_back(argv[i]);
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
               "             [--select <name>] [--focus <panel>] [--screenshot <file.png>]\n"
               "  AeroEditor --fly <aeroplane settings file> [more files...]\n"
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
            for (const std::string& file : settingsFiles)
            {
                if (!FlyAeroplane(host, controller, file))
                    result = 1;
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
