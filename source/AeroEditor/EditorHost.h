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
    GameSettings   mGameSettings;
    Aeroplane*     mAeroplane;
    Viewport*      mViewport;
    ParticleEngine mParticleEngine;
    float          mCurrentDeltaTime;
};

#endif
