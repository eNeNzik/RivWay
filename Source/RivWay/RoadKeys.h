#pragma once
#include "RoadGame.h"
#include "GameFramework/PlayerController.h"

// One binding table for both interaction and controller hints. Keyboard
// shortcuts and mouse hit targets remain active when a pad is connected.
namespace RivKeys
{
struct FAction { FKey Key; const TCHAR* Name; };
inline const FAction Actions[]={
    {EKeys::W,TEXT("Газ")},{EKeys::S,TEXT("Гальмо та задній хід")},
    {EKeys::A,TEXT("Поворот ліворуч")},{EKeys::D,TEXT("Поворот праворуч")},
    {EKeys::SpaceBar,TEXT("Ручне гальмо")},{EKeys::LeftShift,TEXT("Нітро")},
    {EKeys::C,TEXT("Змінити камеру")},{EKeys::B,TEXT("Огляд назад")},
    {EKeys::Tab,TEXT("Карта")},{EKeys::E,TEXT("Старт події або в’їзд у гараж")},
    {EKeys::H,TEXT("Маячки / дуель")},{EKeys::G,TEXT("GPS до гаража")},
    {EKeys::Up,TEXT("Газ")},{EKeys::Down,TEXT("Гальмо та задній хід")},
    {EKeys::Left,TEXT("Поворот ліворуч")},{EKeys::Right,TEXT("Поворот праворуч")},
    {EKeys::Q,TEXT("Технологія погоні 1")},{EKeys::X,TEXT("Технологія погоні 2")}
};
inline bool Bindable(FKey Key)
{
    // Keep system, menu and Steam shortcuts out of the gameplay table.
    return Key.IsValid() && !Key.IsGamepadKey() && !Key.IsMouseButton() &&
        Key!=EKeys::Escape && Key!=EKeys::Enter && Key!=EKeys::BackSpace &&
        Key!=EKeys::I && Key!=EKeys::L && Key!=EKeys::Tilde && Key!=EKeys::T && Key!=EKeys::One && Key!=EKeys::Two &&
        Key!=EKeys::PageUp && Key!=EKeys::PageDown && Key!=EKeys::Home && Key!=EKeys::End &&
        Key!=EKeys::Hyphen && Key!=EKeys::Equals && Key!=EKeys::AnyKey &&
        Key!=EKeys::LeftAlt && Key!=EKeys::RightAlt &&
        !(Key.ToString().StartsWith(TEXT("F")) && Key.ToString().Mid(1).IsNumeric());
}
inline FKey Button(ERivPage Page,FKey Key)
{
    using P=ERivPage;
    if(Key==EKeys::Enter) return EKeys::Gamepad_FaceButton_Bottom;
    if(Key==EKeys::Escape) return EKeys::Gamepad_FaceButton_Right;
    if(Key==EKeys::Tab) return EKeys::Gamepad_Special_Left;
    if(Page!=P::Road && Key==EKeys::Q) return EKeys::Gamepad_LeftShoulder;
    if(Page!=P::Road && Key==EKeys::E) return EKeys::Gamepad_RightShoulder;
    if(Key==EKeys::F1 && Page!=P::Map) return EKeys::Gamepad_LeftThumbstick;
    if(Page==P::Map)
    {
        if(Key==EKeys::V || Key==EKeys::J) return EKeys::Gamepad_RightThumbstick;
        if(Key==EKeys::F) return EKeys::Gamepad_LeftThumbstick;
        if(Key==EKeys::Home) return EKeys::Gamepad_FaceButton_Left;
        if(Key==EKeys::End) return EKeys::Gamepad_FaceButton_Top;
    }
    if((Page==P::Garage || Page==P::Friends) && Key==EKeys::I) return EKeys::Gamepad_FaceButton_Top;
    if(Page==P::Friends && Key==EKeys::L) return EKeys::Gamepad_FaceButton_Left;
    if(Page==P::Equipment && Key==EKeys::R)
        return EKeys::Gamepad_FaceButton_Top;
    if(Page==P::Road)
    {
        if(Key==EKeys::Q) return EKeys::Gamepad_LeftShoulder;
        if(Key==EKeys::X) return EKeys::Gamepad_RightShoulder;
        if(Key==EKeys::E) return EKeys::Gamepad_DPad_Up;
        if(Key==EKeys::C) return EKeys::Gamepad_DPad_Down;
        if(Key==EKeys::H) return EKeys::Gamepad_DPad_Left;
        if(Key==EKeys::G) return EKeys::Gamepad_DPad_Right;
        if(Key==EKeys::B) return EKeys::Gamepad_RightThumbstick;
    }
    return EKeys::Invalid;
}
inline bool Press(APlayerController* PC,ERivPage Page,FKey Key)
{
    if(PC->WasInputKeyJustPressed(Key)) return true;
    const auto Pad=Button(Page,Key);
    return Pad.IsValid() && PC->WasInputKeyJustPressed(Pad);
}
inline bool UsingPad(APlayerController* PC,bool Last)
{
    static const FKey Pad[]={EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Right,
        EKeys::Gamepad_FaceButton_Left,EKeys::Gamepad_FaceButton_Top,EKeys::Gamepad_Special_Left,
        EKeys::Gamepad_Special_Right,EKeys::Gamepad_LeftThumbstick,EKeys::Gamepad_RightThumbstick,
        EKeys::Gamepad_LeftShoulder,EKeys::Gamepad_RightShoulder,EKeys::Gamepad_DPad_Down,
        EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Left,EKeys::Gamepad_DPad_Right};
    static const FKey Keyboard[]={EKeys::W,EKeys::A,EKeys::S,EKeys::D,EKeys::Enter,EKeys::Escape,
        EKeys::Up,EKeys::Down,EKeys::Left,EKeys::Right,EKeys::SpaceBar,EKeys::LeftShift,EKeys::M,
        EKeys::F1,EKeys::Tab,EKeys::G,EKeys::H,EKeys::I,EKeys::L,EKeys::C,EKeys::B,EKeys::E,
        EKeys::T,EKeys::One,EKeys::Two,EKeys::R,EKeys::Q,EKeys::X,EKeys::V,EKeys::J,EKeys::PageUp,EKeys::PageDown,EKeys::Home,EKeys::End,
        EKeys::LeftMouseButton,EKeys::RightMouseButton,EKeys::MiddleMouseButton,EKeys::MouseScrollUp,
        EKeys::MouseScrollDown,EKeys::Hyphen,EKeys::Equals};
    for(const auto& Key:Keyboard) if(PC->WasInputKeyJustPressed(Key)) return false;
    for(const auto& Key:Pad) if(PC->WasInputKeyJustPressed(Key)) return true;
    if(PC->bShowMouseCursor)
    {
        float X=0,Y=0;
        PC->GetInputMouseDelta(X,Y);
        if(X!=0 || Y!=0) return false;
    }
    return Last || PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)>.09 ||
        PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis)>.09 ||
        std::abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX))>.25 ||
        std::abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX))>.25 ||
        std::abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY))>.25;
}
}
