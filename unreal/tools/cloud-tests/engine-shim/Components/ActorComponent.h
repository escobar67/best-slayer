// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/EngineTypes.h"
class AActor;
class UActorComponent : public UObject
{
public:
	UActorComponent(const FObjectInitializer& = FObjectInitializer::Get()); static UClass* StaticClass(); FActorComponentTickFunction PrimaryComponentTick; TArray<FName> ComponentTags; EComponentCreationMethod CreationMethod; uint8 bAutoActivate : 1; uint8 bWantsInitializeComponent : 1;
	AActor* GetOwner() const; template <typename T> T* GetOwner() const { return Cast<T>(GetOwner()); } virtual UWorld* GetWorld() const override final; bool ComponentHasTag(FName) const; void RegisterComponent(); void RegisterComponentWithWorld(UWorld*); void UnregisterComponent(); virtual void DestroyComponent(bool = false); bool IsRegistered() const; bool HasBegunPlay() const; bool HasBeenInitialized() const; void SetComponentTickEnabled(bool); bool IsComponentTickEnabled() const; void SetComponentTickInterval(float); virtual void Activate(bool = false); virtual void Deactivate(); virtual void SetActive(bool, bool = false); bool IsActive() const; void MarkRenderStateDirty(); void MarkRenderDynamicDataDirty(); void SetTickGroup(ETickingGroup); bool SetupActorComponentTickFunction(FTickFunction*); ENetMode GetNetMode() const; void SetIsReplicated(bool); void SetIsReplicatedByDefault(bool); virtual void OnComponentCreated();
	virtual void AddTickPrerequisiteActor(AActor*); virtual void AddTickPrerequisiteComponent(UActorComponent*); virtual void RemoveTickPrerequisiteActor(AActor*); virtual void RemoveTickPrerequisiteComponent(UActorComponent*); virtual void InitializeComponent(); virtual void UninitializeComponent(); virtual void BeginPlay(); virtual void EndPlay(const EEndPlayReason::Type EndPlayReason); virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction); bool IsBeingDestroyed() const;
protected: virtual void OnRegister(); virtual void OnUnregister(); virtual void RegisterComponentTickFunctions(bool bRegister); virtual void OnComponentDestroyed(bool);
};
