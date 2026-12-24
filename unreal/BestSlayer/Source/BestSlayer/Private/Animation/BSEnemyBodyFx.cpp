#include "Animation/BSEnemyBodyFx.h"

#include "Animation/BSCrowdVariety.h"

namespace
{
	const char* const DeathStyleKeys[] = {"chute", "avant", "projete", "agonie"};

	float BodyClamp01(float V)
	{
		return FMath::Clamp(V, 0.f, 1.f);
	}

	/** sRGB → linéaire d'une composante (la conversion du shader de Godot pour albedo_color). */
	float BodySrgbToLinear(float C)
	{
		C = FMath::Max(C, 0.f);
		return C <= 0.04045f ? C / 12.92f : FMath::Pow((C + 0.055f) / 1.055f, 2.4f);
	}

	/** wrapf(x, −π, π) de Godot. */
	float BodyWrapPi(float X)
	{
		const float Range = 2.f * PI;
		float R = FMath::Fmod(X + PI, Range);
		if (R < 0.f)
		{
			R += Range;
		}
		return R - PI;
	}
}

FLinearColor FBSEnemyLook::LinearTint() const
{
	return FLinearColor(BodySrgbToLinear(Tint.R), BodySrgbToLinear(Tint.G), BodySrgbToLinear(Tint.B), 1.f);
}

const char* BSEnemyBodyFx::StyleKey(EBSDeathStyle Style)
{
	const int32 I = static_cast<int32>(Style);
	return (I >= 0 && I < 4) ? DeathStyleKeys[I] : "";
}

float BSEnemyBodyFx::BackOut(float T)
{
	// Tween.TRANS_BACK + EASE_OUT de Godot (s = 1,70158)
	const float S = 1.70158f;
	const float U = BodyClamp01(T) - 1.f;
	return U * U * ((S + 1.f) * U + S) + 1.f;
}

float BSEnemyBodyFx::CubicOut(float T)
{
	const float U = BodyClamp01(T) - 1.f;
	return U * U * U + 1.f;
}

float BSEnemyBodyFx::QuadOut(float T)
{
	const float U = BodyClamp01(T);
	return -U * (U - 2.f);
}

float BSEnemyBodyFx::QuadIn(float T)
{
	const float U = BodyClamp01(T);
	return U * U;
}

FBSEnemyLook BSEnemyBodyFx::Look(const FBSLooksConfig& Cfg, int64 Id)
{
	FBSEnemyLook Out;
	if (!Cfg.bEnabled || Cfg.Variants.Num() == 0)
	{
		return Out;
	}
	const int32 N = Cfg.Variants.Num();
	const FBSLookVariant& V = Cfg.Variants[FMath::Min(static_cast<int32>(BSCrowdVariety::Unit(Id, 61) * static_cast<float>(N)), N - 1)];
	const float SizeJ = FMath::Clamp(Cfg.SizeJitter, 0.f, 0.12f);
	const float Size = 1.f + BSCrowdVariety::Signed(Id, 67) * SizeJ;
	// `bright` > 1 éclaircit une texture sombre (la teinte seule ne peut que l'assombrir)
	const float Bright = FMath::Clamp(V.Bright, 0.5f, 1.8f);
	Out.Name = V.Name;
	Out.Tint = FLinearColor(V.Tint.R * Bright, V.Tint.G * Bright, V.Tint.B * Bright, 1.f);
	Out.RoughnessAdd = V.RoughnessAdd;
	Out.Scale = FVector(V.Wide, V.Tall, V.Wide) * Size;
	return Out;
}

EBSDeathStyle BSEnemyBodyFx::DeathStyle(const FBSDeathConfig& Cfg, int64 Id, bool bHeavy)
{
	if (!Cfg.bStyles)
	{
		return EBSDeathStyle::Chute;
	}
	const float* W = bHeavy ? Cfg.HeavyWeights : Cfg.NormalWeights;
	float Total = 0.f;
	for (int32 I = 0; I < 4; ++I)
	{
		Total += W[I] >= 0.f ? W[I] : 0.f;
	}
	if (Total <= 0.f)
	{
		return EBSDeathStyle::Chute;
	}
	float R = BSCrowdVariety::Unit(Id, 83) * Total;
	// Ordre fixe : le tirage ne dépend pas de l'ordre des clés du JSON
	for (int32 I = 0; I < 4; ++I)
	{
		if (W[I] < 0.f)
		{
			continue;
		}
		R -= W[I];
		if (R < 0.f)
		{
			return static_cast<EBSDeathStyle>(I);
		}
	}
	return EBSDeathStyle::Chute;
}

FBSDeathPlan BSEnemyBodyFx::DeathPlan(const FBSDeathConfig& Cfg, int64 Id, const FVector2D& PushIn, const FVector2D& FacingIn, bool bHeavy)
{
	FBSDeathPlan Out;
	if (!Cfg.bPlan)
	{
		return Out;
	}
	FVector2D Push = PushIn;
	float Yaw = 0.f;
	if (Push.SizeSquared() > 0.0001 && FacingIn.SizeSquared() > 0.0001)
	{
		Push = Push.GetSafeNormal();
		// Faire face au tueur : le regard (−Z) vise −Push
		Yaw = BodyWrapPi(FMath::Atan2(static_cast<float>(Push.X), static_cast<float>(Push.Y))
			- FMath::Atan2(static_cast<float>(-FacingIn.X), static_cast<float>(-FacingIn.Y)));
	}
	else
	{
		Push = FVector2D(0.0, 0.0);
	}
	Yaw += BSCrowdVariety::Signed(Id, 41) * FMath::DegreesToRadians(Cfg.YawJitterDeg);
	const float TipMin = FMath::DegreesToRadians(Cfg.TipMinDeg);
	const float TipMax = FMath::DegreesToRadians(Cfg.TipMaxDeg);
	float Tip = FMath::Lerp(TipMin, TipMax, BSCrowdVariety::Unit(Id, 43));
	float Slide = (bHeavy ? Cfg.SlideHeavyM : Cfg.SlideM) * FMath::Lerp(0.7f, 1.15f, BSCrowdVariety::Unit(Id, 47));
	if (bHeavy)
	{
		Tip *= Cfg.HeavyTipMult;
	}
	if (Push.SizeSquared() <= 0.0)
	{
		Slide = 0.f;
	}
	Out.Yaw = Yaw;
	Out.Push = Push;
	Out.SlideM = FMath::Max(Slide, 0.f);
	Out.Tip = Tip;
	Out.SlideS = Cfg.SlideS;
	return Out;
}

FVector2D BSEnemyBodyFx::ReactLean(const FBSHitBodyConfig& Cfg, const FVector& PushLocal, bool bHeavy, bool bArea)
{
	if (!Cfg.bReact)
	{
		return FVector2D(0.0, 0.0);
	}
	const float Amp = bArea ? Cfg.ReactArea : (bHeavy ? Cfg.ReactHeavy : Cfg.ReactLight);
	// rotation.x > 0 : le haut du corps part vers +Z (l'arrière) ; rotation.z > 0 : vers −X (la gauche)
	const FVector2D Dir(PushLocal.Z, -PushLocal.X);
	if (FVector2D(PushLocal.Z, PushLocal.X).Size() > 0.01)
	{
		return Dir.GetSafeNormal() * Amp;
	}
	return FVector2D(Amp, 0.0);
}

FVector BSEnemyBodyFx::RecoilOffset(const FBSHitBodyConfig& Cfg, const FVector& PushLocal, bool bHeavy, bool bArea, bool bElite)
{
	const FVector Flat(PushLocal.X, 0.0, PushLocal.Z);
	if (!Cfg.bRecoil || Flat.Size() < 1e-3)
	{
		return FVector::ZeroVector;
	}
	float Amount = bArea ? Cfg.RecoilArea : (bHeavy ? Cfg.RecoilHeavy : Cfg.RecoilLight);
	if (bElite)
	{
		Amount *= Cfg.RecoilEliteMult;
	}
	Amount = FMath::Clamp(Amount, 0.f, Cfg.RecoilMaxM);
	return Flat.GetSafeNormal() * Amount + FVector(0.0, 1.0, 0.0) * Amount * Cfg.RecoilLift;
}

void FBSHitBody::FChannel::Start(const FVector& Target, float In, float Back)
{
	From = Value;
	Peak = Target;
	Age = 0.f;
	InS = FMath::Max(In, 0.001f);
	BackS = FMath::Max(Back, 0.001f);
	bActive = true;
}

void FBSHitBody::FChannel::Tick(float Dt)
{
	if (!bActive)
	{
		return;
	}
	Age += Dt;
	if (Age < InS)
	{
		Value = From + (Peak - From) * (Age / InS);
		return;
	}
	const float U = (Age - InS) / BackS;
	if (U >= 1.f)
	{
		Value = FVector::ZeroVector;
		bActive = false;
		return;
	}
	Value = Peak * (1.f - BSEnemyBodyFx::BackOut(U));
}

void FBSHitBody::Kick(const FBSHitBodyConfig& Cfg, const FVector& PushLocal, bool bHeavy, bool bArea, bool bElite)
{
	if (Cfg.bReact)
	{
		const FVector2D L = BSEnemyBodyFx::ReactLean(Cfg, PushLocal, bHeavy, bArea);
		Lean.Start(FVector(L.X, L.Y, 0.0), Cfg.ReactInS, Cfg.ReactBackS);
	}
	const FVector R = BSEnemyBodyFx::RecoilOffset(Cfg, PushLocal, bHeavy, bArea, bElite);
	if (R.SizeSquared() > 0.0)
	{
		Recoil.Start(R, Cfg.RecoilInS, Cfg.RecoilBackS);
	}
}

void FBSHitBody::Tick(float Dt)
{
	Lean.Tick(Dt);
	Recoil.Tick(Dt);
}

FBSCorpseStage FBSCorpseStage::Make(const FBSDeathConfig& Cfg, int64 Id, const FVector2D& PushIn, const FVector2D& Facing, bool bHeavy,
	float VisualScale)
{
	FBSCorpseStage S;
	S.Plan = BSEnemyBodyFx::DeathPlan(Cfg, Id, PushIn, Facing, bHeavy);
	S.Style = BSEnemyBodyFx::DeathStyle(Cfg, Id, bHeavy);
	const FBSDeathStyleParams& P = Cfg.Styles[static_cast<int32>(S.Style)];
	S.Push = S.Plan.Push;
	S.Slide = S.Plan.SlideM * P.SlideMult;
	S.Tip = FMath::Abs(S.Plan.Tip) * P.TipMult;
	S.SlideS = FMath::Max(S.Plan.SlideS * P.TimeMult, 0.01f);
	S.Yaw = S.Plan.Yaw + BSCrowdVariety::Signed(Id, 89) * FMath::DegreesToRadians(P.SpinDeg);
	if (S.Style == EBSDeathStyle::Avant)
	{
		S.Tip = -S.Tip; // face au sol
	}
	if (S.Style == EBSDeathStyle::Agonie)
	{
		// La machine refuse de tomber : geste ralenti et secousses, puis la chute reprend à son allure
		S.Delay = P.HoldS;
		S.Slow = FMath::Clamp(P.ClipSlow, 0.05f, 1.f);
		S.Extra = S.Delay * (1.f - S.Slow);
		S.ShakeM = P.ShakeM;
		S.ShakeHz = P.ShakeHz;
	}
	S.Lift = P.LiftM * VisualScale;
	return S;
}

FBSCorpseFrame FBSCorpseStage::At(float T) const
{
	FBSCorpseFrame F;
	F.Yaw = Yaw;
	if (Slide > 0.f)
	{
		F.Slide = Push * Slide * BSEnemyBodyFx::CubicOut((T - Delay) / SlideS);
	}
	if (Lift > 0.f)
	{
		// Projeté : arc soulevé puis retombée, le temps de la glissade
		const float Up = SlideS * 0.4f;
		F.Lift = T < Up ? Lift * BSEnemyBodyFx::QuadOut(T / Up) : Lift * (1.f - BSEnemyBodyFx::QuadIn((T - Up) / (SlideS * 0.6f)));
	}
	if (FMath::Abs(Tip) > 0.0001f)
	{
		F.TipK = BSEnemyBodyFx::QuadOut((T - Delay) / (SlideS * 1.6f));
	}
	if (Delay > 0.f && T < Delay)
	{
		const float U = FMath::Max(T, 0.f) / Delay;
		const float A = ShakeM * (1.f - U * 0.5f);
		F.Shake = FVector2D(FMath::Sin(U * Delay * ShakeHz * 2.f * PI) * A, FMath::Cos(U * Delay * ShakeHz * 0.7f * 2.f * PI) * A * 0.6f);
		F.ClipRate = Slow;
	}
	return F;
}
