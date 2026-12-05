#ifndef AEROPLANE_GRAPHICS_H
#define AEROPLANE_GRAPHICS_H

#include "RenderModel.h"

#include "Framework.h"
#include "Entity.h"
#include "GameSettings.h"

#include <vector>

class AeroplaneGraphics : public RenderObject, Entity
{
public:
    void Init(class TiXmlDocument& aeroplaneDoc, class Aeroplane* aeroplane);
    void Terminate();

    void RenderUpdate(Viewport* viewport, int renderLevel) OVERRIDE;
    void EntityUpdate(float deltaTime, int entityLevel) OVERRIDE;

    const Transform& GetTM() const OVERRIDE;

    float GetRenderBoundingRadius() const OVERRIDE;

    /// When hidden, the aeroplane and its shadow aren't drawn, but debug drawing (such as the centre of mass) still is
    void SetVisible(bool visible) {mVisible = visible;}
    bool GetShadowVisible() const OVERRIDE {return mVisible;}

private:
    bool mVisible = true;

    struct Box
    {
        void SetWingColours();
        void SetGrey();
        void SetBlack();
        void SetRed();
        Transform mTM;
        Vector3 mExtents;
        Vector3 mColourTop;
        Vector3 mColourSides;
        Vector3 mColourFront;
        Vector3 mColourBottom;
        std::string mName;
        bool  mIsWing = false;
        float mFlapFraction = 0.0f; ///< For wings, how much of the chord moves as the control surface
    };

    struct PropDisk
    {
        Transform mTM = Transform::g_Identity;
        float mRadius = 0.0f;
        Vector4 mColour = Vector4(0, 0, 0, 0);    ///< The blades' colour and opacity
        Vector4 mTipColour = Vector4(0, 0, 0, 0); ///< The colour of the outer mTipLength of the blades
        float mTipLength = 0.0f;
        float mPitch = 0.0f;                      ///< How far it would move in a turn, which sets the blades' twist
        bool mIsVariable = false;                 ///< Variable pitch blades have the same angle all along
        std::string mName;

        /// A point of the disk's mesh, which is made of rings, each one colour
        struct Vertex
        {
            Vector3 mPosition;
            Vector3 mMove;    ///< The direction a blade moves here, when turning positively about x
            float mCosBlade;  ///< The blade's angle to the disk, from its twist
            float mSinBlade;
            bool mTip;
        };
        std::vector<Vertex> mVertices;
        std::vector<GLushort> mIndices;
    };

    struct ControlSurface
    {
        ControlSurface() : mHingePoint1(0,1,2), mHingePoint2(2,1,0), mAngleMultiplier(1.0f) {}
        std::string mName;
        std::string mSource;
        Vector3 mHingePoint1;
        Vector3 mHingePoint2;
        float mAngleMultiplier;
    };

    void RenderUpdateComponents(Viewport* viewport, int renderLevel);
    void RenderBox(const Transform& tm, const Vector3& extents, const Vector3& colourTop, const Vector3& colourSides,
        const Vector3& colourFront, const Vector3& colourBottom, int renderLevel);
    void RenderUpdatePropDisks(Viewport* viewport, int renderLevel);
    static void BuildPropDiskMesh(PropDisk& propDisk);
    void RenderUpdate3DS(Viewport* viewport, int renderLevel, RenderModel::Parts parts);
    void RenderDebug(Viewport* viewport, int renderLevel);
    Aeroplane* mAeroplane;

    /// Used to set the graphical control surfaces
    typedef std::vector<ControlSurface> ControlSurfaces;
    ControlSurfaces mControlSurfaces;

    /// Use to render the components
    typedef std::vector<Box> Boxes;
    Boxes mBoxes;

    typedef std::vector<PropDisk> PropDisks;
    PropDisks mPropDisks;

    RenderModel mRenderModel;

    /// The disk vertices being drawn: position, normal and colour
    std::vector<GLfloat> mPropDiskDrawVertices;

    float mLastGraphPointTime;

    int mSmokeEmitterIDs[AeroplaneSettings::MAX_NUM_SMOKES_PER_PLANE];
    float mSmokeHueOffset[AeroplaneSettings::MAX_NUM_SMOKES_PER_PLANE];
};

#endif
