#include "PvP/BSPvpLobbyShow.h"

namespace BSPvpLobbyShowImpl
{
	/** Vitesse des lumières d'appoint (énergie par seconde), hauteur du buste éclairé (m). */
	constexpr float FocusRate = 14.f;
	constexpr double ChestM = 1.1;

	/** Repère de Godot (m) vers Unreal (cm), comme BSArenaSpace::ToUnreal. */
	FVector ToWorld(const FVector& G) { return FVector(-G.Z, G.X, G.Y) * 100.0; }
	FVector Flat(const FVector& V) { return FVector(V.X, 0.0, V.Z).GetSafeNormal(); }
	/** Droite d'une direction, dans le repère de Godot (y vers le haut) : direction × haut. */
	FVector RightOf(const FVector& Dir) { return FVector(-Dir.Z, 0.0, Dir.X).GetSafeNormal(); }
	FVector Chest(const FVector2D& Place) { return FVector(Place.X, ChestM, Place.Y); }
}

FBSPvpLobbyShowConfig FBSPvpLobbyShowConfig::Load(const IBSPvpNumbers& Hud)
{
	FBSPvpLobbyShowConfig C;
	const FString Root = TEXT("pvp_menus.lobby.stage.");
	const auto N = [&Hud, &Root](const FString& Key, double Default) { double V = Default; return Hud.Number(Root + Key, V) ? V : Default; };
	const auto F = [&N](const TCHAR* Key, float& InOut) { InOut = static_cast<float>(N(FString(Key), static_cast<double>(InOut))); };
	const auto V3 = [&N](const TCHAR* Key, FVector& InOut)
	{
		const FString K(Key);
		InOut = FVector(N(K + TEXT(".0"), InOut.X), N(K + TEXT(".1"), InOut.Y), N(K + TEXT(".2"), InOut.Z));
	};
	const auto V2 = [&N](const TCHAR* Key, FVector2D& InOut)
	{
		const FString K(Key);
		InOut = FVector2D(N(K + TEXT(".0"), InOut.X), N(K + TEXT(".1"), InOut.Y));
	};
	V3(TEXT("camera"), C.Camera);
	V3(TEXT("aim"), C.Aim);
	F(TEXT("fov"), C.FovDeg);
	V2(TEXT("mine.0"), C.Places[0]);
	V2(TEXT("theirs.0"), C.Places[1]);
	V2(TEXT("mine.1"), C.Places[2]);
	V2(TEXT("theirs.1"), C.Places[3]);
	F(TEXT("turn_mine"), C.TurnMine);
	F(TEXT("turn_theirs"), C.TurnTheirs);
	F(TEXT("rim_light"), C.RimLight);
	F(TEXT("focus_light"), C.FocusLight);
	F(TEXT("unfocus_k"), C.UnfocusK);
	F(TEXT("fanal_light"), C.FanalLight);
	F(TEXT("fanal_range"), C.FanalRangeM);
	F(TEXT("fanal_light_h"), C.FanalLightH);
	F(TEXT("fanal_halo_m"), C.HaloM);
	F(TEXT("fanal_halo_h"), C.HaloH);
	F(TEXT("fanal_halo_alpha"), C.HaloAlpha);
	F(TEXT("charge_boost"), C.ChargeBoost);
	F(TEXT("charge_creep_m"), C.ChargeCreepM);
	F(TEXT("swap_s"), C.SwapS);
	F(TEXT("swap_flash"), C.SwapFlash);
	F(TEXT("ignite_s"), C.IgniteS);
	V3(TEXT("dive"), C.Dive);
	F(TEXT("dive_fov"), C.DiveFovDeg);
	F(TEXT("silhouette_rim"), C.SilhouetteRim);
	FString Dark;
	if (Hud.Text(Root + FString(TEXT("silhouette")), Dark)) { C.Silhouette = Dark; }
	return C;
}

FBSPvpLobbyShow::FBSPvpLobbyShow(const FBSPvpLobbyShowConfig& InCfg) : Cfg(InCfg) {}

void FBSPvpLobbyShow::Update(float Dt, float Charge, int32 Focused)
{
	using namespace BSPvpLobbyShowImpl;
	TimeS += Dt;
	ChargeK = bIgnited ? 1.f : FMath::Clamp(Charge, 0.f, 1.f);
	if (bIgnited) { IgniteAge += Dt; }
	for (int32 I = 0; I < 4; ++I)
	{
		const float Want = Cfg.FocusLight * (I + 1 == Focused ? 1.f : Cfg.UnfocusK) + Swap[I] * Cfg.SwapFlash;
		Focus[I] += FMath::Clamp(Want - Focus[I], -FocusRate * Dt, FocusRate * Dt);
		Swap[I] = FMath::Max(Swap[I] - Dt / FMath::Max(Cfg.SwapS, 0.01f), 0.f);
	}
}

void FBSPvpLobbyShow::Ignite()
{
	if (bIgnited) { return; }
	bIgnited = true;
	CreepAt = Cfg.ChargeCreepM * ChargeK;
	ChargeK = 1.f;
}

FVector FBSPvpLobbyShow::Forward() const { return (Cfg.Aim - Cfg.Camera).GetSafeNormal(); }

FBSPvpLobbyShow::FView FBSPvpLobbyShow::View() const
{
	using namespace BSPvpLobbyShowImpl;
	const FVector Ahead = Forward();
	const FVector Right = RightOf(Ahead);
	// Haut de l'objectif : droite × avant (repère droitier)
	const FVector Up = FVector::CrossProduct(Right, Ahead);
	FVector Eye = Cfg.Camera;
	FView Out;
	Out.VerticalFovDeg = Cfg.FovDeg;
	if (bMotion)
	{
		const float T = bIgnited ? FMath::Clamp(IgniteAge / FMath::Max(Cfg.IgniteS, 0.01f), 0.f, 1.f) : 0.f;
		const float K = T * T * T * T;
		const double Side = 0.04 * static_cast<double>(FMath::Sin(TimeS * 0.6f)) * static_cast<double>(1.f - K);
		const double Creep = static_cast<double>(bIgnited ? CreepAt : Cfg.ChargeCreepM * ChargeK) * static_cast<double>(1.f - K);
		Eye = Eye + Right * (Side + Cfg.Dive.X * K) + Up * (Cfg.Dive.Y * K) + Ahead * (Creep - Cfg.Dive.Z * K);
		Out.VerticalFovDeg += Cfg.DiveFovDeg * K;
	}
	Out.Eye = ToWorld(Eye);
	Out.Forward = ToWorld(Ahead).GetSafeNormal();
	return Out;
}

float FBSPvpLobbyShow::FanalEnergy(bool bMine) const
{
	const float Flicker = 1.f + 0.06f * FMath::Sin(TimeS * 7.3f + (bMine ? 1.7f : 0.f)) + 0.04f * FMath::Sin(TimeS * 13.1f);
	return Cfg.FanalLight * (bMotion ? Flicker : 1.f) * (1.f + ChargeK * Cfg.ChargeBoost);
}

float FBSPvpLobbyShow::Scale(int32 Slot) const
{
	if (!bMotion) { return 1.f; }
	const float Left = Swap[Slot - 1];
	return 0.9f + 0.1f * (1.f - Left * Left * Left);
}

FVector FBSPvpLobbyShow::Feet(int32 Slot) const
{
	const FVector2D& P = Cfg.Places[Slot - 1];
	return BSPvpLobbyShowImpl::ToWorld(FVector(P.X, 0.0, P.Y));
}

FVector FBSPvpLobbyShow::Facing(int32 Slot) const
{
	using namespace BSPvpLobbyShowImpl;
	const FVector2D& P = Cfg.Places[Slot - 1];
	const FVector Here(P.X, 0.0, P.Y);
	const FVector ToCenter = Flat(FVector(0.0, 0.0, 0.0) - Here);
	const FVector ToEye = Flat(Cfg.Camera - Here);
	// Tour à plat du centre vers la caméra, par le plus court
	const double From = FMath::Atan2(ToCenter.Z, ToCenter.X);
	double Turn = FMath::Atan2(ToEye.Z, ToEye.X) - From;
	const double Full = 6.283185307179586;
	if (Turn > Full * 0.5) { Turn -= Full; }
	if (Turn < -Full * 0.5) { Turn += Full; }
	const double Angle = From + Turn * static_cast<double>(FMath::Clamp(IsMine(Slot) ? Cfg.TurnMine : Cfg.TurnTheirs, 0.f, 1.f));
	return ToWorld(FVector(FMath::Cos(Angle), 0.0, FMath::Sin(Angle))).GetSafeNormal();
}

FBSPvpLobbySpot FBSPvpLobbyShow::FocusSpot(int32 Slot) const
{
	using namespace BSPvpLobbyShowImpl;
	const FVector At = Chest(Cfg.Places[Slot - 1]);
	const FVector ToEye = Flat(Cfg.Camera - At);
	FBSPvpLobbySpot S;
	S.From = ToWorld(At + ToEye * 2.6 + FVector(0.0, 3.0, 0.0) + RightOf(ToEye) * 1.2);
	S.To = ToWorld(At);
	S.RangeM = IsMine(Slot) ? 9.f : 14.f;
	S.HalfAngleDeg = 26.f;
	return S;
}

FBSPvpLobbySpot FBSPvpLobbyShow::RimSpot(int32 Slot) const
{
	using namespace BSPvpLobbyShowImpl;
	const FVector At = Chest(Cfg.Places[Slot - 1]);
	FBSPvpLobbySpot S;
	S.From = ToWorld(At - Flat(Cfg.Camera - At) * 2.4 + FVector(0.0, 2.6, 0.0));
	S.To = ToWorld(At);
	S.RangeM = 8.f;
	S.HalfAngleDeg = 30.f;
	return S;
}
