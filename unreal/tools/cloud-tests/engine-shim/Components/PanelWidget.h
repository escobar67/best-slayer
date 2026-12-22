// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/Widget.h"
class UPanelSlot : public UVisual { public: static UClass* StaticClass(); }; class UPanelWidget : public UWidget { public: static UClass* StaticClass(); UPanelSlot* AddChild(UWidget*); void ClearChildren(); int32 GetChildrenCount() const; };
