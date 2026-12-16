#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace Core3D {

// Manages Win32 IMM32 state, composition/candidate geometry scaling, and WM_IME_* messages.
namespace ImGuiImeController {

void Attach(HWND hwnd);
void Detach();

bool IsComposing();
bool IsTextInputActive();

// Returns true if the message was handled (outResult should be returned by the hook WndProc).
bool HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& outResult);

} // namespace ImGuiImeController

} // namespace Core3D

