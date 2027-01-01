#include "Vfx/BSVfxDanger.h"

#include "Vfx/BSVfxTypes.h"

namespace BSVfxDangerDetail
{
	struct FState
	{
		FBSDangerPalette Palette;
		EBSColorblindMode Mode = EBSColorblindMode::None;
	};

	FState& State()
	{
		static FState One;
		return One;
	}

	float ToSrgb(float C)
	{
		const float V = FMath::Clamp(C, 0.f, 1.f);
		return V <= 0.0031308f ? V * 12.92f : 1.055f * FMath::Pow(V, 1.f / 2.4f) - 0.055f;
	}

	/** Vrai si Raw est une couleur de danger : Out reçoit sa traduction, opaque. */
	bool Translate(const FLinearColor& Raw, FLinearColor& Out)
	{
		const FState& S = State();
		const FBSRgb C{ToSrgb(Raw.R), ToSrgb(Raw.G), ToSrgb(Raw.B)};
		if (S.Palette.RoleOf(C) < 0)
		{
			return false;
		}
		Out = BSVfxMath::ToLinear(S.Palette.Adapt(C, S.Mode));
		return true;
	}
}

bool BSVfxDanger::ReadPalette(const FBSFlatJson& Feedback, FBSDangerPalette& Out, TArray<FString>& OutErrors)
{
	const TCHAR* Roles[FBSDangerPalette::RoleCount] = {TEXT("melee"), TEXT("ranged"), TEXT("fire"), TEXT("lightning"), TEXT("rift")};
	const TCHAR* Modes[3] = {TEXT("palettes.protanopia."), TEXT("palettes.deuteranopia."), TEXT("palettes.tritanopia.")};
	const FString Head = TEXT("colorblind.");
	FBSDangerPalette Read;
	bool bOk = true;
	const auto Need = [&](const FString& Key, bool bFound)
	{
		if (!bFound)
		{
			OutErrors.Add(FString(TEXT("feedback.json > ")) + Key);
			bOk = false;
		}
	};
	Need(Head + TEXT("match_tolerance"), Feedback.Number(Head + TEXT("match_tolerance"), Read.Tolerance));
	for (int32 R = 0; R < FBSDangerPalette::RoleCount; ++R)
	{
		const FString Base = Head + TEXT("base.") + Roles[R];
		Need(Base, BSVfxMath::ParseHex(Feedback.TextOr(Base, FString()), Read.Base[R]));
		for (int32 M = 0; M < 3; ++M)
		{
			const FString Key = Head + Modes[M] + Roles[R];
			Need(Key, BSVfxMath::ParseHex(Feedback.TextOr(Key, FString()), Read.Modes[M][R]));
		}
	}
	if (bOk)
	{
		Out = Read;
	}
	return bOk;
}

void BSVfxDanger::Set(const FBSDangerPalette& Palette, EBSColorblindMode InMode)
{
	BSVfxDangerDetail::State().Palette = Palette;
	BSVfxDangerDetail::State().Mode = InMode;
}

EBSColorblindMode BSVfxDanger::Mode()
{
	return BSVfxDangerDetail::State().Mode;
}

FLinearColor BSVfxDanger::Seen(const FLinearColor& Raw)
{
	FLinearColor Out;
	if (Mode() == EBSColorblindMode::None || !BSVfxDangerDetail::Translate(Raw, Out))
	{
		return Raw;
	}
	Out.A = Raw.A;
	return Out;
}

FLinearColor BSVfxDanger::SeenZone(const FLinearColor& Raw)
{
	if (Mode() == EBSColorblindMode::None)
	{
		return Raw;
	}
	FLinearColor Out;
	if (!BSVfxDangerDetail::Translate(Raw, Out))
	{
		const float Force = FMath::Max(Raw.R, FMath::Max(Raw.G, Raw.B));
		if (Force < 0.0001f || !BSVfxDangerDetail::Translate(FLinearColor(Raw.R / Force, Raw.G / Force, Raw.B / Force), Out))
		{
			return Raw;
		}
		Out = FLinearColor(Out.R * Force, Out.G * Force, Out.B * Force);
	}
	Out.A = Raw.A;
	return Out;
}

FLinearColor BSVfxDanger::Arrival(const FString& TypeId)
{
	if (TypeId == TEXT("tireur"))
	{
		return BSVfxMath::ToLinear(FBSRgb{0.4f, 1.f, 0.3f});
	}
	if (TypeId == TEXT("petard") || TypeId == TEXT("fissureur"))
	{
		return BSVfxMath::ToLinear(FBSRgb{1.f, 0.55f, 0.1f});
	}
	if (TypeId == TEXT("arpenteur"))
	{
		return BSVfxMath::ToLinear(FBSRgb{0.61f, 0.3f, 1.f}); // Faille
	}
	if (TypeId == TEXT("soigneur"))
	{
		return BSVfxMath::ToLinear(FBSRgb{0.91f, 1.f, 0.96f}); // aucune attaque : pas de couleur de danger
	}
	return BSVfxMath::ToLinear(FBSRgb{1.f, 0.2f, 0.1f});
}
