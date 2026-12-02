#include "EditorView.h"
#include "EditorHost.h"
#include "KeyBindings.h"

#include "FrameBufferObject.h"

#include "imgui.h"
#include "ImGuizmo.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>

//======================================================================================================================
EditorView::EditorView(EditorHost& host, KeyBindings& keys)
    : mHost(host), mKeys(keys), mWidth(0), mHeight(0), mPivot(0, 0, 0), mYaw(-150.0f), mPitch(20.0f),
      mDistance(5.0f), mNavigating(false), mMoveSpeedShownUntil(0.0), mShowModel(true), mShowParts(false), mShowCoM(true), mShowSmoke(false),
      mShowShadow(true), mTool(TOOL_MOVE), mLocalAxes(true), mUsingGizmo(false)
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
    else if (sscanf(line, "LocalAxes=%d", &value) == 1)
        mLocalAxes = value != 0;
    else
        return false;
    return true;
}

//======================================================================================================================
void EditorView::ResetSettings()
{
    mShowModel = true;
    mShowParts = false;
    mShowCoM = true;
    mShowShadow = true;
    mLocalAxes = true;
}

//======================================================================================================================
void EditorView::WriteSettings(ImGuiTextBuffer& buffer) const
{
    buffer.appendf("ShowModel=%d\n", mShowModel ? 1 : 0);
    buffer.appendf("ShowParts=%d\n", mShowParts ? 1 : 0);
    buffer.appendf("ShowCentreOfMass=%d\n", mShowCoM ? 1 : 0);
    buffer.appendf("ShowShadow=%d\n", mShowShadow ? 1 : 0);
    buffer.appendf("LocalAxes=%d\n", mLocalAxes ? 1 : 0);
}

//======================================================================================================================
Vector3 EditorView::GetDirection() const
{
    float yaw = DegreesToRadians(mYaw);
    float pitch = DegreesToRadians(mPitch);
    return Vector3(cosf(pitch) * cosf(yaw), cosf(pitch) * sinf(yaw), -sinf(pitch));
}

//======================================================================================================================
void EditorView::TurnCamera(float yawDelta, float pitchDelta)
{
    Vector3 position = GetCameraPosition();
    mYaw += yawDelta;
    mPitch = ClampToRange(mPitch + pitchDelta, -89.0f, 89.0f);
    mPivot = position + GetDirection() * mDistance;
}

//======================================================================================================================
void EditorView::Focus(const Vector3& centre, float size, bool resetDirection)
{
    if (resetDirection)
    {
        mYaw = -150.0f;
        mPitch = 20.0f;
    }
    mPivot = centre;
    mDistance = std::max(size, 0.05f) * 1.6f;
}

//======================================================================================================================
void EditorView::DrawToolbar(float airflowSpeed, const Vector3& aeroplaneCentre, float aeroplaneSize, bool& rebuild)
{
    // Put the next widget on the same line if it fits, or start a new line
    auto sameLineIfFits = [](const char* label, bool hasBox)
    {
        const ImGuiStyle& style = ImGui::GetStyle();
        float width = ImGui::CalcTextSize(label, nullptr, true).x + style.FramePadding.x * 2.0f +
            (hasBox ? ImGui::GetFrameHeight() + style.ItemInnerSpacing.x : 0.0f);
        float end = ImGui::GetItemRectMax().x + style.ItemSpacing.x + width;
        if (end <= ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x)
            ImGui::SameLine();
    };
    char tooltip[256];
    int tool = (int) mTool;
    ImGui::RadioButton("Select", &tool, TOOL_SELECT);
    snprintf(tooltip, sizeof(tooltip), "Click on a part to select it (%s)", mKeys.GetKeysText(KeyBindings::TOOL_SELECT));
    ImGui::SetItemTooltip("%s", tooltip);
    sameLineIfFits("Move", true);
    ImGui::RadioButton("Move", &tool, TOOL_MOVE);
    snprintf(tooltip, sizeof(tooltip), "Drag the arrows to move the selected part. Hold Ctrl for 5 mm steps (%s)",
        mKeys.GetKeysText(KeyBindings::TOOL_MOVE));
    ImGui::SetItemTooltip("%s", tooltip);
    sameLineIfFits("Rotate", true);
    ImGui::RadioButton("Rotate", &tool, TOOL_ROTATE);
    snprintf(tooltip, sizeof(tooltip), "Drag the rings to rotate the selected part. Hold Ctrl for 1 degree steps (%s)",
        mKeys.GetKeysText(KeyBindings::TOOL_ROTATE));
    ImGui::SetItemTooltip("%s", tooltip);

    // Tool keys, unless the right button is held for moving the camera
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Right) && !mUsingGizmo)
    {
        if (mKeys.Pressed(KeyBindings::TOOL_SELECT))
            tool = TOOL_SELECT;
        if (mKeys.Pressed(KeyBindings::TOOL_MOVE))
            tool = TOOL_MOVE;
        if (mKeys.Pressed(KeyBindings::TOOL_ROTATE))
            tool = TOOL_ROTATE;
        if (mKeys.Pressed(KeyBindings::CYCLE_TOOL))
            tool = (tool + 1) % NUM_TOOLS;
        if (mKeys.Pressed(KeyBindings::TOGGLE_SPACE))
            mLocalAxes = !mLocalAxes;
    }
    mTool = (Tool) tool;

    sameLineIfFits("World", false);
    if (ImGui::Button(mLocalAxes ? "Local" : "World"))
        mLocalAxes = !mLocalAxes;
    snprintf(tooltip, sizeof(tooltip), "Whether the manipulator follows the part's own axes or the aeroplane's (%s)",
        mKeys.GetKeysText(KeyBindings::TOGGLE_SPACE));
    ImGui::SetItemTooltip("%s", tooltip);
    sameLineIfFits("Model", true);
    ImGui::Checkbox("Model", &mShowModel);
    if (mModelNames.size() > 1)
    {
        // A choice of the aeroplane's models (its colour schemes)
        ImGui::SameLine();
        int showing = std::min(std::max(mShowingModel, 0), (int) mModelNames.size() - 1);
        float width = 0.0f;
        for (const std::string& name : mModelNames)
            width = std::max(width, ImGui::CalcTextSize(name.c_str()).x);
        ImGui::SetNextItemWidth(width + ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.x * 2.0f);
        if (ImGui::BeginCombo("##model", mModelNames[showing].c_str()))
        {
            for (int i = 0 ; i != (int) mModelNames.size() ; ++i)
            {
                if (ImGui::Selectable(mModelNames[i].c_str(), i == showing) && i != showing)
                {
                    mChosenModel = i;
                    rebuild = true;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("Which of the aeroplane's models to show, like the colour scheme in PicaSim. This "
            "doesn't change the files.");
    }
    sameLineIfFits("Physics parts", true);
    ImGui::Checkbox("Physics parts", &mShowParts);
    sameLineIfFits("Centre of mass", true);
    ImGui::Checkbox("Centre of mass", &mShowCoM);
    sameLineIfFits("Shadow", true);
    ImGui::Checkbox("Shadow", &mShowShadow);
    sameLineIfFits("Smoke", true);
    if (ImGui::Checkbox("Smoke", &mShowSmoke))
        rebuild = true;
    ImGui::SetItemTooltip("Shows the aeroplane's smoke, with the air blowing past at %.0f m/s", airflowSpeed);
    sameLineIfFits("Reset view", false);
    if (ImGui::Button("Reset view"))
        Focus(aeroplaneCentre, aeroplaneSize, true);
}

//======================================================================================================================
bool EditorView::Draw(const Vector3& aeroplaneCentre, float aeroplaneSize, float airflowSpeed,
                      const std::vector<PartBox>& parts, int selectedElement, int& clickedElement, GizmoTarget& gizmo)
{
    bool rebuild = false;
    DrawToolbar(airflowSpeed, aeroplaneCentre, aeroplaneSize, rebuild);

    // Focus on the selected parts, or the whole aeroplane
    if (mKeys.Pressed(KeyBindings::FOCUS))
    {
        Vector3 minimum(FLT_MAX, FLT_MAX, FLT_MAX), maximum(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        bool any = false;
        for (const PartBox& part : parts)
        {
            if (part.mElement != selectedElement)
                continue;
            for (int i = 0 ; i != 8 ; ++i)
            {
                Vector3 corner = part.mTM.TransformVec(Vector3((i & 1) ? part.mHalfSize.x : -part.mHalfSize.x,
                    (i & 2) ? part.mHalfSize.y : -part.mHalfSize.y, (i & 4) ? part.mHalfSize.z : -part.mHalfSize.z));
                minimum = Vector3(std::min(minimum.x, corner.x), std::min(minimum.y, corner.y),
                    std::min(minimum.z, corner.z));
                maximum = Vector3(std::max(maximum.x, corner.x), std::max(maximum.y, corner.y),
                    std::max(maximum.z, corner.z));
                any = true;
            }
        }
        if (!any && gizmo.mCanMove && selectedElement >= 0)
            Focus(gizmo.mTM.GetTrans(), aeroplaneSize * 0.2f, false);
        else if (any)
            Focus((minimum + maximum) * 0.5f, (maximum - minimum).GetLength(), false);
        else
            Focus(aeroplaneCentre, aeroplaneSize, false);
    }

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

    bool overGizmo = mUsingGizmo || (ImGuizmo::IsOver() && !ImGui::GetIO().KeyAlt);
    if (!overGizmo)
        Navigate(imageHovered, aeroplaneSize);

    // A left click without dragging selects what's under the mouse
    ImGuiIO& io = ImGui::GetIO();
    if (!overGizmo && imageHovered && !io.KeyAlt && ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
        !ImGui::IsMouseDown(ImGuiMouseButton_Right) && io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < 16.0f)
    {
        float x = 2.0f * (io.MousePos.x - imageMin.x) / width - 1.0f;
        float y = 1.0f - 2.0f * (io.MousePos.y - imageMin.y) / height;
        Vector3 start, direction;
        GetRay(x, y, start, direction);
        clickedElement = PickPart(parts, start, direction);
    }

    DrawGizmo(gizmo, imageMin, width, height);

    // Show the movement speed for a moment after it changes
    if (ImGui::GetTime() < mMoveSpeedShownUntil)
    {
        char text[64];
        snprintf(text, sizeof(text), "Movement speed x%.2g", mKeys.GetMoveSpeed());
        ImVec2 textSize = ImGui::CalcTextSize(text);
        ImVec2 pos(imageMin.x + (width - textSize.x) * 0.5f, imageMin.y + 12.0f);
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        drawList->AddRectFilled(ImVec2(pos.x - 8.0f, pos.y - 4.0f), ImVec2(pos.x + textSize.x + 8.0f,
            pos.y + textSize.y + 4.0f), IM_COL32(0, 0, 0, 160), 4.0f);
        drawList->AddText(pos, IM_COL32(255, 255, 255, 255), text);
    }

    // Air blows past the aeroplane, from the front, while there's smoke, so the smoke streams back
    EnvironmentSettings& es = mHost.GetSettings().mEnvironmentSettings;
    es.mWindBearing = 0.0f;
    es.mWindSpeed = mShowSmoke ? airflowSpeed : 0.0f;
    return rebuild;
}

//======================================================================================================================
void EditorView::Navigate(bool imageHovered, float aeroplaneSize)
{
    ImGuiIO& io = ImGui::GetIO();
    bool left = ImGui::IsMouseDown(ImGuiMouseButton_Left);
    bool right = ImGui::IsMouseDown(ImGuiMouseButton_Right);
    bool middle = ImGui::IsMouseDown(ImGuiMouseButton_Middle);

    // Only navigate with presses that start over the picture
    if (imageHovered && (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right) ||
        ImGui::IsMouseClicked(ImGuiMouseButton_Middle)))
        mNavigating = true;
    if (!left && !right && !middle)
        mNavigating = false;

    const float turnRate = mKeys.GetTurnRate(); // degrees per pixel
    const float scale = std::max(aeroplaneSize, 0.2f);
    Vector3 direction = GetDirection();
    Vector3 rightDir = direction.Cross(Vector3(0, 0, 1)).GetNormalised();
    Vector3 upDir = rightDir.Cross(direction);
    // Panning moves the point under the mouse with it
    float panPerPixel = 2.0f * mDistance * tanf(DegreesToRadians(20.0f)) / std::max(mHeight, 1);
    float dx = io.MouseDelta.x;
    float dy = io.MouseDelta.y;

    if (mNavigating && (dx != 0.0f || dy != 0.0f))
    {
        bool dragging = ImGui::IsMouseDragging(ImGuiMouseButton_Left, 2.0f) ||
            ImGui::IsMouseDragging(ImGuiMouseButton_Right, 2.0f) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 2.0f);
        if (!dragging)
        {
        }
        else if (io.KeyAlt && left && !right)
        {
            // Orbit about the pivot
            mYaw -= dx * turnRate;
            mPitch = ClampToRange(mPitch + dy * turnRate, -89.0f, 89.0f);
        }
        else if (io.KeyAlt && right)
        {
            // Dolly towards the pivot
            mDistance = ClampToRange(mDistance * expf(dy * 0.01f), scale * 0.02f, 2000.0f);
        }
        else if (middle || (left && right))
        {
            // Pan
            MoveCamera(rightDir * (-dx * panPerPixel) + upDir * (dy * panPerPixel));
        }
        else if (right)
        {
            // Look around
            TurnCamera(-dx * turnRate, dy * turnRate);
        }
        else if (left)
        {
            if (mKeys.GetLeftDragOrbits())
            {
                mYaw -= dx * turnRate;
                mPitch = ClampToRange(mPitch + dy * turnRate, -89.0f, 89.0f);
            }
            else
            {
                // As in Unreal: forwards and backwards over the ground, and turn
                Vector3 flat = Vector3(direction.x, direction.y, 0.0f);
                if (flat.GetLengthSquared() > 1e-6f)
                    flat.Normalise();
                MoveCamera(flat * (-dy * panPerPixel * 2.0f));
                TurnCamera(-dx * turnRate, 0.0f);
            }
        }
    }

    // Zoom with the wheel
    if (imageHovered && io.MouseWheel != 0.0f && !right)
        mDistance = ClampToRange(mDistance * powf(0.85f, io.MouseWheel), scale * 0.02f, 2000.0f);

    // Move with the keys while the right button is held, and change the speed with the wheel, as in Unreal
    if (mNavigating && right)
    {
        if (io.MouseWheel != 0.0f)
        {
            mKeys.SetMoveSpeed(mKeys.GetMoveSpeed() * powf(1.25f, io.MouseWheel));
            mMoveSpeedShownUntil = ImGui::GetTime() + 1.5;
        }
        float speed = scale * 1.5f * mKeys.GetMoveSpeed() * io.DeltaTime * (io.KeyShift ? 3.0f : 1.0f);
        Vector3 move(0, 0, 0);
        if (mKeys.Down(KeyBindings::FLY_FORWARD))
            move += direction;
        if (mKeys.Down(KeyBindings::FLY_BACK))
            move -= direction;
        if (mKeys.Down(KeyBindings::FLY_RIGHT))
            move += rightDir;
        if (mKeys.Down(KeyBindings::FLY_LEFT))
            move -= rightDir;
        if (mKeys.Down(KeyBindings::FLY_UP))
            move += Vector3(0, 0, 1);
        if (mKeys.Down(KeyBindings::FLY_DOWN))
            move -= Vector3(0, 0, 1);
        MoveCamera(move * speed);
    }
}

//======================================================================================================================
void EditorView::DrawGizmo(GizmoTarget& gizmo, const ImVec2& imageMin, int width, int height)
{
    bool wasUsing = mUsingGizmo;
    bool active = (mTool == TOOL_MOVE && gizmo.mCanMove) || (mTool == TOOL_ROTATE && gizmo.mCanRotate);
    if (!active)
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
    bool snapping = ImGui::GetIO().KeyCtrl;
    float moveSnap[3] = {0.005f, 0.005f, 0.005f};
    float rotateSnap[3] = {1.0f, 1.0f, 1.0f};
    ImGuizmo::OPERATION operation = mTool == TOOL_MOVE ? ImGuizmo::TRANSLATE : ImGuizmo::ROTATE;
    if (ImGuizmo::Manipulate(view, projection, operation, mLocalAxes ? ImGuizmo::LOCAL : ImGuizmo::WORLD, model,
        nullptr, snapping ? (mTool == TOOL_MOVE ? moveSnap : rotateSnap) : nullptr))
    {
        Vector3 x(model[0], model[1], model[2]);
        Vector3 y(model[4], model[5], model[6]);
        Vector3 z(model[8], model[9], model[10]);
        // Keep the axes exactly at right angles
        x.Normalise();
        z = x.Cross(y).GetNormalised();
        y = z.Cross(x);
        SetRowX(gizmo.mTM, x);
        SetRowY(gizmo.mTM, y);
        SetRowZ(gizmo.mTM, z);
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

    Camera* camera = mHost.GetViewport()->GetCamera();
    camera->SetPosition(GetCameraPosition());
    camera->SetTargetPosition(mPivot);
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
