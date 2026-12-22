// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/ActorComponent.h"
#include "NavigationData.h"
namespace EPathFollowingRequestResult { enum Type : int { Failed, AlreadyAtGoal, RequestSuccessful }; } namespace EPathFollowingStatus { enum Type : int { Idle, Waiting, Paused, Moving }; } namespace EPathFollowingResult { enum Type : int { Success, Blocked, OffPath, Aborted, Invalid }; } class UPathFollowingComponent : public UActorComponent { public: static UClass* StaticClass(); EPathFollowingStatus::Type GetStatus() const; const FNavPathSharedPtr GetPath() const; bool HasValidPath() const; };
