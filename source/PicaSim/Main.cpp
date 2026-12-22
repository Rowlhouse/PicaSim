#include "PicaSim.h"
#include "GameSettings.h"
#include "ShaderManager.h"
#include "Menus/Menu.h"
#include "Menus/StartMenu.h"
#include "Menus/SettingsMenu.h"
#include "Menus/FileMenu.h"
#include "Menus/LoadingScreen.h"
#include "Menus/WhatsNewMenu.h"
#include "PicaStrings.h"
#include "VersionChecker.h"
#include "VersionInfo.h"
#include "PicaJoystick.h"
#include "Menus/PicaDialog.h"

#include "../Platform/S3ECompat.h"
#include "../Platform/Window.h"
#include "../Platform/Input.h"
#include "../Platform/FontRenderer.h"
#include "../Framework/Graphics.h"
#include "Platform.h"
#include "Menus/UIHelpers.h"
#include <SDL.h>

#ifdef PICASIM_VR_SUPPORT
#include "../Platform/VRManager.h"
#include "../Platform/VRRuntime.h"
#endif

#ifdef PICASIM_ANDROID
#include "../Platform/AndroidAssets.h"
#include <android/log.h>
#include <unistd.h>  // _exit
#endif

#ifdef PICASIM_IOS
#include <unistd.h>  // chdir
#endif

//======================================================================================================================
// Attempt to lock to a constant frame rate, set by Options::mMaxFrameRate (60 by default, 0 to match the
// display's refresh rate)
#define CAP_FRAME_RATE

#ifdef CAP_FRAME_RATE
//======================================================================================================================
// Returns the shortest time a frame should take, in microseconds, or zero for no limit. The cap is 4% faster than
// the frame rate asked for, so that it never holds a frame back past the display's refresh when vsync is pacing at
// about that rate. That's what the original fixed cap did too: 1000 / 60 rounded down to 16 ms, which is 62.5 fps.
static int64 GetMinFrameTimeUs(int maxFrameRate)
{
    if (maxFrameRate <= 0)
    {
        // Normally vsync paces the frames, but it may be off (for example if the graphics driver overrides it), so
        // don't go faster than the display can show them. A rate that's rounded down (59 for 59.94 Hz) is still
        // inside the 4%.
        SDL_DisplayMode mode;
        int display = gWindow ? SDL_GetWindowDisplayIndex(gWindow->GetSDLWindow()) : 0;
        if (display < 0 || SDL_GetCurrentDisplayMode(display, &mode) != 0 || mode.refresh_rate <= 0)
            return 0;
        maxFrameRate = mode.refresh_rate;
    }
    return 960000 / maxFrameRate;
}
#endif

//======================================================================================================================
static bool SelectChallenge(GameSettings& gameSettings)
{
    const Language language = gameSettings.mOptions.mLanguage;
    TRACE_FILE_IF(ONCE_1) TRACE("Loading challenge from file");
    std::string file;
    std::string userChallengePath = Platform::GetUserSettingsPath() + "Challenge";
    FileMenuLoad(file, gameSettings, "SystemSettings/Challenge", userChallengePath.c_str(), 
                 ".xml", TXT(PS_SELECTRACE), 0, 0, TXT(PS_BACK), NULL, FILEMENUTYPE_CHALLENGE);
    if (!file.empty())
    {
        TRACE_FILE_IF(ONCE_1) TRACE("Loading challenge %s", file.c_str());
        gameSettings.mChallengeSettings = ChallengeSettings();
        bool result = gameSettings.mChallengeSettings.LoadFromFile(file);

        IwAssert(ROWLHOUSE, result);
        TRACE_FILE_IF(ONCE_1) TRACE(" %s\n", result ? "success" : "failed");

        gameSettings.mChallengeSettings.CalculateChecksum(file);
    }
    else
    {
        TRACE_FILE_IF(ONCE_1) TRACE("Got cancel on challenge choice");
        return false;
    }
    return true;
}

//======================================================================================================================
// Returns true if options were set, false otherwise (e.g. cancel)
static bool InitialiseOptions(GameSettings& gameSettings)
{
    const Language language = gameSettings.mOptions.mLanguage;
    if (gameSettings.mOptions.mFrameworkSettings.isWindows())
    {
        bool result = gameSettings.mOptions.LoadFromFile("SystemSettings/Options/HighQuality-LargeScreen.xml");
        IwAssert(ROWLHOUSE, result);
        TRACE_FILE_IF(ONCE_1) TRACE(" %s\n", result ? "success" : "failed");
        gameSettings.mStatistics.mLoadedOptions = true;
    }
    else
    {
        // Attempt to guess the screen size and CPU power
        float diagonalInches = Platform::GetSurfaceDiagonalInches();
        int32 numCores = Platform::GetCPUCount();
        TRACE_FILE_IF(ONCE_1) TRACE("diagonalInches = %5.2f numCores = %d ", diagonalInches, numCores);

        if (diagonalInches > 0.0f && numCores > 0)
        {
            const char* settingsFile = 0;
            if (diagonalInches > 6.0f)
            {
                if (numCores <= 2)
                    settingsFile = "SystemSettings/Options/LowQuality-LargeScreen.xml";
                else if (numCores <= 4)
                    settingsFile = "SystemSettings/Options/StandardQuality-LargeScreen.xml";
                else
                    settingsFile = "SystemSettings/Options/HighQuality-LargeScreen.xml";
            }
            else
            {
                if (numCores <= 2)
                    settingsFile = "SystemSettings/Options/LowQuality-SmallScreen.xml";
                else if (numCores <= 4)
                    settingsFile = "SystemSettings/Options/StandardQuality-SmallScreen.xml";
                else
                    settingsFile = "SystemSettings/Options/HighQuality-SmallScreen.xml";
            }
            TRACE_FILE_IF(ONCE_1) TRACE("Loading %s\n", settingsFile);
            bool result = gameSettings.mOptions.LoadFromFile(settingsFile);
            IwAssert(ROWLHOUSE, result);
            TRACE_FILE_IF(ONCE_1) TRACE(" %s\n", result ? "success" : "failed");

            gameSettings.mStatistics.mLoadedOptions = true;
        }
        else
        {
            TRACE_FILE_IF(ONCE_1) TRACE("Forcing options choice");
            std::string file;
            std::string userOptionsPath = Platform::GetUserSettingsPath() + "Options";
            FileMenuLoad(file, gameSettings, "SystemSettings/Options", userOptionsPath.c_str(), 
                         ".xml", TXT(PS_SELECTOPTIONS), 0, 0, TXT(PS_BACK), NULL);
            if (!file.empty())
            {
                TRACE_FILE_IF(ONCE_1) TRACE("Loading Options %s - ", file.c_str());
                bool result = gameSettings.mOptions.LoadFromFile(file);
                IwAssert(ROWLHOUSE, result);
                TRACE_FILE_IF(ONCE_1) TRACE(" %s\n", result ? "success" : "failed");
                gameSettings.mStatistics.mLoadedOptions = true;
            }
            else
            {
                TRACE_FILE_IF(ONCE_1) TRACE("Got cancel on options choice");
                return false;
            }
        }
    }

    int32 memoryMB = Platform::GetSystemRAM();
    TRACE_FILE_IF(ONCE_1) TRACE("InitialiseOptions: reported memory = %d MB", memoryMB);
    if (memoryMB > 400 || memoryMB <= 0)
        gameSettings.mOptions.m16BitTextures = false;
    else
        gameSettings.mOptions.m16BitTextures = true;
    TRACE_FILE_IF(ONCE_1) TRACE("Options: Using 16 bit textures = %d", gameSettings.mOptions.m16BitTextures);

        return true;
}

//======================================================================================================================
static bool FileExists(const std::string& path)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    fclose(f);
    return true;
}

//======================================================================================================================
static void PrintUsage()
{
    printf("Usage: PicaSim [options]\n");
    printf("\n");
    printf("Options:\n");
    printf("  --fly             Skip the menus and start flying immediately\n");
    printf("  --plane <name>    Aeroplane to fly (implies --fly)\n");
    printf("  --scenery <name>  Scenery to fly in (implies --fly)\n");
    printf("  --help            Print this help and exit\n");
    printf("\n");
    printf("<name> is the basename of an XML file under data/SystemSettings/Aeroplane/\n");
    printf("or data/SystemSettings/Environment/ respectively - e.g. Trainer or Hills.\n");
}

//======================================================================================================================
int main(int argc, char* argv[])
{
    // Parse the command line up front so --help and option errors don't initialise anything
    bool cmdLineFly = false;
    std::string cmdLinePlaneFile;
    std::string cmdLineSceneryFile;
    for (int iArg = 1 ; iArg != argc ; ++iArg)
    {
        const std::string arg = argv[iArg];
        if (arg == "--fly")
        {
            cmdLineFly = true;
        }
        else if (arg == "--plane" || arg == "--scenery")
        {
            if (iArg + 1 == argc)
            {
                printf("Missing <name> after %s\n\n", arg.c_str());
                PrintUsage();
                return 1;
            }
            std::string name = argv[++iArg];
            if (arg == "--plane")
                cmdLinePlaneFile = "SystemSettings/Aeroplane/" + name + ".xml";
            else
                cmdLineSceneryFile = "SystemSettings/Environment/" + name + ".xml";
            // Specifying a plane or scenery implies wanting to fly it
            cmdLineFly = true;
        }
        else if (arg == "--help")
        {
            PrintUsage();
            return 0;
        }
        else if (!arg.empty() && arg[0] == '-')
        {
            printf("Unknown option %s\n\n", arg.c_str());
            PrintUsage();
            return 1;
        }
    }

    SetTraceLevel(1);

#ifdef PICASIM_ANDROID
    __android_log_print(ANDROID_LOG_INFO, "PicaSim", "main() entered, SDL_WasInit=0x%x", SDL_WasInit(0));
#endif

    TRACE_FILE_IF(ONCE_1) TRACE("main() started");

#ifdef PICASIM_ANDROID
    // Extract APK assets to internal storage and chdir there.
    // Must happen before any file I/O since all paths are relative to data/.
    TRACE_FILE_IF(ONCE_1) TRACE("Extracting APK assets if needed");
    if (!AndroidAssets::ExtractIfNeeded())
    {
        TRACE_FILE_IF(ONCE_1) TRACE("Asset extraction failed, aborting");
        // Fatal: can't run without assets
        return 1;
    }
    TRACE_FILE_IF(ONCE_1) TRACE("Asset extraction complete");
#endif

#ifdef PICASIM_IOS
    // On iOS the app bundle contains data/ alongside the executable.
    // chdir there so all relative paths (SystemSettings/, SystemData/, etc.) resolve correctly.
    {
        std::string dataDir = FileSystem::GetBasePath() + "data";
        if (chdir(dataDir.c_str()) == 0)
            TRACE_FILE_IF(ONCE_1) TRACE("iOS: chdir to %s", dataDir.c_str());
        else
            TRACE_FILE_IF(ONCE_1) TRACE("iOS: chdir FAILED for %s", dataDir.c_str());
    }
#endif

#ifdef PICASIM_DESKTOP
    if (FileSystem::FindDataDirectory())
        TRACE_FILE_IF(ONCE_1) TRACE("Using the data in the program's directory: %s", FileSystem::GetBasePath().c_str());
    FileSystem::RepairUserFileNames();
#endif

    // The working directory is now data/ on all platforms (or the install directory, which has the
    // same contents), so command-line file overrides can be checked before the window and GL are
    // initialised.
    if (!cmdLinePlaneFile.empty() && !FileExists(cmdLinePlaneFile))
    {
        printf("Aeroplane file %s not found\n", cmdLinePlaneFile.c_str());
        return 1;
    }
    if (!cmdLineSceneryFile.empty() && !FileExists(cmdLineSceneryFile))
    {
        printf("Scenery file %s not found\n", cmdLineSceneryFile.c_str());
        return 1;
    }

    // Reset stale static state for Android relaunch safety.
    // On Android the shared library stays loaded between app launches,
    // so statics retain values from the previous run. These are all
    // no-ops on a fresh launch.
    TRACE_FILE_IF(ONCE_1) TRACE("Resetting stale state from previous run");
    ResetQuitRequest();
    ResetTrace();

    // Clean up any stale SDL state from a previous Android launch.
    // On Android the process (and shared library statics) survive between
    // Activity launches. SDL_Quit is a no-op if SDL isn't initialized,
    // so this is harmless on a fresh launch or on desktop.
    TRACE_FILE_IF(ONCE_1) TRACE("Cleaning up stale SDL state (SDL_WasInit=0x%x)", SDL_WasInit(0));
    SDL_Quit();
    TRACE_FILE_IF(ONCE_1) TRACE("SDL_Quit complete (SDL_WasInit=0x%x)", SDL_WasInit(0));

    InitMemoryOverrunCheck();
    MEMTEST();

    // --- RAII-owned subsystems (destroyed in reverse order) ---
    // Destruction order: fontRenderer -> input -> window (correct: GL resources
    // freed while context alive, then SDL subsystems, then GL context + window)

    Window window;
    gWindow = &window;

    std::string settingsPath = Platform::GetUserSettingsPath() + "settings.xml";

    // Read MSAA setting early (before window creation)
    int msaaSamples = ReadMSAASamplesFromSettings(settingsPath.c_str());
    TRACE_FILE_IF(ONCE_1) TRACE("MSAA samples from settings: %d", msaaSamples);

    // Create SDL window and OpenGL context
    TRACE_FILE_IF(ONCE_1) TRACE("Creating SDL window and GL context");
    if (!window.Init(1280, 720, "PicaSim", false, msaaSamples))
    {
        TRACE_FILE_IF(ONCE_1) TRACE("Window initialization failed, aborting");
        gWindow = nullptr;
        return 1;
    }
    TRACE_FILE_IF(ONCE_1) TRACE("Window initialized successfully");

    Input input;
    gInput = &input;
    input.Init();
    TRACE_FILE_IF(ONCE_1) TRACE("Input initialized");

    FontRenderer fontRenderer;
    gFontRenderer = &fontRenderer;

    // Initialize matrix stacks, light arrays, and font renderer (needs GL context)
    TRACE_FILE_IF(ONCE_1) TRACE("Initializing GL state (matrix stacks, lights, fonts)");
    eglInit();
    TRACE_FILE_IF(ONCE_1) TRACE("GL state initialized");

    // Initialize UI helpers (loads fonts, requires ImGui context)
    TRACE_FILE_IF(ONCE_1) TRACE("Initializing UI helpers (ImGui, fonts)");
    UIHelpers::Init();
    TRACE_FILE_IF(ONCE_1) TRACE("UI helpers initialized");

#ifdef PICASIM_VR_SUPPORT
    // Initialize VR manager (requires OpenGL context to be created)
    TRACE_FILE_IF(ONCE_1) TRACE("Initializing VRManager");
    if (VRManager::Init())
    {
        TRACE_FILE_IF(ONCE_1) TRACE("VRManager initialized successfully");
    }
    else
    {
        TRACE_FILE_IF(ONCE_1) TRACE("VRManager initialization failed or no headset connected");
    }
#endif

    TRACE("dpi = %d so physical diagonal = %5.2f inches", (int)Platform::GetScreenDPI(), Platform::GetSurfaceDiagonalInches());

    TRACE_FILE_IF(ONCE_1) TRACE("Initializing AudioManager");
    AudioManager::Init();
    TRACE_FILE_IF(ONCE_1) TRACE("AudioManager initialized");

    InitPicaStrings();
    VersionInfo::Init();

    srand(time(0));

    MEMTEST();
    TRACE_FILE_IF(ONCE_1) TRACE("Creating GameSettings");
    // Make sure everything goes out of scope before the subsystems are shut down
    {
        GameSettings gameSettings;

        TRACE_FILE_IF(ONCE_1) TRACE("Calling MenuInit");
        MenuInit(gameSettings);
        TRACE_FILE_IF(ONCE_1) TRACE("MenuInit has been called");

        // Make the user settings directory if necessary (in user-writable location)
        TRACE_FILE_IF(ONCE_1) TRACE("Making settings directories if necessary in %s", Platform::GetUserSettingsPath().c_str());
        std::string userSettingsBase = Platform::GetUserSettingsPath();
        std::string userDataBase = Platform::GetUserDataPath();

        FileSystem::MakeDirectory(userSettingsBase);
        FileSystem::MakeDirectory(userSettingsBase + "Options");
        FileSystem::MakeDirectory(userSettingsBase + "Aeroplane");
        FileSystem::MakeDirectory(userSettingsBase + "Environment");
        FileSystem::MakeDirectory(userSettingsBase + "Objects");
        FileSystem::MakeDirectory(userSettingsBase + "AIControllers");
        FileSystem::MakeDirectory(userSettingsBase + "Lighting");
        FileSystem::MakeDirectory(userSettingsBase + "Controller");
        FileSystem::MakeDirectory(userSettingsBase + "Joystick");
        FileSystem::MakeDirectory(userSettingsBase + "Challenge");

        FileSystem::MakeDirectory(userDataBase);
        FileSystem::MakeDirectory(userDataBase + "Aerofoils");
        FileSystem::MakeDirectory(userDataBase + "Aeroplanes");
        FileSystem::MakeDirectory(userDataBase + "Audio");
        FileSystem::MakeDirectory(userDataBase + "Menu");
        FileSystem::MakeDirectory(userDataBase + "Panoramas");
        FileSystem::MakeDirectory(userDataBase + "FileTerrains");
        FileSystem::MakeDirectory(userDataBase + "Syboxes");
        FileSystem::MakeDirectory(userDataBase + "Textures");

        TRACE_FILE_IF(ONCE_1) TRACE("Loading game settings");
        std::string userSettingsFile = userSettingsBase + "settings.xml";
        gameSettings.LoadFromFile(userSettingsFile, false);

        if (gameSettings.mStatistics.mPicaSimBuildNumber < GetBuildNumber() && gameSettings.mStatistics.mPicaSimBuildNumber != 0)
        {
            DisplayWhatsNewMenu(gameSettings);
            gameSettings.mStatistics.mPicaSimBuildNumber = GetBuildNumber();
            TRACE_FILE_IF(ONCE_1) TRACE("Saving settings to remember the build number");
            gameSettings.SaveToFile(userSettingsFile);
        }
        else
        {
            gameSettings.mStatistics.mPicaSimBuildNumber = GetBuildNumber();
        }

        if (gameSettings.mStatistics.mPicaSimSettingsVersion < Statistics::LATEST_PICASIM_SETTINGS_VERSION)
        {
            TRACE_FILE_IF(ONCE_1) TRACE("Using default settings due to version update");
            // Preserve just a few things.
            Statistics origStatistics = gameSettings.mStatistics;

            gameSettings = GameSettings();
            InitialiseOptions(gameSettings);

            gameSettings.mStatistics = origStatistics;
            gameSettings.mStatistics.mPicaSimSettingsVersion = Statistics::LATEST_PICASIM_SETTINGS_VERSION;
        }

        // Force options to be loaded at least once
        if (!gameSettings.mStatistics.mLoadedOptions)
        {
            TRACE_FILE_IF(ONCE_1) TRACE("Forcing options loading");
            InitialiseOptions(gameSettings);
        }

        // Apply command-line overrides after the saved settings have been loaded so they take precedence
        if (!cmdLinePlaneFile.empty())
        {
            TRACE_FILE_IF(ONCE_1) TRACE("Loading command-line aeroplane %s", cmdLinePlaneFile.c_str());
            bool loadResult = gameSettings.mAeroplaneSettings.LoadFromFile(cmdLinePlaneFile);
            IwAssert(ROWLHOUSE, loadResult);
            TRACE_FILE_IF(ONCE_1) TRACE(" %s", loadResult ? "success" : "failed");
            gameSettings.mStatistics.mLoadedAeroplane = true;
        }
        if (!cmdLineSceneryFile.empty())
        {
            TRACE_FILE_IF(ONCE_1) TRACE("Loading command-line scenery %s", cmdLineSceneryFile.c_str());
            bool loadResult = gameSettings.mEnvironmentSettings.LoadFromFile(cmdLineSceneryFile);
            IwAssert(ROWLHOUSE, loadResult);
            TRACE_FILE_IF(ONCE_1) TRACE(" %s", loadResult ? "success" : "failed");
            bool objectsResult = gameSettings.mObjectsSettings.LoadFromFile(gameSettings.mEnvironmentSettings.mObjectsSettingsFile);
            IwAssert(ROWLHOUSE, objectsResult);
            gameSettings.mStatistics.mLoadedTerrain = true;
        }

        LoadingScreen* initialLoadingScreen = new LoadingScreen(GetPS(PS_LOADING, gameSettings.mOptions.mLanguage), gameSettings, true, false, true);

        GLint depthBits = 0;
#if defined(PICASIM_MACOS)
        // On macOS, GL_DEPTH_BITS returns 0 even when a depth buffer exists (OpenGL 2.1 quirk).
        // Use glGetFramebufferAttachmentParameteriv (available since OpenGL 3.0 / as extension on 2.1)
        // with fallback to GL_DEPTH_BITS so the bogus "no depth buffer" dialog is not shown.
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                                              GL_FRAMEBUFFER_ATTACHMENT_DEPTH_SIZE, &depthBits);
        if (depthBits == 0)
            glGetIntegerv(GL_DEPTH_BITS, &depthBits);
#else
        glGetIntegerv(GL_DEPTH_BITS, &depthBits);
#endif
        TRACE_FILE_IF(ONCE_1) TRACE("Depth buffer = %d bits", depthBits);
        if (depthBits == 0)
        {
            const Language language = gameSettings.mOptions.mLanguage;
            ShowDialog("PicaSim",
                "Failed to get a depth buffer - graphics will be incorrect. "
                "Please try running PicaSim on a different device, or wait for a workaround. Sorry.",
                TXT(PS_OK));
        }
        gameSettings.mStatistics.mNumDepthBits = depthBits;

        ShaderManager::Init(initialLoadingScreen);

#ifdef PICASIM_VR_SUPPORT
        // Initialize VR if it was enabled in saved settings
        if (VRManager::IsAvailable() && gameSettings.mOptions.mEnableVR)
        {
            VRManager::GetInstance().SetMSAASamples(gameSettings.mOptions.mVRMSAASamples);
            VRManager::GetInstance().SetVRAudioDevice(gameSettings.mOptions.mVRAudioDevice);

            // Auto-detect VR audio device if not configured
            std::string autoDevice = VRManager::GetInstance().AutoDetectVRAudioDevice();
            if (!autoDevice.empty() && gameSettings.mOptions.mVRAudioDevice.empty())
            {
                gameSettings.mOptions.mVRAudioDevice = autoDevice;
            }

            VRManager::GetInstance().EnableVR();
        }
#endif

        // Cache the thumbnails
        TRACE_FILE_IF(ONCE_1) TRACE("Caching thumbnails");
        CacheThumbnailsFromDir("SystemSettings/Thumbnails",
            gameSettings.mOptions.m16BitTextures, initialLoadingScreen, GetPS(PS_LOADING, gameSettings.mOptions.mLanguage));

        // Prompt version check if on windows
        if (gameSettings.mOptions.mFrameworkSettings.isWindows())
            InitVersionChecker();

        delete initialLoadingScreen;
        initialLoadingScreen = 0;

        // Drain any SDL_QUIT events that arrived during initialization (e.g. from
        // the previous Android lifecycle teardown) so they don't immediately exit.
        SDL_FlushEvent(SDL_QUIT);
        ResetQuitRequest();

        TRACE_FILE_IF(ONCE_1) TRACE("Entering main game loop");
        {
            bool doDefaultFreeFly = gameSettings.mOptions.mFreeFlyOnStartup || cmdLineFly;
            cmdLineFly = false; // The command-line request only applies the first time round the loop

            while (1)
            {
                MEMTEST();

                // Reset the challenge settings so that by default we're not doing a challenge
                gameSettings.mChallengeSettings = ChallengeSettings();

                gameSettings.mOptions.mFrameworkSettings.UpdateScreenDimensions();

                if (CheckForQuitRequest())
                {
                    TRACE_FILE_IF(ONCE_1) TRACE("Quit requested before start menu");
                    break;
                }

                StartMenuResult startMenuResult;

                if (doDefaultFreeFly)
                {
                    TRACE_FILE_IF(ONCE_1) TRACE("Doing default Free Fly");
                    startMenuResult = STARTMENU_FLY;
                }
                else
                {
                    TRACE_FILE_IF(ONCE_1) TRACE("Displaying start menu");
                    startMenuResult = DisplayStartMenu(gameSettings);
                }

                if (startMenuResult == STARTMENU_QUIT)
                {
                    TRACE_FILE_IF(ONCE_1) TRACE("Got start menu quit");
                    break;
                }

                // Force options to be loaded at least once
                if (!gameSettings.mStatistics.mLoadedOptions)
                {
                    TRACE_FILE_IF(ONCE_1) TRACE("Forcing options loading");
                    if (!InitialiseOptions(gameSettings))
                        continue;
                }

                const Language language = gameSettings.mOptions.mLanguage;

                // Prompt for the challenge
                if (startMenuResult == STARTMENU_CHALLENGE)
                {
                    TRACE_FILE_IF(ONCE_1) TRACE("Selecting aeroplane");
                    if (!SelectChallenge(gameSettings))
                        continue;
                    if (gameSettings.mChallengeSettings.mAllowAeroplaneSettings)
                    {
                        if (SelectAndLoadAeroplane(gameSettings, TXT(PS_SELECTAEROPLANE), TXT(PS_BACK), TXT(PS_USEDEFAULT)) == SELECTRESULT_CANCELLED)
                            continue;
                    }
                }
                else
                {
SelectScenario:
                    ScenarioResult scenarioResult;
                    if (doDefaultFreeFly)
                        scenarioResult = SCENARIO_DEFAULT;
                    else
                        scenarioResult = SelectScenario(gameSettings, TXT(PS_SELECTSCENARIO), TXT(PS_BACK), TXT(PS_USEDEFAULTPREVIOUS));

                    gameSettings.mOptions.mFreeFlyMode = Options::FREEFLYMODE_MAX;
                    // Select plane and scenery
                    if (scenarioResult == SCENARIO_CHOOSE)
                    {
SelectPlane:
                        TRACE_FILE_IF(ONCE_1) TRACE("Selecting plane");
                        if (SelectAndLoadAeroplane(gameSettings, TXT(PS_SELECTAEROPLANE), TXT(PS_BACK), TXT(PS_USEDEFAULTPREVIOUS)) == SELECTRESULT_CANCELLED)
                            goto SelectScenario;
                        TRACE_FILE_IF(ONCE_1) TRACE("Selecting scenery");
                        if (SelectAndLoadEnvironment(gameSettings, TXT(PS_SELECTSCENERY), TXT(PS_BACK), TXT(PS_USEDEFAULTPREVIOUS)) == SELECTRESULT_CANCELLED)
                            goto SelectPlane;
                        bool objectsResult = gameSettings.mObjectsSettings.LoadFromFile(gameSettings.mEnvironmentSettings.mObjectsSettingsFile);
                        IwAssert(ROWLHOUSE, objectsResult);
                    }
                    else if (scenarioResult == SCENARIO_TRAINERGLIDER)
                    {
                        gameSettings.mOptions.mFreeFlyMode = Options::FREEFLYMODE_TRAINERGLIDER;
                        TRACE_FILE_IF(ONCE_1) TRACE("Using default/learner plane and environment settings");
                        bool result = gameSettings.mAeroplaneSettings.LoadFromFile("SystemSettings/Aeroplane/Trainer.xml");
                        IwAssert(ROWLHOUSE, result);
                        bool controllerResult = gameSettings.mControllerSettings.LoadFromFile("SystemSettings/Controller/SingleStick.xml");
                        IwAssert(ROWLHOUSE, controllerResult);
                        bool environmentResult = gameSettings.mEnvironmentSettings.LoadFromFile("SystemSettings/Environment/Hills.xml");
                        IwAssert(ROWLHOUSE, environmentResult);
                        bool lightingResult = gameSettings.mLightingSettings.LoadFromFile("SystemSettings/Lighting/CloudyDaytime.xml");
                        IwAssert(ROWLHOUSE, lightingResult);
                        // Tweak some things
                        gameSettings.mEnvironmentSettings.mThermalDensity = 0.0f;
                        gameSettings.mEnvironmentSettings.mWindSpeed = 4.0f;
                        gameSettings.mEnvironmentSettings.mTurbulenceAmount = 0.5f;
                        gameSettings.mEnvironmentSettings.mSurfaceTurbulence = 1.0f;
                        gameSettings.mEnvironmentSettings.mShearTurbulence = 1.0f;
                        gameSettings.mEnvironmentSettings.mDeadAirTurbulence = 0.0f;
                        gameSettings.mAeroplaneSettings.mLaunchUp = 1.0f;
                        gameSettings.mAeroplaneSettings.mLaunchLeft = -1.0f;
                        gameSettings.mAeroplaneSettings.mLaunchOffsetUp = 0.0f;

                        bool objectsResult = gameSettings.mObjectsSettings.LoadFromFile(gameSettings.mEnvironmentSettings.mObjectsSettingsFile);
                        IwAssert(ROWLHOUSE, objectsResult);
                    }
                    else if (scenarioResult == SCENARIO_TRAINERPOWERED)
                    {
                        gameSettings.mOptions.mFreeFlyMode = Options::FREEFLYMODE_TRAINERPOWERED;
                        bool result = gameSettings.mAeroplaneSettings.LoadFromFile("SystemSettings/Aeroplane/Jackdaw.xml");
                        IwAssert(ROWLHOUSE, result);
                        bool controllerResult = gameSettings.mControllerSettings.LoadFromFile("SystemSettings/Controller/TwoSticksWithThrottle.xml");
                        IwAssert(ROWLHOUSE, controllerResult);
                        bool environmentResult = gameSettings.mEnvironmentSettings.LoadFromFile("SystemSettings/Environment/RecreationGroundPanoramic.xml");
                        IwAssert(ROWLHOUSE, environmentResult);
                        gameSettings.mEnvironmentSettings.mThermalDensity = 0.0f;
                        bool objectsResult = gameSettings.mObjectsSettings.LoadFromFile(gameSettings.mEnvironmentSettings.mObjectsSettingsFile);
                        IwAssert(ROWLHOUSE, objectsResult);
                    }
                    else if (scenarioResult != SCENARIO_DEFAULT)
                    {
                        continue;
                    }
                }

                doDefaultFreeFly = false;

                {
                    TRACE_FILE_IF(ONCE_1) TRACE("Setting up loading screen");
                    LoadingScreen loadingScreen(TXT(PS_LOADING), gameSettings, true, true, true);
                    TRACE_FILE_IF(ONCE_1) TRACE("Initialising PicaSim");
                    if (!PicaSim::Init(gameSettings, &loadingScreen))
                    {
                        // Message box should have been shown from the source of the error
                        continue;
                    }
                }

                // Frames are timed in microseconds, as whole milliseconds are too coarse at high frame rates
                int64 lastTimeUs = (int64) Timer::GetMicroseconds();

                PicaSim::UpdateResult updateResult = PicaSim::UPDATE_CONTINUE;

                TRACE_FILE_IF(ONCE_1) TRACE("Starting main loop");
                while (updateResult == PicaSim::UPDATE_CONTINUE)
                {
                    MEMTEST();

                    gameSettings.mOptions.mFrameworkSettings.UpdateScreenDimensions();

                    PollEvents();
                    int64 currentTimeUs = (int64) Timer::GetMicroseconds();

#ifdef PICASIM_VR_SUPPORT
                    // VR frame handling
                    bool inVRFrame = false;
                    VRFrameInfo vrFrameInfo;
                    if (VRManager::IsAvailable() && VRManager::GetInstance().IsVREnabled())
                    {
                        // Always poll events to detect headset reconnection
                        VRManager::GetInstance().PollEvents();

                        // Only start VR frames when headset is actually active
                        if (VRManager::GetInstance().IsVRReady())
                        {
                            inVRFrame = VRManager::GetInstance().BeginVRFrame(vrFrameInfo);
                        }
                    }
#endif

                    updateResult = PicaSim::GetInstance().Update(currentTimeUs - lastTimeUs);

#ifdef PICASIM_VR_SUPPORT
                    if (inVRFrame)
                    {
                        VRManager::GetInstance().EndVRFrame(vrFrameInfo);
                    }
#endif

#ifdef CAP_FRAME_RATE
#ifdef PICASIM_VR_SUPPORT
                    // Skip frame rate capping when in VR (VR runtime handles timing)
                    if (!inVRFrame)
#endif
                    {
                        // Attempt constant frame rate. Read every frame so a change in the settings applies at once.
                        const int64 minFrameTimeUs = GetMinFrameTimeUs(gameSettings.mOptions.mMaxFrameRate);
                        for (;;)
                        {
                            int64 remainingUs = minFrameTimeUs - ((int64) Timer::GetMicroseconds() - currentTimeUs);
                            if (remainingUs <= 0)
                                break;
                            // Sleep in whole milliseconds while there's time, leaving some over as a sleep can last
                            // a little longer than asked, then just yield until it's time
                            if (remainingUs > 1500)
                                SDL_Delay((Uint32) ((remainingUs - 500) / 1000));
                            else
                                SDL_Delay(0);
                        }
                    }
#endif
                    lastTimeUs = currentTimeUs;
                }
                TRACE_FILE_IF(ONCE_1) TRACE("Finished main loop. Terminating PicaSim ready to start again");

                PicaSim::Terminate();

                if (updateResult == PicaSim::UPDATE_QUIT)
                    break;
            }
            TRACE_FILE_IF(ONCE_1) TRACE("PicaSim requested quit - terminating audio");
        }

        ShaderManager::Terminate();

#ifdef IW_USE_PROFILE
        destroyDebugMenu();
#endif

        TRACE_FILE_IF(ONCE_1) TRACE("Saving settings");
        gameSettings.SaveToFile(userSettingsFile);

        TerminateVersionChecker();
        VersionInfo::Terminate();

        TRACE_FILE_IF(ONCE_1) TRACE("MenuTerminate");
        MenuTerminate();

    }

    TRACE_FILE_IF(ONCE_1) TRACE("AudioManager::Terminate()");
    AudioManager::Terminate();

#ifdef PICASIM_VR_SUPPORT
    TRACE_FILE_IF(ONCE_1) TRACE("VRManager::Terminate()");
    VRManager::Terminate();
#endif

    // Shutdown UI helpers (must happen before GL context is destroyed)
    TRACE_FILE_IF(ONCE_1) TRACE("Shutting down UI helpers");
    UIHelpers::Shutdown();

    // RAII cleanup: fontRenderer, input, and window destructors run here
    // (in reverse declaration order), calling Shutdown() automatically.
    // Null out global pointers so stale references aren't used on Android relaunch.
    TRACE_FILE_IF(ONCE_1) TRACE("Releasing subsystems (FontRenderer, Input, Window)");
    gFontRenderer = nullptr;
    gInput = nullptr;
    gWindow = nullptr;

    TRACE_FILE_IF(ONCE_1) TRACE("main() exiting normally");

#ifdef PICASIM_ANDROID
    // Force process termination so the next launch gets a completely fresh
    // process. Without this, Android keeps the process alive and the next
    // Activity launch reuses it — but SDL2's Java↔Native communication
    // (semaphores, SurfaceView callbacks, EGL surface) is left in an
    // inconsistent state, causing a deadlocked UI thread (ANR).
    _exit(0);
#endif

    return 0;
}
