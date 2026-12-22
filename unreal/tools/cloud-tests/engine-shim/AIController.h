// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Controller.h"
#include "AITypes.h"
#include "Navigation/PathFollowingComponent.h"
class UBehaviorTree; class UNavigationQueryFilter; class AAIController : public AController { public: AAIController(const FObjectInitializer& = FObjectInitializer::Get()); static UClass* StaticClass(); EPathFollowingRequestResult::Type MoveToLocation(const FVector&, float = -1, bool = true, bool = true, bool = false, bool = true, TSubclassOf<UNavigationQueryFilter> = nullptr, bool = true); EPathFollowingRequestResult::Type MoveToActor(AActor*, float = -1, bool = true, bool = true, bool = true, TSubclassOf<UNavigationQueryFilter> = nullptr, bool = true); UPathFollowingComponent* GetPathFollowingComponent() const; EPathFollowingStatus::Type GetMoveStatus() const; void SetFocus(AActor*, uint8 = 2); void ClearFocus(uint8); virtual void OnMoveCompleted(FAIRequestID, const struct FPathFollowingResult&); TObjectPtr<class UBrainComponent> BrainComponent; TObjectPtr<class UBlackboardComponent> Blackboard; private: TObjectPtr<UPathFollowingComponent> PathFollowingComponent; };
