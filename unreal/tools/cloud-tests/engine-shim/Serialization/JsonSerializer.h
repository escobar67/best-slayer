// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
class FJsonSerializer { public: template <typename C> static bool Deserialize(const TSharedRef<TJsonReader<C>>&, TSharedPtr<FJsonObject>&); template <typename C> static bool Deserialize(TJsonReader<C>&, TSharedPtr<FJsonObject>&); template <typename C> static bool Deserialize(const TSharedRef<TJsonReader<C>>&, TArray<TSharedPtr<FJsonValue>>&); template <typename C> static bool Deserialize(const TSharedRef<TJsonReader<C>>&, TSharedPtr<FJsonValue>&); template <typename C, typename P> static bool Serialize(const TSharedRef<FJsonObject>&, const TSharedRef<TJsonWriter<C, P>>&, bool = true); template <typename C, typename P> static bool Serialize(const TArray<TSharedPtr<FJsonValue>>&, const TSharedRef<TJsonWriter<C, P>>&, bool = true); };
