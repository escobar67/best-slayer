// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FKeyHandle {}; struct FRichCurve { float Eval(float, float = 0.f) const; FKeyHandle AddKey(float, float, const bool = false, FKeyHandle = FKeyHandle()); void Reset(); int32 GetNumKeys() const; }; class UCurveFloat : public UObject { public: static UClass* StaticClass(); FRichCurve FloatCurve; float GetFloatValue(float) const; }; struct FRuntimeFloatCurve { FRichCurve EditorCurveData; TObjectPtr<UCurveFloat> ExternalCurve; FRichCurve* GetRichCurve(); const FRichCurve* GetRichCurveConst() const; };
