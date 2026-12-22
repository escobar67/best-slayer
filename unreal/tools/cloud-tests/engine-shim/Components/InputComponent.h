// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/ActorComponent.h"
#include "InputCoreTypes.h"
class UInputComponent : public UActorComponent { public: static UClass* StaticClass(); int32 Priority; uint8 bBlockInput : 1; template <typename U> void BindKeyShim(U*); template <typename U> struct FInputKeyBinding& BindKey(const FKey, const EInputEvent, U*, void (std::type_identity_t<U>::*)()); }; struct FInputKeyBinding { bool bConsumeInput, bExecuteWhenPaused; };
