// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
template <typename T> class TObjectIterator { public: TObjectIterator(); T* operator*() const; T* operator->() const; TObjectIterator& operator++(); explicit operator bool() const; };
