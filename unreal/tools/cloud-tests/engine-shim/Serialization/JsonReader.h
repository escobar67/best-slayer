// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Dom/JsonObject.h"
template <typename C = TCHAR> class TJsonReader { public: virtual ~TJsonReader(); const FString& GetErrorMessage() const; uint32 GetLineNumber() const; }; template <typename C = TCHAR> class TJsonReaderFactory { public: static TSharedRef<TJsonReader<C>> Create(const FString&); static TSharedRef<TJsonReader<C>> Create(FString&&); };
