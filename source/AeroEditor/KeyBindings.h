#ifndef KEYBINDINGS_H
#define KEYBINDINGS_H

#include "imgui.h"

//======================================================================================================================
/// The editor's keyboard shortcuts, which can be changed. The defaults follow Unreal Engine's level editor, so they're
/// familiar: Q, W and E for the select, move and rotate tools, F to focus, and W, A, S, D, Q and E to move the camera
/// while the right mouse button is held. It also has the mouse settings for the 3D view.
class KeyBindings
{
public:
    enum Action
    {
        TOOL_SELECT,
        TOOL_MOVE,
        TOOL_ROTATE,
        TOOL_SCALE,
        CYCLE_TOOL,
        TOGGLE_SPACE,
        FOCUS,
        FLY_FORWARD,
        FLY_BACK,
        FLY_LEFT,
        FLY_RIGHT,
        FLY_UP,
        FLY_DOWN,
        VIEW_DEFAULT,
        VIEW_FRONT,
        VIEW_BACK,
        VIEW_LEFT,
        VIEW_RIGHT,
        VIEW_TOP,
        VIEW_BOTTOM,
        UNDO,
        REDO,
        SAVE,
        OPEN,
        DUPLICATE,
        DELETE_ELEMENT,
        NUM_ACTIONS
    };

    KeyBindings();

    /// True on the frame the action's keys are pressed, unless text is being typed
    bool Pressed(Action action) const;
    /// True while the action's key is held, ignoring modifiers (for flying)
    bool Down(Action action) const;

    ImGuiKeyChord Get(Action action) const {return mChords[action];}
    const char* GetName(Action action) const;
    /// The keys as text, such as "Ctrl+Z"
    const char* GetKeysText(Action action) const;

    /// Mouse option: left drag orbits the aeroplane, rather than moving the camera as Unreal does
    bool GetLeftDragOrbits() const {return mLeftDragOrbits;}

    /// How fast dragging turns the camera, in degrees per pixel
    float GetTurnRate() const;

    /// Multiplies the camera's speed when moving with the keys. The wheel changes it while the right button is held.
    float GetMoveSpeed() const {return mMoveSpeed;}
    void SetMoveSpeed(float speed);

    /// Puts all the keys and mouse settings back to their defaults
    void ResetToDefaults();

    /// Shows the window for changing the keys
    void DrawWindow(bool* open);

    bool ReadSetting(const char* line);
    void WriteSettings(ImGuiTextBuffer& buffer) const;

private:
    static ImGuiKeyChord GetDefault(Action action);

    ImGuiKeyChord mChords[NUM_ACTIONS];
    bool mLeftDragOrbits;
    float mMouseSensitivity; ///< Multiplies the turn rate
    float mMoveSpeed;
    int  mCapturing;    ///< The action waiting for a key, or -1
};

#endif
