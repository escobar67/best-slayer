// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/Player.h"
#include "Subsystems/LocalPlayerSubsystem.h"
class UGameViewportClient; class ULocalPlayer : public UPlayer { public: static UClass* StaticClass(); TObjectPtr<UGameViewportClient> ViewportClient; template <typename T> T* GetSubsystem() const { static_assert(std::is_base_of_v<ULocalPlayerSubsystem, T>); return nullptr; } template <typename T> static T* GetSubsystem(const ULocalPlayer*); int32 GetControllerId() const; };
