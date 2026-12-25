#include "Presentation/BSBossArrival.h"

namespace BSBossArrivalDetail
{
	constexpr double ArrivalCm = 100.0;

	FBSArrivalEvent SoundAt(const FString& Name, const FVector& At)
	{
		FBSArrivalEvent E;
		E.Kind = EBSArrivalBeat::Sound;
		E.Sound = Name;
		E.At = At;
		return E;
	}

	FBSArrivalEvent ShakeAt(float Trauma, const FVector& At, float KickM)
	{
		FBSArrivalEvent E;
		E.Kind = EBSArrivalBeat::Shake;
		E.Trauma = Trauma;
		E.At = At;
		E.KickM = KickM;
		return E;
	}

	FBSArrivalEvent Fact(EBSArrivalBeat Kind, const FVector& At, float Amount = 0.f)
	{
		FBSArrivalEvent E;
		E.Kind = Kind;
		E.At = At;
		E.Amount = Amount;
		return E;
	}

	float Smooth01(float U)
	{
		const float X = FMath::Clamp(U, 0.f, 1.f);
		return X * X * (3.f - 2.f * X);
	}

	float YawLerp(float From, float To, float U)
	{
		return FMath::UnwindDegrees(From + FMath::UnwindDegrees(To - From) * U);
	}
}

namespace BSBossArrival
{
	FBSFlatJson Overlay(const FBSFlatJson& Json, const FString& Block, const FString& Over)
	{
		const FString Head = Over + TEXT("."), Into = Block + TEXT(".");
		FBSFlatJson New;
		TArray<FString> Gone; // listes remplacées : « arrival.hits. »
		for (const FBSFlatJson::FEntry& E : Json.Entries)
		{
			if (!E.Key.StartsWith(Head)) { continue; }
			FBSFlatJson::FEntry Copy = E;
			Copy.Key = Into + E.Key.Mid(Head.Len(), E.Key.Len() - Head.Len());
			const TCHAR* Chars = *Copy.Key;
			for (int32 I = Into.Len(); I + 1 < Copy.Key.Len(); ++I)
			{
				if (Chars[I] == TEXT('.') && Chars[I + 1] >= TEXT('0') && Chars[I + 1] <= TEXT('9'))
				{
					Gone.Add(Copy.Key.Mid(0, I + 1));
					break;
				}
			}
			New.Entries.Add(Copy);
		}
		FBSFlatJson Out;
		for (const FBSFlatJson::FEntry& E : Json.Entries)
		{
			const bool bReplaced = New.Has(E.Key) || Gone.ContainsByPredicate([&E](const FString& List) { return E.Key.StartsWith(List); });
			if (!bReplaced) { Out.Entries.Add(E); }
		}
		for (const FBSFlatJson::FEntry& E : New.Entries) { Out.Entries.Add(E); }
		return Out;
	}

	EBSArrivalStyle StyleOf(const FBSVfxSheet& Arrival, bool bHasDoor)
	{
		const FString Name = Arrival.Json.TextOr(TEXT("style"), FString());
		if (Name == TEXT("door")) { return bHasDoor ? EBSArrivalStyle::Door : EBSArrivalStyle::None; }
		if (Name == TEXT("leap")) { return EBSArrivalStyle::Leap; }
		if (Name == TEXT("rift")) { return EBSArrivalStyle::Rift; }
		if (Name == TEXT("assemble")) { return EBSArrivalStyle::Assemble; }
		return EBSArrivalStyle::None;
	}

	float GroundRise(float T, float From, float To)
	{
		const float X = To <= From ? (T >= To ? 1.f : 0.f) : FMath::Clamp((T - From) / (To - From), 0.f, 1.f);
		return X * X;
	}

	float WalkEase(float U)
	{
		const float X = FMath::Clamp(U, 0.f, 1.f);
		return X * X * (3.f - 2.f * X) * 0.35f + X * 0.65f;
	}

	void AddPathPoint(TArray<FVector2D>& Path, double AlongCm, double HeightCm)
	{
		constexpr double MaxRiseCm = 25.0;
		if (Path.Num() == 0 || HeightCm - Path.Last().Y <= MaxRiseCm)
		{
			Path.Add(FVector2D(AlongCm, HeightCm));
		}
	}

	double PathHeight(const TArray<FVector2D>& Path, double AlongCm)
	{
		for (int32 I = 1; I < Path.Num(); ++I)
		{
			if (AlongCm < Path[I].X)
			{
				const double Span = FMath::Max(Path[I].X - Path[I - 1].X, 0.01);
				return FMath::Lerp(Path[I - 1].Y, Path[I].Y, FMath::Clamp((AlongCm - Path[I - 1].X) / Span, 0.0, 1.0));
			}
		}
		return Path.Last().Y;
	}

	float LungeEase(float T, float BurstT, float WalkT)
	{
		if (T <= BurstT)
		{
			return 0.f;
		}
		const float X = FMath::Clamp((T - BurstT) / FMath::Max(WalkT - BurstT, 0.01f), 0.f, 1.f);
		return 1.f - (1.f - X) * (1.f - X);
	}

	FVector Arc(const FVector& From, const FVector& To, float ApexCm, float U)
	{
		const float X = FMath::Clamp(U, 0.f, 1.f);
		return From + (To - From) * X + FVector(0, 0, ApexCm * 4.f * X * (1.f - X));
	}

	float Squash(float S, float Dur)
	{
		if (S < 0.f || Dur <= 0.f || S >= Dur)
		{
			return 0.f;
		}
		const float K = S / Dur;
		return FMath::Cos(K * PI * 2.5f) * (1.f - K) * (1.f - K);
	}

	float Opening(float T, const FBSVfxSheet& Arrival)
	{
		if (T < Arrival.N(TEXT("crack_t"), 0.15f))
		{
			return 0.f;
		}
		float V = Arrival.N(TEXT("crack_open"), 0.08f);
		const float From = Arrival.N(TEXT("open.0"), 0.6f);
		const float To = Arrival.N(TEXT("open.1"), 2.f);
		if (T >= From)
		{
			V = FMath::Lerp(V, 1.f, BSBossArrivalDetail::Smooth01((T - From) / FMath::Max(To - From, 0.01f)));
		}
		const float CloseT = Arrival.N(TEXT("close_t"), 4.f);
		if (T >= CloseT)
		{
			V *= 1.f - FMath::Clamp((T - CloseT) / FMath::Max(Arrival.N(TEXT("close_s"), 0.8f), 0.01f), 0.f, 1.f);
		}
		return V;
	}

	float ZoomFov(float SizeM, float DistM, float Share, float MinDeg, float MaxDeg)
	{
		if (SizeM <= 0.f || DistM <= 0.01f || Share <= 0.f)
		{
			return MaxDeg;
		}
		const float Deg = FMath::RadiansToDegrees(2.f * FMath::Atan(SizeM / Share * 0.5f / DistM));
		return FMath::Clamp(Deg, FMath::Min(MinDeg, MaxDeg), MaxDeg);
	}

	bool LookAngles(const FVector& From, const FVector& To, float& OutYaw, float& OutPitch)
	{
		const FVector D = To - From;
		const float Flat = static_cast<float>(FVector(D.X, D.Y, 0.0).Size());
		if (Flat < 0.1f)
		{
			return false;
		}
		OutYaw = YawOf(D);
		OutPitch = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(D.Z), Flat));
		return true;
	}

	float ApproachDeg(float Current, float Target, float K, float Dt)
	{
		return BSBossArrivalDetail::YawLerp(Current, Target, 1.f - FMath::Exp(-FMath::Max(K, 0.f) * FMath::Max(Dt, 0.f)));
	}

	float YawOf(const FVector& Dir)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Dir.Y), static_cast<float>(Dir.X)));
	}
}

void FBSBossArrival::Setup(const FBSVfxSheet& Arrival, float IntroS, const FBSArrivalPlace& InPlace, bool bOwnRoar)
{
	Cfg = Arrival;
	Style = InPlace.bGround ? EBSArrivalStyle::Ground : BSBossArrival::StyleOf(Arrival, InPlace.bDoor);
	Place = InPlace;
	Intro = FMath::Max(IntroS, 0.5f);
	bSelfRoar = bOwnRoar;
	T = 0.f;
	HitIndex = StepIndex = ShockIndex = 0;
	TremorLeft = 0.f;
	Played = 0;
	LiftIndex = SnapIndex = WaitTurn = 0;
	if (Style == EBSArrivalStyle::Assemble)
	{
		if (Place.Scraps.Num() == 0)
		{
			Style = EBSArrivalStyle::None; // rien à assembler : entrée simple
		}
		else
		{
			Build.Setup(Arrival, Place.Scraps, Place.Spot, Place.Facing);
		}
	}
	FVector D = Place.bHero ? Place.Spot - Place.Hero : FVector(0, 0, 0);
	D.Z = 0.0;
	if (D.Size() < 50.0)
	{
		const float Deg = Style == EBSArrivalStyle::Leap || Style == EBSArrivalStyle::Rift ? Cfg.N(TEXT("fallback_deg"), 90.f) : 90.f;
		D = BSVfxMath::Yaw(FVector(1, 0, 0), Deg);
	}
	Away = D.GetSafeNormal();
}

bool FBSBossArrival::Once(int32 Bit, float At)
{
	const uint32 Mask = 1u << Bit;
	if ((Played & Mask) != 0u || T < At)
	{
		return false;
	}
	Played |= Mask;
	return true;
}

void FBSBossArrival::Step(float Dt, TArray<FBSArrivalEvent>& Out)
{
	if (IsDone())
	{
		return;
	}
	T += Dt;
	switch (Style)
	{
	case EBSArrivalStyle::Door: StepDoor(Out); break;
	case EBSArrivalStyle::Leap: StepLeap(Out); break;
	case EBSArrivalStyle::Rift: StepRift(Dt, Out); break;
	case EBSArrivalStyle::Assemble: StepAssemble(Dt, Out); break;
	case EBSArrivalStyle::Ground: StepGround(Dt, Out); break;
	default: break;
	}
}

// --- Porte de forge ---------------------------------------------------------------------------------------------------

int32 FBSBossArrival::HitCount() const
{
	return Cfg.Json.ArrayNum(TEXT("hits"));
}

float FBSBossArrival::Hit(int32 Index, int32 Field) const
{
	return Cfg.N(FBSFlatJson::Key(FBSFlatJson::Key(TEXT("hits"), Index), Field));
}

float FBSBossArrival::BurstT() const
{
	const int32 Count = HitCount();
	return Place.bDoorBroken || Count == 0 ? 0.f : Hit(Count - 1, 0);
}

void FBSBossArrival::WalkWindow(float& OutFrom, float& OutTo) const
{
	const FString Key = Place.bDoorBroken ? TEXT("broken.walk") : TEXT("walk");
	OutFrom = Cfg.N(FBSFlatJson::Key(Key, 0), 3.2f);
	OutTo = Cfg.N(FBSFlatJson::Key(Key, 1), 5.2f) + WalkExtra();
}

float FBSBossArrival::WalkExtra() const
{
	if (Place.WalkScale <= 1.f)
	{
		return 0.f;
	}
	const FString Key = Place.bDoorBroken ? TEXT("broken.walk") : TEXT("walk");
	const float From = Cfg.N(FBSFlatJson::Key(Key, 0), 3.2f), To = Cfg.N(FBSFlatJson::Key(Key, 1), 5.2f);
	return FMath::Clamp((Place.WalkScale - 1.f) * (To - From), 0.f, FMath::Max(Intro - To - Cfg.Json.NumberOr(TEXT("after_walk_s"), 1.4f), 0.f));
}

int32 FBSBossArrival::WalkSteps() const
{
	return FMath::Max(FMath::RoundToInt(static_cast<float>(Cfg.I(TEXT("steps"), 4)) * FMath::Max(Place.WalkScale, 1.f)), 1);
}

void FBSBossArrival::StepDoor(TArray<FBSArrivalEvent>& Out)
{
	using namespace BSBossArrivalDetail;
	const FVector Heart = Place.Sill + FVector(0, 0, 420);
	const int32 Count = HitCount();
	if (!Place.bDoorBroken)
	{
		while (HitIndex < Count && T >= Hit(HitIndex, 0))
		{
			if (HitIndex == Count - 1)
			{
				Out.Add(Fact(EBSArrivalBeat::DoorBurst, Heart, Cfg.N(TEXT("fall_s"), 0.7f)));
				Out.Add(SoundAt(TEXT("porte_arrachee"), Heart));
			}
			else
			{
				FBSArrivalEvent E = Fact(EBSArrivalBeat::DoorStrike, Heart);
				E.Index = HitIndex;
				E.Bomb1 = Hit(HitIndex, 1);
				E.Bomb2 = Hit(HitIndex, 2);
				E.OpenDeg = Hit(HitIndex, 3);
				E.Glow = Hit(HitIndex, 4);
				Out.Add(E);
				Out.Add(SoundAt(FString(TEXT("porte_coup_")) + FString::FromInt(HitIndex + 1), Heart));
			}
			Out.Add(ShakeAt(Hit(HitIndex, 5), Heart, Hit(HitIndex, 6)));
			++HitIndex;
		}
		if (Once(0, Cfg.N(TEXT("creak_t"), 2.35f)))
		{
			Out.Add(SoundAt(TEXT("porte_grincement"), Heart));
			Out.Add(ShakeAt(0.08f, Heart, 0.f));
		}
		if (Count > 0 && HitIndex >= Count && Once(1, BurstT() + Cfg.N(TEXT("fall_s"), 0.7f)))
		{
			const FVector Slab = Place.Sill + Place.Out * (3.0 * ArrivalCm);
			Out.Add(Fact(EBSArrivalBeat::DoorLand, Slab));
			Out.Add(SoundAt(TEXT("porte_chute"), Slab));
			Out.Add(ShakeAt(Cfg.N(TEXT("fall_shake"), 0.5f), Slab, 0.12f));
		}
	}
	float From = 0.f, To = 0.f;
	WalkWindow(From, To);
	const int32 Steps = WalkSteps();
	while (StepIndex < Steps && T >= FMath::Lerp(From, To, static_cast<float>(StepIndex + 1) / (static_cast<float>(Steps) + 0.5f)))
	{
		++StepIndex;
		const FVector At = Pose(0.f).Feet;
		const bool bLast = StepIndex == Steps;
		Out.Add(SoundAt(TEXT("bos_contremaitre_step"), At));
		if (bLast)
		{
			Out.Add(SoundAt(TEXT("boss_slam"), At));
		}
		Out.Add(ShakeAt(Cfg.N(TEXT("step_shake"), 0.16f) * (bLast ? 1.6f : 1.f), At, 0.f));
	}
	if (Once(2, To))
	{
		if (!bSelfRoar)
		{
			Out.Add(SoundAt(TEXT("bos_contremaitre_intro"), Place.Spot));
			Out.Add(ShakeAt(Cfg.N(TEXT("roar_shake"), 0.35f), Place.Spot, 0.f));
		}
		Out.Add(Fact(EBSArrivalBeat::DoorSettle, Heart, Cfg.N(TEXT("settle_s"), 1.8f)));
	}
}

// --- Saut géant -------------------------------------------------------------------------------------------------------

void FBSBossArrival::StepLeap(TArray<FBSArrivalEvent>& Out)
{
	using namespace BSBossArrivalDetail;
	const float Land = Cfg.N(TEXT("land_t"), 2.2f);
	if (Once(0, Cfg.N(TEXT("launch_t"), 0.6f)))
	{
		Out.Add(SoundAt(TEXT("crachat_saut"), Pose(0.f).Feet));
	}
	if (Once(1, Land - Cfg.N(TEXT("whistle_lead_s"), 1.5f)))
	{
		Out.Add(SoundAt(TEXT("crachat_chute"), Place.Spot + FVector(0, 0, 600)));
	}
	if (Once(2, Land - Cfg.N(TEXT("gust_lead_s"), 0.18f)))
	{
		Out.Add(Fact(EBSArrivalBeat::Gust, Place.Spot));
	}
	if (Once(3, Land))
	{
		Out.Add(Fact(EBSArrivalBeat::Impact, Place.Spot, Cfg.N(TEXT("shock_radius_m"), 16.f)));
		Out.Add(SoundAt(TEXT("crachat_atterrissage"), Place.Spot));
		Out.Add(ShakeAt(Cfg.N(TEXT("land_shake"), 1.f), Place.Spot, Cfg.N(TEXT("land_kick_m"), 0.55f)));
	}
	const int32 Shocks = Cfg.Json.ArrayNum(TEXT("aftershocks"));
	while (ShockIndex < Shocks && T >= Cfg.N(FBSFlatJson::Key(FBSFlatJson::Key(TEXT("aftershocks"), ShockIndex), 0)))
	{
		Out.Add(ShakeAt(Cfg.N(FBSFlatJson::Key(FBSFlatJson::Key(TEXT("aftershocks"), ShockIndex), 1)), Place.Spot, 0.f));
		++ShockIndex;
	}
	if (Once(4, Cfg.N(TEXT("roar_t"), 2.75f)) && !bSelfRoar)
	{
		Out.Add(SoundAt(TEXT("bos_mere_crachat_intro"), Place.Spot));
		Out.Add(ShakeAt(Cfg.N(TEXT("roar_shake"), 0.3f), Place.Spot, 0.f));
	}
}

// --- Sortie de terre (boss_arrival.gd) : arène sans porte de forge ------------------------------------------------------

void FBSBossArrival::StepGround(float Dt, TArray<FBSArrivalEvent>& Out)
{
	using namespace BSBossArrivalDetail;
	const float To = GroundTo();
	if (Once(0, 0.f)) { Out.Add(SoundAt(TEXT("boss_arrival_rumble"), Place.Spot)); }
	if (T < To)
	{
		TremorLeft -= Dt;
		if (TremorLeft <= 0.f)
		{
			TremorLeft = Cfg.N(TEXT("pulse_s"), 0.3f);
			const float K = FMath::Clamp(T / FMath::Max(To, 0.01f), 0.f, 1.f);
			Out.Add(ShakeAt(FMath::Lerp(Cfg.N(TEXT("rumble_min"), 0.08f), Cfg.N(TEXT("rumble_max"), 0.32f), K * K), Place.Spot, 0.f));
			FBSArrivalEvent E = Fact(EBSArrivalBeat::GroundPulse, Place.Spot, K);
			E.Index = ++WaitTurn;
			Out.Add(E);
		}
	}
	if (Once(1, To))
	{
		Out.Add(Fact(EBSArrivalBeat::GroundBreak, Place.Spot));
		Out.Add(SoundAt(TEXT("boss_slam"), Place.Spot));
		Out.Add(ShakeAt(0.8f, Place.Spot, 0.3f));
	}
	if (Once(2, To + 0.45f) && !bSelfRoar && !Place.RoarSound.IsEmpty())
	{
		Out.Add(SoundAt(*Place.RoarSound, Place.Spot));
		Out.Add(ShakeAt(0.3f, Place.Spot, 0.f));
	}
}

// --- Très grande Faille -----------------------------------------------------------------------------------------------

FVector FBSBossArrival::RiftFoot() const
{
	return Place.Spot + Away * (static_cast<double>(Cfg.N(TEXT("rift_back_m"), 2.f)) * BSBossArrivalDetail::ArrivalCm);
}

void FBSBossArrival::StepRift(float Dt, TArray<FBSArrivalEvent>& Out)
{
	using namespace BSBossArrivalDetail;
	const FVector Heart = RiftFoot() + FVector(0, 0, 400);
	const float Open = Cfg.N(TEXT("open.0"), 0.6f);
	const float Exit = Cfg.N(TEXT("emerge.0"), 2.2f);
	if (Once(0, Cfg.N(TEXT("crack_t"), 0.15f)))
	{
		Out.Add(SoundAt(TEXT("faille_fissure"), Heart));
		Out.Add(ShakeAt(Cfg.N(TEXT("crack_shake"), 0.15f), Heart, 0.f));
	}
	if (Once(1, Open))
	{
		Out.Add(SoundAt(TEXT("faille_dechirure"), Heart));
	}
	if (T >= Open && T < Exit)
	{
		TremorLeft -= Dt;
		if (TremorLeft <= 0.f)
		{
			TremorLeft = Cfg.N(TEXT("tremor_s"), 0.32f);
			const float K = FMath::Clamp((T - Open) / FMath::Max(Exit - Open, 0.01f), 0.f, 1.f);
			Out.Add(ShakeAt(FMath::Lerp(Cfg.N(TEXT("tremor_min"), 0.1f), Cfg.N(TEXT("tremor_max"), 0.32f), K * K), Heart, 0.f));
			Out.Add(Fact(EBSArrivalBeat::Tremor, RiftFoot(), K));
		}
	}
	if (Once(2, Exit))
	{
		Out.Add(Fact(EBSArrivalBeat::Emerge, RiftFoot()));
		Out.Add(SoundAt(TEXT("faille_sortie"), Heart));
		Out.Add(ShakeAt(Cfg.N(TEXT("emerge_shake"), 0.5f), Heart, Cfg.N(TEXT("emerge_kick_m"), 0.25f)));
	}
	if (Once(3, Cfg.N(TEXT("roar_t"), 3.5f)))
	{
		if (!bSelfRoar)
		{
			Out.Add(SoundAt(TEXT("bos_astrarique_intro"), Place.Spot));
		}
		// Le cri du boss secoue déjà : il ne reste que le coup de caméra
		Out.Add(ShakeAt(bSelfRoar ? 0.f : Cfg.N(TEXT("roar_shake"), 0.6f), Place.Spot, Cfg.N(TEXT("roar_kick_m"), 0.3f)));
	}
	if (Once(4, Cfg.N(TEXT("close_t"), 4.f)))
	{
		Out.Add(SoundAt(TEXT("faille_fermeture"), Heart));
	}
}

// --- Assemblage -------------------------------------------------------------------------------------------------------

void FBSBossArrival::StepAssemble(float Dt, TArray<FBSArrivalEvent>& Out)
{
	using namespace BSBossArrivalDetail;
	const int32 Count = Build.PieceNum();
	const auto Mark = [](EBSArrivalBeat Kind, const FVector& At, int32 Index)
	{
		FBSArrivalEvent E = Fact(Kind, At);
		E.Index = Index;
		return E;
	};
	if (Once(0, 0.f))
	{
		Out.Add(SoundAt(TEXT("porte_grincement"), Place.Spot));
	}
	TremorLeft -= Dt;
	if (TremorLeft <= 0.f && LiftIndex < Count)
	{
		// Un morceau sur trois à la fois : l'arène entière frémit
		TremorLeft = Cfg.N(TEXT("spark_every_s"), 0.18f);
		++WaitTurn;
		for (int32 I = LiftIndex; I < Count; ++I)
		{
			if ((I + WaitTurn) % 3 == 0) { Out.Add(Mark(EBSArrivalBeat::ScrapWait, Build.HomeOf(I).At, I)); }
		}
	}
	if (Once(1, Cfg.N(TEXT("lift_t"), 0.8f)))
	{
		Out.Add(SoundAt(TEXT("recycleur_envol"), Place.Spot));
		Out.Add(ShakeAt(Cfg.N(TEXT("lift_shake"), 0.2f), Place.Spot, 0.f));
	}
	while (LiftIndex < Count && T >= Build.LiftTime(LiftIndex))
	{
		Out.Add(Mark(EBSArrivalBeat::ScrapLift, Build.HomeOf(LiftIndex).At, LiftIndex));
		++LiftIndex;
	}
	while (SnapIndex < Count && T >= Build.LandTime(SnapIndex))
	{
		const FVector At = Build.Slot(SnapIndex);
		const bool bBig = Build.HomeOf(SnapIndex).bBig;
		Out.Add(SoundAt(TEXT("recycleur_emboite"), At));
		Out.Add(Mark(EBSArrivalBeat::ScrapSnap, At, SnapIndex));
		Out.Add(ShakeAt(Cfg.N(bBig ? TEXT("snap_shake_big") : TEXT("snap_shake"), 0.16f), At, Cfg.N(TEXT("snap_kick_m"), 0.06f)));
		int32 P0 = 0, P1 = 0;
		Build.PartsLandingWith(SnapIndex, P0, P1);
		for (int32 P = P0; P < P1; ++P)
		{
			Out.Add(Mark(EBSArrivalBeat::PartSet, Build.PartCenter(P), P));
		}
		++SnapIndex;
	}
	if (Once(2, Build.JoinTime()))
	{
		Out.Add(SoundAt(TEXT("recycleur_vapeur"), Place.Spot));
		Out.Add(Fact(EBSArrivalBeat::Join, Place.Spot));
		Out.Add(ShakeAt(Cfg.N(TEXT("join_shake"), 0.45f), Place.Spot, Cfg.N(TEXT("join_kick_m"), 0.25f)));
	}
	if (Once(3, Build.SpinStart()))
	{
		Out.Add(Fact(EBSArrivalBeat::SawStart, Place.Spot));
	}
	if (Once(4, Build.RoarTime()))
	{
		if (!bSelfRoar)
		{
			Out.Add(SoundAt(TEXT("bos_grand_recycleur_intro"), Place.Spot));
		}
		Out.Add(ShakeAt(Cfg.N(TEXT("roar_shake"), 0.6f), Place.Spot, Cfg.N(TEXT("roar_kick_m"), 0.3f)));
	}
}

// --- Place, caméra, clips ---------------------------------------------------------------------------------------------

FBSArrivalPose FBSBossArrival::Pose(float RestYaw) const
{
	using namespace BSBossArrivalDetail;
	FBSArrivalPose P;
	P.Feet = Place.Spot;
	P.YawDeg = RestYaw;
	if (IsDone())
	{
		return P;
	}
	if (Style == EBSArrivalStyle::Door)
	{
		float From = 0.f, To = 0.f;
		WalkWindow(From, To);
		const double Inside = static_cast<double>(Cfg.N(TEXT("inside_m"), 6.5f)) * (Place.bDoorBroken ? 0.3 : 1.0) * ArrivalCm;
		const double WalkFrom = Place.bDoorBroken ? Inside : FMath::Min(static_cast<double>(Cfg.N(TEXT("walk_from_m"), 3.f)) * ArrivalCm, Inside);
		const double Behind = Inside + (WalkFrom - Inside) * static_cast<double>(BSBossArrival::LungeEase(T, BurstT(), From));
		const FVector Start = Place.Sill - Place.Out * Behind;
		const float U = FMath::Clamp((T - From) / FMath::Max(To - From, 0.01f), 0.f, 1.f);
		P.Feet = Start + (Place.Spot - Start) * BSBossArrival::WalkEase(U);
		P.Feet.Z = Place.Path.Num() > 0 ? BSBossArrival::PathHeight(Place.Path, FVector::DotProduct(P.Feet - Place.Sill, Place.Out))
			: Start.Z + (Place.Spot.Z - Start.Z) * static_cast<double>(FMath::Clamp(U * 1.6f - 0.4f, 0.f, 1.f));
		P.YawDeg = YawLerp(BSBossArrival::YawOf(Place.Out), RestYaw, FMath::Clamp((T - To) / FMath::Max(Cfg.N(TEXT("turn_s"), 0.5f), 0.01f), 0.f, 1.f));
	}
	else if (Style == EBSArrivalStyle::Leap)
	{
		const float Launch = Cfg.N(TEXT("launch_t"), 0.6f);
		const float Land = Cfg.N(TEXT("land_t"), 2.2f);
		const float Heading = BSBossArrival::YawOf(Away * -1.0);
		P.bVisible = T >= Launch;
		if (T < Land)
		{
			const FVector Start = Place.Spot + Away * (static_cast<double>(Cfg.N(TEXT("launch_dist_m"), 30.f)) * ArrivalCm)
				+ FVector(0, 0, static_cast<double>(Cfg.N(TEXT("launch_up_m"), 9.f)) * ArrivalCm);
			P.Feet = BSBossArrival::Arc(Start, Place.Spot, Cfg.N(TEXT("apex_m"), 22.f) * static_cast<float>(ArrivalCm), (T - Launch) / FMath::Max(Land - Launch, 0.01f));
			P.YawDeg = Heading;
			return P;
		}
		const float E = BSBossArrival::Squash(T - Land, Cfg.N(TEXT("squash_s"), 0.5f)) * Cfg.N(TEXT("squash"), 0.24f);
		P.ScaleFlat = 1.f + E * 0.5f;
		P.ScaleUp = 1.f - E;
		P.YawDeg = YawLerp(Heading, RestYaw, FMath::Clamp((T - Land - Cfg.N(TEXT("turn_delay_s"), 0.25f)) / FMath::Max(Cfg.N(TEXT("turn_s"), 0.5f), 0.01f), 0.f, 1.f));
	}
	else if (Style == EBSArrivalStyle::Rift)
	{
		const float From = Cfg.N(TEXT("emerge.0"), 2.2f);
		const float To = Cfg.N(TEXT("emerge.1"), 3.4f);
		P.bVisible = T >= From;
		const FVector Start = RiftFoot() + Away * (static_cast<double>(Cfg.N(TEXT("inside_m"), 2.5f)) * ArrivalCm);
		P.Feet = Start + (Place.Spot - Start) * Smooth01((T - From) / FMath::Max(To - From, 0.01f));
		P.YawDeg = YawLerp(BSBossArrival::YawOf(Away * -1.0), RestYaw, FMath::Clamp((T - To) / FMath::Max(Cfg.N(TEXT("turn_s"), 0.4f), 0.01f), 0.f, 1.f));
	}
	else if (Style == EBSArrivalStyle::Assemble)
	{
		// Le corps se forme sans pivoter sous ses morceaux, puis se tourne vers le héros au cri
		P.YawDeg = YawLerp(BSBossArrival::YawOf(Place.Facing), RestYaw, Smooth01((T - Build.SpinEnd()) / FMath::Max(Build.RoarTime() - Build.SpinEnd(), 0.05f)));
		P.bVisible = Build.Built(T) > 0;
	}
	else if (Style == EBSArrivalStyle::Ground)
	{
		P.bVisible = T >= GroundFrom();
		P.Feet.Z -= static_cast<double>(Place.DepthCm * (1.f - BSBossArrival::GroundRise(T, GroundFrom(), GroundTo())));
		// Le corps jaillit un peu plus haut que le sol, puis s'y plante
		const float Hop = (T - GroundTo()) / FMath::Max(Cfg.N(TEXT("hop_s"), 0.35f), 0.01f);
		if (Hop > 0.f && Hop < 1.f) { P.Feet.Z += static_cast<double>(Cfg.N(TEXT("hop_m"), 0.5f)) * ArrivalCm * 4.0 * static_cast<double>(Hop * (1.f - Hop)); }
	}
	return P;
}

bool FBSBossArrival::Focus(FVector& Out) const
{
	using namespace BSBossArrivalDetail;
	if (IsDone())
	{
		return false;
	}
	const auto Up = [this](const TCHAR* Key, float Fallback) { return FVector(0, 0, static_cast<double>(Cfg.N(Key, Fallback)) * ArrivalCm); };
	if (Style == EBSArrivalStyle::Door)
	{
		float From = 0.f, To = 0.f;
		WalkWindow(From, To);
		if (T >= To)
		{
			return false;
		}
		Out = T < From ? Place.Sill + FVector(0, 0, 420) : Pose(0.f).Feet + Up(TEXT("walk_aim_m"), 3.5f);
		return true;
	}
	if (Style == EBSArrivalStyle::Leap)
	{
		const float Land = Cfg.N(TEXT("land_t"), 2.2f);
		if (T >= Land + Cfg.N(TEXT("land_frame_s"), 0.7f))
		{
			return false;
		}
		if (T < Cfg.N(TEXT("launch_t"), 0.6f))
		{
			Out = Place.Spot + Away * (static_cast<double>(Cfg.N(TEXT("wait_aim_back_m"), 8.f)) * ArrivalCm) + Up(TEXT("wait_aim_up_m"), 7.f);
		}
		else
		{
			Out = T < Land ? Pose(0.f).Feet + Up(TEXT("air_aim_up_m"), 2.f) : Place.Spot + Up(TEXT("land_aim_up_m"), 3.f);
		}
		return true;
	}
	if (Style == EBSArrivalStyle::Rift)
	{
		if (T >= Cfg.N(TEXT("roar_t"), 3.5f))
		{
			return false;
		}
		Out = T < Cfg.N(TEXT("emerge.0"), 2.2f) ? RiftFoot() + Up(TEXT("rift_aim_up_m"), 5.f) : Pose(0.f).Feet + Up(TEXT("emerge_aim_up_m"), 3.5f);
		return true;
	}
	if (Style == EBSArrivalStyle::Assemble && T < Build.RoarTime())
	{
		Out = Place.Spot + Up(TEXT("aim_up_m"), 2.4f);
		return true;
	}
	return false;
}

float FBSBossArrival::FrameM() const
{
	if (IsDone())
	{
		return -1.f;
	}
	if (Style == EBSArrivalStyle::Door)
	{
		float From = 0.f, To = 0.f;
		WalkWindow(From, To);
		return T >= To ? -1.f : (T >= From ? Cfg.N(TEXT("walk_frame_m"), 9.f) : Cfg.N(TEXT("frame_m"), 11.f));
	}
	if (Style == EBSArrivalStyle::Leap)
	{
		const float Land = Cfg.N(TEXT("land_t"), 2.2f);
		if (T < Cfg.N(TEXT("launch_t"), 0.6f)) { return Cfg.N(TEXT("frame_wait_m"), 22.f); }
		if (T < Land) { return Cfg.N(TEXT("frame_air_m"), 14.f); }
		return T < Land + Cfg.N(TEXT("land_frame_s"), 0.7f) ? Cfg.N(TEXT("frame_land_m"), 10.f) : -1.f;
	}
	if (Style == EBSArrivalStyle::Rift)
	{
		if (T < Cfg.N(TEXT("emerge.0"), 2.2f)) { return Cfg.N(TEXT("frame_rift_m"), 16.f); }
		return T < Cfg.N(TEXT("roar_t"), 3.5f) ? Cfg.N(TEXT("frame_emerge_m"), 11.f) : -1.f;
	}
	if (Style == EBSArrivalStyle::Assemble && T < Build.RoarTime())
	{
		return Build.FrameM(T);
	}
	if (Style == EBSArrivalStyle::Ground)
	{
		return T < GroundTo() + 0.45f ? Place.DepthCm / 100.f * 1.05f : -1.f;
	}
	return -1.f;
}

FBSArrivalClip FBSBossArrival::Clip() const
{
	const auto Make = [](const TCHAR* Name, float DurationS, const FString& Key, bool bLoop)
	{
		FBSArrivalClip C;
		C.Name = Name;
		C.DurationS = DurationS;
		C.Key = Key;
		C.bLoop = bLoop;
		return C;
	};
	if (IsDone())
	{
		return FBSArrivalClip();
	}
	if (Style == EBSArrivalStyle::Door)
	{
		float From = 0.f, To = 0.f;
		WalkWindow(From, To);
		if (T >= To) { return Make(TEXT("intro"), FMath::Max(Intro - To, 0.6f), TEXT("cri"), false); }
		if (T >= From) { return Make(TEXT("move"), (To - From) / FMath::Max(static_cast<float>(WalkSteps()) * 0.5f, 1.f), TEXT("marche"), true); }
		if (!Place.bDoorBroken)
		{
			const float Lead = FMath::Max(Cfg.N(TEXT("windup_s"), 0.6f), 0.05f);
			for (int32 I = 0; I < HitCount(); ++I)
			{
				const float At = Hit(I, 0);
				if (T >= At - Lead && T < At) { return Make(TEXT("windup_pilon"), Lead, FString(TEXT("prepa")) + FString::FromInt(I), false); }
				if (T >= At && T < At + 0.6f) { return Make(TEXT("attack_pilon"), 0.6f, FString(TEXT("coup")) + FString::FromInt(I), false); }
			}
		}
		return Make(TEXT("idle"), 2.4f, TEXT("attente"), true);
	}
	if (Style == EBSArrivalStyle::Leap)
	{
		const float Launch = Cfg.N(TEXT("launch_t"), 0.6f);
		const float Land = Cfg.N(TEXT("land_t"), 2.2f);
		const float Roar = Cfg.N(TEXT("roar_t"), 2.75f);
		if (T >= Roar) { return Make(TEXT("intro"), FMath::Max(Intro - Roar, 0.6f), TEXT("cri"), false); }
		if (T >= Land) { return Make(TEXT("idle"), 2.6f, TEXT("pose"), true); }
		if (T >= Launch) { return Make(TEXT("hop"), Land - Launch, TEXT("vol"), false); }
		return Make(TEXT("idle"), 2.6f, TEXT("attente"), true);
	}
	if (Style == EBSArrivalStyle::Rift)
	{
		const float Roar = Cfg.N(TEXT("roar_t"), 3.5f);
		const float From = Cfg.N(TEXT("emerge.0"), 2.2f);
		if (T >= Roar) { return Make(TEXT("intro"), FMath::Max(Intro - Roar, 0.6f), TEXT("cri"), false); }
		if (T >= From) { return Make(TEXT("move"), FMath::Max(Cfg.N(TEXT("emerge.1"), 3.4f) - From, 0.4f), TEXT("sortie"), true); }
		return Make(TEXT("idle"), 2.4f, TEXT("attente"), true);
	}
	if (Style == EBSArrivalStyle::Assemble)
	{
		if (T >= Build.RoarTime()) { return Make(TEXT("intro"), FMath::Max(Intro - Build.RoarTime(), 0.6f), TEXT("cri"), false); }
		return Make(TEXT("idle"), 2.4f, TEXT("assemblage"), true);
	}
	if (Style == EBSArrivalStyle::Ground)
	{
		const float Roar = GroundTo() + 0.45f;
		if (T >= Roar) { return Make(TEXT("intro"), FMath::Max(Intro - Roar, 0.6f), TEXT("cri"), false); }
		return Make(TEXT("idle"), 2.4f, TEXT("attente"), true);
	}
	return FBSArrivalClip();
}

float FBSBossArrival::RevealS() const
{
	switch (Style)
	{
	case EBSArrivalStyle::Door: return (Place.bDoorBroken ? Cfg.N(TEXT("broken.reveal_t"), 3.6f) : Cfg.N(TEXT("reveal_t"), 5.4f)) + WalkExtra();
	case EBSArrivalStyle::Leap: return Cfg.N(TEXT("reveal_t"), 2.9f);
	case EBSArrivalStyle::Rift: return Cfg.N(TEXT("reveal_t"), 3.7f);
	case EBSArrivalStyle::Assemble: return Build.RevealTime();
	case EBSArrivalStyle::Ground: return GroundTo();
	default: return -1.f;
	}
}
