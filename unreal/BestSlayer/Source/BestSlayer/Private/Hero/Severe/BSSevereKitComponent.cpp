#include "Hero/Severe/BSSevereKitComponent.h"

#include "GameFramework/Actor.h"

namespace
{
	constexpr double SevereCm = 100.0;
	/** Les deux premiers croissants ont leur propre échelle (`orbit.size_first`). */
	constexpr int32 SevereFirstCrescents = 2;
}

bool UBSSevereKitComponent::KitLoad(const FData& Data, TArray<FString>& OutErrors)
{
	FBSSevereConfig Config;
	if (!FBSSevereConfig::Load(Data.Hero, Data.Controller, Data.Feedback, Data.Stats, Data.Loot, Config, OutErrors))
	{
		return false;
	}
	FBSHeroStats Catalog;
	Catalog.LoadCatalog(Data.Stats);
	Kit.Configure(Config, Catalog);

	BankClips.Reset();
	const FString Prefix = TEXT("animation_bank.clips.");
	for (const FBSFlatJson::FEntry& Entry : Data.Hero.Entries)
	{
		if (!Entry.bIsNumber && Entry.Key.StartsWith(Prefix))
		{
			BankClips.Add(Entry.Key.RightChop(Prefix.Len()), FName(*Entry.Text));
		}
	}
	PlaceKit();
	return true;
}

float UBSSevereKitComponent::KitFastestSpeed() const
{
	const FBSSevereConfig& Config = Kit.GetConfig();
	return FMath::Max(Config.Body.DashSpeed, Config.DashAttackStrikeSpeed);
}

FVector UBSSevereKitComponent::KitTick(const FTickInput& In)
{
	FBSSevereTickInput KitIn;
	KitIn.bAttackPressed = In.bAttackPressed;
	KitIn.bAttackHeld = In.bAttackHeld;
	KitIn.bDashPressed = In.bDashPressed;
	KitIn.bJumpPressed = In.bJumpPressed;
	KitIn.bSkillPressed = In.bSkillPressed;
	KitIn.bUltimatePressed = In.bUltimatePressed;
	KitIn.MoveDir = In.MoveDir;
	KitIn.AimYawDeg = In.AimYawDeg;
	KitIn.AimPitchDeg = In.AimPitchDeg;
	KitIn.SwingYawDeg = In.SwingYawDeg;
	KitIn.bHasSwingYaw = true;
	KitIn.bGrounded = In.bGrounded;
	KitIn.Position = In.Position;
	KitIn.Velocity = In.Velocity;
	RememberPositions();
	Kit.Tick(KitIn, *this);
	return Kit.GetMove().Velocity;
}

void UBSSevereKitComponent::KitRespawn(float InvulnerabilitySeconds, float HealthRatio)
{
	Kit.ClearEvents(); // les sons et gestes d'avant la réapparition ne se jouent pas à la nouvelle place
	Kit.Respawn(InvulnerabilitySeconds, HealthRatio);
	PlaceKit();
}

void UBSSevereKitComponent::PlaceKit()
{
	// Sans cela, l'affichage lissé tracerait un trait depuis l'origine du monde ou le lieu de la mort
	Kit.PlaceAt(FeetMeters(), GetOwner() ? static_cast<float>(GetOwner()->GetActorRotation().Yaw) : 0.f);
	RememberPositions();
}

void UBSSevereKitComponent::RememberPositions()
{
	PreviousCrescents.Reset();
	for (const FBSSevereCrescents::FFragment& F : Kit.GetCrescents().GetFragments())
	{
		PreviousCrescents.Add(F.Pos);
	}
	PreviousBolts.Reset();
	for (const FBSKitBolt& Bolt : Kit.GetBolts().Active())
	{
		PreviousBolts.Add(Bolt.Id, Bolt.Pos);
	}
}

void UBSSevereKitComponent::KitFlushEvents()
{
	// Copie vidée avant diffusion : un abonné peut provoquer un coup reçu, qui ajoute ses propres événements
	const TArray<FBSSevereEventData> Events = Kit.GetEvents();
	Kit.ClearEvents();
	const int32 ResetBefore = GetResetCount();
	for (const FBSSevereEventData& E : Events)
	{
		if (GetResetCount() != ResetBefore)
		{
			return; // un abonné a fait réapparaître le héros : la suite est périmée
		}
		if (E.Type == EBSSevereEvent::Shake)
		{
			AddShake(E.Value);
		}
		else if (E.Type == EBSSevereEvent::Feel)
		{
			PlayFeel(E.Name, E.Name2, E.Name3, E.Target, E.Dir);
		}
		else
		{
			OnSevereEventBP.Broadcast(ToInfo(E));
		}
	}
}

FName UBSSevereKitComponent::ClipKeyFor(const FBSSevereEventData& E) const
{
	switch (E.Type)
	{
	case EBSSevereEvent::Attacked:
		return FName(*FString::Printf(TEXT("attack_%d"), E.Step + 1));
	case EBSSevereEvent::DashStart:
		return TEXT("dash");
	case EBSSevereEvent::Special:
		if (E.Name == TEXT("dash"))
		{
			return TEXT("dash_attack");
		}
		if (E.Name == TEXT("ember_rise"))
		{
			return TEXT("jump_cancel");
		}
		return E.Name == TEXT("charge_cancel") ? FName() : FName(*E.Name); // charge, charge_release, plunge
	case EBSSevereEvent::SealPlaced:
		return TEXT("skill");
	case EBSSevereEvent::UltimateWindup:
		return TEXT("ult_windup");
	case EBSSevereEvent::UltimateWave:
		return E.Name.IsEmpty() ? FName(TEXT("ultimate")) : FName(); // la seconde vague part sans geste
	case EBSSevereEvent::Rise:
		return TEXT("jump");
	case EBSSevereEvent::Landed:
		return TEXT("land");
	case EBSSevereEvent::Died:
		return TEXT("death");
	default:
		return FName();
	}
}

FBSSevereEventInfo UBSSevereKitComponent::ToInfo(const FBSSevereEventData& E) const
{
	FBSSevereEventInfo Info;
	Info.Kind = static_cast<EBSSevereEventKind>(static_cast<uint8>(E.Type));
	Info.Name = E.Name.IsEmpty() ? FName() : FName(*E.Name);
	Info.Step = E.Step;
	Info.Location = E.At * SevereCm;
	Info.Direction = E.Dir;
	Info.TargetActor = E.Target != 0 ? FindActor(E.Target) : nullptr;
	const float ValueCm = E.Value * static_cast<float>(SevereCm);
	switch (E.Type)
	{
	case EBSSevereEvent::AirCastTelegraph:
	case EBSSevereEvent::PyrePlanted:
		Info.RadiusCm = ValueCm;
		Info.Seconds = E.Value2;
		break;
	case EBSSevereEvent::Eruption:
		Info.RadiusCm = ValueCm;
		Info.Strength = E.Value2;
		break;
	case EBSSevereEvent::SealPlaced:
	case EBSSevereEvent::SealMoved:
	case EBSSevereEvent::SealPulse:
		Info.RadiusCm = ValueCm;
		break;
	case EBSSevereEvent::FanRelease:
		Info.Strength = E.Value;
		Info.Count = FMath::RoundToInt(E.Value2);
		break;
	case EBSSevereEvent::UltimateWindup:
		Info.Seconds = E.Value;
		break;
	case EBSSevereEvent::UltimateWave:
		Info.RadiusCm = ValueCm;
		Info.HalfAngleDeg = E.Value2;
		break;
	default:
		break;
	}
	Info.ClipKey = ClipKeyFor(E);
	if (!Info.ClipKey.IsNone())
	{
		// La fiche nomme autrement certaines clés : combo.N, charge_hold (pose tenue), release, charge (ultime)
		FString Key = Info.ClipKey.ToString();
		if (E.Type == EBSSevereEvent::Attacked)
		{
			Key = FString::Printf(TEXT("combo.%d"), E.Step);
		}
		else if (E.Type == EBSSevereEvent::Special && E.Name == TEXT("charge"))
		{
			Key = TEXT("charge_hold");
		}
		else if (E.Type == EBSSevereEvent::Special && E.Name == TEXT("charge_release"))
		{
			Key = TEXT("release");
		}
		else if (E.Type == EBSSevereEvent::UltimateWindup)
		{
			Key = TEXT("charge");
		}
		Info.Clip = BankClips.FindRef(Key);
	}
	return Info;
}

float UBSSevereKitComponent::GetSkillCooldownSeconds() const
{
	return Kit.GetBody().SkillCooldownLeft();
}

float UBSSevereKitComponent::GetSkillCooldownRatio() const
{
	return Kit.GetBody().SkillCooldownRatio();
}

bool UBSSevereKitComponent::GetSeal(FVector& OutCenterCm, float& OutRadiusCm, int32& OutPulsesLeft) const
{
	const bool bActive = Kit.IsSealActive();
	OutCenterCm = bActive ? Kit.SealCenter() * SevereCm : FVector::ZeroVector;
	OutRadiusCm = bActive ? Kit.SealRadius() * static_cast<float>(SevereCm) : 0.f;
	OutPulsesLeft = Kit.SealPulsesLeft();
	return bActive;
}

int32 UBSSevereKitComponent::GetBraiseCount(const AActor* Target) const
{
	return Target ? Kit.BraiseCount(static_cast<uint64>(Target->GetUniqueID())) : 0;
}

void UBSSevereKitComponent::GetCrescents(TArray<FBSSevereCrescentView>& OutViews) const
{
	OutViews.Reset();
	const TArray<FBSSevereCrescents::FFragment>& Fragments = Kit.GetCrescents().GetFragments();
	const FBSSevereOrbit& Orbit = Kit.GetConfig().Orbit;
	for (int32 Index = 0; Index < Fragments.Num(); ++Index)
	{
		const FBSSevereCrescents::FFragment& F = Fragments[Index];
		// Un croissant ajouté depuis le dernier tick n'a pas de position précédente : il s'affiche où il est
		const FVector Before = PreviousCrescents.IsValidIndex(Index) ? PreviousCrescents[Index] : F.Pos;
		FBSSevereCrescentView& View = OutViews.AddDefaulted_GetRef();
		View.Location = FMath::Lerp(Before, F.Pos, static_cast<double>(TickAlpha())) * SevereCm;
		View.Heading = (F.Pos - Before).GetSafeNormal();
		View.Phase = static_cast<EBSSevereCrescentPhase>(static_cast<uint8>(F.Phase));
		View.Size = Index < SevereFirstCrescents ? Orbit.SizeFirst : Orbit.SizeExtra;
		View.bBurning = F.bBurning;
		View.Edge = F.Phase == FBSSevereCrescents::EPhase::Orbit ? Kit.GetEdgeLit() : 0.f;
	}
}

void UBSSevereKitComponent::GetBolts(TArray<FBSSevereBoltView>& OutViews) const
{
	OutViews.Reset();
	for (const FBSKitBolt& Bolt : Kit.GetBolts().Active())
	{
		const FVector* Before = PreviousBolts.Find(Bolt.Id);
		FBSSevereBoltView& View = OutViews.AddDefaulted_GetRef();
		View.Id = static_cast<int32>(Bolt.Id);
		View.Location = FMath::Lerp(Before ? *Before : Bolt.Pos, Bolt.Pos, static_cast<double>(TickAlpha())) * SevereCm;
		View.Heading = Bolt.Dir;
		View.Tag = FName(*Bolt.Tag);
		View.bIgnited = Bolt.bIgnited;
	}
}

bool UBSSevereKitComponent::AddStatModifier(const FString& Stat, EBSStatLayer Layer, float Value, const FString& SourceName)
{
	const bool bKnown = Kit.GetStats().CanModify(Stat, SourceName);
	RunOrDefer([this, Stat, Layer, Value, SourceName]()
	{
		Kit.GetStats().AddModifier(Stat, Layer, Value, SourceName);
		SyncKitStats();
	});
	return bKnown;
}

void UBSSevereKitComponent::RemoveStatSource(const FString& SourceName)
{
	RunOrDefer([this, SourceName]()
	{
		Kit.GetStats().RemoveSource(SourceName);
		SyncKitStats();
	});
}

void UBSSevereKitComponent::SetSpecialCount(const FString& Special, int32 Count)
{
	RunOrDefer([this, Special, Count]() { Kit.SetSpecialCount(Special, Count); });
}

void UBSSevereKitComponent::SyncKitStats()
{
	const int32 Before = Kit.GetCrescents().Count();
	Kit.SyncStats();
	if (Kit.GetCrescents().Count() != Before)
	{
		RememberPositions(); // les croissants viennent d'être rappelés : pas de traîne depuis leur ancienne place
	}
}
