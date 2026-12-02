#ifndef EDITORVIEW_H
#define EDITORVIEW_H

#include "Framework.h"
#include "Parts.h"

#include <memory>

class EditorHost;
class FrameBufferObject;

//======================================================================================================================
/// A part the view can move with a manipulator. The app fills it in, and the view says what happened to it.
struct GizmoTarget
{
    bool      mEnabled = false;  ///< Whether the selected part can be moved
    Transform mTM;               ///< Where the manipulator is, in world space. Updated while dragging.
    bool      mStarted = false;  ///< Set when a drag starts
    bool      mChanged = false;  ///< Set when mTM has been moved
    bool      mEnded = false;    ///< Set when a drag finishes
};
struct ImGuiTextBuffer;

//======================================================================================================================
/// The 3D view of the aeroplane, drawn by PicaSim's own renderer into a texture that's shown in a panel. The
/// camera orbits the aeroplane.
class EditorView
{
public:
    explicit EditorView(EditorHost& host);
    ~EditorView();

    /// Draws the view's panel contents: the toggles and the picture. airflowSpeed is the speed of the air blowing
    /// past the aeroplane when smoke is shown. The selected element's parts are outlined, and clickedElement is
    /// set to the element clicked on (-1 for empty space), or left alone if there was no click. Returns true if
    /// the aeroplane needs building again, which is how its smoke is removed.
    bool Draw(const Vector3& focus, float aeroplaneSize, float airflowSpeed, const std::vector<PartBox>& parts,
              int selectedElement, int& clickedElement, GizmoTarget& gizmo);

    /// Reads one line of the saved settings, returning false if it isn't one of the view's
    bool ReadSetting(const char* line);
    void WriteSettings(ImGuiTextBuffer& buffer) const;

    /// Points the camera at the aeroplane from the front left, at a distance that shows all of it
    void ResetCamera(float aeroplaneSize);

private:
    void Render(int width, int height);
    void HandleMouse(float aeroplaneSize);
    void DrawGizmo(GizmoTarget& gizmo, const ImVec2& imageMin, int width, int height);
    /// The ray from the camera through a point in the picture, from -1 to 1 across and up
    void GetRay(float x, float y, Vector3& start, Vector3& direction) const;

    EditorHost& mHost;
    std::unique_ptr<FrameBufferObject> mFrameBuffer;
    int   mWidth;
    int   mHeight;

    Vector3 mFocus;
    float mYaw;      ///< Degrees, 0 looking forwards along x
    float mPitch;    ///< Degrees, positive looking down
    float mDistance;

    bool mShowModel;
    bool mShowParts;
    bool mShowCoM;
    bool mShowSmoke;
    bool mShowShadow;
    enum Tool {TOOL_SELECT, TOOL_MOVE};
    Tool mTool;
    bool mUsingGizmo;
};

#endif
