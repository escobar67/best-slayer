// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/Widget.h"
class UWidgetTree : public UObject { public: static UClass* StaticClass(); TObjectPtr<UWidget> RootWidget; template <typename T> T* ConstructWidget(TSubclassOf<UWidget> = T::StaticClass(), FName = NAME_None); };
