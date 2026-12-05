#ifndef EDITORHOST_H
#define EDITORHOST_H

#include "SimHost.h"
#include "GameSettings.h"
#include "Controller.h"

//======================================================================================================================
/// Controls that are set directly, rather than coming from sticks
class EditorController : public Controller
{
public:
    EditorController();

    float GetControl(Channel channel) const OVERRIDE {return mControls[channel];}

    void SetControl(Channel channel, float value) {mControls[channel] = value;}

private:
    float mControls[MAX_CHANNELS];
};

//======================================================================================================================
/// Runs PicaSim's aeroplane and environment code without the game. The environment is flat ground with calm air,
/// so that results only depend on the aeroplane.
class EditorHost : public SimHost
{
public:
    EditorHost();
    ~EditorHost();

    /// Starts the framework and the environment. Needs an OpenGL context.
    bool Init();
    void Terminate();

    /// Shows a scenery and lighting from PicaSim, or the plain ground and default lighting if they're empty. They're
    /// only for looks: the air stays calm, and the measurements use standard air whatever is shown. Returns false,
    /// leaving things as they were, if a file can't be read or the scenery is a panoramic one.
    bool SetScenery(const std::string& sceneryFile, const std::string& lightingFile);
    /// Whether a scenery can be shown, which panoramic ones can't, and its title
    static bool CanShowScenery(const std::string& sceneryFile, std::string* title = nullptr);

    /// Steps the physics and everything else that isn't graphical
    void Update(float deltaTime);

    GameSettings& GetSettings() OVERRIDE {return mGameSettings;}
    const GameSettings& GetSettings() const OVERRIDE {return mGameSettings;}

    Mode GetMode() const OVERRIDE {return MODE_GROUND;}
    Status GetStatus() const OVERRIDE {return STATUS_FLYING;}

    float GetCurrentUpdateDeltaTime() const OVERRIDE {return mCurrentDeltaTime;}
    float GetTimeScale() const OVERRIDE {return 1.0f;}

    Aeroplane* GetPlayerAeroplane() OVERRIDE {return mAeroplane;}
    const Aeroplane* GetPlayerAeroplane() const OVERRIDE {return mAeroplane;}

    Challenge* GetChallenge() OVERRIDE {return nullptr;}

    void AddAeroplane(Aeroplane* aeroplane) OVERRIDE;
    void RemoveAeroplane(Aeroplane* aeroplane) OVERRIDE;

    const Viewport& GetMainViewport() const OVERRIDE {return *mViewport;}
    Viewport* GetViewport() {return mViewport;}

    ParticleEngine& GetParticleEngine() OVERRIDE {return mParticleEngine;}

    Vector3 GetObserverPosition() const OVERRIDE {return mGameSettings.mEnvironmentSettings.mObserverPosition;}

private:
    /// No wind, gusts, turbulence or thermals
    static void MakeCalm(EnvironmentSettings& es);

    GameSettings   mGameSettings;
    EnvironmentSettings mPlainGround; ///< The flat ground shown when no scenery is chosen
    Aeroplane*     mAeroplane;
    Viewport*      mViewport;
    ParticleEngine mParticleEngine;
    float          mCurrentDeltaTime;
};

#endif
