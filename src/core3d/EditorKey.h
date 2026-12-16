#pragma once

#include <cstddef>
#include <cstdint>

namespace Core3D {

// Backend-agnostic physical key identifiers used by editor shortcuts and input state.
enum class EditorKey : uint16_t {
    Key1 = 0,
    Key2,
    Key3,
    Key4,
    Key5,
    Key6,

    A,
    C,
    D,
    E,
    I,
    Q,
    R,
    S,
    V,
    W,
    X,
    Y,
    Z,

    Escape,
    Return,
    Delete,
    Backspace,
    Up,
    Down,
    Left,
    Right,

    LShift,
    RShift,
    LCtrl,
    RCtrl,
    LAlt,
    RAlt,

    Count
};

inline constexpr size_t kEditorKeyCount = static_cast<size_t>(EditorKey::Count);

} // namespace Core3D

