#ifndef EDITORVIEW_H
#define EDITORVIEW_H

#include "Framework.h"
#include "KeyBindings.h"
#include "Parts.h"

#include <memory>

class EditorHost;
class FrameBufferObject;
struct ImGuiTextBuffer;
struct ImVec2;

//======================================================================================================================
/// A part the view can move, rotate or scale with a manipulator. The app fills it in, and the view says what happened
/// to it.
struct GizmoTarget
{
    bool      mCanMove = false;   ///< Whether the selected part has a position that can be changed
    bool      mCanRotate = false; ///< Whether it has a rotation that can be changed
    bool      mCanScale = false;  ///< Whether it has a size (extents) that can be changed
    Transform mTM;                ///< Where the manipulator is, in world space. Updated while dragging.
    bool      mStarted = false;   ///< Set when a drag starts
    bool      mChanged = false;   ///< Set when mTM has been changed
    bool      mEnded = false;     ///< Set when a drag finishes
    Transform mStartTM;           ///< mTM before any change this frame
    Transform mFrame = Transform::g_Identity; ///< The aeroplane, whose axes the manipulator calls World
    bool      mScaled = false;    ///< Set when mScale has been changed
    Vector3   mScale = Vector3(1, 1, 1); ///< While scaling, the scale along the part's axes since the drag started
};

//======================================================================================================================
/// The 3D view of the aeroplane, drawn by PicaSim's own renderer into a texture that's shown in a panel. The
/// navigation follows Unreal Engine's viewport.
class EditorView
{
public:
    EditorView(EditorHost& host, KeyBindings& keys);
    ~EditorView();

    /// Draws the view's panel contents: the toolbar and the picture. aeroplaneCentre and aeroplaneSize are for
    /// focusing on the whole aeroplane. airflowSpeed is the speed of the air blowing past the aeroplane when smoke is
    /// shown. The selected element's parts are outlined, and clickedElement is set to the element clicked on (-1 for
    /// empty space), or left alone if there was no click. Returns true if the aeroplane needs building again, which
    /// is how its smoke is removed.
    bool Draw(const Vector3& aeroplaneCentre, float aeroplaneSize, float airflowSpeed,
              const std::vector<PartBox>& parts, int selectedElement, int& clickedElement, GizmoTarget& gizmo);

    /// Looks at the point, at a distance that shows something of this size. resetDirection looks from the front left.
    void Focus(const Vector3& centre, float size, bool resetDirection);

    /// The directions the view can be set to look from, with keys and a menu
    enum ViewDirection {VIEW_DEFAULT, VIEW_FRONT, VIEW_BACK, VIEW_LEFT, VIEW_RIGHT, VIEW_TOP, VIEW_BOTTOM, NUM_VIEWS};
    /// The default view looks at the whole aeroplane. The others turn the camera to look from that direction, at
    /// what it's looking at now.
    void LookFrom(ViewDirection direction, const Vector3& aeroplaneCentre, float aeroplaneSize);

    /// The aeroplane's 3D models (from its Graphics/Model elements) and which one is showing, for the toolbar.
    /// Choosing another one asks for the aeroplane to be rebuilt, and GetChosenModel then gives it.
    void SetModels(const std::vector<std::string>& names, int showing) {mModelNames = names; mShowingModel = showing;}
    /// The model chosen in the toolbar, or -1 to use the one the settings file gives
    int GetChosenModel() const {return mChosenModel;}
    void ResetChosenModel() {mChosenModel = -1;}

    /// Whether the aeroplane is drawn at all: as its model, its physics parts, or both
    bool GetShowsAeroplane() const {return mShowModel || mShowParts;}

    /// The box with the same mass and moments of inertia as the aeroplane: where its middle is, along the principal
    /// axes, and half its size. It's drawn if that's turned on.
    void SetInertiaBox(const Transform& tm, const Vector3& halfSize) {mInertiaBoxTM = tm; mInertiaBoxHalfSize = halfSize;}

    /// Drawing the view at twice the size and shrinking it, which smooths the edges
    bool GetSmoothEdges() const {return mSmoothEdges;}
    void SetSmoothEdges(bool smooth) {mSmoothEdges = smooth;}
    /// Looks at the pivot from this direction (in degrees), keeping the distance
    void SetViewAngles(float yaw, float pitch) {mYaw = yaw; mPitch = pitch;}
    /// Moves the camera, and where it looks, by this much
    void ShiftView(const Vector3& delta) {mPivot += delta;}
    /// Turns the camera, and where it looks, about a vertical line through centre
    void TurnViewAbout(const Vector3& centre, float degrees);
    /// The way the aeroplane's nose points, in degrees left of x, so that Front, Left and so on are the aeroplane's
    void SetHeading(float degrees) {mHeading = degrees;}
    /// The way the air blows past the aeroplane to show the smoke: from straight ahead of the nose
    void SetAirflowDirection(const Vector3& direction) {mAirflowDirection = direction;}
    /// Stops the camera going below the ground, which matters when there's scenery to hide things
    void SetKeepAboveGround(bool keep) {mKeepAboveGround = keep;}

    /// Shows the square that a thumbnail is taken from
    void SetThumbnailFrame(bool show) {mShowThumbnailFrame = show;}
    /// The picture of the view, and where the thumbnail's square is in it, for showing it elsewhere
    ImTextureID GetViewTexture() const;
    bool GetThumbnailFrameUVs(ImVec2& uv0, ImVec2& uv1) const;
    /// Draws what's in the square as a picture size pixels across, as rows of RGB from the top. Returns false if
    /// the view hasn't been drawn yet.
    bool CaptureThumbnail(int size, std::vector<unsigned char>& rgb);

    /// Reads one line of the saved settings, returning false if it isn't one of the view's
    bool ReadSetting(const char* line);
    /// Puts the view's options (what's shown, and local or world axes) back to their defaults
    void ResetSettings();
    void WriteSettings(ImGuiTextBuffer& buffer) const;

private:
    enum Tool {TOOL_SELECT, TOOL_MOVE, TOOL_ROTATE, TOOL_SCALE, NUM_TOOLS};

    void DrawToolbar(float airflowSpeed, const Vector3& aeroplaneCentre, float aeroplaneSize, bool selected,
                     const GizmoTarget& gizmo, bool& rebuild);
    void Render(int width, int height);
    /// Draws the view into a frame buffer of this size
    void RenderInto(FrameBufferObject& frameBuffer, int renderWidth, int renderHeight, float lineWidth);
    /// The side of the thumbnail's square, in the pixels the view is shown at
    float GetThumbnailFrameSize() const;
    void Navigate(bool imageHovered, float aeroplaneSize);
    void DrawGizmo(GizmoTarget& gizmo, const ImVec2& imageMin, int width, int height);
    /// The ray from the camera through a point in the picture, from -1 to 1 across and up
    void GetRay(float x, float y, Vector3& start, Vector3& direction) const;

    Vector3 GetDirection() const;
    Vector3 GetCameraPosition() const {return mPivot - GetDirection() * mDistance;}
    /// Moves the camera without changing where it looks
    void MoveCamera(const Vector3& delta) {mPivot += delta;}
    /// Turns the camera about its own position
    void TurnCamera(float yawDelta, float pitchDelta);
    /// Looks down more, or failing that raises the camera, so it's above the ground
    void KeepAboveGround();

    EditorHost& mHost;
    KeyBindings& mKeys;
    std::unique_ptr<FrameBufferObject> mFrameBuffer;
    int   mWidth;
    int   mHeight;
    int   mRenderWidth = 0;   ///< The size it's drawn at, which can be bigger than it's shown

    /// The default view looks from the front right and a little above, so the nose points down and to the right
    static constexpr float DEFAULT_VIEW_YAW = 125.0f;
    static constexpr float DEFAULT_VIEW_PITCH = 35.0f;
    static constexpr float DEFAULT_VIEW_DISTANCE = 1.05f;   ///< As a multiple of the aeroplane's size

    struct ViewInfo
    {
        const char*         mName;
        KeyBindings::Action mAction;
        float               mYaw;
        float               mPitch;
    };
    static const ViewInfo VIEWS[NUM_VIEWS];

    /// The camera looks at the pivot, from mDistance away. Orbiting and zooming are about the pivot.
    Vector3 mPivot;
    float mYaw;      ///< Degrees, 0 looking forwards along x
    float mPitch;    ///< Degrees, positive looking down
    float mDistance;
    bool  mNavigating;  ///< A mouse button went down over the picture and is still held
    double mMoveSpeedShownUntil; ///< The movement speed is shown over the picture until this time

    bool mShowModel;
    bool mShowParts;
    bool mShowCoM;
    bool mShowSmoke;
    bool mShowShadow;
    bool mShowInertiaBox = false;
    Transform mInertiaBoxTM;
    Vector3 mInertiaBoxHalfSize = Vector3(0, 0, 0);
    bool mSmoothEdges = true;
    bool mKeepAboveGround = false;
    bool mShowThumbnailFrame = false;
    static constexpr float THUMBNAIL_FRAME_FRACTION = 0.85f; ///< Of the view's width or height, whichever is less
    float mHeading = 0.0f;
    Vector3 mAirflowDirection = Vector3(-1, 0, 0);
    Tool mTool;
    bool mLocalAxes;
    std::vector<std::string> mModelNames;
    int  mShowingModel = 0;
    int  mChosenModel = -1;
    bool mUsingGizmo;
};

#endif
