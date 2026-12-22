// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
class ULocalPlayer; class FTimerManager; class APlayerController; class UGameInstance : public UObject { public: static UClass* StaticClass(); template <typename T> T* GetSubsystem() const { static_assert(std::is_base_of_v<UGameInstanceSubsystem, T>); return nullptr; } virtual void Init(); virtual void Shutdown(); void InitializeStandalone(const FName = NAME_None, UPackage* = nullptr); struct FWorldContext* GetWorldContext() const; FTimerManager& GetTimerManager() const; const TArray<ULocalPlayer*>& GetLocalPlayers() const; ULocalPlayer* GetFirstGamePlayer() const; APlayerController* GetFirstLocalPlayerController(const UWorld* = nullptr) const; class UGameViewportClient* GetGameViewportClient() const; };
