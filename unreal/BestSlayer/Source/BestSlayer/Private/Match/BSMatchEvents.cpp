// Événements aléatoires et Faille : portage de src/gameplay/events/event_rules.gd, event_director.gd, rift_rules.gd et
// rift_director.gd. L'ordre des tirages est celui de Godot : même graine, mêmes événements.

#include "Match/BSMatchEvents.h"

#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSProgressionNum.h"

#include <cmath>

namespace
{
	/** Tour complet en double : TAU de Godot. */
	constexpr double EventTau = 6.283185307179586;

	const FString& EventGold()
	{
		static const FString Gold(TEXT("gold"));
		return Gold;
	}

	TArray<FBSResourceAmount> EventGoldOf(int32 Amount)
	{
		TArray<FBSResourceAmount> Out;
		BSResources::Add(Out, EventGold(), Amount);
		return Out;
	}

	FVector2D EventPolar(double Angle, double Radius)
	{
		return FVector2D(std::cos(Angle) * Radius, std::sin(Angle) * Radius);
	}

	EBSMatchEventType EventTypeOf(const FString& Kind)
	{
		if (Kind == TEXT("altar")) { return EBSMatchEventType::Altar; }
		if (Kind == TEXT("merchant")) { return EBSMatchEventType::Merchant; }
		if (Kind == TEXT("convoy")) { return EBSMatchEventType::Convoy; }
		if (Kind == TEXT("breach")) { return EBSMatchEventType::Breach; }
		if (Kind == TEXT("anomaly")) { return EBSMatchEventType::Anomaly; }
		return EBSMatchEventType::None;
	}
}

// --- Données ----------------------------------------------------------------------------------------------------------

TArray<FString> FBSEventsConfig::IdsIn(const FBSFlatJson& Json, const FString& Prefix)
{
	const FString Start = Prefix + TEXT(".");
	TArray<FString> Out;
	for (const FBSFlatJson::FEntry& E : Json.Entries)
	{
		if (!E.Key.StartsWith(Start))
		{
			continue;
		}
		const FString Rest = E.Key.Mid(Start.Len(), E.Key.Len() - Start.Len());
		int32 End = 0;
		while (End < Rest.Len() && (*Rest)[End] != TEXT('.'))
		{
			++End;
		}
		const FString Id = Rest.Mid(0, End);
		if (!Out.Contains(Id))
		{
			Out.Add(Id);
		}
	}
	Out.Sort([](const FString& A, const FString& B) { return BSProgressionNum::Less(A, B); });
	return Out;
}

FBSMatchModels FBSMatchModels::Read(const FBSFlatJson& Json)
{
	FBSMatchModels Out;
	const FString Prefix(TEXT("events."));
	for (const FBSFlatJson::FEntry& E : Json.Entries)
	{
		if (E.bIsNumber || E.Text.IsEmpty())
		{
			continue;
		}
		if (E.Key == TEXT("breach_chest"))
		{
			Out.BreachChest = E.Text;
		}
		else if (E.Key.StartsWith(Prefix) && !E.Key.Mid(Prefix.Len(), E.Key.Len()).Contains(TEXT(".")))
		{
			FEventModel Model;
			Model.Id = E.Key.Mid(Prefix.Len(), E.Key.Len());
			Model.Path = E.Text;
			Out.Events.Add(Model);
		}
	}
	return Out;
}

FString FBSMatchModels::ForEvent(const FBSEventDef& Def) const
{
	if (!Def.Model.IsEmpty())
	{
		return Def.Model;
	}
	for (const FEventModel& E : Events)
	{
		if (E.Id == Def.Id)
		{
			return E.Path;
		}
	}
	return FString();
}

const FBSEventDef* FBSEventsConfig::Find(const FString& Id) const
{
	for (const FBSEventDef& E : Events)
	{
		if (E.Id == Id)
		{
			return &E;
		}
	}
	return nullptr;
}

bool FBSEventsConfig::Load(const FBSFlatJson& Json, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	*this = FBSEventsConfig();
	const FBSFlatReader R(Json, TEXT("events.json"), OutErrors);
	auto Real = [&R](const FString& Key) { return BSProgressionNum::Exact(R.Num(Key)); };

	Modes = Json.Texts(TEXT("modes"));
	for (const float W : Json.Numbers(TEXT("windows_after_waves")))
	{
		Windows.Add(FMath::RoundToInt(W));
	}
	PoiSeconds = R.Num(TEXT("poi_seconds"));
	AnomalySeconds = R.Num(TEXT("anomaly_seconds"));
	Placement.RingMin = Real(TEXT("poi_ring_min"));
	Placement.RingMax = Real(TEXT("poi_ring_max"));
	Placement.HeroDistance = Real(TEXT("poi_hero_distance"));
	Placement.Attempts = R.Int(TEXT("poi_attempts"));

	for (const FString& Id : IdsIn(Json, TEXT("events")))
	{
		const FString Base = FString(TEXT("events.")) + Id;
		auto K = [&Base](const TCHAR* Field) { return FBSFlatJson::Key(Base, FString(Field)); };
		FBSEventDef D;
		D.Id = Id;
		D.Label = Json.TextOr(K(TEXT("label")), Id);
		D.Sub = Json.TextOr(K(TEXT("sub")), FString());
		D.Type = EventTypeOf(Json.TextOr(K(TEXT("kind")), FString()));
		D.Weight = R.Int(K(TEXT("weight")));
		D.MinWave = R.Int(K(TEXT("min_wave")));
		D.bSoloOnly = R.OptBool(K(TEXT("solo_only")), false);
		switch (D.Type)
		{
		case EBSMatchEventType::Altar:
			D.SacrificeBase = R.Num(K(TEXT("sacrifice_base")));
			D.SacrificeMax = R.Num(K(TEXT("sacrifice_max")));
			D.HealthFloor = R.Num(K(TEXT("health_floor")));
			break;
		case EBSMatchEventType::Merchant:
		{
			D.OfferCount = R.Int(K(TEXT("offer_count")));
			D.MinRarity = Json.TextOr(K(TEXT("min_rarity")), FBSItemCatalog::RarityId(0));
			D.DiscountMin = Real(K(TEXT("discount_min")));
			D.DiscountMax = Real(K(TEXT("discount_max")));
			D.CurseChance = Real(K(TEXT("curse_chance")));
			for (int32 Rank = 0; Rank < FBSItemCatalog::RarityCount; ++Rank)
			{
				D.BasePrice.Add(R.Int(FBSFlatJson::Key(K(TEXT("base_price")), FBSItemCatalog::RarityId(Rank))));
			}
			D.Pitches = Json.Texts(K(TEXT("pitches")));
			const FString CursesKey = K(TEXT("curses"));
			for (int32 i = 0; i < Json.ArrayNum(CursesKey); ++i)
			{
				const FString CurseKey = FBSFlatJson::Key(CursesKey, i);
				FBSEventCurse C;
				C.Id = Json.TextOr(FBSFlatJson::Key(CurseKey, FString(TEXT("id"))), FString());
				C.Label = Json.TextOr(FBSFlatJson::Key(CurseKey, FString(TEXT("label"))), C.Id);
				C.Weight = R.Int(FBSFlatJson::Key(CurseKey, FString(TEXT("weight"))));
				const FString StatsKey = FBSFlatJson::Key(CurseKey, FString(TEXT("stats")));
				for (const FString& Stat : IdsIn(Json, StatsKey))
				{
					FBSItemStat S;
					S.Key = Stat;
					S.Value = Real(FBSFlatJson::Key(StatsKey, Stat));
					C.Stats.Add(S);
				}
				D.Curses.Add(C);
			}
			break;
		}
		case EBSMatchEventType::Convoy:
		{
			D.Model = Json.TextOr(K(TEXT("model")), FString());
			D.Seconds = R.Num(K(TEXT("seconds")));
			D.LootGoldBase = R.Int(K(TEXT("loot_gold_base")));
			D.LootGoldPerWave = R.Int(K(TEXT("loot_gold_per_wave")));
			D.EscortGoldMult = R.Num(K(TEXT("escort_gold_mult")));
			D.EscortDistance = R.Num(K(TEXT("escort_distance")));
			D.EscortSpeed = R.Num(K(TEXT("escort_speed")));
			D.EscortRadius = R.Num(K(TEXT("escort_radius")));
			D.AmbushBase = R.Int(K(TEXT("ambush_base")));
			D.AmbushPerWaves = FMath::Max(R.Int(K(TEXT("ambush_per_waves"))), 1);
			D.AmbushMax = R.Int(K(TEXT("ambush_max")));
			D.AmbushRingMin = Real(K(TEXT("ambush_ring_min")));
			D.AmbushRingMax = Real(K(TEXT("ambush_ring_max")));
			const FString TypesKey = K(TEXT("ambush_types"));
			for (int32 i = 0; i < Json.ArrayNum(TypesKey); ++i)
			{
				const FString TypeKey = FBSFlatJson::Key(TypesKey, i);
				FBSEventDef::FWeight W;
				W.Id = Json.TextOr(FBSFlatJson::Key(TypeKey, FString(TEXT("id"))), FString());
				W.Weight = R.Int(FBSFlatJson::Key(TypeKey, FString(TEXT("weight"))));
				D.AmbushTypes.Add(W);
			}
			break;
		}
		case EBSMatchEventType::Breach:
			D.LootSeconds = R.Num(K(TEXT("loot_seconds")));
			D.ChestsBase = R.Int(K(TEXT("chests_base")));
			D.ChestsPerWaves = FMath::Max(R.Int(K(TEXT("chests_per_waves"))), 1);
			D.ChestsMax = R.Int(K(TEXT("chests_max")));
			D.ChestRingMin = Real(K(TEXT("chest_ring_min")));
			D.ChestRingMax = Real(K(TEXT("chest_ring_max")));
			D.DangerBudgetMult = R.Num(K(TEXT("danger_budget_mult")));
			D.DangerRingMin = Real(K(TEXT("danger_ring_min")));
			D.DangerRingMax = Real(K(TEXT("danger_ring_max")));
			break;
		case EBSMatchEventType::Anomaly:
		{
			const FString ModsKey = K(TEXT("modifiers"));
			for (int32 i = 0; i < Json.ArrayNum(ModsKey); ++i)
			{
				const FString ModKey = FBSFlatJson::Key(ModsKey, i);
				FBSEventModifier M;
				M.Stat = Json.TextOr(FBSFlatJson::Key(ModKey, FString(TEXT("stat"))), FString());
				M.Layer = Json.TextOr(FBSFlatJson::Key(ModKey, FString(TEXT("layer"))), FString(TEXT("add")));
				M.Value = R.Num(FBSFlatJson::Key(ModKey, FString(TEXT("value"))));
				D.Modifiers.Add(M);
			}
			break;
		}
		case EBSMatchEventType::None:
			OutErrors.Add(FString(TEXT("events.json > ")) + K(TEXT("kind")));
			break;
		}
		Events.Add(D);
	}
	return OutErrors.Num() == ErrorsBefore;
}

// --- Règles -----------------------------------------------------------------------------------------------------------

namespace BSEventRules
{
	bool IsWindow(int32 Wave, const FBSEventsConfig& Cfg, const FString& Mode)
	{
		return Cfg.Modes.Contains(Mode) && Cfg.Windows.Contains(Wave);
	}

	const FBSEventDef* Draw(const FBSEventsConfig& Cfg, int32 Wave, bool bSolo, FBSGameRng& Rng)
	{
		TArray<FBSWeighted> Pool;
		for (int32 i = 0; i < Cfg.Events.Num(); ++i)
		{
			const FBSEventDef& E = Cfg.Events[i];
			if (Wave >= E.MinWave && E.Weight > 0 && (bSolo || !E.bSoloOnly))
			{
				FBSWeighted W;
				W.Id = E.Id;
				W.Weight = E.Weight;
				W.Payload = i;
				Pool.Add(W);
			}
		}
		const int32 Picked = Rng.PickWeighted(Pool);
		return Pool.IsValidIndex(Picked) ? &Cfg.Events[Pool[Picked].Payload] : nullptr;
	}

	float PactCost(int32 PactsDone, const FBSEventDef& Altar)
	{
		return FMath::Min(Altar.SacrificeBase * static_cast<float>(1 + FMath::Max(PactsDone, 0)), Altar.SacrificeMax);
	}

	bool PactAllowed(float CurrentMax, float BaseMax, float Cost, const FBSEventDef& Altar)
	{
		// Marge d'un dix-millième, comme Godot, en relatif : les PV sont des float
		return CurrentMax * (1.f - Cost) >= Altar.HealthFloor * BaseMax - 0.0001f * FMath::Max(BaseMax, 1.f);
	}

	FString Source(const FString& Id, int32 Index)
	{
		const FString Name = FString(TEXT("event:")) + Id;
		return Index >= 0 ? Name + TEXT(":") + FString::FromInt(Index) : Name;
	}

	int32 MerchantPrice(const FString& Rarity, double Discount, const FBSEventDef& Merchant)
	{
		const int32 Rank = FBSItemCatalog::RarityRank(Rarity);
		const int32 Base = Merchant.BasePrice.IsValidIndex(Rank) ? Merchant.BasePrice[Rank] : 0;
		return FMath::Max(BSProgressionNum::Round(static_cast<double>(Base) * (1.0 - FMath::Clamp(Discount, 0.0, 1.0))), 1);
	}

	TArray<FBSMerchantEntry> MerchantStock(const TArray<FBSItemDef>& Items, const FBSEventDef& Merchant, FBSGameRng& Rng)
	{
		TArray<FBSMerchantEntry> Out;
		for (const FBSItemDef& Item : Items)
		{
			FBSMerchantEntry E;
			E.Item = Item;
			E.Discount = Rng.RangeF(Merchant.DiscountMin, Merchant.DiscountMax);
			E.Price = MerchantPrice(Item.Rarity, E.Discount, Merchant);
			if (!Merchant.Curses.IsEmpty() && Rng.Chance(Merchant.CurseChance))
			{
				TArray<FBSWeighted> Pool;
				for (int32 i = 0; i < Merchant.Curses.Num(); ++i)
				{
					FBSWeighted W;
					W.Id = Merchant.Curses[i].Id;
					W.Weight = Merchant.Curses[i].Weight;
					W.Payload = i;
					Pool.Add(W);
				}
				const int32 Picked = Rng.PickWeighted(Pool);
				if (Pool.IsValidIndex(Picked))
				{
					// L'inconvénient fait partie des stats de l'objet : il part avec lui
					const FBSEventCurse& Curse = Merchant.Curses[Pool[Picked].Payload];
					E.Curse = Curse.Label;
					for (const FBSItemStat& S : Curse.Stats)
					{
						bool bMerged = false;
						for (FBSItemStat& Own : E.Item.Stats)
						{
							if (Own.Key == S.Key)
							{
								Own.Value += S.Value;
								bMerged = true;
							}
						}
						if (!bMerged)
						{
							E.Item.Stats.Add(S);
						}
					}
				}
			}
			if (!Merchant.Pitches.IsEmpty())
			{
				const int32 N = Merchant.Pitches.Num();
				E.Pitch = Merchant.Pitches[static_cast<int32>(Rng.RangeF(0.0, static_cast<double>(N))) % N];
			}
			Out.Add(E);
		}
		return Out;
	}

	int32 ConvoyLootGold(int32 Wave, const FBSEventDef& Convoy)
	{
		return FMath::Max(Convoy.LootGoldBase + Convoy.LootGoldPerWave * FMath::Max(Wave, 0), 0);
	}

	int32 ConvoyEscortGold(int32 Wave, const FBSEventDef& Convoy)
	{
		return FMath::RoundToInt(static_cast<float>(ConvoyLootGold(Wave, Convoy)) * Convoy.EscortGoldMult);
	}

	int32 ConvoyAmbushCount(int32 Wave, const FBSEventDef& Convoy)
	{
		return FMath::Clamp(Convoy.AmbushBase + FMath::Max(Wave, 0) / FMath::Max(Convoy.AmbushPerWaves, 1), 0, Convoy.AmbushMax);
	}

	int32 BreachChestCount(int32 Wave, const FBSEventDef& Breach)
	{
		return FMath::Clamp(Breach.ChestsBase + FMath::Max(Wave, 0) / FMath::Max(Breach.ChestsPerWaves, 1), 0, Breach.ChestsMax);
	}

	FVector2D PlacePoi(const FBSPoiPlacement& P, const TArray<FBSEventHero>& Heroes, const IBSMatchEventPorts& Ports, FBSGameRng& Rng)
	{
		FVector2D Fallback = FVector2D(0.0, 0.0);
		for (int32 Attempt = 0; Attempt < P.Attempts; ++Attempt)
		{
			const double Angle = Rng.RangeF(0.0, EventTau);
			const double Radius = Rng.RangeF(P.RingMin, P.RingMax);
			const FVector2D Pos = EventPolar(Angle, Radius);
			if (Attempt == 0)
			{
				Fallback = Pos;
			}
			bool bNear = false;
			for (const FBSEventHero& H : Heroes)
			{
				bNear |= (Pos - H.Pos).Size() < P.HeroDistance;
			}
			if (!bNear && Ports.IsFree(Pos))
			{
				return Pos;
			}
		}
		return Fallback;
	}

	FVector2D PlaceInRing(const FVector2D& Center, int32 Index, int32 Count, double RingMin, double RingMax, int32 Attempts,
		const IBSMatchEventPorts& Ports, FBSGameRng& Rng)
	{
		const double Sector = EventTau / static_cast<double>(FMath::Max(Count, 1));
		FVector2D Fallback = Center;
		for (int32 Attempt = 0; Attempt < Attempts; ++Attempt)
		{
			const double Angle = Sector * Index + Rng.RangeF(0.0, Sector);
			const double Radius = Rng.RangeF(RingMin, RingMax);
			const FVector2D Offset = EventPolar(Angle, Radius);
			const FVector2D Pos(Center.X + Offset.X, Center.Y + Offset.Y);
			if (Attempt == 0)
			{
				Fallback = Pos;
			}
			if (Ports.IsFree(Pos))
			{
				return Pos;
			}
		}
		return Fallback;
	}
}

// --- Directeur des événements -----------------------------------------------------------------------------------------

void FBSEventDirector::Setup(const FBSEventsConfig& InConfig, const FString& InMode, bool bInSolo, FBSRngStreams* InRng, IBSMatchEventPorts* InPorts)
{
	*this = FBSEventDirector();
	Config = InConfig;
	Mode = InMode;
	bSolo = bInSolo;
	Rng = InRng;
	Ports = InPorts;
}

FBSEventNotice& FBSEventDirector::Notify(const FString& What)
{
	FBSEventNotice& N = Notices.AddDefaulted_GetRef();
	N.What = What;
	N.Id = Def.Id;
	N.Label = Def.Label;
	N.Sub = Def.Sub;
	return N;
}

TArray<FBSEventNotice> FBSEventDirector::TakeNotices()
{
	TArray<FBSEventNotice> Out = Notices;
	Notices.Reset();
	return Out;
}

FString FBSEventDirector::OnWaveCleared(int32 Wave, bool bBossNext, const TArray<FBSEventHero>& Heroes)
{
	if (bBossNext || IsActive() || !BSEventRules::IsWindow(Wave, Config, Mode))
	{
		return FString();
	}
	FBSGameRng* Stream = Rng ? Rng->Stream(TEXT("events")) : nullptr;
	const FBSEventDef* Drawn = Stream ? BSEventRules::Draw(Config, Wave, bSolo, *Stream) : nullptr;
	if (!Drawn)
	{
		return FString();
	}
	const FString Id = Drawn->Id;
	return StartEvent(Id, Wave, Heroes) ? Id : FString();
}

bool FBSEventDirector::StartEvent(const FString& Id, int32 Wave, const TArray<FBSEventHero>& Heroes)
{
	const FBSEventDef* Wanted = Config.Find(Id);
	FBSGameRng* Stream = Rng ? Rng->Stream(TEXT("events")) : nullptr;
	if (!Wanted || !Stream || !Ports || Wanted->Type == EBSMatchEventType::None)
	{
		return false;
	}
	Clear(TEXT("replaced"));
	Def = *Wanted;
	EventWave = Wave;
	Left = Config.PoiSeconds;
	switch (Def.Type)
	{
	case EBSMatchEventType::Anomaly:
		Left = Config.AnomalySeconds;
		ApplyAnomaly(Heroes);
		break;
	case EBSMatchEventType::Merchant:
	{
		// L'étal est tiré AVANT la place du marchand. Solo : flux « events » ; coop : un étal par joueur, dans son flux.
		TArray<int32> Slots;
		for (const FBSEventHero& H : Heroes)
		{
			Slots.Add(H.Slot);
		}
		Slots.Sort([](int32 A, int32 B) { return A < B; });
		for (const int32 Slot : Slots)
		{
			FBSGameRng* Own = bSolo ? Stream : Rng->Stream(TEXT("merchant"), Slot);
			if (!Own || (bSolo && !Stalls.IsEmpty()))
			{
				continue;
			}
			const TArray<FBSItemDef> Items = Ports->DrawMerchantItems(Slot, Def.MinRarity, Def.OfferCount, *Own);
			FBSMerchantStall Stall;
			Stall.Slot = Slot;
			Stall.Entries = BSEventRules::MerchantStock(Items, Def, *Own);
			Stalls.Add(Stall);
		}
		break;
	}
	case EBSMatchEventType::Convoy:
		Left = Def.Seconds;
		break;
	default:
		break;
	}
	if (HasPoi())
	{
		Poi = BSEventRules::PlacePoi(Config.Placement, Heroes, *Ports, *Stream);
	}
	if (Def.Type == EBSMatchEventType::Convoy)
	{
		// Vers le centre de l'arène, sombre et dégagé
		ConvoyFrom = Poi;
		const double Length = Poi.Size();
		const FVector2D Dir = Length > 0.01 ? FVector2D(-Poi.X / Length, -Poi.Y / Length) : FVector2D(0.0, -1.0);
		const double Distance = static_cast<double>(Def.EscortDistance);
		ConvoyTo = FVector2D(Poi.X + Dir.X * Distance, Poi.Y + Dir.Y * Distance);
		ConvoyProgress = 0.f;
	}
	Notify(TEXT("started"));
	return true;
}

void FBSEventDirector::Clear(const FString& Why)
{
	if (!IsActive())
	{
		return;
	}
	if (Ports)
	{
		for (const int32 Slot : AnomalySlots)
		{
			Ports->RemoveModifiers(Slot, BSEventRules::Source(Def.Id));
		}
	}
	AnomalySlots.Reset();
	Notify(TEXT("ended")).Why = Why;
	Def = FBSEventDef();
	Left = 0.f;
	bBreachOpen = false;
	BreachChests.Reset();
	Stalls.Reset();
	ConvoyProgress = 0.f;
}

void FBSEventDirector::Tick(float Dt, const TArray<FBSEventHero>& Heroes)
{
	if (!IsActive() || (Def.Type == EBSMatchEventType::Convoy && AdvanceConvoy(Dt, Heroes)))
	{
		return;
	}
	Left -= Dt;
	if (Left <= 0.f)
	{
		Clear(bBreachOpen ? TEXT("closed") : TEXT("expired"));
	}
}

FString FBSEventDirector::Interact(const FBSEventHero& Hero)
{
	if (!Ports || !HasPoi())
	{
		return TEXT("no_event");
	}
	if (!Hero.bAlive)
	{
		return TEXT("dead");
	}
	switch (Def.Type)
	{
	case EBSMatchEventType::Altar:
		return Pact(Hero);
	case EBSMatchEventType::Merchant:
		if (!StallOf(Hero.Slot))
		{
			return TEXT("not_in_match");
		}
		Notify(TEXT("merchant")).Slot = Hero.Slot;
		return FString();
	case EBSMatchEventType::Convoy:
		return Loot(Hero);
	case EBSMatchEventType::Breach:
		return OpenBreach(Hero);
	default:
		return TEXT("no_event");
	}
}

// --- Autel du Pacte ---

int32 FBSEventDirector::PactsOf(int32 Slot) const
{
	for (const FBSPactCount& P : PactCounts)
	{
		if (P.Slot == Slot)
		{
			return P.Count;
		}
	}
	return 0;
}

void FBSEventDirector::ApplyPact(int32 Slot, int32 Index)
{
	if (const FBSEventDef* Altar = Config.Find(TEXT("autel_pacte")); Altar && Ports)
	{
		Ports->AddModifier(Slot, TEXT("max_health"), TEXT("mult"), 1.f - BSEventRules::PactCost(Index, *Altar),
			BSEventRules::Source(Altar->Id, Index));
	}
}

FString FBSEventDirector::Pact(const FBSEventHero& Hero)
{
	const int32 Done = PactsOf(Hero.Slot);
	float Current = 0.f;
	float Base = 0.f;
	if (!Ports->MaxHealthOf(Hero.Slot, Current, Base))
	{
		return TEXT("no_stats");
	}
	if (!BSEventRules::PactAllowed(Current, Base, BSEventRules::PactCost(Done, Def), Def))
	{
		return TEXT("floor");
	}
	ApplyPact(Hero.Slot, Done);
	bool bFound = false;
	for (FBSPactCount& P : PactCounts)
	{
		if (P.Slot == Hero.Slot)
		{
			++P.Count;
			bFound = true;
		}
	}
	if (!bFound)
	{
		FBSPactCount New;
		New.Slot = Hero.Slot;
		New.Count = 1;
		PactCounts.Add(New);
	}
	Notify(TEXT("pact")).Slot = Hero.Slot;
	Ports->OpenRewardOffer(Hero.Slot, TEXT("epique")); // l'autel reste : un autre joueur peut pactiser
	return FString();
}

void FBSEventDirector::RestorePacts(const TArray<FBSPactCount>& Saved)
{
	PactCounts = Saved;
	for (const FBSPactCount& P : Saved)
	{
		for (int32 i = 0; i < P.Count; ++i)
		{
			ApplyPact(P.Slot, i);
		}
	}
}

// --- Marchand Louche ---

const FBSMerchantStall* FBSEventDirector::StallOf(int32 Slot) const
{
	for (const FBSMerchantStall& S : Stalls)
	{
		if (S.Slot == Slot)
		{
			return &S;
		}
	}
	return nullptr;
}

FString FBSEventDirector::Buy(const FBSEventHero& Hero, int32 Index)
{
	if (Def.Type != EBSMatchEventType::Merchant || !Ports)
	{
		return TEXT("Le marchand est parti");
	}
	FBSMerchantStall* Stall = nullptr;
	for (FBSMerchantStall& S : Stalls)
	{
		Stall = S.Slot == Hero.Slot ? &S : Stall;
	}
	if (!Stall)
	{
		return TEXT("Acheteur absent de la partie");
	}
	if (!Stall->Entries.IsValidIndex(Index))
	{
		return TEXT("Objet introuvable");
	}
	FBSMerchantEntry& Entry = Stall->Entries[Index];
	if (Entry.bSold)
	{
		return TEXT("Déjà vendu");
	}
	if (!Hero.bAlive)
	{
		return TEXT("Impossible pendant un K.O.");
	}
	const TArray<FBSResourceAmount> Cost = EventGoldOf(Entry.Price);
	const FString Refusal = Ports->SpendRefusal(Hero.Slot, Cost);
	if (!Refusal.IsEmpty())
	{
		return Refusal;
	}
	// Donné avant de payer : un objet que le joueur ne peut plus porter ne lui prend pas son or
	if (!Ports->GiveItem(Hero.Slot, Entry.Item))
	{
		return TEXT("Tu en portes déjà le maximum");
	}
	Ports->Spend(Hero.Slot, Cost);
	Entry.bSold = true;
	FBSEventNotice& N = Notify(TEXT("bought"));
	N.Slot = Hero.Slot;
	N.Gold = Entry.Price;
	N.Sub = Entry.Item.Name;
	return FString();
}

// --- Convoi Écrasé ---

bool FBSEventDirector::AdvanceConvoy(float Dt, const TArray<FBSEventHero>& Heroes)
{
	bool bEscorted = false;
	for (const FBSEventHero& H : Heroes)
	{
		bEscorted |= H.bAlive && (H.Pos - Poi).Size() <= static_cast<double>(Def.EscortRadius);
	}
	bEscortNear = bEscorted;
	if (bEscorted)
	{
		ConvoyProgress = FMath::Min(ConvoyProgress + Def.EscortSpeed * FMath::Max(Dt, 0.f), Def.EscortDistance);
	}
	const double T = static_cast<double>(ConvoyProgress) / FMath::Max(static_cast<double>(Def.EscortDistance), 0.001);
	Poi = FVector2D(ConvoyFrom.X + (ConvoyTo.X - ConvoyFrom.X) * T, ConvoyFrom.Y + (ConvoyTo.Y - ConvoyFrom.Y) * T);
	if (ConvoyProgress < Def.EscortDistance - 0.0001f)
	{
		return false;
	}
	const int32 Gold = BSEventRules::ConvoyEscortGold(EventWave, Def);
	for (const FBSEventHero& H : Heroes)
	{
		if (H.bAlive && Ports)
		{
			Ports->Grant(H.Slot, EventGoldOf(Gold));
			Ports->OpenRewardOffer(H.Slot, TEXT("epique")); // unreal/DECISIONS.md, D-02
			FBSEventNotice& N = Notify(TEXT("escorted"));
			N.Slot = H.Slot;
			N.Gold = Gold;
		}
	}
	Clear(TEXT("escorted"));
	return true;
}

FString FBSEventDirector::Loot(const FBSEventHero& Hero)
{
	FBSGameRng* Stream = Rng ? Rng->Stream(TEXT("events")) : nullptr;
	if (!Stream)
	{
		return TEXT("not_authority");
	}
	const int32 Gold = BSEventRules::ConvoyLootGold(EventWave, Def);
	Ports->Grant(Hero.Slot, EventGoldOf(Gold));

	TArray<FBSWeighted> Pool;
	for (const FBSEventDef::FWeight& W : Def.AmbushTypes)
	{
		FBSWeighted Item;
		Item.Id = W.Id;
		Item.Weight = W.Weight;
		Pool.Add(Item);
	}
	TArray<FBSAmbushEntry> Entries;
	const int32 Count = Pool.IsEmpty() ? 0 : BSEventRules::ConvoyAmbushCount(EventWave, Def);
	for (int32 i = 0; i < Count; ++i)
	{
		const int32 Picked = Stream->PickWeighted(Pool);
		if (Pool.IsValidIndex(Picked))
		{
			FBSAmbushEntry E;
			E.Type = Pool[Picked].Id;
			Entries.Add(E);
		}
	}
	TArray<FVector2D> Positions;
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		Positions.Add(BSEventRules::PlaceInRing(Poi, i, Entries.Num(), Def.AmbushRingMin, Def.AmbushRingMax,
			Config.Placement.Attempts, *Ports, *Stream));
	}
	FBSEventNotice& N = Notify(TEXT("looted"));
	N.Slot = Hero.Slot;
	N.Gold = Gold;
	Clear(TEXT("looted"));
	if (!Entries.IsEmpty())
	{
		Ports->SpawnAmbush(Entries, Positions);
	}
	return FString();
}

// --- Faille Instable ---

FString FBSEventDirector::OpenBreach(const FBSEventHero& Hero)
{
	if (bBreachOpen)
	{
		return TEXT("already_open");
	}
	FBSGameRng* Stream = Rng ? Rng->Stream(TEXT("events")) : nullptr;
	if (!Stream)
	{
		return TEXT("not_authority");
	}
	bBreachOpen = true;
	Left = Def.LootSeconds;
	const int32 Count = BSEventRules::BreachChestCount(EventWave, Def);
	for (int32 i = 0; i < Count; ++i)
	{
		FBSBreachChest Chest;
		Chest.Id = NextChestId++;
		Chest.Pos = BSEventRules::PlaceInRing(Poi, i, Count, Def.ChestRingMin, Def.ChestRingMax, Config.Placement.Attempts, *Ports, *Stream);
		BreachChests.Add(Chest);
	}
	const TArray<FBSAmbushEntry> Danger = Ports->ComposeDanger(EventWave, Def.DangerBudgetMult, *Stream);
	TArray<FVector2D> Positions;
	for (int32 i = 0; i < Danger.Num(); ++i)
	{
		Positions.Add(BSEventRules::PlaceInRing(Poi, i, Danger.Num(), Def.DangerRingMin, Def.DangerRingMax,
			Config.Placement.Attempts, *Ports, *Stream));
	}
	Notify(TEXT("opened")).Slot = Hero.Slot;
	if (!Danger.IsEmpty())
	{
		Ports->SpawnAmbush(Danger, Positions);
	}
	return FString();
}

TArray<FBSResourceAmount> FBSEventDirector::OpenChest(int32 ChestId, const FBSEventHero& Hero)
{
	int32 Index = -1;
	for (int32 i = 0; i < BreachChests.Num(); ++i)
	{
		Index = BreachChests[i].Id == ChestId ? i : Index;
	}
	if (!bBreachOpen || Index < 0 || !Hero.bAlive || !Ports)
	{
		return TArray<FBSResourceAmount>();
	}
	const TArray<FBSResourceAmount> Gains = Ports->RollChest(EventWave, Hero.Slot);
	if (!Gains.IsEmpty())
	{
		Ports->Grant(Hero.Slot, Gains);
	}
	BreachChests.RemoveAt(Index);
	FBSEventNotice& N = Notify(TEXT("chest"));
	N.Slot = Hero.Slot;
	N.Gold = BSResources::Get(Gains, EventGold());
	if (BreachChests.IsEmpty())
	{
		Clear(TEXT("emptied"));
	}
	return Gains;
}

// --- Anomalie ---

void FBSEventDirector::ApplyAnomaly(const TArray<FBSEventHero>& Heroes)
{
	for (const FBSEventHero& H : Heroes)
	{
		for (const FBSEventModifier& M : Def.Modifiers)
		{
			Ports->AddModifier(H.Slot, M.Stat, M.Layer, M.Value, BSEventRules::Source(Def.Id));
		}
		AnomalySlots.Add(H.Slot);
	}
}

FString FBSEventDirector::Prompt(const FBSEventHero& Hero) const
{
	if (!Ports || !Hero.bAlive)
	{
		return FString();
	}
	switch (Def.Type)
	{
	case EBSMatchEventType::Altar:
	{
		float Current = 0.f;
		float Base = 0.f;
		if (!Ports->MaxHealthOf(Hero.Slot, Current, Base))
		{
			return FString();
		}
		const float Cost = BSEventRules::PactCost(PactsOf(Hero.Slot), Def);
		return BSEventRules::PactAllowed(Current, Base, Cost, Def)
			? FString(TEXT("−")) + FString::FromInt(FMath::RoundToInt(Cost * 100.f)) + TEXT(" % PV max : objet épique")
			: FString(TEXT("PV max trop bas pour un autre pacte"));
	}
	case EBSMatchEventType::Merchant:
		return TEXT("Voir l'étal");
	case EBSMatchEventType::Convoy:
		return FString(TEXT("Piller (")) + FString::FromInt(BSEventRules::ConvoyLootGold(EventWave, Def))
			+ TEXT(" or, embuscade)  ·  Rester près : escorter");
	case EBSMatchEventType::Breach:
		if (bBreachOpen)
		{
			return FString::FromInt(BreachChests.Num()) + TEXT(" coffre(s)  ·  ") + FString::FromInt(FMath::CeilToInt(FMath::Max(Left, 0.f))) + TEXT(" s");
		}
		return FString(TEXT("Ouvrir : ")) + FString::FromInt(BSEventRules::BreachChestCount(EventWave, Def)) + TEXT(" coffres en ")
			+ FString::FromInt(FMath::RoundToInt(Def.LootSeconds)) + TEXT(" s… et ce qui en sort");
	default:
		return FString();
	}
}

bool FBSEventDirector::PromptActs(const FBSEventHero& Hero) const
{
	if (Def.Type == EBSMatchEventType::Breach)
	{
		return !bBreachOpen;
	}
	float Current = 0.f;
	float Base = 0.f;
	return Def.Type != EBSMatchEventType::Altar || (Ports && Ports->MaxHealthOf(Hero.Slot, Current, Base)
		&& BSEventRules::PactAllowed(Current, Base, BSEventRules::PactCost(PactsOf(Hero.Slot), Def), Def));
}

// --- La Faille --------------------------------------------------------------------------------------------------------

bool FBSRiftConfig::Load(const FBSFlatJson& ArenaWaves, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	*this = FBSRiftConfig();
	const FBSFlatReader R(ArenaWaves, TEXT("arena_waves.json"), OutErrors);
	Modes = ArenaWaves.Texts(TEXT("rift.modes"));
	FromWave = R.Int(TEXT("rift.from_wave"));
	OpenChance = BSProgressionNum::Exact(R.Num(TEXT("rift.chance")));
	Pity = R.Int(TEXT("rift.pity"));
	MaxPerMatch = R.Int(TEXT("rift.max_per_match"));
	DecisionTime = R.Num(TEXT("rift.decision_time"));
	BudgetMult = R.Num(TEXT("rift.budget_mult"));
	HealthMult = R.Num(TEXT("rift.health_mult"));
	DamageMult = R.Num(TEXT("rift.damage_mult"));
	EliteBonus = R.Num(TEXT("rift.elite_bonus"));
	for (const FString& Id : FBSEventsConfig::IdsIn(ArenaWaves, TEXT("rift.reward")))
	{
		BSResources::Add(Reward, Id, R.Int(FString(TEXT("rift.reward.")) + Id));
	}
	RewardMinRarity = ArenaWaves.TextOr(TEXT("rift.reward_min_rarity"), FString());
	Label = ArenaWaves.TextOr(TEXT("rift.label"), FString());
	Sub = ArenaWaves.TextOr(TEXT("rift.sub"), FString());
	WaveLabel = ArenaWaves.TextOr(TEXT("rift.wave_label"), FString());
	WaveSub = ArenaWaves.TextOr(TEXT("rift.wave_sub"), FString());
	return OutErrors.Num() == ErrorsBefore;
}

namespace BSRiftRules
{
	bool Eligible(const FBSRiftConfig& Cfg, const FString& Mode, int32 Wave, bool bBossNext, bool bBusy, const FBSRiftCounters& State)
	{
		return !bBossNext && !bBusy && (Cfg.Modes.IsEmpty() || Cfg.Modes.Contains(Mode)) && Wave >= Cfg.FromWave
			&& State.Opened < Cfg.MaxPerMatch && Wave - State.LastWave > 1;
	}

	bool ShouldOpen(const FBSRiftConfig& Cfg, const FString& Mode, int32 Wave, bool bBossNext, bool bBusy, FBSRiftCounters& State, FBSGameRng& Rng)
	{
		if (!Eligible(Cfg, Mode, Wave, bBossNext, bBusy, State))
		{
			return false;
		}
		const bool bForced = Cfg.Pity > 0 && State.Dry >= Cfg.Pity;
		if (bForced || Rng.Chance(FMath::Clamp(Cfg.OpenChance, 0.0, 1.0)))
		{
			++State.Opened;
			State.Dry = 0;
			State.LastWave = Wave;
			return true;
		}
		++State.Dry;
		return false;
	}
}

void FBSRiftDirector::Setup(const FBSRiftConfig& InConfig, const FBSPoiPlacement& InPlacement, const FString& InMode, FBSRngStreams* InRng, IBSMatchEventPorts* InPorts)
{
	*this = FBSRiftDirector();
	Config = InConfig;
	Placement = InPlacement;
	Mode = InMode;
	Rng = InRng;
	Ports = InPorts;
}

bool FBSRiftDirector::OnBreakStarted(int32 Wave, bool bBossNext, bool bBusy, const TArray<FBSEventHero>& Heroes)
{
	bPortal = false;
	bAccepted = false;
	FBSGameRng* Stream = Rng ? Rng->Stream(TEXT("rift")) : nullptr;
	if (!Stream || !Ports || !BSRiftRules::ShouldOpen(Config, Mode, Wave, bBossNext, bBusy, State, *Stream))
	{
		return false;
	}
	bPortal = true;
	Portal = BSEventRules::PlacePoi(Placement, Heroes, *Ports, *Stream);
	FBSEventNotice& N = Notices.AddDefaulted_GetRef();
	N.What = TEXT("rift_open");
	N.Label = Config.Label;
	N.Sub = Config.Sub;
	return true;
}

FString FBSRiftDirector::Interact(const FBSEventHero& Hero)
{
	if (!IsPortalOpen())
	{
		return TEXT("no_portal");
	}
	if (!Hero.bAlive)
	{
		return TEXT("dead");
	}
	bAccepted = true;
	FBSEventNotice& N = Notices.AddDefaulted_GetRef();
	N.What = TEXT("rift_accepted");
	N.Slot = Hero.Slot;
	return FString();
}

bool FBSRiftDirector::OnWaveStarting()
{
	bWaveActive = bAccepted;
	bAccepted = false;
	bPortal = false;
	if (bWaveActive)
	{
		FBSEventNotice& N = Notices.AddDefaulted_GetRef();
		N.What = TEXT("rift_wave");
		N.Label = Config.WaveLabel;
		N.Sub = Config.WaveSub;
	}
	return bWaveActive;
}

int32 FBSRiftDirector::OnWaveCleared(const TArray<FBSEventHero>& Heroes)
{
	if (!bWaveActive)
	{
		return 0;
	}
	bWaveActive = false;
	int32 Paid = 0;
	for (const FBSEventHero& H : Heroes)
	{
		if (!H.bAlive || !Ports)
		{
			continue;
		}
		if (!Config.Reward.IsEmpty())
		{
			Ports->Grant(H.Slot, Config.Reward);
		}
		Ports->OpenRewardOffer(H.Slot, Config.RewardMinRarity);
		FBSEventNotice& N = Notices.AddDefaulted_GetRef();
		N.What = TEXT("rift_reward");
		N.Slot = H.Slot;
		N.Gold = BSResources::Get(Config.Reward, EventGold());
		++Paid;
	}
	return Paid;
}

void FBSRiftDirector::Clear()
{
	bPortal = false;
	bAccepted = false;
	bWaveActive = false;
}

FString FBSRiftDirector::Prompt() const
{
	if (!IsPortalOpen())
	{
		return bAccepted ? FString(TEXT("La Faille est ouverte")) : FString();
	}
	return FString(TEXT("Entrer : vague plus dure  ·  +")) + FString::FromInt(BSResources::Get(Config.Reward, EventGold())) + TEXT(" or, ")
		+ FString::FromInt(BSResources::Get(Config.Reward, TEXT("rift_dust"))) + TEXT(" poussière, objet ") + Config.RewardMinRarity + TEXT(" ou mieux");
}

TArray<FBSEventNotice> FBSRiftDirector::TakeNotices()
{
	TArray<FBSEventNotice> Out = Notices;
	Notices.Reset();
	return Out;
}
