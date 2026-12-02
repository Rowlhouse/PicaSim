#include "EditorView.h"
#include "EditorHost.h"

#include "FrameBufferObject.h"

#include "imgui.h"

#include <algorithm>
#include <cmath>

//======================================================================================================================
EditorView::EditorView(EditorHost& host)
    : mHost(host), mWidth(0), mHeight(0), mFocus(0, 0, 0), mYaw(-150.0f), mPitch(20.0f), mDistance(5.0f),
      mShowModel(true), mShowParts(false), mShowCoM(true), mShowSmoke(false), mShowShadow(true)
{
}

//======================================================================================================================
EditorView::~EditorView()
{
}

//======================================================================================================================
void EditorView::ResetCamera(float aeroplaneSize)
{
    mYaw = -150.0f;
    mPitch = 20.0f;
    mDistance = std::max(aeroplaneSize, 0.2f) * 1.6f;
}

//======================================================================================================================
bool EditorView::Draw(const Vector3& focus, float aeroplaneSize, float airflowSpeed)
{
    mFocus = focus;
    bool rebuild = false;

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

    ImVec2 size = ImGui::GetContentRegionAvail();
    int width = std::max((int) size.x, 16);
    int height = std::max((int) size.y, 16);
    Render(width, height);

    // The texture is upside down compared with ImGui's convention
    ImGui::Image((ImTextureID) (intptr_t) mFrameBuffer->GetTextureHandle(), ImVec2((float) width, (float) height),
        ImVec2(0, 1), ImVec2(1, 0));
    HandleMouse(aeroplaneSize);

    // Air blows past the aeroplane, from the front, while there's smoke, so the smoke streams back
    EnvironmentSettings& es = mHost.GetSettings().mEnvironmentSettings;
    es.mWindBearing = 0.0f;
    es.mWindSpeed = mShowSmoke ? airflowSpeed : 0.0f;
    return rebuild;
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
