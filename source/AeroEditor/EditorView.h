#ifndef EDITORVIEW_H
#define EDITORVIEW_H

#include "Framework.h"

#include <memory>

class EditorHost;
class FrameBufferObject;

//======================================================================================================================
/// The 3D view of the aeroplane, drawn by PicaSim's own renderer into a texture that's shown in a panel. The
/// camera orbits the aeroplane.
class EditorView
{
public:
    explicit EditorView(EditorHost& host);
    ~EditorView();

    /// Draws the view's panel contents: the toggles and the picture. airflowSpeed is the speed of the air blowing
    /// past the aeroplane when smoke is shown. Returns true if the aeroplane needs building again, which is how
    /// its smoke is removed.
    bool Draw(const Vector3& focus, float aeroplaneSize, float airflowSpeed);

    /// Points the camera at the aeroplane from the front left, at a distance that shows all of it
    void ResetCamera(float aeroplaneSize);

private:
    void Render(int width, int height);
    void HandleMouse(float aeroplaneSize);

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
};

#endif
