// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Engine/EngineTypes.h"
class APlayerController; namespace EQuitPreference { enum Type : int { Quit, Background }; } class UKismetSystemLibrary : public UBlueprintFunctionLibrary { public: static void QuitGame(const UObject*, APlayerController*, EQuitPreference::Type, bool); static void ExecuteConsoleCommand(const UObject*, const FString&, APlayerController* = nullptr); static FString GetDisplayName(const UObject*); static double GetGameTimeInSeconds(const UObject*); };
