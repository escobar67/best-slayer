// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Actor.h"
class UStaticMeshComponent; class AStaticMeshActor : public AActor { public: static UClass* StaticClass(); UStaticMeshComponent* GetStaticMeshComponent() const; void SetMobility(EComponentMobility::Type); };
