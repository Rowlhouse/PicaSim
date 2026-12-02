#include "EditorHost.h"
#include "Environment.h"
#include "Aeroplane.h"

#include <algorithm>

namespace
{
//======================================================================================================================
class SilentLoadingScreen : public LoadingScreenHelper
{
public:
    void Update(const char*) OVERRIDE {}
};
}

//======================================================================================================================
EditorController::EditorController()
{
    for (int i = 0 ; i != MAX_CHANNELS ; ++i)
        mControls[i] = 0.0f;
}

//======================================================================================================================
EditorHost::EditorHost()
    : mAeroplane(nullptr), mViewport(nullptr), mCurrentDeltaTime(0.0f)
{
}

//======================================================================================================================
EditorHost::~EditorHost()
{
    IwAssert(ROWLHOUSE, !IsCreated());
}

//======================================================================================================================
bool EditorHost::Init()
{
    SetHost(this);

    // Flat ground, generated rather than loaded, and calm air. The ground ends up a few metres above zero, so use
    // the terrain height rather than assuming it's zero.
    EnvironmentSettings& es = mGameSettings.mEnvironmentSettings;
    TerrainSettings& ts = es.mTerrainSettings;
    ts.mType = TerrainSettings::TYPE_MIDPOINT_DISPLACEMENT;
    ts.mMidpointDisplacementHeight = 0.0f;
    ts.mMidpointDisplacementEdgeHeight = 0.0f;
    ts.mMidpointDisplacementUpwardsBias = 0.0f;
    ts.mHeightmapDetail = 4;
    ts.mPlainHeight = 0.0f;
    es.mObserverPosition = Vector3(0, 0, 0);
    es.mWindSpeed = 0.0f;
    es.mWindGustAmplitudeFraction = 0.0f;
    es.mWindGustBearingAmplitude = 0.0f;
    es.mTurbulenceAmount = 0.0f;
    es.mSurfaceTurbulence = 0.0f;
    es.mShearTurbulence = 0.0f;
    es.mDeadAirTurbulence = 0.0f;
    es.mThermalDensity = 0.0f;
    es.mRunwayType = EnvironmentSettings::RUNWAY_NONE;
    mGameSettings.mObjectsSettings = ObjectsSettings();

    SilentLoadingScreen loadingScreen;
    RenderManager::Init(mGameSettings.mOptions.mFrameworkSettings, &loadingScreen);
    EntityManager::Init(mGameSettings.mOptions.mFrameworkSettings);
    mParticleEngine.Init();

    if (!Environment::Init(&loadingScreen))
    {
        Terminate();
        return false;
    }

    Camera* camera = RenderManager::GetInstance().CreateCamera();
    mViewport = RenderManager::GetInstance().CreateViewport(0.0f, 0.0f, 1.0f, 1.0f, camera);
    return true;
}

//======================================================================================================================
void EditorHost::Terminate()
{
    Environment::Terminate();
    mParticleEngine.Terminate();
    EntityManager::Terminate();
    RenderManager::Terminate();
    mViewport = nullptr;
    SetHost(nullptr);
}

//======================================================================================================================
void EditorHost::Update(float deltaTime)
{
    mCurrentDeltaTime = deltaTime;
    EntityManager::GetInstance().UpdateEntities(deltaTime);
}

//======================================================================================================================
void EditorHost::AddAeroplane(Aeroplane* aeroplane)
{
    mAeroplane = aeroplane;
}

//======================================================================================================================
void EditorHost::RemoveAeroplane(Aeroplane* aeroplane)
{
    if (mAeroplane == aeroplane)
        mAeroplane = nullptr;
}
