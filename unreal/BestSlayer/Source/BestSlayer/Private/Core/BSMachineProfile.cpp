#include "Core/BSMachineProfile.h"

bool FBSMachineRules::Load(const FBSFlatJson& Json, TArray<FString>& OutErrors)
{
	Tiers.Reset();
	const int32 Count = Json.ArrayNum(TEXT("profils"));
	for (int32 I = 0; I < Count; ++I)
	{
		const FString Row = FBSFlatJson::Key(TEXT("profils"), I);
		const auto K = [&Row](const TCHAR* Field) { return FBSFlatJson::Key(Row, FString(Field)); };
		FTier T;
		T.Id = Json.TextOr(K(TEXT("id")), FString());
		T.MinGpu = Json.NumberOr(K(TEXT("indice")), T.MinGpu);
		T.Quality = FMath::Clamp(Json.IntOr(K(TEXT("qualite")), T.Quality), 0, 3);
		T.bRays = Json.BoolOr(K(TEXT("rayons")), T.bRays);
		// Un float ne vaut pas 0,85 pile : arrondi, pour que le fichier du joueur garde un nombre court
		T.Scale = static_cast<double>(FMath::RoundToInt(Json.NumberOr(K(TEXT("finesse")), 1.f) * 100.f)) / 100.0;
		T.Lines = Json.IntOr(K(TEXT("lignes")), T.Lines);
		if (Tiers.Num() > 0 && T.MinGpu <= Tiers[Tiers.Num() - 1].MinGpu) { OutErrors.Add(FString(TEXT("profils_machine.json > ")) + Row + TEXT(" : les indices doivent monter")); }
		Tiers.Add(T);
	}
	if (Tiers.Num() == 0) { OutErrors.Add(FString(TEXT("profils_machine.json > profils manque : l'image garde ses réglages de départ"))); }
	SixtyQuality = Json.IntOr(TEXT("soixante.qualite_max"), SixtyQuality);
	SixtyLines = Json.IntOr(TEXT("soixante.lignes_max"), SixtyLines);
	WeakCpu = Json.NumberOr(TEXT("processeur_faible"), WeakCpu);
	return Tiers.Num() > 0;
}

const FBSMachineRules::FTier* FBSMachineRules::TierOf(const FBSMachineReading& Machine) const
{
	const FTier* Out = nullptr;
	for (const FTier& T : Tiers)
	{
		const bool bFits = Machine.Gpu < 0.f ? !T.bRays : T.MinGpu <= Machine.Gpu;
		if (Out == nullptr || bFits) { Out = &T; }
	}
	return Out;
}

void FBSMachineRules::Apply(FBSGameSettings& S, int32 Profile, const FBSMachineReading& Machine) const
{
	S.Profile = Profile;
	const FTier* Mine = TierOf(Machine);
	if (Profile == EBSImageProfile::Custom || Mine == nullptr) { return; }
	S.Quality = Mine->Quality;
	S.bHardwareRays = Mine->bRays;
	S.RenderScale = Mine->Scale;
	S.RenderLines = Mine->Lines;
	S.bNativeResolution = false;
	S.bTemporalAA = true;
	S.bAmbientOcclusion = true;
	S.bGlow = true;
	S.Shadows = -1;
	S.Effects = -1;
	S.Textures = -1;
	S.ViewDistance = -1;
	S.Reflections = -1;
	S.GlobalLight = -1;
	S.bAdaptive = true;
	if (Profile == EBSImageProfile::Sixty)
	{
		S.Quality = FMath::Min(S.Quality, SixtyQuality);
		S.RenderLines = FMath::Min(S.RenderLines, SixtyLines);
		S.bHardwareRays = false;
	}
	else if (Profile == EBSImageProfile::Beauty)
	{
		S.Quality = 3;
		S.bHardwareRays = true;
		S.RenderScale = 1.0;
		S.RenderLines = Machine.ScreenLines > 1080 ? FMath::Max(S.RenderLines, 1440) : S.RenderLines;
	}
	if (Machine.Cpu >= 0.f && Machine.Cpu < WeakCpu && Profile != EBSImageProfile::Beauty && S.Quality >= 1)
	{
		S.Shadows = S.Quality >= 2 ? 1 : 0;
		S.Effects = S.Shadows;
	}
	S.bHardwareRays = S.bHardwareRays && Machine.bRays;
}

bool FBSMachineRules::StepDown(FBSGameSettings& S) const
{
	for (int32 I = Tiers.Num() - 1; I >= 0; --I)
	{
		const FTier& T = Tiers[I];
		const bool bLighter = T.Quality < S.Quality || (T.Quality == S.Quality && ((S.bHardwareRays && !T.bRays) || T.Lines < S.RenderLines || T.Scale < S.RenderScale - 0.001));
		if (!bLighter) { continue; }
		S.Quality = T.Quality;
		S.bHardwareRays = S.bHardwareRays && T.bRays;
		S.RenderScale = FMath::Min(S.RenderScale, T.Scale);
		S.RenderLines = FMath::Min(S.RenderLines, T.Lines);
		return true;
	}
	return false;
}

bool BSMachine::SameImage(const FBSGameSettings& A, const FBSGameSettings& B)
{
	return A.Quality == B.Quality && A.bHardwareRays == B.bHardwareRays && FMath::Abs(A.RenderScale - B.RenderScale) < 0.001 && A.RenderLines == B.RenderLines
		&& A.bNativeResolution == B.bNativeResolution && A.bTemporalAA == B.bTemporalAA && A.bAmbientOcclusion == B.bAmbientOcclusion && A.bGlow == B.bGlow
		&& A.Shadows == B.Shadows && A.Effects == B.Effects
		&& A.Textures == B.Textures && A.ViewDistance == B.ViewDistance && A.Reflections == B.Reflections && A.GlobalLight == B.GlobalLight && A.bAdaptive == B.bAdaptive;
}

float BSMachine::TargetFps(int32 FpsCap, bool bVSync, int32 ScreenHz)
{
	float Out = 60.f;
	if (FpsCap > 0) { Out = FMath::Min(Out, static_cast<float>(FpsCap)); }
	// Sous 20 Hz, Windows répond « par défaut » (0 ou 1) et non une fréquence
	if (bVSync && ScreenHz >= 20) { Out = FMath::Min(Out, static_cast<float>(ScreenHz)); }
	return Out;
}

TArray<int32> BSMachine::WindowLines(int32 ScreenLines)
{
	TArray<int32> Out;
	Out.Add(0);
	for (const int32 Lines : {720, 900, 1080, 1440, 2160})
	{
		if (ScreenLines <= 0 || Lines < ScreenLines) { Out.Add(Lines); }
	}
	return Out;
}

int32 BSMachine::WidthFor(int32 Lines, int32 ScreenW, int32 ScreenH)
{
	const float Aspect = ScreenW > 0 && ScreenH > 0 ? static_cast<float>(ScreenW) / static_cast<float>(ScreenH) : 16.f / 9.f;
	return FMath::RoundToInt(static_cast<float>(Lines) * Aspect / 8.f) * 8;
}
