#include "EditorView.h"
#include "EditorHost.h"

#include "FrameBufferObject.h"

#include "imgui.h"
#include "ImGuizmo.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

//======================================================================================================================
EditorView::EditorView(EditorHost& host)
    : mHost(host), mWidth(0), mHeight(0), mFocus(0, 0, 0), mYaw(-150.0f), mPitch(20.0f), mDistance(5.0f),
      mShowModel(true), mShowParts(false), mShowCoM(true), mShowSmoke(false), mShowShadow(true), mTool(TOOL_MOVE), mUsingGizmo(false)
{
}

//======================================================================================================================
EditorView::~EditorView()
{
}

//======================================================================================================================
bool EditorView::ReadSetting(const char* line)
{
    int value;
    if (sscanf(line, "ShowModel=%d", &value) == 1)
        mShowModel = value != 0;
    else if (sscanf(line, "ShowParts=%d", &value) == 1)
        mShowParts = value != 0;
    else if (sscanf(line, "ShowCentreOfMass=%d", &value) == 1)
        mShowCoM = value != 0;
    else if (sscanf(line, "ShowShadow=%d", &value) == 1)
        mShowShadow = value != 0;
    else
        return false;
    return true;
}

//======================================================================================================================
void EditorView::WriteSettings(ImGuiTextBuffer& buffer) const
{
    buffer.appendf("ShowModel=%d\n", mShowModel ? 1 : 0);
    buffer.appendf("ShowParts=%d\n", mShowParts ? 1 : 0);
    buffer.appendf("ShowCentreOfMass=%d\n", mShowCoM ? 1 : 0);
    buffer.appendf("ShowShadow=%d\n", mShowShadow ? 1 : 0);
}

//======================================================================================================================
void EditorView::ResetCamera(float aeroplaneSize)
{
    mYaw = -150.0f;
    mPitch = 20.0f;
    mDistance = std::max(aeroplaneSize, 0.2f) * 1.6f;
}

//======================================================================================================================
bool EditorView::Draw(const Vector3& focus, float aeroplaneSize, float airflowSpeed, const std::vector<PartBox>& parts,
                      int selectedElement, int& clickedElement, GizmoTarget& gizmo)
{
    mFocus = focus;
    bool rebuild = false;

    int tool = (int) mTool;
    ImGui::RadioButton("Select", &tool, TOOL_SELECT);
    ImGui::SetItemTooltip("Click on a part to select it (S)");
    ImGui::SameLine();
    ImGui::RadioButton("Move", &tool, TOOL_MOVE);
    ImGui::SetItemTooltip("Drag the arrows to move the selected part. Hold Ctrl to move in 5 mm steps (M)");
    if (!ImGui::GetIO().WantTextInput)
    {
        if (ImGui::IsKeyPressed(ImGuiKey_S, false) && !ImGui::GetIO().KeyCtrl)
            tool = TOOL_SELECT;
        if (ImGui::IsKeyPressed(ImGuiKey_M, false))
            tool = TOOL_MOVE;
    }
    mTool = (Tool) tool;
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    ImGui::Checkbox("Model", &mShowModel);
    ImGui::SameLine();
    ImGui::Checkbox("Physics parts", &mShowParts);
    ImGui::SameLine();
    ImGui::Checkbox("Centre of mass", &mShowCoM);
    ImGui::SameLine();
    ImGui::Checkbox("Shadow", &mShowShadow);
    ImGui::SameLine();
    if (ImGui::Checkbox("Smoke", &mShowSmoke))
        rebuild = true;
    ImGui::SetItemTooltip("Shows the aeroplane's smoke, with the air blowing past at %.0f m/s", airflowSpeed);
    ImGui::SameLine();
    if (ImGui::Button("Reset view"))
        ResetCamera(aeroplaneSize);

    if (selectedElement >= 0)
        DrawPartOutlines(parts, selectedElement, Vector3(1.0f, 0.8f, 0.0f));

    ImVec2 size = ImGui::GetContentRegionAvail();
    int width = std::max((int) size.x, 16);
    int height = std::max((int) size.y, 16);
    Render(width, height);

    // The texture is upside down compared with ImGui's convention
    ImGui::Image((ImTextureID) (intptr_t) mFrameBuffer->GetTextureHandle(), ImVec2((float) width, (float) height),
        ImVec2(0, 1), ImVec2(1, 0));
    ImVec2 imageMin = ImGui::GetItemRectMin();
    bool imageHovered = ImGui::IsItemHovered();
    bool overGizmo = mUsingGizmo || ImGuizmo::IsOver();
    if (!overGizmo)
        HandleMouse(aeroplaneSize);

    // A click without dragging selects what's under the mouse
    ImGuiIO& io = ImGui::GetIO();
    if (!overGizmo && imageHovered && ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
        io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < 16.0f)
    {
        float x = 2.0f * (io.MousePos.x - imageMin.x) / width - 1.0f;
        float y = 1.0f - 2.0f * (io.MousePos.y - imageMin.y) / height;
        Vector3 start, direction;
        GetRay(x, y, start, direction);
        clickedElement = PickPart(parts, start, direction);
    }

    DrawGizmo(gizmo, imageMin, width, height);

    // Air blows past the aeroplane, from the front, while there's smoke, so the smoke streams back
    EnvironmentSettings& es = mHost.GetSettings().mEnvironmentSettings;
    es.mWindBearing = 0.0f;
    es.mWindSpeed = mShowSmoke ? airflowSpeed : 0.0f;
    return rebuild;
}

//======================================================================================================================
void EditorView::DrawGizmo(GizmoTarget& gizmo, const ImVec2& imageMin, int width, int height)
{
    bool wasUsing = mUsingGizmo;
    if (mTool != TOOL_MOVE || !gizmo.mEnabled)
    {
        if (wasUsing)
            gizmo.mEnded = true;
        mUsingGizmo = false;
        return;
    }

    // The camera's view and projection, as column-major matrices
    const Camera* camera = mHost.GetViewport()->GetCamera();
    Vector3 eye = camera->GetPosition();
    Vector3 f = (camera->GetTargetPosition() - eye).GetNormalised();
    Vector3 s = f.Cross(camera->GetUpdirection()).GetNormalised();
    Vector3 u = s.Cross(f);
    float view[16] = {
        s.x, u.x, -f.x, 0.0f,
        s.y, u.y, -f.y, 0.0f,
        s.z, u.z, -f.z, 0.0f,
        -s.Dot(eye), -u.Dot(eye), f.Dot(eye), 1.0f};
    float n = camera->GetNearClipPlaneDistance();
    float fa = camera->GetFarClipPlaneDistance();
    float w = camera->GetNearClipPlaneWidth();
    float h = camera->GetNearClipPlaneHeight();
    float projection[16] = {
        2.0f * n / w, 0.0f, 0.0f, 0.0f,
        0.0f, 2.0f * n / h, 0.0f, 0.0f,
        0.0f, 0.0f, -(fa + n) / (fa - n), -1.0f,
        0.0f, 0.0f, -2.0f * fa * n / (fa - n), 0.0f};

    const Transform& tm = gizmo.mTM;
    float model[16] = {
        tm.RowX().x, tm.RowX().y, tm.RowX().z, 0.0f,
        tm.RowY().x, tm.RowY().y, tm.RowY().z, 0.0f,
        tm.RowZ().x, tm.RowZ().y, tm.RowZ().z, 0.0f,
        tm.t.x, tm.t.y, tm.t.z, 1.0f};

    ImGuizmo::SetOrthographic(false);
    ImGuizmo::SetDrawlist();
    ImGuizmo::SetRect(imageMin.x, imageMin.y, (float) width, (float) height);
    float snap[3] = {0.005f, 0.005f, 0.005f};
    bool snapping = ImGui::GetIO().KeyCtrl;
    if (ImGuizmo::Manipulate(view, projection, ImGuizmo::TRANSLATE, ImGuizmo::LOCAL, model, nullptr,
        snapping ? snap : nullptr))
    {
        gizmo.mTM.t = Vector3(model[12], model[13], model[14]);
        gizmo.mChanged = true;
    }
    mUsingGizmo = ImGuizmo::IsUsing();
    if (mUsingGizmo && !wasUsing)
        gizmo.mStarted = true;
    if (!mUsingGizmo && wasUsing)
        gizmo.mEnded = true;
}

//======================================================================================================================
void EditorView::GetRay(float x, float y, Vector3& start, Vector3& direction) const
{
    const Camera* camera = mHost.GetViewport()->GetCamera();
    Vector3 forward = (camera->GetTargetPosition() - camera->GetPosition()).GetNormalised();
    Vector3 right = forward.Cross(camera->GetUpdirection()).GetNormalised();
    Vector3 up = right.Cross(forward);
    // The size of the near clip plane gives the camera's actual field of view
    float nearDistance = camera->GetNearClipPlaneDistance();
    float tanX = 0.5f * camera->GetNearClipPlaneWidth() / nearDistance;
    float tanY = 0.5f * camera->GetNearClipPlaneHeight() / nearDistance;
    start = camera->GetPosition();
    direction = (forward + right * (x * tanX) + up * (y * tanY)).GetNormalised();
}

//======================================================================================================================
void EditorView::HandleMouse(float aeroplaneSize)
{
    if (!ImGui::IsItemHovered() && !ImGui::IsItemActive())
        return;
    ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
    {
        mYaw -= io.MouseDelta.x * 0.4f;
        mPitch = ClampToRange(mPitch + io.MouseDelta.y * 0.4f, -89.0f, 89.0f);
    }
    if (ImGui::IsItemHovered() && io.MouseWheel != 0.0f)
    {
        float minDistance = std::max(aeroplaneSize, 0.2f) * 0.2f;
        mDistance = ClampToRange(mDistance * powf(0.88f, io.MouseWheel), minDistance, 500.0f);
    }
}

//======================================================================================================================
void EditorView::Render(int width, int height)
{
    if (!mFrameBuffer || width != mWidth || height != mHeight)
    {
        mFrameBuffer = std::make_unique<FrameBufferObject>(width, height, GL_RGBA, GL_UNSIGNED_BYTE);
        mWidth = width;
        mHeight = height;
    }

    Options& options = mHost.GetSettings().mOptions;
    if (mShowModel && mShowParts)
        options.mRenderPreference = Options::RENDER_PREFER_BOTH;
    else if (mShowParts)
        options.mRenderPreference = Options::RENDER_PREFER_COMPONENTS;
    else
        options.mRenderPreference = Options::RENDER_PREFER_3DS;
    options.mDrawAeroplaneCoM = mShowCoM ? Options::COM_CROSS : Options::COM_NONE;
    options.mEnableSmoke = mShowSmoke;
    options.mControlledPlaneShadows = mShowShadow ? Options::PROJECTED : Options::NONE;
    options.mOtherShadows = Options::NONE;

    // The renderer draws to the "screen", which is this texture
    FrameworkSettings& fs = options.mFrameworkSettings;
    fs.mScreenWidth = width;
    fs.mScreenHeight = height;

    float yaw = DegreesToRadians(mYaw);
    float pitch = DegreesToRadians(mPitch);
    Vector3 direction(cosf(pitch) * cosf(yaw), cosf(pitch) * sinf(yaw), -sinf(pitch));
    Camera* camera = mHost.GetViewport()->GetCamera();
    camera->SetPosition(mFocus - direction * mDistance);
    camera->SetTargetPosition(mFocus);
    camera->SetUpDirection(Vector3(0, 0, 1));
    camera->SetVerticalFOV(DegreesToRadians(40.0f));

    mFrameBuffer->Bind();
    glViewport(0, 0, width, height);
    RenderManager::GetInstance().RenderWithoutSwap();
    // Some of the drawing (such as shadows) leaves the alpha below 1, which would let the panel show through when
    // the picture is drawn, so make it opaque
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    mFrameBuffer->Release();
}
