#ifndef RIDGEWIND_H
#define RIDGEWIND_H

#include "Helpers.h"

#include <cmath>

//======================================================================================================================
/// Wind over a ridge: the shear layer that separates from the crest, and the compression of the flow over it.
///
/// The "sheet" is the zero-flow surface: the terrain, or the streamline that separates from the crest. Heights are in m
/// and speeds in m/s. Environment supplies the terrain and the settings.
namespace RidgeWind
{

/// The separated shear layer at one place
struct ShearLayer
{
    float mThickness; ///< Vorticity thickness, m
    float mSeparated; ///< 0 where the flow is attached, 1 in a fully developed lee
};

/// Change of the wind due to the terrain, as fractions of the free wind
struct HillFlow
{
    float mHorizontal;
    float mVertical;
};

//======================================================================================================================
/// Greatest fall of the sheet's slope per m downwind. maxD2ZDR2 is the normal limit, which also decides where the flow
/// reattaches. An upward slope behind the crest dies out over flattenDistance on top of that: the wind bends it over.
inline float GetSheetCurvature(float maxD2ZDR2, float slope)
{
    const float flattenDistance = 15.0f;
    return maxD2ZDR2 + Maximum(slope, 0.0f) / flattenDistance;
}

//======================================================================================================================
/// depth is the height of the sheet above the terrain. fetch is the distance downwind of where the flow separated.
/// growth is the increase of the thickness per m downwind.
inline ShearLayer GetShearLayer(float depth, float fetch, float initialThickness, float growth)
{
    // The layer fades in over this distance, so that the wind doesn't jump where the flow separates
    const float developDistance = 4.0f;
    ShearLayer layer;
    layer.mThickness = initialThickness + growth * Maximum(fetch, 0.0f);
    layer.mSeparated = ClampToRange(depth / layer.mThickness, 0.0f, 1.0f) *
        ClampToRange(fetch / developDistance, 0.0f, 1.0f);
    return layer;
}

//======================================================================================================================
/// Weak reverse flow under the layer. A shallow lee has no room for it.
inline float GetLeeSpeed(float windSpeed, float rotorTendency, float depth)
{
    return -0.5f * rotorTendency * windSpeed * ClampToRange(depth / 10.0f, 0.0f, 1.0f);
}

//======================================================================================================================
/// Horizontal speed at height z above the sheet, from the speeds of attached flow, of the wind above the layer, and in
/// the lee.
inline float GetLayerSpeed(float attached, float outer, float lee, float z, const ShearLayer& layer)
{
    const float sheared = lee + (outer - lee) * 0.5f * (1.0f + tanhf(2.0f * z / layer.mThickness));
    return attached + (sheared - attached) * layer.mSeparated;
}

//======================================================================================================================
/// Amplitude of wave i, a sin*sin wave (so RMS 1/2). All the waves together have an RMS of 0.15 of the speed difference
/// across the layer, with most of it in eddies about four layer thicknesses long.
/// gradient is du/dz here, which makes the turbulence strongest in the middle of the layer.
inline float GetEddyAmplitude(const float* wavelengths, int numWaves, int i, float gradient, const ShearLayer& layer)
{
    const float peakWavelength = Maximum(4.0f * layer.mThickness, wavelengths[0]);
    float sumSquares = 0.0f;
    float weight = 0.0f;
    for (int j = 0 ; j != numWaves ; ++j)
    {
        const float x = logf(wavelengths[j] / peakWavelength);
        const float w = expf(-x * x);
        sumSquares += w * w;
        if (j == i)
            weight = w;
    }
    const float rms = 0.15f * fabsf(gradient) * layer.mThickness * layer.mSeparated;
    return 2.0f * rms * weight / sqrtf(sumSquares);
}

//======================================================================================================================
/// Linear potential flow over the sheet, at z above it. getHeight(r) is the sheet r m downwind of here (negative is
/// upwind).
///
///   u = 1/pi * int f'(x') (x-x') / ((x-x')^2 + z^2) dx'     w = 1/pi * int f'(x') z / ((x-x')^2 + z^2) dx'
///
/// over cells that grow with distance, out to 580 m, each with its mean slope and its exact weight. One integral gives
/// the slower air at the foot, the faster air over the crest, the lift, and how they fade with height.
template <typename GetHeight>
HillFlow GetHillFlow(const GetHeight& getHeight, float z)
{
    // Linear theory lets u grow without limit at a sharp crest, so don't resolve it any finer than this
    const float zu = Maximum(z, 3.0f);
    const float zw = Maximum(z, 0.01f);

    float r = 2.0f;
    float up = getHeight(-r);
    float down = getHeight(r);
    float u = 0.0f;
    float w = (down - up) / r * atanf(r / zw);
    for (int i = 0 ; i != 14 ; ++i)
    {
        const float nextR = 1.5f * r;
        const float nextUp = getHeight(-nextR);
        const float nextDown = getHeight(nextR);
        const float slopeUp = (up - nextUp) / (nextR - r);
        const float slopeDown = (nextDown - down) / (nextR - r);
        u += (slopeUp - slopeDown) * 0.5f * logf((nextR * nextR + zu * zu) / (r * r + zu * zu));
        w += (slopeUp + slopeDown) * (atanf(nextR / zw) - atanf(r / zw));
        r = nextR;
        up = nextUp;
        down = nextDown;
    }

    HillFlow flow;
    flow.mHorizontal = u / PI;
    flow.mVertical = w / PI;
    return flow;
}

//======================================================================================================================
/// Factor on the wind above the layer. Linear theory overshoots on steep hills, hence the limits.
inline float GetCrestGain(float horizontal, float crestSpeedup)
{
    return 1.0f + ClampToRange(crestSpeedup * horizontal, -0.4f, 0.8f);
}

} // namespace RidgeWind

#endif
