#ifndef ENVIRONMENT_H
#define ENVIRONMENT_H

#include "Framework.h"
#include "Terrain.h"
#include "Skybox.h"
#include "ThermalManager.h"
#include "Runway.h"
#include "RidgeWind.h"

#include <set>
#include <memory>

class ObjectEditingOverlay;
class Runway;
struct EnvironmentSettings;
struct LightingSettings;

struct TurbulenceData
{
    Vector3 mPosition;
    /// Linear Turbulence - m/s at mPosition
    Vector3 mTurbulence;
    // Rate of change of turbulence in each axis direction
    Vector3 mTurbulencePerX;
    Vector3 mTurbulencePerY;
    Vector3 mTurbulencePerZ;
};


class Environment : public Entity
{
public:
    /// Gets the singleton
    static Environment& GetInstance(); 

    static bool Init(LoadingScreenHelper* loadingScreen);

    static void Terminate();

    ~Environment();

    static Terrain& GetTerrain() {return mInstance->mTerrain;}

    static Skybox& getSkybox() {return mInstance->mSkybox;}

    void InitZeroFlowHeightfield(class LoadingScreenHelper* loadingScreen = 0);

    void EntityUpdate(float deltaTime, int entityLevel) OVERRIDE;

    ThermalManager& GetThermalManager() {return mThermalManager;}
    const ThermalManager& GetThermalManager() const {return mThermalManager;}

    /// When requesting the turbulent wind you need to pass in a TurbulenceData structure which has various things
    /// precalculated. This may be a little slow, but then each call to GetWindAtPosition should be quick
    TurbulenceData PrepareTurbulenceData(const Vector3& pos);

    enum WindType {
        WIND_TYPE_SMOOTH = 1 << 0, 
        WIND_TYPE_GUSTY  = 1 << 1, 
        WIND_TYPE_TURBULENT = 1 << 2,
        WIND_TYPE_THERMALS = 1 << 3
    };
    static const uint32 WIND_TYPE_ALL = 0xffffffff;
    Vector3 GetWindAtPosition(const Vector3& pos, uint32 windType, const TurbulenceData* turbulenceData = 0) const;

    Vector3 GetWindDirection(uint32 windType) const;

    float GetZeroWindHeightFast(float x, float y) const;

    float GetZeroWindHeight(float x, float y) const;

    /// Distance downwind of where the flow separated, 0 where it is attached
    float GetFetch(float x, float y) const;

    /// Horizontal wind speed with the separated shear layer. outerGain scales the wind above the layer.
    float GetShearedWindSpeed(const Vector3& pos, float freeWindSpeed,
                              float zeroWindHeight, float terrainHeight, float outerGain) const;

    /// Change of the wind over the hills, by compression and lift, as fractions of the free wind
    RidgeWind::HillFlow GetHillFlow(const Vector3& pos, const Vector3& windDirection, float zeroWindHeight) const;

    uint32 GetChecksum() const {return mChecksum;}

    float GetSurfaceRoughness(const Vector3& pos) const;

    const Runway* GetRunway() const {return mRunway.get();}

    void ResetTime() {mTime = 0.0f;}

    float GetTime() const { return mTime; }

    static float GetAirDensity(const Vector3& pos);

    /// Checks that the files a scenery and lighting need can be found
    static bool CanLoadScenery(const EnvironmentSettings& es, const LightingSettings& ls);

    /// Makes the wind this everywhere, whatever the settings and the terrain, or with null goes back to the wind
    /// from the settings. The editor uses it to blow air past the aeroplane; the game doesn't use it.
    void SetUniformWind(const Vector3* wind);
    /// Whether there's a uniform wind, and if so what it is
    bool GetUniformWind(Vector3& wind) const;

private:
    friend class ObjectEditingOverlay;

    Environment();

    float GetZeroWindHeightAt(int i, int j) const;
    Vector3 GetZeroWindPosAt(int i, int j) const;

    void UpdateWind(float deltaTime);
    static std::unique_ptr<Environment> mInstance;

    const char* GetEditModeString() const;

    Terrain mTerrain;

    bool    mHasUniformWind = false;
    Vector3 mUniformWind = Vector3(0, 0, 0);
    std::unique_ptr<Runway> mRunway;

    std::unique_ptr<ObjectEditingOverlay> mObjectEditingOverlay;

    typedef std::set<class BoxObject*> Boxes;
    Boxes mBoxes;

    std::unique_ptr<Texture> mObjectEditingTexture;

    ThermalManager mThermalManager;

    /// The absolute height of the zero flow transition. This will be different to the terrain height when the flow separates. 
    std::vector<float> mZeroFlowHeightfield;

    /// Distance downwind of separation at each heightfield point. See GetFetch.
    std::vector<float> mFetch;

    /// Speed up of the free wind 10 m above the launch point, where the wind speed setting applies.
    float mLaunchGain = 1.0f;

    // Note that the skybox can be a panorama or a simple skybox
    Skybox mSkybox;

    Vector3 mWindDirection;

    // Gusts are assumed to take place on time scales longer than the update itself, and on a global scale, so calculated once per update
    float mTime;
    Vector3 mGustyWindDirection;
    float   mGustyWindSpeed;

    uint32 mChecksum;
};

#endif
