// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Dom/JsonObject.h"
template <typename C> struct TPrettyJsonPrintPolicy {}; template <typename C> struct TCondensedJsonPrintPolicy {}; template <typename C = TCHAR, typename P = TPrettyJsonPrintPolicy<C>> class TJsonWriter { public: bool Close(); void WriteObjectStart(); void WriteObjectEnd(); void WriteObjectStart(const FString&); void WriteArrayStart(const FString&); void WriteArrayEnd(); template <typename V> void WriteValue(const FString&, V); template <typename V> void WriteValue(V); }; template <typename C = TCHAR, typename P = TPrettyJsonPrintPolicy<C>> class TJsonWriterFactory { public: static TSharedRef<TJsonWriter<C, P>> Create(FString*, int32 = 0); };
