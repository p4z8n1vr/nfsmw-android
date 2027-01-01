#pragma once
#include <cstddef>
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
// Engage reserves the first player's D-pad Up for the HUD's entry prompt.
enum class PadMode { Menu, Driving, Engage };
void SetPadMode(PadMode mode);
void LoadPadBindings();      // after the settings load
std::string PressedPadInput();  // an input of any controller pressed now, empty for none

}  // namespace input
