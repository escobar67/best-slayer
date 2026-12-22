// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Subsystems/Subsystem.h"
#include "Engine/EngineBaseTypes.h"
#include "Tickable.h"
class UWorldSubsystem : public USubsystem { public: static UClass* StaticClass(); virtual UWorld* GetWorld() const override; UWorld& GetWorldRef() const; virtual void PostInitialize(); virtual void OnWorldBeginPlay(UWorld& InWorld); virtual void OnWorldComponentsUpdated(UWorld&); protected: virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const; };
class UTickableWorldSubsystem : public UWorldSubsystem, public FTickableGameObject { public: static UClass* StaticClass(); UWorld* GetTickableGameObjectWorld() const override; ETickableTickType GetTickableTickType() const override; virtual void Tick(float DeltaTime) override; virtual TStatId GetStatId() const override = 0; virtual void Initialize(FSubsystemCollectionBase& Collection) override; virtual void Deinitialize() override; bool IsInitialized() const; };
