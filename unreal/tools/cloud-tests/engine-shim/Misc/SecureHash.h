// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class FSHA1 { public: FSHA1(); ~FSHA1(); void Reset(); void Update(const uint8* Data, uint64 Len); void UpdateWithString(const TCHAR* Text, uint32 Length); void Final(); void GetHash(uint8* Dest) const; static void HashBuffer(const void* Data, uint64 DataSize, uint8* OutHash); };
