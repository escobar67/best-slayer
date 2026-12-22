// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
enum class EVirtualizationMode : uint8 { Disabled, PlayWhenSilent, Restart, SeekRestart }; class USoundClass; class USoundAttenuation; class USoundBase : public UObject { public: static UClass* StaticClass(); TObjectPtr<USoundClass> SoundClassObject; float Priority; float Duration; EVirtualizationMode VirtualizationMode; virtual float GetDuration() const; virtual float GetMaxDistance() const; virtual bool IsLooping() const; };
