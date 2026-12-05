#include "EditorView.h"
#include "EditorHost.h"
#include "Environment.h"
#include "KeyBindings.h"
#include "Icons.h"

#include "FrameBufferObject.h"

#include "imgui.h"
#include "ImGuizmo.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{
//======================================================================================================================
/// The inverse of a transform that only rotates and moves
Transform InverseOf(const Transform& tm)
{
    Transform inverse;
    for (int i = 0 ; i != 3 ; ++i)
    {
        for (int j = 0 ; j != 3 ; ++j)
            inverse.m[i][j] = tm.m[j][i];
    }
    inverse.t = -tm.TransposeRotateVec(tm.t);
    return inverse;
}

//======================================================================================================================
/// A button that shows whether it's on, for tools and view options
bool ToggleButton(const char* label, bool on)
{
    if (on)
    {
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Header));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_HeaderHovered));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive));
    }
    bool pressed = ImGui::Button(label);
    if (on)
        ImGui::PopStyleColor(3);
    return pressed;
}
}

//======================================================================================================================
EditorView::EditorView(EditorHost& host, KeyBindings& keys)
    : mHost(host), mKeys(keys), mWidth(0), mHeight(0), mPivot(0, 0, 0), mYaw(DEFAULT_VIEW_YAW), mPitch(DEFAULT_VIEW_PITCH),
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
    else if (sscanf(line, "ShowInertiaBox=%d", &value) == 1)
        mShowInertiaBox = value != 0;
    else if (sscanf(line, "SmoothEdges=%d", &value) == 1)
        mSmoothEdges = value != 0;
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
    mShowInertiaBox = false;
    mSmoothEdges = true;
    mLocalAxes = true;
}

//======================================================================================================================
void EditorView::WriteSettings(ImGuiTextBuffer& buffer) const
{
    buffer.appendf("ShowModel=%d\n", mShowModel ? 1 : 0);
    buffer.appendf("ShowParts=%d\n", mShowParts ? 1 : 0);
    buffer.appendf("ShowCentreOfMass=%d\n", mShowCoM ? 1 : 0);
    buffer.appendf("ShowShadow=%d\n", mShowShadow ? 1 : 0);
    buffer.appendf("ShowInertiaBox=%d\n", mShowInertiaBox ? 1 : 0);
    buffer.appendf("SmoothEdges=%d\n", mSmoothEdges ? 1 : 0);
    buffer.appendf("LocalAxes=%d\n", mLocalAxes ? 1 : 0);
}

//======================================================================================================================
const EditorView::ViewInfo EditorView::VIEWS[NUM_VIEWS] = {
    {"Default view", KeyBindings::VIEW_DEFAULT, DEFAULT_VIEW_YAW, DEFAULT_VIEW_PITCH},
    {"Front", KeyBindings::VIEW_FRONT, 180.0f, 0.0f},
    {"Back", KeyBindings::VIEW_BACK, 0.0f, 0.0f},
    {"Left", KeyBindings::VIEW_LEFT, -90.0f, 0.0f},
    {"Right", KeyBindings::VIEW_RIGHT, 90.0f, 0.0f},
    // From above and below, the nose points to the right, as it does from the right
    {"Top", KeyBindings::VIEW_TOP, 90.0f, 89.0f},
    {"Bottom", KeyBindings::VIEW_BOTTOM, 90.0f, -89.0f},
};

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
void EditorView::KeepAboveGround()
{
    // A little above the ground, so the near edge of the view doesn't cut into it
    const float clearance = 0.3f;
    const Terrain& terrain = Environment::GetTerrain();
    // The ground under the camera changes as it moves, so settle it over a few goes
    for (int i = 0 ; i != 3 ; ++i)
    {
        const Vector3 eye = GetCameraPosition();
        const float lowest = terrain.GetTerrainHeight(eye.x, eye.y, true) + clearance;
        if (eye.z >= lowest - 1e-4f)
            return;
        // The camera is at the pivot's height plus mDistance x sin(pitch), so look down more if that can reach,
        // and otherwise raise the pivot
        const float sinPitch = (lowest - mPivot.z) / std::max(mDistance, 1e-3f);
        if (sinPitch <= sinf(DegreesToRadians(89.0f)))
            mPitch = std::max(mPitch, RadiansToDegrees(asinf(sinPitch)));
        else
            mPivot.z += lowest - eye.z;
    }
}

//======================================================================================================================
void EditorView::Focus(const Vector3& centre, float size, bool resetDirection)
{
    if (resetDirection)
    {
        mYaw = DEFAULT_VIEW_YAW + mHeading;
        mPitch = DEFAULT_VIEW_PITCH;
    }
    mPivot = centre;
    // The default view comes in closer than focusing does, so the aeroplane fills the view
    mDistance = std::max(size, 0.05f) * (resetDirection ? DEFAULT_VIEW_DISTANCE : 1.6f);
}

//======================================================================================================================
void EditorView::LookFrom(ViewDirection direction, const Vector3& aeroplaneCentre, float aeroplaneSize)
{
    if (direction == VIEW_DEFAULT)
    {
        Focus(aeroplaneCentre, aeroplaneSize, true);
        return;
    }
    mYaw = VIEWS[direction].mYaw + mHeading;
    mPitch = VIEWS[direction].mPitch;
}

//======================================================================================================================
void EditorView::TurnViewAbout(const Vector3& centre, float degrees)
{
    const float a = DegreesToRadians(degrees);
    const Vector3 offset = mPivot - centre;
    mPivot = centre + Vector3(offset.x * cosf(a) - offset.y * sinf(a), offset.x * sinf(a) + offset.y * cosf(a),
        offset.z);
    mYaw += degrees;
}

//======================================================================================================================
void EditorView::DrawToolbar(float airflowSpeed, const Vector3& aeroplaneCentre, float aeroplaneSize, bool selected,
                             const GizmoTarget& gizmo, bool& rebuild)
{
    // Put the next widget on the same line if it fits, or start a new line. extraGap leaves a little more space, to
    // separate groups.
    auto sameLineIfFits = [](const char* label, float extraGap = 0.0f)
    {
        const ImGuiStyle& style = ImGui::GetStyle();
        float width = ImGui::CalcTextSize(label, nullptr, true).x + style.FramePadding.x * 2.0f;
        float end = ImGui::GetItemRectMax().x + style.ItemSpacing.x + extraGap + width;
        if (end <= ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x)
            ImGui::SameLine(0.0f, style.ItemSpacing.x + extraGap);
    };
    const float groupGap = ImGui::GetFontSize() * 0.75f;
    char tooltip[256];
    int tool = (int) mTool;

    // The tools, as a group of buttons with the current one lit, and greyed out if the selected part can't use them
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2.0f, ImGui::GetStyle().ItemSpacing.y));
    if (ToggleButton(ICON_SELECT " Select", tool == TOOL_SELECT))
        tool = TOOL_SELECT;
    snprintf(tooltip, sizeof(tooltip), "Click on a part to select it (%s)", mKeys.GetKeysText(KeyBindings::TOOL_SELECT));
    ImGui::SetItemTooltip("%s", tooltip);
    ImGui::SameLine();
    ImGui::BeginDisabled(selected && !gizmo.mCanMove);
    if (ToggleButton(ICON_MOVE " Move", tool == TOOL_MOVE))
        tool = TOOL_MOVE;
    snprintf(tooltip, sizeof(tooltip), "Drag the arrows to move the selected part. Hold Ctrl for 5 mm steps (%s)",
        mKeys.GetKeysText(KeyBindings::TOOL_MOVE));
    ImGui::SetItemTooltip("%s", tooltip);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(selected && !gizmo.mCanRotate);
    if (ToggleButton(ICON_ROTATE " Rotate", tool == TOOL_ROTATE))
        tool = TOOL_ROTATE;
    snprintf(tooltip, sizeof(tooltip), "Drag the rings to rotate the selected part. Hold Ctrl for 1 degree steps (%s)",
        mKeys.GetKeysText(KeyBindings::TOOL_ROTATE));
    ImGui::SetItemTooltip("%s", tooltip);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(selected && !gizmo.mCanScale);
    if (ToggleButton(ICON_SCALE " Scale", tool == TOOL_SCALE))
        tool = TOOL_SCALE;
    snprintf(tooltip, sizeof(tooltip), "Drag the handles to change the size (extents) of the selected wing, fuselage "
        "or shape along its own axes, or the middle to scale it evenly. Hold Ctrl for 5%% steps (%s)",
        mKeys.GetKeysText(KeyBindings::TOOL_SCALE));
    ImGui::SetItemTooltip("%s", tooltip);
    ImGui::EndDisabled();
    ImGui::PopStyleVar();

    // Tool keys, unless the right button is held for moving the camera
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Right) && !mUsingGizmo)
    {
        if (mKeys.Pressed(KeyBindings::TOOL_SELECT))
            tool = TOOL_SELECT;
        if (mKeys.Pressed(KeyBindings::TOOL_MOVE))
            tool = TOOL_MOVE;
        if (mKeys.Pressed(KeyBindings::TOOL_ROTATE))
            tool = TOOL_ROTATE;
        if (mKeys.Pressed(KeyBindings::TOOL_SCALE))
            tool = TOOL_SCALE;
        if (mKeys.Pressed(KeyBindings::CYCLE_TOOL))
            tool = (tool + 1) % NUM_TOOLS;
        if (mKeys.Pressed(KeyBindings::TOGGLE_SPACE) && tool != TOOL_SCALE)
            mLocalAxes = !mLocalAxes;
    }
    mTool = (Tool) tool;

    // Scaling is always along the part's own axes
    sameLineIfFits(ICON_WORLD " World");
    const bool scaling = mTool == TOOL_SCALE;
    ImGui::BeginDisabled(scaling);
    if (ImGui::Button(mLocalAxes || scaling ? ICON_LOCAL " Local" : ICON_WORLD " World"))
        mLocalAxes = !mLocalAxes;
    if (scaling)
        snprintf(tooltip, sizeof(tooltip), "Scaling is always along the part's own axes");
    else
        snprintf(tooltip, sizeof(tooltip), "Whether the manipulator follows the part's own axes or the aeroplane's (%s)",
            mKeys.GetKeysText(KeyBindings::TOGGLE_SPACE));
    ImGui::SetItemTooltip("%s", tooltip);
    ImGui::EndDisabled();
    // What's shown, as buttons that stay lit while they're on
    sameLineIfFits(ICON_MODEL " Model", groupGap);
    if (ToggleButton(ICON_MODEL " Model", mShowModel))
        mShowModel = !mShowModel;
    ImGui::SetItemTooltip("Shows the aeroplane's 3D model");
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
    sameLineIfFits(ICON_PARTS " Physics parts");
    if (ToggleButton(ICON_PARTS " Physics parts", mShowParts))
        mShowParts = !mShowParts;
    ImGui::SetItemTooltip("Shows the parts the physics uses: wings, fuselages, shapes, wheels and engines");
    sameLineIfFits(ICON_CENTRE_OF_MASS " Centre of mass");
    if (ToggleButton(ICON_CENTRE_OF_MASS " Centre of mass", mShowCoM))
        mShowCoM = !mShowCoM;
    ImGui::SetItemTooltip("Marks the centre of mass");
    sameLineIfFits(ICON_MASS_BOX " Inertia box");
    if (ToggleButton(ICON_MASS_BOX " Inertia box", mShowInertiaBox))
        mShowInertiaBox = !mShowInertiaBox;
    ImGui::SetItemTooltip("Shows a solid box with the same mass and moments of inertia as the aeroplane, around its "
        "centre of mass and along its principal axes (the Summary panel's equivalent box)");
    sameLineIfFits(ICON_SHADOW " Shadow");
    if (ToggleButton(ICON_SHADOW " Shadow", mShowShadow))
        mShowShadow = !mShowShadow;
    ImGui::SetItemTooltip("Shows the aeroplane's shadow on the ground");
    sameLineIfFits(ICON_SMOKE " Smoke");
    if (ToggleButton(ICON_SMOKE " Smoke", mShowSmoke))
    {
        mShowSmoke = !mShowSmoke;
        rebuild = true;
    }
    ImGui::SetItemTooltip("Shows the aeroplane's smoke, with the air blowing past at %.0f m/s", airflowSpeed);
    // The default view, with the other directions in a menu beside it
    sameLineIfFits(ICON_DEFAULT_VIEW " Default view", groupGap + ImGui::GetFrameHeight());
    if (ImGui::Button(ICON_DEFAULT_VIEW " Default view"))
        LookFrom(VIEW_DEFAULT, aeroplaneCentre, aeroplaneSize);
    snprintf(tooltip, sizeof(tooltip), "Looks at the whole aeroplane from the front right, a little above (%s)",
        mKeys.GetKeysText(KeyBindings::VIEW_DEFAULT));
    ImGui::SetItemTooltip("%s", tooltip);
    ImGui::SameLine(0.0f, 1.0f);
    if (ImGui::ArrowButton("##views", ImGuiDir_Down))
        ImGui::OpenPopup("Views");
    ImGui::SetItemTooltip("Look from the front, back, sides, top or bottom");
    if (ImGui::BeginPopup("Views"))
    {
        for (int i = 0 ; i != NUM_VIEWS ; ++i)
        {
            if (i == 1)
                ImGui::Separator();
            if (ImGui::MenuItem(VIEWS[i].mName, mKeys.GetKeysText(VIEWS[i].mAction)))
                LookFrom((ViewDirection) i, aeroplaneCentre, aeroplaneSize);
        }
        ImGui::EndPopup();
    }
}

//======================================================================================================================
bool EditorView::Draw(const Vector3& aeroplaneCentre, float aeroplaneSize, float airflowSpeed,
                      const std::vector<PartBox>& parts, int selectedElement, int& clickedElement, GizmoTarget& gizmo)
{
    bool rebuild = false;
    DrawToolbar(airflowSpeed, aeroplaneCentre, aeroplaneSize, selectedElement >= 0, gizmo, rebuild);

    for (int i = 0 ; i != NUM_VIEWS ; ++i)
    {
        if (mKeys.Pressed(VIEWS[i].mAction))
            LookFrom((ViewDirection) i, aeroplaneCentre, aeroplaneSize);
    }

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

    // While making a thumbnail, the view shows just what it will: no outlines, centre of mass or manipulator
    if (selectedElement >= 0 && !mShowThumbnailFrame)
        DrawPartOutlines(parts, selectedElement, Vector3(1.0f, 0.8f, 0.0f));
    if (mShowInertiaBox && mInertiaBoxHalfSize.GetLengthSquared() > 0.0f && !mShowThumbnailFrame)
    {
        PartBox box;
        box.mElement = -1;
        box.mTM = mInertiaBoxTM;
        box.mHalfSize = mInertiaBoxHalfSize;
        DrawPartOutlines(std::vector<PartBox>(1, box), -1, Vector3(0.75f, 0.3f, 0.95f));
    }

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

    if (!mShowThumbnailFrame)
        DrawGizmo(gizmo, imageMin, width, height);

    // The square that a thumbnail is taken from, with the rest dimmed
    if (mShowThumbnailFrame)
    {
        const float side = GetThumbnailFrameSize();
        const ImVec2 min(imageMin.x + 0.5f * (width - side), imageMin.y + 0.5f * (height - side));
        const ImVec2 max(min.x + side, min.y + side);
        const ImVec2 end(imageMin.x + width, imageMin.y + height);
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const ImU32 dim = IM_COL32(0, 0, 0, 110);
        drawList->AddRectFilled(imageMin, ImVec2(end.x, min.y), dim);
        drawList->AddRectFilled(ImVec2(imageMin.x, max.y), end, dim);
        drawList->AddRectFilled(ImVec2(imageMin.x, min.y), ImVec2(min.x, max.y), dim);
        drawList->AddRectFilled(ImVec2(max.x, min.y), ImVec2(end.x, max.y), dim);
        drawList->AddRect(min, max, IM_COL32(255, 255, 255, 220), 0.0f, 0, 2.0f);
    }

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

    // Air blows past the aeroplane, from straight ahead of it, while there's smoke, so the smoke streams back. It's
    // the same everywhere, whatever the scenery, and otherwise the air is still.
    const Vector3 airflow = mAirflowDirection * airflowSpeed;
    Environment::GetInstance().SetUniformWind(mShowSmoke ? &airflow : nullptr);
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
    bool active = (mTool == TOOL_MOVE && gizmo.mCanMove) || (mTool == TOOL_ROTATE && gizmo.mCanRotate) ||
        (mTool == TOOL_SCALE && gizmo.mCanScale);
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

    // Work in the aeroplane's own axes, so World means those however the aeroplane is turned: the part relative to
    // the aeroplane, seen through a view that includes the aeroplane's transform
    const Transform& frame = gizmo.mFrame;
    float frameMatrix[16] = {
        frame.RowX().x, frame.RowX().y, frame.RowX().z, 0.0f,
        frame.RowY().x, frame.RowY().y, frame.RowY().z, 0.0f,
        frame.RowZ().x, frame.RowZ().y, frame.RowZ().z, 0.0f,
        frame.t.x, frame.t.y, frame.t.z, 1.0f};
    float worldView[16];
    memcpy(worldView, view, sizeof(view));
    for (int column = 0 ; column != 4 ; ++column)
    {
        for (int row = 0 ; row != 4 ; ++row)
        {
            float sum = 0.0f;
            for (int k = 0 ; k != 4 ; ++k)
                sum += worldView[k * 4 + row] * frameMatrix[column * 4 + k];
            view[column * 4 + row] = sum;
        }
    }
    const Transform tm = gizmo.mTM * InverseOf(frame);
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
    float scaleSnap[3] = {0.05f, 0.05f, 0.05f};
    if (mTool == TOOL_SCALE)
    {
        // The matrix comes back scaled from where it was when the drag started, along the part's own axes. The
        // part's transform stays as it is, and the app changes its size.
        if (ImGuizmo::Manipulate(view, projection, ImGuizmo::SCALE, ImGuizmo::LOCAL, model, nullptr,
            snapping ? scaleSnap : nullptr))
        {
            gizmo.mScale = Vector3(Vector3(model[0], model[1], model[2]).GetLength(),
                Vector3(model[4], model[5], model[6]).GetLength(), Vector3(model[8], model[9], model[10]).GetLength());
            gizmo.mScaled = true;
        }
    }
    else if (ImGuizmo::Manipulate(view, projection, mTool == TOOL_MOVE ? ImGuizmo::TRANSLATE : ImGuizmo::ROTATE,
        mLocalAxes ? ImGuizmo::LOCAL : ImGuizmo::WORLD, model, nullptr,
        snapping ? (mTool == TOOL_MOVE ? moveSnap : rotateSnap) : nullptr))
    {
        Vector3 x(model[0], model[1], model[2]);
        Vector3 y(model[4], model[5], model[6]);
        Vector3 z(model[8], model[9], model[10]);
        // Keep the axes exactly at right angles
        x.Normalise();
        z = x.Cross(y).GetNormalised();
        y = z.Cross(x);
        Transform local;
        SetRowX(local, x);
        SetRowY(local, y);
        SetRowZ(local, z);
        local.t = Vector3(model[12], model[13], model[14]);
        gizmo.mTM = local * frame;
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
    // With smooth edges, the picture is drawn at twice the size, and averaging each 2x2 block when it's shown
    // smooths the edges. mWidth and mHeight stay the size it's shown at.
    const int scale = mSmoothEdges ? 2 : 1;
    const int renderWidth = width * scale;
    const int renderHeight = height * scale;
    if (!mFrameBuffer || width != mWidth || height != mHeight || renderWidth != mRenderWidth)
    {
        mFrameBuffer = std::make_unique<FrameBufferObject>(renderWidth, renderHeight, GL_RGBA, GL_UNSIGNED_BYTE);
        mWidth = width;
        mHeight = height;
        mRenderWidth = renderWidth;
    }
    RenderInto(*mFrameBuffer, renderWidth, renderHeight, (float) scale);
}

//======================================================================================================================
void EditorView::RenderInto(FrameBufferObject& frameBuffer, int renderWidth, int renderHeight, float lineWidth)
{
    Options& options = mHost.GetSettings().mOptions;
    if (mShowModel && mShowParts)
        options.mRenderPreference = Options::RENDER_PREFER_BOTH;
    else if (mShowParts)
        options.mRenderPreference = Options::RENDER_PREFER_COMPONENTS;
    else
        options.mRenderPreference = Options::RENDER_PREFER_3DS;
    options.mDrawAeroplaneCoM = mShowCoM && !mShowThumbnailFrame ? Options::COM_CROSS : Options::COM_NONE;
    options.mEnableSmoke = mShowSmoke;
    options.mControlledPlaneShadows = mShowShadow ? Options::PROJECTED : Options::NONE;
    options.mOtherShadows = Options::NONE;

    // The renderer draws to the "screen", which is this texture
    FrameworkSettings& fs = options.mFrameworkSettings;
    fs.mScreenWidth = renderWidth;
    fs.mScreenHeight = renderHeight;

    if (mKeepAboveGround)
        KeepAboveGround();
    Camera* camera = mHost.GetViewport()->GetCamera();
    camera->SetPosition(GetCameraPosition());
    camera->SetTargetPosition(mPivot);
    camera->SetUpDirection(Vector3(0, 0, 1));
    camera->SetVerticalFOV(DegreesToRadians(40.0f));

    frameBuffer.Bind();
    glViewport(0, 0, renderWidth, renderHeight);
    // Thicker lines, so outlines don't fade when the picture is shrunk
    glLineWidth(lineWidth);
    RenderManager::GetInstance().RenderWithoutSwap();
    glLineWidth(1.0f);
    // Some of the drawing (such as shadows) leaves the alpha below 1, which would let the panel show through when
    // the picture is drawn, so make it opaque
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    frameBuffer.Release();
}

//======================================================================================================================
ImTextureID EditorView::GetViewTexture() const
{
    return mFrameBuffer ? (ImTextureID) (intptr_t) mFrameBuffer->GetTextureHandle() : (ImTextureID) 0;
}

//======================================================================================================================
float EditorView::GetThumbnailFrameSize() const
{
    return THUMBNAIL_FRAME_FRACTION * (float) std::min(mWidth, mHeight);
}

//======================================================================================================================
bool EditorView::GetThumbnailFrameUVs(ImVec2& uv0, ImVec2& uv1) const
{
    if (!mFrameBuffer || mWidth <= 0 || mHeight <= 0)
        return false;
    const float side = GetThumbnailFrameSize();
    const float x0 = 0.5f * (mWidth - side) / mWidth;
    const float y0 = 0.5f * (mHeight - side) / mHeight;
    // The texture is upside down compared with ImGui's convention
    uv0 = ImVec2(x0, 1.0f - y0);
    uv1 = ImVec2(1.0f - x0, y0);
    return true;
}

//======================================================================================================================
bool EditorView::CaptureThumbnail(int size, std::vector<unsigned char>& rgb)
{
    if (!mFrameBuffer || mWidth <= 0 || mHeight <= 0 || size <= 0)
        return false;

    // Draw the whole view again, at the size that makes the square twice the thumbnail's size, so that halving it
    // smooths the edges. The camera and the shape of the view are the same, so the square shows the same thing.
    const int square = size * 2;
    const float scale = square / GetThumbnailFrameSize();
    const int renderWidth = std::max((int) lroundf(mWidth * scale), square);
    const int renderHeight = std::max((int) lroundf(mHeight * scale), square);
    FrameBufferObject frameBuffer(renderWidth, renderHeight, GL_RGBA, GL_UNSIGNED_BYTE);

    // Just the aeroplane and its surroundings, with any smoke, but no centre of mass cross or outlines. (The
    // manipulator is drawn over the picture, not into it.)
    const bool showCoM = mShowCoM;
    mShowCoM = false;
    RenderInto(frameBuffer, renderWidth, renderHeight, 2.0f);
    mShowCoM = showCoM;

    std::vector<unsigned char> pixels(square * square * 4);
    frameBuffer.Bind();
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels((renderWidth - square) / 2, (renderHeight - square) / 2, square, square, GL_RGBA, GL_UNSIGNED_BYTE,
        pixels.data());
    frameBuffer.Release();

    // Average each 2x2 block, turning it the right way up (OpenGL's rows go from the bottom)
    rgb.resize(size * size * 3);
    for (int y = 0 ; y != size ; ++y)
    {
        for (int x = 0 ; x != size ; ++x)
        {
            for (int c = 0 ; c != 3 ; ++c)
            {
                int sum = 0;
                for (int dy = 0 ; dy != 2 ; ++dy)
                {
                    for (int dx = 0 ; dx != 2 ; ++dx)
                        sum += pixels[((2 * y + dy) * square + 2 * x + dx) * 4 + c];
                }
                rgb[((size - 1 - y) * size + x) * 3 + c] = (unsigned char) ((sum + 2) / 4);
            }
        }
    }
    return true;
}
