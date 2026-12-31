#include "Match/BSMatchPilot.h"

#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Bosses/BSBossBase.h"
#include "Components/CapsuleComponent.h"
#include "Dom/JsonObject.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/Elites/BSEliteZone.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/PlatformMisc.h"
#include "GameFramework/Pawn.h"
#include "InputCoreTypes.h"
#include "Loading/BSRunPreload.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchGameMode.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchHud.h"
#include "Match/BSMatchPlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Progression/BSProgressionSubsystem.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UI/BSOfferScreenWidget.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UnrealClient.h"
#include "Waves/BSMatchFeed.h"
#include "Waves/BSWaveWorld.h"
#include "Widgets/SWidget.h"

namespace
{
	/** Aide de capture : sous cette part de vie, le héros est remis sur pied. */
	constexpr float MatchPilotHelpShare = 0.35f;
	const TCHAR* const MatchPilotHelp = TEXT("pilote_capture");

	FString MatchPilotDir() { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("PlayReport")); }

	FVector2D MatchPilotFlat(const FVector& At) { return FVector2D(At.X / 100.0, At.Y / 100.0); }

	FString MatchPilotKey(EBSMatchPhase Phase, int32 Wave)
	{
		switch (Phase)
		{
		case EBSMatchPhase::Prep: return TEXT("preparation");
		case EBSMatchPhase::Wave: return FString(TEXT("vague_")) + FString::FromInt(Wave);
		case EBSMatchPhase::Break: return TEXT("pause");
		case EBSMatchPhase::Boss: return TEXT("boss");
		case EBSMatchPhase::Victory: return TEXT("victoire");
		default: return TEXT("defaite");
		}
	}

	float MatchPilotMean(const TArray<float>& Values)
	{
		float Sum = 0.f;
		for (const float V : Values) { Sum += V; }
		return Values.Num() > 0 ? Sum / static_cast<float>(Values.Num()) : 0.f;
	}

	/** Values trié. */
	float MatchPilotP99(const TArray<float>& Values)
	{
		return Values.Num() > 0 ? Values[FMath::Clamp(FMath::FloorToInt(static_cast<float>(Values.Num()) * 0.99f), 0, Values.Num() - 1)] : 0.f;
	}
}

ABSMatchPilot::ABSMatchPilot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void ABSMatchPilot::BeginPlay()
{
	Super::BeginPlay();
	bKeepAlive = FParse::Param(FCommandLine::Get(), TEXT("BSAutoPlayKeepAlive"));
	FParse::Value(FCommandLine::Get(), TEXT("BSAutoPlayTimeout="), TimeoutS);
	FParse::Value(FCommandLine::Get(), TEXT("BSAutoPlayPower="), Power);
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this))
	{
		Feed->OnPhase.AddUObject(this, &ABSMatchPilot::HandlePhase);
		Feed->OnHeroDown.AddUObject(this, &ABSMatchPilot::HandleHeroDown);
	}
	UE_LOG(LogBestSlayer, Log, TEXT("Partie de contrôle (partie complète) : captures et mesures dans %s"), *MatchPilotDir());
}

void ABSMatchPilot::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this))
	{
		Feed->OnPhase.RemoveAll(this);
		Feed->OnHeroDown.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

ABSMatchDirector* ABSMatchPilot::Director() const
{
	const ABSMatchGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ABSMatchGameMode>() : nullptr;
	return Mode ? Mode->GetDirector() : nullptr;
}

ABSMatchPlayerController* ABSMatchPilot::Controller() const
{
	return GetWorld() ? Cast<ABSMatchPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr;
}

UBSOfferScreenWidget* ABSMatchPilot::Cards() const
{
	const ABSMatchPlayerController* PC = Controller();
	const ABSMatchHud* Hud = PC ? PC->GetHUD<ABSMatchHud>() : nullptr;
	return Hud ? Hud->GetOfferScreen() : nullptr;
}

// --- Moments --------------------------------------------------------------------------------------------------------

void ABSMatchPilot::HandlePhase(EBSMatchPhase Phase, int32 Wave)
{
	Moment = MatchPilotKey(Phase, Wave);
	MomentClock = 0.f;
	const auto Mark = [this](float AtS)
	{
		const FString Seconds = FMath::IsNearlyEqual(AtS, FMath::RoundToFloat(AtS))
			? FString(AtS < 10.f ? TEXT("_0") : TEXT("_")) + FString::FromInt(FMath::RoundToInt(AtS)) + TEXT("s")
			: FString::Printf(TEXT("_%04dms"), FMath::RoundToInt(AtS * 1000.f));
		ShootLater(Moment + Seconds, AtS);
	};
	switch (Phase)
	{
	case EBSMatchPhase::Prep: Mark(3.f); break;
	case EBSMatchPhase::Wave: Mark(10.f); Mark(25.f); break;
	case EBSMatchPhase::Boss: Mark(3.f); Mark(12.f); Mark(30.f); Mark(60.f); break;
	case EBSMatchPhase::Victory:
	case EBSMatchPhase::Defeat:
		// Le dernier coup au ralenti, la chute du corps, puis le bilan
		for (const float AtS : {0.4f, 1.f, 1.8f, 3.f, 4.f}) { Mark(AtS); }
		// Puis l'écran de fin que voit vraiment le joueur : le bilan du HUD ne sert qu'aux parties sans menus
		BilanAt = Clock + 5.f;
		ShootLater(TEXT("bilan"), 7.5f);
		EndAt = Clock + 9.f;
		break;
	default: break;
	}
}

void ABSMatchPilot::HandleHeroDown()
{
	++Downs;
	ShootLater(TEXT("ko"), 0.8f);
}

void ABSMatchPilot::ShootLater(const FString& Name, float DelayS)
{
	if (!ShotNames.Contains(Name))
	{
		ShotNames.Add(Name);
		Waiting.Add(TPair<FString, float>(Name, Clock + DelayS));
	}
}

void ABSMatchPilot::FlushShots()
{
	// Une capture par image : le moteur n'en garde qu'une demande à la fois
	for (int32 i = 0; i < Waiting.Num(); ++i)
	{
		if (Clock < Waiting[i].Value)
		{
			continue;
		}
		const FString Path = FPaths::Combine(MatchPilotDir(), Waiting[i].Key + TEXT(".png"));
		Waiting.RemoveAt(i);
		FScreenshotRequest::RequestScreenshot(Path, true, false);
		Shots.Add(Path);
		ShotFrames = 3;
		// Où étaient le héros et l'objectif : une image prise dans un mur se comprend sans rejouer la partie
		const APlayerController* Seer = GetWorld()->GetFirstPlayerController();
		const APawn* Seen = Seer ? Seer->GetPawn() : nullptr;
		UE_LOG(LogBestSlayer, Log, TEXT("Capture demandée : %s (héros %s, objectif %s)"), *Path, Seen ? *Seen->GetActorLocation().ToCompactString() : TEXT("-"),
			Seer && Seer->PlayerCameraManager ? *Seer->PlayerCameraManager->GetCameraLocation().ToCompactString() : TEXT("-"));
		Views.Add(FString::Printf(TEXT("%s : héros %s, objectif %s, regard %s, visée %s"), *FPaths::GetBaseFilename(Path), Seen ? *Seen->GetActorLocation().ToCompactString() : TEXT("-"),
			Seer && Seer->PlayerCameraManager ? *Seer->PlayerCameraManager->GetCameraLocation().ToCompactString() : TEXT("-"),
			Seer && Seer->PlayerCameraManager ? *Seer->PlayerCameraManager->GetCameraRotation().ToString() : TEXT("-"),
			Seer ? *Seer->GetControlRotation().ToString() : TEXT("-")));
		return;
	}
}

// --- Jeu ------------------------------------------------------------------------------------------------------------

bool ABSMatchPilot::PickCard()
{
	UBSOfferScreenWidget* Screen = Cards();
	if (!Screen || !Screen->IsOfferOpen())
	{
		bOfferSeen = false;
		return false;
	}
	if (!bOfferSeen)
	{
		bOfferSeen = true;
		OfferClock = 0.f;
		OfferPressAt = 2.4f; // le temps de les voir arriver, et que le verrou anti-clic s'ouvre
		++Offers;
		ShootLater(FString(TEXT("offre_")) + FString::FromInt(Offers), 1.4f);
	}
	if (OfferClock > 14.f)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Partie de contrôle : écran des cartes bloqué, offre abandonnée"));
		Screen->ClearOffers();
		return true;
	}
	if (OfferClock >= OfferPressAt)
	{
		// Même chemin qu'un joueur : la touche arrive au widget, qui garde son verrou et ses règles
		OfferPressAt = OfferClock + 1.2f;
		const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three};
		const FKeyEvent KeyPress(Keys[Offers % 3], FModifierKeysState(), static_cast<uint32>(0), false, 0, 0);
		Screen->TakeWidget()->OnKeyDown(Screen->GetCachedGeometry(), KeyPress);
	}
	return true;
}

void ABSMatchPilot::KeepAlive(UBSMatchHeroRig& R)
{
	if (!bKeepAlive || R.IsDead())
	{
		return;
	}
	if (!bHelped)
	{
		// Pas de remise en vie en boucle : elle viderait la jauge d'ultime de certains kits, jamais montrée alors
		bHelped = true;
		R.AddModifier(TEXT("damage_taken_mult"), EBSStatLayer::Mult, 0.25f, MatchPilotHelp);
	}
	if (R.GetHealth() < R.GetMaxHealth() * MatchPilotHelpShare)
	{
		R.Respawn(R.GetOwner()->GetActorLocation(), 0.f, 1.f);
		LastHealth = -1.f;
		++Revives;
	}
}

void ABSMatchPilot::See(FBSPilotView& Out, const ABSMatchDirector& D, const UBSMatchHeroRig& R)
{
	const FVector Me = R.GetOwner()->GetActorLocation();
	Out.Me = MatchPilotFlat(Me);
	Out.bDead = R.IsDead();
	const float Health = R.GetHealth();
	Out.bHurt = LastHealth >= 0.f && Health < LastHealth - 0.5f;
	LastHealth = Health;
	const auto Ready = [](float Cooldown) { return Cooldown >= 0.f && Cooldown <= 0.001f; };
	Out.bDashReady = Ready(R.GetDashCooldown());
	Out.bSkillReady = Ready(R.GetSkillCooldown());
	Out.Ultimate = R.GetUltimate();
	const FBSMatchRun& Run = D.GetRun();
	Out.Center = MatchPilotFlat(D.GetActorLocation());
	Out.HalfSizeM = Run.GetState().GetConfig().BossArenaEdge;
	Out.bPrompt = !D.GetPrompt().IsEmpty();

	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		if (!It->CanReceiveHeroHit()) { continue; }
		FBSPilotFoe Foe;
		Foe.Id = static_cast<int32>(It->GetUniqueID());
		Foe.At = MatchPilotFlat(It->GetActorLocation());
		Foe.RadiusM = It->GetCapsuleComponent()->GetScaledCapsuleRadius() / 100.f;
		Foe.bWinding = It->IsWindingUp();
		Out.Foes.Add(Foe);
	}
	for (const TWeakObjectPtr<ABSBossBase>& Up : D.GetBosses())
	{
		const ABSBossBase* Boss = Up.Get();
		if (!Boss || Boss->IsDead()) { continue; }
		FBSPilotFoe Foe;
		Foe.Id = static_cast<int32>(Boss->GetUniqueID());
		Foe.At = MatchPilotFlat(Boss->GetActorLocation());
		Foe.RadiusM = Boss->GetCapsuleComponent()->GetScaledCapsuleRadius() / 100.f;
		Foe.bBoss = true;
		Foe.bWinding = Boss->GetBossState() == EBSBossState::Windup;
		Out.Foes.Add(Foe);
		for (const FBSBossZone& Z : Boss->Zones)
		{
			FBSPilotZone Zone;
			Zone.Shape = Z.Shape == EBSBossZoneShape::Disc ? FBSPilotZone::EShape::Disc
				: (Z.Shape == EBSBossZoneShape::Corridor || Z.Shape == EBSBossZoneShape::Sweep ? FBSPilotZone::EShape::Corridor : FBSPilotZone::EShape::Annulus);
			Zone.Center = MatchPilotFlat(Z.Center);
			Zone.Direction = FVector2D(Z.Direction.X, Z.Direction.Y).GetSafeNormal();
			Zone.A = (Z.Shape == EBSBossZoneShape::Sweep ? Z.SizeA + 0.5f * Z.SizeB : Z.SizeA) / 100.f;
			Zone.B = Z.SizeB / 100.f;
			Zone.Progress = Z.Progress;
			Out.Zones.Add(Zone);
		}
	}
	for (TActorIterator<ABSEliteZone> It(GetWorld()); It; ++It)
	{
		if (!It->IsDangerous()) { continue; }
		FBSPilotZone Zone;
		Zone.Center = MatchPilotFlat(It->GetActorLocation());
		Zone.A = It->GetRadiusCm() / 100.f;
		Zone.Progress = It->IsWarning() ? 0.5f : 1.f;
		Out.Zones.Add(Zone);
	}

	// But : coffre, puis portail de la Faille, puis point d'intérêt
	const auto Aim = [&Out, &D](const FVector2D& Point)
	{
		Out.bGoal = true;
		Out.Goal = MatchPilotFlat(BSWaveWorld::ToWorld(Point, D.GetActorLocation()));
	};
	const FBSEventDirector& Happening = Run.GetEvents();
	if (Happening.Chests().Num() > 0) { Aim(Happening.Chests()[0].Pos); }
	else if (Run.GetRift().IsPortalOpen()) { Aim(Run.GetRift().PortalPos()); }
	else if (Happening.HasPoi() && !Happening.IsBreachOpen()) { Aim(Happening.PoiPos()); }
}

void ABSMatchPilot::Obey(const FBSPilotOrder& Order, float Dt, ABSMatchDirector& D, UBSMatchHeroRig& R)
{
	ABSMatchPlayerController* PC = Controller();
	const FVector Me = R.GetOwner()->GetActorLocation();
	if (Order.bLook)
	{
		LookPoint = FVector(Order.LookAt.X * 100.0, Order.LookAt.Y * 100.0, Me.Z);
		bLooks = true;
	}
	if (PC && bLooks)
	{
		// La caméra suit en douceur : captures lisibles, comme un joueur qui garde sa cible au centre
		FRotator View = PC->GetControlRotation();
		const FVector To = (LookPoint - Me).GetSafeNormal2D();
		if (!To.IsNearlyZero())
		{
			View.Yaw = FMath::RInterpTo(FRotator(0.f, View.Yaw, 0.f), FRotator(0.f, To.Rotation().Yaw, 0.f), Dt, 3.5f).Yaw;
			PC->SetControlRotation(View);
			// Le coup part vers la cible même si la caméra n'y est pas encore
			R.SetAim(To.Rotation().Yaw, View.Pitch);
		}
	}
	R.SetMove(FVector(Order.Move.X, Order.Move.Y, 0.0));
	if (Order.bAttack) { R.PressAttack(); }
	if (R.IsInputLocked()) { bHolding = false; } // commande perdue pendant l'arrivée : renvoyée dès qu'elle est rendue
	else if (Order.bHold != bHolding)
	{
		bHolding = Order.bHold;
		R.SetAttackHeld(bHolding);
	}
	if (Order.bDash) { R.PressDash(); }
	if (Order.bJump) { R.PressJump(); }
	if (Order.bSkill)
	{
		R.PressSkill();
		++Skills;
	}
	if (Order.bUltimate)
	{
		R.PressUltimate();
		++Ultimates;
		if (Ultimates <= 3)
		{
			// La préparation dure de 0,3 à 0,7 s : une seule image à 0,6 s ne montrait jamais la frappe
			const FString Shot = FString(TEXT("ultime_")) + FString::FromInt(Ultimates);
			ShootLater(Shot, 0.5f);
			ShootLater(Shot + TEXT("_frappe"), 0.8f);
			ShootLater(Shot + TEXT("_suite"), 1.2f);
		}
	}
	if (Order.bInteract)
	{
		if (!D.GetStall()) { D.PressInteract(); } // l'étal ouvre un écran de joueur ; le pilote achète sans lui
		++Interactions;
	}
}

void ABSMatchPilot::Drive(float Dt, ABSMatchDirector& D)
{
	UBSMatchHeroRig* R = D.GetRig();
	ABSMatchPlayerController* PC = Controller();
	if (!R || !PC || !R->IsReady())
	{
		return;
	}
	if (!bReady)
	{
		bReady = true;
		PC->SetPiloted(true);
		Brain.Configure(R->HeroId.ToString());
		if (Power > 1.f) { R->AddModifier(TEXT("damage_mult"), EBSStatLayer::Mult, Power, MatchPilotHelp); }
	}
	KeepAlive(*R);

	// Étal : regarder, capturer, puis acheter ce que la bourse permet
	const FBSMerchantStall* Stall = D.GetStall();
	if (Stall && !bStallOn)
	{
		ShootLater(TEXT("etal"), 0.5f);
		BuyWait = 1.2f;
	}
	bStallOn = Stall != nullptr;
	BuyWait -= Dt;
	if (Stall && BuyWait <= 0.f)
	{
		BuyWait = 1.f;
		int32 Level = 0;
		int32 Gold = 0;
		float Xp = 0.f;
		D.GetProgress(Level, Gold, Xp);
		for (int32 i = 0; i < Stall->Entries.Num(); ++i)
		{
			if (!Stall->Entries[i].bSold && Stall->Entries[i].Price <= Gold)
			{
				D.PressBuy(i);
				++Purchases;
				break;
			}
		}
	}

	const bool bEventNow = D.GetRun().GetEvents().IsActive();
	if (bEventNow && !bEventOn)
	{
		++Events;
		ShootLater(FString(TEXT("evenement_")) + FString::FromInt(Events), 1.5f);
	}
	bEventOn = bEventNow;

	if (ABSBossBase* Boss = D.GetBoss())
	{
		if (Boss != SeenBoss.Get())
		{
			SeenBoss = Boss;
			LastBossHealth = -1.f;
			Bosses.Add(Boss->BossId.ToString());
			if (!Boss->bFinalBoss) { ShootLater(FString(TEXT("mi_boss_")) + Boss->BossId.ToString(), 6.f); }
		}
		if (!Boss->IsDead() && Boss->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore)
		{
			const double GapCm = FVector::Dist2D(Boss->GetActorLocation(), R->GetOwner()->GetActorLocation()) - Boss->GetCapsuleComponent()->GetScaledCapsuleRadius();
			ChargeFramesInReach += GapCm <= 280.0 ? 1 : 0;
			HitsDuringCharge += LastBossHealth >= 0.f && Boss->GetHealth() < LastBossHealth ? 1 : 0;
		}
		LastBossHealth = Boss->GetHealth();
	}

	FBSPilotView View;
	View.Dt = Dt;
	See(View, D, *R);
	Obey(Brain.Think(View), Dt, D, *R);
}

void ABSMatchPilot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bReported)
	{
		return;
	}
	const double Now = GetWorld()->GetRealTimeSeconds();
	const float Real = LastReal >= 0.0 ? static_cast<float>(Now - LastReal) : 0.f;
	LastReal = Now;
	Clock += Real;
	MomentClock += Real;
	OfferClock += Real;
	ABSMatchDirector* D = Director();
	const bool bRunning = D && D->IsRunning();

	FMoment& M = Moments.FindOrAdd(Moment);
	if (ShotFrames > 0)
	{
		--ShotFrames; // écrire la capture fige l'image environ 280 ms : c'est le prix du contrôle, pas du jeu
	}
	else if (Clock > 2.f && Real > 0.f) // les premières images chargent encore
	{
		M.FrameMs.Add(Real * 1000.f);
		if (Real > 0.05f)
		{
			Hitches.Add(FString::Printf(TEXT("%.1f s, %s : %.0f ms, %d ennemis"), Clock, *Moment, Real * 1000.f, bRunning ? D->GetAliveEnemies() : 0));
			UE_LOG(LogBestSlayer, Log, TEXT("À-coup : %s"), *Hitches.Last());
		}
	}
	if (bRunning) { M.MaxAlive = FMath::Max(M.MaxAlive, D->GetAliveEnemies()); }

	const bool bOffer = PickCard();
	if (bRunning && !bOffer && !D->IsOver() && !GetWorld()->IsPaused())
	{
		Drive(FMath::Min(DeltaSeconds, 0.1f), *D);
	}
	IdlePause = bRunning && !bOffer && !D->IsOver() && GetWorld()->IsPaused() ? IdlePause + Real : 0.f;
	if (IdlePause > 2.f)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Partie de contrôle : pause ouverte par une touche du clavier, refermée"));
		IdlePause = 0.f;
		if (ABSMatchPlayerController* PC = Controller()) { PC->ClosePause(); }
	}
	if (D && D->IsBossFalling() && !ShotNames.Contains(TEXT("mort_0300ms")))
	{
		// Le coup de grâce au ralenti et la chute : la phase « victoire » ne s'annonce qu'une fois le corps à terre
		ShootLater(TEXT("mort_0300ms"), 0.3f);
		ShootLater(TEXT("mort_01s"), 1.f);
		ShootLater(TEXT("mort_02s"), 2.f);
		ShootLater(TEXT("mort_03s"), 3.f);
	}
	if (BilanAt > 0.f && Clock >= BilanAt)
	{
		BilanAt = -1.f;
		if (UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>(); Menus && D) { Menus->OpenEnd(D->IsVictory()); }
	}
	FlushShots();

	if (D && !D->GetFailure().IsEmpty()) { WriteReport(FString(TEXT("partie non lancée : ")) + D->GetFailure()); }
	else if (!bRunning && Clock > 20.f) { WriteReport(TEXT("pas de directeur de partie")); }
	else if (EndAt > 0.f && Clock >= EndAt) { WriteReport(Moment); }
	else if (Clock >= TimeoutS) { WriteReport(TEXT("temps écoulé")); }
}

// --- Rapport --------------------------------------------------------------------------------------------------------

void ABSMatchPilot::WriteReport(const FString& Outcome)
{
	bReported = true;
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("issue"), Outcome);
	Root->SetNumberField(TEXT("duree_s"), Clock);
	Root->SetNumberField(TEXT("remises_en_vie_aide_capture"), Revives);
	Root->SetBoolField(TEXT("aide_degats_recus_divises_par_4"), bHelped);
	Root->SetNumberField(TEXT("aide_degats_infliges"), Power);
	Root->SetNumberField(TEXT("coups_au_boss_pendant_sa_charge"), HitsDuringCharge);
	Root->SetNumberField(TEXT("images_a_portee_pendant_sa_charge"), ChargeFramesInReach);

	const auto Names = [](const TArray<FString>& List)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const FString& Name : List) { Out.Add(MakeShared<FJsonValueString>(Name)); }
		return Out;
	};
	if (const ABSMatchGameMode* Mode = GetWorld()->GetAuthGameMode<ABSMatchGameMode>())
	{
		Root->SetStringField(TEXT("heros"), Mode->GetHeroId());
		Root->SetStringField(TEXT("arene"), Mode->GetArenaId());
	}
	Root->SetArrayField(TEXT("boss_rencontres"), Names(Bosses));
	if (const ABSMatchDirector* D = Director(); D && D->IsRunning())
	{
		const FBSMatchRun& Run = D->GetRun();
		Root->SetStringField(TEXT("mode"), Run.GetChoice().Mode);
		Root->SetNumberField(TEXT("graine"), D->Seed);
		Root->SetNumberField(TEXT("vague"), Run.GetFlow().GetWave());
		Root->SetNumberField(TEXT("temps_de_partie_s"), Run.GetState().Clock());
		Root->SetNumberField(TEXT("eliminations"), Run.GetState().GetKills());
		Root->SetNumberField(TEXT("degats_infliges"), Run.GetState().GetDamageDealt());
		int32 Level = 0;
		int32 Gold = 0;
		float Xp = 0.f;
		if (D->GetProgress(Level, Gold, Xp))
		{
			Root->SetNumberField(TEXT("niveau"), Level);
			Root->SetNumberField(TEXT("or"), Gold);
		}
	}
	Root->SetNumberField(TEXT("ko"), Downs);
	Root->SetNumberField(TEXT("offres_de_cartes"), Offers);
	Root->SetNumberField(TEXT("achats"), Purchases);
	Root->SetNumberField(TEXT("interactions"), Interactions);
	Root->SetNumberField(TEXT("evenements"), Events);
	Root->SetNumberField(TEXT("competences"), Skills);
	Root->SetNumberField(TEXT("ultimes"), Ultimates);

	const TSharedRef<FJsonObject> Parts = MakeShared<FJsonObject>();
	TArray<float> All;
	for (TPair<FString, FMoment>& Pair : Moments)
	{
		TArray<float>& Frames = Pair.Value.FrameMs;
		if (Frames.Num() == 0)
		{
			continue;
		}
		All.Append(Frames);
		Frames.Sort();
		const float Mean = MatchPilotMean(Frames);
		const TSharedRef<FJsonObject> Part = MakeShared<FJsonObject>();
		Part->SetNumberField(TEXT("images"), Frames.Num());
		Part->SetNumberField(TEXT("ms_moyenne"), Mean);
		Part->SetNumberField(TEXT("ips_moyennes"), 1000.f / FMath::Max(Mean, 0.01f));
		Part->SetNumberField(TEXT("ms_99e_centile"), MatchPilotP99(Frames));
		Part->SetNumberField(TEXT("ms_pire"), Frames.Last());
		Part->SetNumberField(TEXT("ennemis_en_vie_max"), Pair.Value.MaxAlive);
		Parts->SetObjectField(Pair.Key, Part);
	}
	Root->SetObjectField(TEXT("moments"), Parts);
	if (All.Num() > 0)
	{
		All.Sort();
		Root->SetNumberField(TEXT("ips_moyennes"), 1000.f / FMath::Max(MatchPilotMean(All), 0.01f));
		Root->SetNumberField(TEXT("ms_99e_centile"), MatchPilotP99(All));
		Root->SetNumberField(TEXT("images_au_dessus_16_6_ms"), All.FilterByPredicate([](float V) { return V > 16.7f; }).Num());
	}
	if (const UBSRunPreload* Preload = UBSRunPreload::Of(this))
	{
		Root->SetNumberField(TEXT("chargements_en_jeu"), Preload->GetStalls().Num());
		Root->SetArrayField(TEXT("chargements_en_jeu_liste"), Names(Preload->GetStalls()));
		Root->SetNumberField(TEXT("assets_precharges"), Preload->GetGate().Done);
	}
	Root->SetArrayField(TEXT("a_coups_hors_captures"), Names(Hitches));
	Root->SetArrayField(TEXT("captures"), Names(Shots));
	Root->SetArrayField(TEXT("vues"), Names(Views));

	FString Text;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	FJsonSerializer::Serialize(Root, Writer);
	const FString Path = FPaths::Combine(MatchPilotDir(), TEXT("play_report.json"));
	FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogBestSlayer, Log, TEXT("Partie de contrôle terminée (%s) : %s"), *Outcome, *Path);
	FPlatformMisc::RequestExit(false);
}
