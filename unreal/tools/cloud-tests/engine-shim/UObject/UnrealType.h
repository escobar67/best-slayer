// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class FProperty { public: void* ContainerPtrToValuePtr(void*, int32 = 0) const; FString GetName() const; };
class FBoolProperty : public FProperty { public: void SetPropertyValue_InContainer(void*, bool, int32 = 0) const; bool GetPropertyValue_InContainer(const void*, int32 = 0) const; };
template <typename T> T* FindFProperty(const UStruct*, const TCHAR*);
