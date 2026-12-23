// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "SlateCore.h"
class FSlateApplication; class ICursor;
class IInputProcessor { public: virtual ~IInputProcessor() {} virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) = 0; virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent&) { return false; } virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent&) { return false; } virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) { return false; } virtual bool HandleMouseButtonUpEvent(FSlateApplication&, const FPointerEvent&) { return false; } virtual bool HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent&) { return false; } virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent&) { return false; } };
