#include "PvP/BSPvpEndShow.h"

#include "PvP/BSPvpMatchState.h"

namespace BSPvpEndShowImpl
{
	constexpr double ChestM = 1.15;
	constexpr double Deg = 3.14159265358979 / 180.0;

	/** Repère de Godot (m) vers Unreal (cm). */
	FVector ToCm(const FVector& G) { return FVector(-G.Z, G.X, G.Y) * 100.0; }
	/** Tour autour de la verticale de Godot : positif vers la droite de Dir. */
	FVector Turn(const FVector& Dir, double AngleDeg)
	{
		const double C = FMath::Cos(AngleDeg * Deg);
		const double S = FMath::Sin(AngleDeg * Deg);
		return FVector(Dir.X * C - Dir.Z * S, 0.0, Dir.X * S + Dir.Z * C);
	}
}

FBSPvpEndShowConfig FBSPvpEndShowConfig::Load(const IBSPvpNumbers& Data)
{
	FBSPvpEndShowConfig C;
	const auto F = [&Data](const FString& Key, float& InOut) { double V = 0.0; if (Data.Number(Key, V)) { InOut = static_cast<float>(V); } };
	const auto S = [&Data](const TCHAR* Key, FString& InOut) { FString V; if (Data.Text(FString(Key), V)) { InOut = V; } };
	F(TEXT("camera.fanal_m"), C.FanalM);
	F(TEXT("camera.angle_deg"), C.AngleDeg);
	F(TEXT("camera.eye_m"), C.EyeM);
	F(TEXT("camera.fov"), C.FovDeg);
	F(TEXT("camera.pitch_deg"), C.PitchDeg);
	F(TEXT("camera.table_pitch_deg"), C.TablePitchDeg);
	F(TEXT("camera.table_delay_s"), C.TableDelayS);
	F(TEXT("camera.table_move_s"), C.TableMoveS);
	F(TEXT("camera.fanal_px"), C.FanalPx);
	F(TEXT("camera.push_m"), C.PushM);
	F(TEXT("camera.push_s"), C.PushS);
	F(TEXT("clip_gap_s"), C.ClipGapS);
	F(TEXT("title_delay_s"), C.TitleDelayS);
	F(TEXT("camera.table_fov"), C.TableFovDeg);
	F(TEXT("light.in_s"), C.LightInS);
	F(TEXT("light.key_white"), C.KeyWhite);
	S(TEXT("light.flame"), C.Flame);
	S(TEXT("light.moon"), C.Moon);
	const TCHAR* Names[3] = {TEXT("won"), TEXT("lost"), TEXT("draw")};
	for (int32 I = 0; I < 3; ++I)
	{
		FBSPvpEndMood& M = C.Moods[I];
		const FString Root = FString(Names[I]) + FString(TEXT("."));
		F(Root + TEXT("key"), M.Key);
		F(Root + TEXT("rim"), M.Rim);
		F(Root + TEXT("wash"), M.Wash);
		F(Root + TEXT("saturation"), M.Saturation);
		F(Root + TEXT("shade"), M.Shade);
		F(Root + TEXT("vignette"), M.Vignette);
		F(Root + TEXT("clip_s"), M.ClipS);
		for (const FString& Child : Data.Children(Root + TEXT("places")))
		{
			const FString At = Root + TEXT("places.") + Child;
			FBSPvpEndPlace& P = M.Places.AddDefaulted_GetRef();
			F(At + TEXT(".px"), P.Px);
			F(At + TEXT(".m"), P.DepthM);
			F(At + TEXT(".turn_deg"), P.TurnDeg);
			float Down = 0.f;
			F(At + TEXT(".down"), Down);
			P.bDown = Down > 0.5f;
		}
	}
	return C;
}

FBSPvpEndShow::FBSPvpEndShow(const FBSPvpEndShowConfig& InCfg, EBSPvpEndResult InResult, const FVector2D& Fanal) : Cfg(InCfg), Result(InResult)
{
	using namespace BSPvpEndShowImpl;
	Tower = FVector(Fanal.X, 0.0, Fanal.Y);
	const FVector ToCenter = FVector(-Fanal.X, 0.0, -Fanal.Y).GetSafeNormal();
	Eye = Tower + Turn(ToCenter, Fanal.X < 0.0 ? Cfg.AngleDeg : -Cfg.AngleDeg) * static_cast<double>(Cfg.FanalM) + FVector(0.0, Cfg.EyeM, 0.0);
	const FVector ToTower = FVector(Tower.X - Eye.X, 0.0, Tower.Z - Eye.Z).GetSafeNormal();
	const double PerPx = FMath::Tan(Cfg.FovDeg * 0.5 * Deg) / 540.0;
	Ahead = Turn(ToTower, -FMath::Atan2(Cfg.FanalPx * PerPx, 1.0) / Deg);
}

FVector FBSPvpEndShow::Ray(float Px) const
{
	using namespace BSPvpEndShowImpl;
	const double PerPx = FMath::Tan(Cfg.FovDeg * 0.5 * Deg) / 540.0;
	return Ahead + Turn(Ahead, 90.0) * (static_cast<double>(Px) * PerPx);
}

FBSPvpLobbyShow::FView FBSPvpEndShow::View() const
{
	using namespace BSPvpEndShowImpl;
	FBSPvpLobbyShow::FView Out;
	const float T = bMotion ? FMath::Clamp(Age / FMath::Max(Cfg.PushS, 0.01f), 0.f, 1.f) : 1.f;
	const double Left = static_cast<double>((1.f - T) * (1.f - T) * Cfg.PushM); // elle arrive en douceur à sa place
	Out.Eye = ToCm(Eye - Ahead * Left);
	const float Raised = bMotion ? Table * Table * (3.f - 2.f * Table) : 1.f;
	const double P = FMath::Lerp(Cfg.PitchDeg, Cfg.TablePitchDeg, Raised) * Deg;
	Out.Forward = ToCm(Ahead * FMath::Cos(P) + FVector(0.0, FMath::Sin(P), 0.0)).GetSafeNormal();
	Out.VerticalFovDeg = FMath::Lerp(Cfg.FovDeg, Cfg.TableFovDeg, Raised);
	return Out;
}

TArray<int32> FBSPvpEndShow::Standing(EBSPvpEndResult Of, int32 LocalSlot)
{
	// Emplacements 1 et 3 contre 2 et 4 : l'allié est à deux places
	const int32 Mate = LocalSlot > 2 ? LocalSlot - 2 : LocalSlot + 2;
	const int32 Foe = LocalSlot % 2 == 1 ? 2 : 1;
	if (Of == EBSPvpEndResult::Won) { return {LocalSlot, Mate}; }
	if (Of == EBSPvpEndResult::Lost) { return {Foe, Foe + 2, LocalSlot, Mate}; }
	return {LocalSlot, Mate, Foe, Foe + 2};
}

TArray<FBSPvpEndActor> FBSPvpEndShow::Actors(int32 LocalSlot) const
{
	using namespace BSPvpEndShowImpl;
	TArray<FBSPvpEndActor> Out;
	const TArray<int32> Slots = Standing(Result, LocalSlot);
	for (int32 I = 0; I < Slots.Num() && I < Mood().Places.Num(); ++I)
	{
		const FBSPvpEndPlace& P = Mood().Places[I];
		const FVector Feet = FVector(Eye.X, 0.0, Eye.Z) + Ray(P.Px) * static_cast<double>(P.DepthM);
		const FVector Chest = Feet + FVector(0.0, ChestM, 0.0);
		const FVector ToEye = FVector(Eye.X - Feet.X, 0.0, Eye.Z - Feet.Z).GetSafeNormal();
		FBSPvpEndActor& A = Out.AddDefaulted_GetRef();
		A.Slot = Slots[I];
		A.bMine = BSPvpTeams::ForSlot(A.Slot) == BSPvpTeams::ForSlot(LocalSlot);
		A.bDown = P.bDown;
		A.Feet = ToCm(Feet);
		A.Facing = ToCm(Turn(ToEye, P.TurnDeg)).GetSafeNormal();
		// Face : de trois quarts haut, côté caméra. Contre-jour : derrière lui, côté Fanal
		const double Side = P.Px < Cfg.FanalPx ? 1.0 : -1.0;
		A.Key.From = ToCm(Chest + ToEye * 2.8 + Turn(ToEye, -90.0) * (1.6 * Side) + FVector(0.0, 2.2, 0.0));
		A.Key.To = ToCm(Chest);
		A.Key.RangeM = 8.f;
		A.Key.HalfAngleDeg = 24.f;
		A.Rim.From = ToCm(Chest - ToEye * 2.4 + Turn(ToEye, -90.0) * (0.9 * Side) + FVector(0.0, 1.9, 0.0));
		A.Rim.To = ToCm(Chest + FVector(0.0, 0.2, 0.0));
		A.Rim.RangeM = 7.f;
		A.Rim.HalfAngleDeg = 32.f;
	}
	return Out;
}

FVector FBSPvpEndShow::LabelPoint(const FBSPvpEndActor& A)
{
	return A.bDown ? A.Feet - A.Facing * 100.0 + FVector(0.0, 0.0, 52.0) : A.Feet + FVector(0.0, 0.0, 214.0);
}

FBSMenuPoint FBSPvpEndShow::PointAt(const FVector& P) const
{
	const FBSPvpLobbyShow::FView V = View();
	const FVector Right = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), V.Forward).GetSafeNormal();
	const FVector Up = FVector::CrossProduct(V.Forward, Right);
	const FVector D = P - V.Eye;
	const double Z = FMath::Max(FVector::DotProduct(D, V.Forward), 1.0) * FMath::Tan(V.VerticalFovDeg * 0.5 * BSPvpEndShowImpl::Deg) / 540.0;
	return FBSMenuPoint{static_cast<float>(FVector::DotProduct(D, Right) / Z), static_cast<float>(540.0 - FVector::DotProduct(D, Up) / Z)};
}

bool FBSPvpEndShow::TakesClip()
{
	if (bClipDone || Mood().ClipS < 0.f || Age < Mood().ClipS) { return false; }
	bClipDone = true;
	return true;
}

FVector FBSPvpEndShow::WashPoint() const
{
	const FVector Back = FVector(Eye.X - Tower.X, 0.0, Eye.Z - Tower.Z).GetSafeNormal();
	return BSPvpEndShowImpl::ToCm(Tower + Back * 6.5 + FVector(0.0, 3.2, 0.0));
}
