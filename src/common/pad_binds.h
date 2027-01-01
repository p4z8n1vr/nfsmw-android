#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

#include "common/mouse_keyboard.h"

// a controller's buttons, hats and axes onto the Xbox pad's, for the CONTROLLER page (native/input.cpp). An action
// with no input of its own keeps SDL's mapping; an input bound to an action no longer presses its mapped one.
namespace input {

const Action* PadActions(size_t* count);  // `defaults` names the mapping's input
std::string PadBinding(size_t action);     // the bound input's name, empty for the mapping's
// Secondary slots use action + PadActions count. The new slot takes ownership of the input.
bool PadBind(size_t action, const std::string& source);  // empty goes back to the mapping
void ResetPadBindings();
// First player's available HUD shortcuts, in the low four bits of Pad::buttons.
struct PadMode {
    static constexpr uint8_t kEngage = 1, kRaceSheet = 2, kWorldMap = 4, kSms = 8;
    bool menu = true;
    uint8_t hud_dpad = 0;
};
void SetPadMode(PadMode mode);
void LoadPadBindings();      // after the settings load
std::string PressedPadInput();  // an input of any controller pressed now, empty for none

}  // namespace input
