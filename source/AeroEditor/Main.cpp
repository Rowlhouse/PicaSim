// AeroEditor will be a standalone editor for PicaSim aeroplanes. For now it only checks that PicaSim's aeroplane
// code can run without the game: it loads each aeroplane given on the command line (as aeroplane settings files),
// and flies it from level flight, printing where it goes.
//
// Run it from the data directory, like PicaSim:
//   AeroEditor SystemSettings/Aeroplane/ASW15.xml [more files...]

#include "EditorHost.h"
#include "Aeroplane.h"
#include "AeroplanePhysics.h"
#include "ShaderManager.h"

#include "../Platform/Window.h"
#include "../Platform/Input.h"
#include "../Platform/FontRenderer.h"
#include "../Framework/Graphics.h"

#include <SDL.h>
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
    std::vector<std::string> settingsFiles;
    for (int i = 1 ; i < argc ; ++i)
        settingsFiles.push_back(argv[i]);
    if (settingsFiles.empty())
    {
        printf("Usage: AeroEditor <aeroplane settings file> [more files...]\n"
               "Run it from the data directory.\n");
        return 1;
    }

#ifdef _WIN32
    // A failed assert prints its message and ends the run, rather than waiting on a dialog
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif

    // Keep PicaSim's own log intact
    SetTraceFileName("AeroEditorTrace.txt");

    // The aeroplane code needs an OpenGL context, even though nothing is shown yet
    Window window;
    gWindow = &window;
    if (!window.Init(640, 360, "AeroEditor", false, 0))
    {
        printf("Failed to create the window\n");
        gWindow = nullptr;
        return 1;
    }
    SDL_HideWindow(window.GetSDLWindow());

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

        if (host.Init())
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
