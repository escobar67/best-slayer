// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/InputComponent.h"
#include "InputAction.h"
struct FEnhancedInputActionEventBinding {}; class UEnhancedInputComponent : public UInputComponent { public: static UClass* StaticClass(); template <typename U, typename... Vs> FEnhancedInputActionEventBinding& BindAction(const UInputAction*, ETriggerEvent, U*, void (std::type_identity_t<U>::*)(Vs...), std::type_identity_t<Vs>...); template <typename U, typename... Vs> FEnhancedInputActionEventBinding& BindAction(const UInputAction*, ETriggerEvent, U*, void (std::type_identity_t<U>::*)(const FInputActionValue&, Vs...), std::type_identity_t<Vs>...); template <typename U, typename... Vs> FEnhancedInputActionEventBinding& BindAction(const UInputAction*, ETriggerEvent, U*, void (std::type_identity_t<U>::*)(const FInputActionInstance&, Vs...), std::type_identity_t<Vs>...); };
