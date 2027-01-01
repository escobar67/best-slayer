#include "Net/BSNetBossFx.h"

#include "Bosses/BSBossExecution.h"

namespace BSNetBossFxImpl
{
	constexpr int32 ZoneFields = 12;
	constexpr int32 ShockFields = 10;
	constexpr int32 FissureFields = 8;
	/** Champs d'un coup avant ses directions. */
	constexpr int32 StrikeFields = 7;
	/** Dernier identifiant d'une entité du réseau (16 bits). */
	constexpr int32 LastEntity = 65535;
	/** Nombre d'un effet lisible : fini, positif et à l'échelle d'une arène. */
	bool Sane(float V, float Top) { return V >= 0.f && V <= Top; }

	bool Kinds(const FBSNetEvent& E, const TCHAR* Letters, int32 Count)
	{
		if (E.Type != EBSNetEvent::Fx || E.Fields.Num() != Count)
		{
			return false;
		}
		for (int32 I = 0; I < Count; ++I)
		{
			if (E.Fields[I].Kind != Letters[I])
			{
				return false;
			}
		}
		return true;
	}

	float Clamp01(float V) { return FMath::Clamp(V, 0.f, 1.f); }
}

FVector FBSNetZone::DirAfter(double Seconds) const
{
	const double A = static_cast<double>(Spin) * Seconds;
	const double C = FMath::Cos(A);
	const double S = FMath::Sin(A);
	return FVector(Dir.X * C - Dir.Z * S, Dir.Y, Dir.X * S + Dir.Z * C);
}

FBSNetEvent FBSNetZone::ToEvent() const
{
	return FBSNetEvent(EBSNetEvent::Fx).Text(TEXT("disc")).Int(Boss).Int(Id).Int(Shape).Int(Seed).Vec(Center).Vec(Dir)
		.Vec(FVector(SizeA, SizeB, Spin)).Color(Color).Text(Attack).Num(Progress).Num(Rate);
}

bool FBSNetZone::FromEvent(const FBSNetEvent& Event, FBSNetZone& Out)
{
	if (!BSNetBossFxImpl::Kinds(Event, TEXT("tiiiivvvctff"), BSNetBossFxImpl::ZoneFields) || Event.TextAt(0) != FString(TEXT("disc")))
	{
		return false;
	}
	Out.Boss = Event.IntAt(1);
	Out.Id = Event.IntAt(2);
	Out.Shape = Event.IntAt(3);
	Out.Seed = Event.IntAt(4);
	Out.Center = Event.VecAt(5);
	Out.Dir = Event.VecAt(6);
	const FVector Size = Event.VecAt(7);
	Out.SizeA = static_cast<float>(Size.X);
	Out.SizeB = static_cast<float>(Size.Y);
	Out.Spin = FMath::Clamp(static_cast<float>(Size.Z), -20.f, 20.f);
	Out.Color = Event.ColorAt(8);
	Out.Attack = Event.TextAt(9);
	Out.Progress = BSNetBossFxImpl::Clamp01(Event.NumAt(10));
	Out.Rate = FMath::Clamp(Event.NumAt(11), 0.f, 60.f);
	return Out.Boss > 0 && Out.Boss <= BSNetBossFxImpl::LastEntity && Out.Shape >= Removed && Out.Shape <= LastShape && BSNetBossFxImpl::Sane(Out.SizeA, BSNetEvents::SizeMax)
		&& BSNetBossFxImpl::Sane(Out.SizeB, BSNetEvents::SizeMax);
}

FBSNetEvent FBSNetShock::ToEvent() const
{
	return FBSNetEvent(EBSNetEvent::Fx).Text(TEXT("shock")).Int(Id).Vec(Center).Num(R0).Num(R1).Num(Width).Num(Crest).Num(DurationS)
		.Num(AgeS).Flag(bEnd);
}

bool FBSNetShock::FromEvent(const FBSNetEvent& Event, FBSNetShock& Out)
{
	if (!BSNetBossFxImpl::Kinds(Event, TEXT("tivffffffb"), BSNetBossFxImpl::ShockFields) || Event.TextAt(0) != FString(TEXT("shock")))
	{
		return false;
	}
	Out.Id = Event.IntAt(1);
	Out.Center = Event.VecAt(2);
	Out.R0 = Event.NumAt(3);
	Out.R1 = Event.NumAt(4);
	Out.Width = Event.NumAt(5);
	Out.Crest = Event.NumAt(6);
	Out.DurationS = Event.NumAt(7);
	Out.AgeS = Event.NumAt(8);
	Out.bEnd = Event.FlagAt(9);
	return BSNetBossFxImpl::Sane(Out.R0, BSNetEvents::SizeMax) && BSNetBossFxImpl::Sane(Out.R1, BSNetEvents::SizeMax)
		&& BSNetBossFxImpl::Sane(Out.Width, BSNetEvents::SizeMax) && BSNetBossFxImpl::Sane(Out.Crest, BSNetEvents::SizeMax)
		&& BSNetBossFxImpl::Sane(Out.DurationS, 60.f) && BSNetBossFxImpl::Sane(Out.AgeS, 60.f);
}

FBSNetEvent FBSNetFissure::ToEvent() const
{
	return FBSNetEvent(EBSNetEvent::Fx).Text(TEXT("fissure")).Int(Foe).Int(Seed).Vec(Origin).Vec(Dir).Num(Length).Num(Width).Num(WarnS);
}

bool FBSNetFissure::FromEvent(const FBSNetEvent& Event, FBSNetFissure& Out)
{
	if (!BSNetBossFxImpl::Kinds(Event, TEXT("tiivvfff"), BSNetBossFxImpl::FissureFields) || Event.TextAt(0) != FString(TEXT("fissure")))
	{
		return false;
	}
	Out.Foe = Event.IntAt(1);
	Out.Seed = Event.IntAt(2);
	Out.Origin = Event.VecAt(3);
	Out.Dir = Event.VecAt(4);
	Out.Length = Event.NumAt(5);
	Out.Width = Event.NumAt(6);
	Out.WarnS = Event.NumAt(7);
	return Out.Foe > 0 && Out.Foe <= BSNetBossFxImpl::LastEntity && BSNetBossFxImpl::Sane(Out.Length, 60.f) && BSNetBossFxImpl::Sane(Out.Width, 20.f) && BSNetBossFxImpl::Sane(Out.WarnS, 20.f)
		&& FMath::Abs(Out.Dir.Size() - 1.0) < 0.05;
}

FBSNetEvent FBSNetFoeMark::ToEvent() const
{
	return FBSNetEvent(EBSNetEvent::Fx).Text(TEXT("foe")).Int(What).Int(Foe).Int(Other).Vec(Origin).Vec(Span).Num(Width).Num(WarnS);
}

bool FBSNetFoeMark::FromEvent(const FBSNetEvent& Event, FBSNetFoeMark& Out)
{
	if (!BSNetBossFxImpl::Kinds(Event, TEXT("tiiivvff"), 8) || Event.TextAt(0) != FString(TEXT("foe")))
	{
		return false;
	}
	Out.What = Event.IntAt(1);
	Out.Foe = Event.IntAt(2);
	Out.Other = Event.IntAt(3);
	Out.Origin = Event.VecAt(4);
	Out.Span = Event.VecAt(5);
	Out.Width = Event.NumAt(6);
	Out.WarnS = Event.NumAt(7);
	const auto Known = [](int32 Id) { return Id >= 0 && Id <= BSNetBossFxImpl::LastEntity; };
	return Out.What >= Wire && Out.What < WhatCount && Known(Out.Foe) && Known(Out.Other) && (Out.What == Echo || (Out.Foe > 0 && (Out.Other > 0 || Out.What == Gauge)))
		&& Out.Span.Size() <= 60.0 && BSNetBossFxImpl::Sane(Out.Width, 20.f) && BSNetBossFxImpl::Sane(Out.WarnS, 20.f);
}

FBSNetFoeState FBSNetFoeState::Unpack(int32 State)
{
	FBSNetFoeState S;
	S.Phase = State & 7;
	S.bLate = (State & 8) != 0;
	S.LostPlates = FMath::Clamp((State >> 4) & 7, 0, 4);
	S.bFlinch = (State & 128) != 0;
	return S;
}

FBSNetEvent FBSNetStrike::ToEvent() const
{
	FBSNetEvent E = FBSNetEvent(EBSNetEvent::Fx).Text(TEXT("strike")).Int(Boss).Int(static_cast<int32>(Kind)).Text(Feel).Vec(At)
		.Vec(FVector(SizeA, SizeB, SizeC)).Num(Seconds);
	for (int32 I = 0; I < Dirs.Num() && I < MaxDirs; ++I)
	{
		E.Vec(Dirs[I]);
	}
	return E;
}

bool FBSNetStrike::FromEvent(const FBSNetEvent& Event, FBSNetStrike& Out)
{
	const int32 Ways = Event.Fields.Num() - BSNetBossFxImpl::StrikeFields;
	if (Ways < 0 || Ways > MaxDirs || !BSNetBossFxImpl::Kinds(Event, TEXT("tiitvvfvvvvvvv"), Event.Fields.Num())
		|| Event.TextAt(0) != FString(TEXT("strike")) || Event.IntAt(2) < 0 || Event.IntAt(2) >= static_cast<int32>(EBSNetStrike::Count))
	{
		return false;
	}
	Out.Boss = Event.IntAt(1);
	Out.Kind = static_cast<EBSNetStrike>(Event.IntAt(2));
	Out.Feel = Event.TextAt(3);
	Out.At = Event.VecAt(4);
	const FVector Size = Event.VecAt(5);
	Out.SizeA = static_cast<float>(Size.X);
	Out.SizeB = static_cast<float>(Size.Y);
	Out.SizeC = static_cast<float>(Size.Z);
	Out.Seconds = Event.NumAt(6);
	Out.Dirs.Reset();
	for (int32 I = 0; I < Ways; ++I)
	{
		const FVector Dir = Event.VecAt(BSNetBossFxImpl::StrikeFields + I);
		if (FMath::Abs(Dir.Size() - 1.0) > 0.05)
		{
			return false;
		}
		Out.Dirs.Add(Dir);
	}
	const bool bAimed = Out.Kind != EBSNetStrike::Impact && Out.Kind != EBSNetStrike::Feel && Out.Kind != EBSNetStrike::FurnaceEnd;
	return Out.Boss > 0 && Out.Boss <= BSNetBossFxImpl::LastEntity && (!bAimed || Ways > 0) && BSNetBossFxImpl::Sane(Out.SizeA, BSNetEvents::SizeMax)
		&& BSNetBossFxImpl::Sane(Out.SizeB, BSNetEvents::SizeMax) && BSNetBossFxImpl::Sane(Out.SizeC, BSNetEvents::SizeMax)
		&& BSNetBossFxImpl::Sane(Out.Seconds, 60.f);
}

FBSNetEvent FBSNetStagger::ToEvent() const
{
	return FBSNetEvent(EBSNetEvent::Fx).Text(TEXT("stagger")).Int(Boss).Num(Share);
}

bool FBSNetStagger::FromEvent(const FBSNetEvent& Event, FBSNetStagger& Out)
{
	if (!BSNetBossFxImpl::Kinds(Event, TEXT("tif"), 3) || Event.TextAt(0) != FString(TEXT("stagger")))
	{
		return false;
	}
	Out.Boss = Event.IntAt(1);
	Out.Share = BSNetBossFxImpl::Clamp01(Event.NumAt(2));
	return Out.Boss > 0 && Out.Boss <= BSNetBossFxImpl::LastEntity;
}

FBSNetEvent FBSNetExecution::ToEvent() const
{
	return FBSNetEvent(EBSNetEvent::Fx).Text(TEXT("execute")).Int(Boss).Int(Step).Int(Slot);
}

bool FBSNetExecution::FromEvent(const FBSNetEvent& Event, FBSNetExecution& Out)
{
	if (!BSNetBossFxImpl::Kinds(Event, TEXT("tiii"), 4) || Event.TextAt(0) != FString(TEXT("execute")))
	{
		return false;
	}
	Out.Boss = Event.IntAt(1);
	Out.Step = Event.IntAt(2);
	Out.Slot = Event.IntAt(3);
	const bool bPlays = Out.Step == static_cast<int32>(EBSExecutionStep::Rush) || Out.Step == static_cast<int32>(EBSExecutionStep::Struck);
	return Out.Boss > 0 && Out.Boss <= BSNetBossFxImpl::LastEntity && Out.Step >= 0 && Out.Step < static_cast<int32>(EBSExecutionStep::Count)
		&& Out.Slot >= (bPlays ? 0 : -1) && Out.Slot < 64;
}

bool FBSNetGaugeFeed::Due(float Share, int64 Tick)
{
	const float Gap = FMath::Abs(Share - Sent);
	const bool bEnd = Gap > 0.f && (Share <= 0.f || Share >= 1.f);
	if (!bEnd && (Gap < Step || Tick - SentTick < Every))
	{
		return false;
	}
	Sent = Share;
	SentTick = Tick;
	return true;
}

void FBSNetZoneFeed::Scan(int64 Tick, const TArray<FBSNetZone>& Present, TArray<FBSNetEvent>& Out)
{
	for (int32 I = Known.Num() - 1; I >= 0; --I)
	{
		bool bStill = false;
		for (const FBSNetZone& Z : Present)
		{
			bStill |= Z.Boss == Known[I].Sent.Boss && Z.Id == Known[I].Sent.Id;
		}
		if (!bStill)
		{
			FBSNetZone Gone = Known[I].Sent;
			Gone.Shape = FBSNetZone::Removed;
			Out.Add(Gone.ToEvent());
			Known.RemoveAt(I);
		}
	}
	for (const FBSNetZone& Z : Present)
	{
		FKnown* K = nullptr;
		for (FKnown& Each : Known)
		{
			if (Each.Sent.Boss == Z.Boss && Each.Sent.Id == Z.Id)
			{
				K = &Each;
			}
		}
		if (K == nullptr)
		{
			FKnown Fresh;
			Fresh.Sent = Z;
			Fresh.Sent.Rate = 0.f;
			Fresh.SentTick = Fresh.FirstTick = Tick;
			Fresh.FirstProgress = Z.Progress;
			Known.Add(Fresh);
			Out.Add(Fresh.Sent.ToEvent());
			continue;
		}
		const float Rate = Tick > K->FirstTick
			? FMath::Max(Z.Progress - K->FirstProgress, 0.f) * 60.f / static_cast<float>(Tick - K->FirstTick) : 0.f;
		const float Expected = BSNetBossFxImpl::Clamp01(K->Sent.Progress + K->Sent.Rate * static_cast<float>(Tick - K->SentTick) / 60.f);
		const bool bFirstRate = !K->bRated && Rate > 0.f && Tick - K->FirstTick >= RateTicks;
		const bool bMoved = (Z.Center - K->Sent.Center).Size() > MoveM || (Z.Dir - K->Sent.DirAfter(static_cast<double>(Tick - K->SentTick) / 60.0)).Size() > 0.03
			|| FMath::Abs(Z.Spin - K->Sent.Spin) > 0.01f
			|| FMath::Abs(Z.SizeA - K->Sent.SizeA) > 0.05f || FMath::Abs(Z.SizeB - K->Sent.SizeB) > 0.05f;
		const bool bDrifts = K->bRated && FMath::Abs(Z.Progress - Expected) > ProgressSlack;
		if ((!bFirstRate && !bMoved && !bDrifts) || Tick - K->SentTick < SendEvery)
		{
			continue;
		}
		if (bDrifts)
		{
			// La préparation a changé d'allure : la vitesse se mesure de nouveau à partir d'ici
			K->FirstTick = K->SentTick;
			K->FirstProgress = K->Sent.Progress;
		}
		K->bRated |= bFirstRate;
		K->Sent = Z;
		K->Sent.Rate = K->bRated && Tick > K->FirstTick
			? FMath::Max(Z.Progress - K->FirstProgress, 0.f) * 60.f / static_cast<float>(Tick - K->FirstTick) : 0.f;
		K->SentTick = Tick;
		Out.Add(K->Sent.ToEvent());
	}
}

TArray<FBSNetEvent> FBSNetZoneFeed::Present(int64 Tick) const
{
	TArray<FBSNetEvent> Out;
	for (const FKnown& K : Known)
	{
		const double Seconds = static_cast<double>(Tick - K.SentTick) / 60.0;
		FBSNetZone Now = K.Sent;
		Now.Progress = BSNetBossFxImpl::Clamp01(Now.Progress + Now.Rate * static_cast<float>(Seconds));
		Now.Dir = Now.DirAfter(Seconds);
		Out.Add(Now.ToEvent());
	}
	return Out;
}

bool FBSNetZoneBoard::Apply(const FBSNetEvent& Event)
{
	FBSNetZone Z;
	if (!FBSNetZone::FromEvent(Event, Z))
	{
		return false;
	}
	for (int32 I = 0; I < Zones.Num(); ++I)
	{
		if (Zones[I].Boss == Z.Boss && Zones[I].Id == Z.Id)
		{
			if (Z.Shape == FBSNetZone::Removed)
			{
				Zones.RemoveAt(I);
			}
			else
			{
				Zones[I] = Z;
			}
			return true;
		}
	}
	if (Z.Shape != FBSNetZone::Removed && Zones.Num() < Max)
	{
		Zones.Add(Z);
	}
	return true;
}

void FBSNetZoneBoard::Advance(float DeltaSeconds)
{
	for (FBSNetZone& Z : Zones)
	{
		Z.Progress = BSNetBossFxImpl::Clamp01(Z.Progress + Z.Rate * DeltaSeconds);
		Z.Dir = Z.DirAfter(DeltaSeconds);
	}
}

void FBSNetZoneBoard::Forget(int32 Boss)
{
	for (int32 I = Zones.Num() - 1; I >= 0; --I)
	{
		if (Zones[I].Boss == Boss)
		{
			Zones.RemoveAt(I);
		}
	}
}
