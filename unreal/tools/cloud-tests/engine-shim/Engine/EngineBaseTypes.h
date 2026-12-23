// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
enum ETickingGroup : int { TG_PrePhysics, TG_StartPhysics, TG_DuringPhysics, TG_EndPhysics, TG_PostPhysics, TG_PostUpdateWork, TG_LastDemotable, TG_NewlySpawned, TG_MAX };
enum ELevelTick { LEVELTICK_TimeOnly = 0, LEVELTICK_ViewportsOnly = 1, LEVELTICK_All = 2, LEVELTICK_PauseTick = 3 };
enum ENetMode { NM_Standalone, NM_DedicatedServer, NM_ListenServer, NM_Client, NM_MAX };
namespace ENamedThreads { enum Type : int32 {AnyBackgroundThreadNormalTask,  GameThread, AnyThread }; } class FGraphEvent; using FGraphEventRef = TSharedPtr<FGraphEvent>;
struct FTickFunction { ETickingGroup TickGroup, EndTickGroup; uint8 bTickEvenWhenPaused : 1; uint8 bCanEverTick : 1; uint8 bStartWithTickEnabled : 1; uint8 bHighPriority : 1; float TickInterval; FTickFunction(); virtual ~FTickFunction(); void RegisterTickFunction(class ULevel*); void UnRegisterTickFunction(); bool IsTickFunctionRegistered() const; void SetTickFunctionEnable(bool); bool IsTickFunctionEnabled() const; void AddPrerequisite(UObject*, FTickFunction&); void RemovePrerequisite(UObject*, FTickFunction&);
	virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent) = 0; virtual FString DiagnosticMessage() = 0; virtual FName DiagnosticContext(bool); };
struct FActorTickFunction : FTickFunction { class AActor* Target; void ExecuteTick(float, ELevelTick, ENamedThreads::Type, const FGraphEventRef&) override; FString DiagnosticMessage() override; }; struct FActorComponentTickFunction : FTickFunction { class UActorComponent* Target; void ExecuteTick(float, ELevelTick, ENamedThreads::Type, const FGraphEventRef&) override; FString DiagnosticMessage() override; };
struct FURL { FString Map, Host; int32 Port; TArray<FString> Op; FURL(const TCHAR* = nullptr); const TCHAR* GetOption(const TCHAR*, const TCHAR*) const; bool HasOption(const TCHAR*) const; };
namespace EWorldType { enum Type : int { None, Game, Editor, PIE, EditorPreview, GamePreview, GameRPC, Inactive }; }
