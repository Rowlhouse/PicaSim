#ifndef PICASIM_H
#define PICASIM_H

#include "Environment.h"
#include "Aeroplane.h"
#include "HumanController.h"
#include "Observer.h"
#include "GameSettings.h"
#include "SimHost.h"

#include "Framework.h"

#include <vector>
#include <string>
#include <memory>
#include "../Platform/S3ECompat.h"

enum GraphIDs
{
    GRAPH_FPS,
    GRAPH_AIR_SPEED,
    GRAPH_GROUND_SPEED,
    GRAPH_CLIMB_RATE,
    GRAPH_WIND_SPEED,
    GRAPH_WIND_VERTICAL_VELOCITY,
    GRAPH_ALTITUDE,
    GRAPH_TOWFORCE,
};

enum CameraID
{
    CAMERA_AEROPLANE,
    CAMERA_CHASE,
    CAMERA_GROUND,
    CAMERA_ZOOM
};

class PicaSim : public SimHost
{
public:
    enum UpdateResult
    {
        UPDATE_CONTINUE,
        UPDATE_START,
        UPDATE_QUIT
    };

    /// Creates the singleton. Returns false if it fails, and will tidy up
    static bool Init(GameSettings& gameSettings, LoadingScreenHelper* loadingScreen);

    /// Destroys the singleton
    static void Terminate();

    static PicaSim& GetInstance() {return *mInstance;}

    static bool IsCreated() {return mInstance != nullptr;}

    // Returns when it's time to quit. The time since the last update is in microseconds.
    UpdateResult Update(int64 deltaTimeUs);

    Mode GetMode() const OVERRIDE {return mMode;}
    void SetMode(Mode mode) {mMode = mode;}

    Status GetStatus() const OVERRIDE {return mStatus;}
    void SetStatus(Status status) {mStatus = status;}

    GameSettings& GetSettings() OVERRIDE {return mGameSettings;}
    const GameSettings& GetSettings() const OVERRIDE {return mGameSettings;}

    Aeroplane* GetPlayerAeroplane() OVERRIDE {return mPlayerAeroplane.get();}
    const Aeroplane* GetPlayerAeroplane() const OVERRIDE {return mPlayerAeroplane.get();}

    /// This returns the unclamped total timestep delta
    float GetCurrentUpdateDeltaTime() const OVERRIDE {return mCurrentDeltaTime;}

    const Viewport& GetMainViewport() const OVERRIDE {return *mViewport;}

    const Observer& GetObserver() const {return *mObserver;}
    Observer& GetObserver() {return *mObserver;}

    Vector3 GetObserverPosition() const OVERRIDE {return mObserver->GetTransform().GetTrans();}

    void ReinitOverlays();

    float GetTimeScale() const OVERRIDE {return mActualTimeScale;}

    /// Adds the Aeroplane as a potential camera target
    void AddCameraTarget(Aeroplane* cameraAeroplane);
    void RemoveCameraTarget(Aeroplane* cameraAeroplane);
    void AddRemoveCameraTarget(Aeroplane* cameraAeroplane, bool add);

    void AddAeroplane(Aeroplane* aeroplane) OVERRIDE;
    void RemoveAeroplane(Aeroplane* aeroplane) OVERRIDE;
    size_t GetNumAeroplanes() const {return mAeroplanes.size();}
    Aeroplane* GetAeroplane(size_t iPlane) {return iPlane < mAeroplanes.size() ? mAeroplanes[iPlane] : 0;}
    const Aeroplane* GetAeroplane(size_t iPlane) const {return iPlane < mAeroplanes.size() ? mAeroplanes[iPlane] : 0;}

    bool GetShowUI() const {return mShowUI;}
    bool GetShowVRUI() const {return mShowVRUI;}

    ParticleEngine& GetParticleEngine() OVERRIDE {return mParticleEngine;}

    class Challenge* GetChallenge() OVERRIDE {return mChallenge.get();}
    const class Challenge* GetChallenge() const {return mChallenge.get();}

private:
    typedef std::vector<class BoxObject*> BoxObjects;

    PicaSim(GameSettings& gameSettings);

    void HandleMode();
    void UpdateJoystickToggles(bool& joystickRelaunch, bool& joystickChangeView, bool& joystickPausePlay);
    void HandleJoystickToggle(const JoystickSettings::JoystickButtonOverride& j, float buttonDown,
        bool& joystickRelaunch, bool& joystickChangeView, bool& joystickPausePlay);

    void ShowHelpOverlays();

    int ShowInGameDialog(float width, float height, const char* title, const char* text, const char* button0, const char* button1 = 0, const char* button2 = 0);

    static std::unique_ptr<PicaSim> mInstance;

    Viewport* mViewport;
    Viewport* mZoomViewport;

    std::unique_ptr<class Challenge> mChallenge;

    BoxObjects mBoxObjects;

    std::unique_ptr<Aeroplane> mPlayerAeroplane;
    std::unique_ptr<HumanController> mPlayerController;

    Aeroplanes mAeroplanes;
    Aeroplanes mCameraAeroplanes;
    size_t mCameraAeroplaneIndex;

    std::unique_ptr<Observer> mObserver;
    ParticleEngine mParticleEngine;

    std::unique_ptr<class ButtonOverlay> mPauseOverlay;
    std::unique_ptr<class ButtonOverlay> mHelpOverlay;
    std::unique_ptr<class ButtonOverlay> mStartMenuOverlay;
    std::unique_ptr<class ButtonOverlay> mResumeOverlay;
    std::unique_ptr<class ButtonOverlay> mSettingsMenuOverlay;
    std::unique_ptr<class ButtonOverlay> mRelaunchOverlay;
    std::unique_ptr<class ButtonOverlay> mChangeViewOverlay;
    std::unique_ptr<class ButtonOverlay> mWalkaboutOverlay;
    std::unique_ptr<class ButtonOverlay> mControllerOverlay;

    std::unique_ptr<class WindsockOverlay> mWindsockOverlay;

    bool mShouldExit;
    Mode mMode;
    Status mStatus;
    float mCurrentDeltaTime;
    float mTimeSinceEnabled;
    float mActualTimeScale;
    float mControllerOverlayTextOpacity;
    bool mShowUI;
    bool mShowVRUI;
    bool mShowHelpAfterLoading; // Show the basic help after loading

    uint32 mUpdateCounter;

    GameSettings& mGameSettings;

    AudioManager::Sound* mSound;
    AudioManager::SoundChannel mSoundChannel;

    std::unique_ptr<class ConnectionListener> mConnectionListener;

    // For when using the joystick
    bool mPrevJoystickRelaunch;
    bool mPrevJoystickCamera;
    bool mPrevJoystickPausePlay;
    bool mPrevJoystickRatesCycle;
    bool mPrevJoystickButton0Cycle;
    bool mPrevJoystickButton1Cycle;
    bool mPrevJoystickButton2Cycle;
};

#endif

