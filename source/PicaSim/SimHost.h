#ifndef SIMHOST_H
#define SIMHOST_H

#include "Framework.h"

class Aeroplane;
class Challenge;
struct GameSettings;

/// What the aeroplane, environment and related code need from whatever is running them. In the game that's
/// PicaSim, and other programs (such as AeroEditor) can provide their own, so that they use exactly the same
/// aeroplane and environment code without running the game.
class SimHost
{
public:
    enum Mode
    {
        MODE_GROUND,
        MODE_AEROPLANE,
        MODE_CHASE,
        MODE_WALK,
        MODE_MAX
    };

    enum Status
    {
        STATUS_FLYING,
        STATUS_PAUSED
    };

    /// Gets the current host. There must be one.
    static SimHost& Get() {return *sInstance;}

    static bool IsCreated() {return sInstance != nullptr;}

    virtual ~SimHost() {}

    virtual GameSettings& GetSettings() = 0;
    virtual const GameSettings& GetSettings() const = 0;

    virtual Mode GetMode() const = 0;
    virtual Status GetStatus() const = 0;

    /// This returns the unclamped total timestep delta
    virtual float GetCurrentUpdateDeltaTime() const = 0;

    virtual float GetTimeScale() const = 0;

    /// The aeroplane flown by the user, which may be null
    virtual Aeroplane* GetPlayerAeroplane() = 0;
    virtual const Aeroplane* GetPlayerAeroplane() const = 0;

    /// The current challenge, which may be null
    virtual Challenge* GetChallenge() = 0;

    virtual void AddAeroplane(Aeroplane* aeroplane) = 0;
    virtual void RemoveAeroplane(Aeroplane* aeroplane) = 0;

    virtual const Viewport& GetMainViewport() const = 0;

    virtual ParticleEngine& GetParticleEngine() = 0;

    /// The position of the person flying
    virtual Vector3 GetObserverPosition() const = 0;

protected:
    /// Hosts call this when they start, and with null when they finish
    static void SetHost(SimHost* host) {sInstance = host;}

private:
    static SimHost* sInstance;
};

#endif
