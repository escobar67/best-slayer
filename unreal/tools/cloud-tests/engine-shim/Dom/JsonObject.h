// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Dom/JsonValue.h"
// En 5.9 la clé n'est plus une FString : `const auto&` donne une clé sans les méthodes de FString (erreur vue sur le PC).
class FShimJsonKey { public: FShimJsonKey(const FString&); FShimJsonKey(const TCHAR*); operator FString() const; const TCHAR* operator*() const; bool operator==(const FShimJsonKey&) const; }; uint32 GetTypeHash(const FShimJsonKey&);
class FJsonObject
{
public:
	TMap<FShimJsonKey, TSharedPtr<FJsonValue>> Values;
	template <EJson T> TSharedPtr<FJsonValue> GetField(FStringView) const; TSharedPtr<FJsonValue> TryGetField(FStringView) const; bool HasField(FStringView) const; template <EJson T> bool HasTypedField(FStringView) const; void SetField(FString, const TSharedPtr<FJsonValue>&); void RemoveField(FStringView);
	double GetNumberField(FStringView) const; int32 GetIntegerField(FStringView) const; bool TryGetNumberField(FStringView, double&) const; bool TryGetNumberField(FStringView, float&) const; bool TryGetNumberField(FStringView, int32&) const; bool TryGetNumberField(FStringView, int64&) const; bool TryGetNumberField(FStringView, uint32&) const; void SetNumberField(FString, double);
	FString GetStringField(FStringView) const; bool TryGetStringField(FStringView, FString&) const; bool TryGetStringArrayField(FStringView, TArray<FString>&) const; void SetStringField(FString, const FString&); bool GetBoolField(FStringView) const; bool TryGetBoolField(FStringView, bool&) const; void SetBoolField(FString, bool);
	const TArray<TSharedPtr<FJsonValue>>& GetArrayField(FStringView) const; bool TryGetArrayField(FStringView, const TArray<TSharedPtr<FJsonValue>>*&) const; void SetArrayField(FString, const TArray<TSharedPtr<FJsonValue>>&); const TSharedPtr<FJsonObject>& GetObjectField(FStringView) const; bool TryGetObjectField(FStringView, const TSharedPtr<FJsonObject>*&) const; void SetObjectField(FString, const TSharedPtr<FJsonObject>&);
};
