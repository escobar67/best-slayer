#pragma once

// Outils des tests du réseau : vraies données, réseau de datagrammes simulé (pertes, retard, désordre, doublons) et
// parties factices, pour jouer un hôte et ses invités sans moteur ni prise réseau.

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetGuestSession.h"
#include "Net/BSNetHostSession.h"
#include "Net/BSNetUdpLink.h"

#ifdef BS_CLOUD_TESTS
#include "BSNetJsonFixture.h"
#else
#include "Data/BSDataTuning.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/Paths.h"
#endif

namespace BSNetTestKit
{
	inline bool LoadJson(const TCHAR* File, FBSFlatJson& Out)
	{
#ifdef BS_CLOUD_TESTS
		const auto& M = BSNetJsonFixture::Files();
		const auto It = M.find(File);
		if (It == M.end())
		{
			return false;
		}
		for (const BSNetJsonFixture::FEntry& E : It->second)
		{
			if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
		}
		return true;
#else
		TArray<FString> Errors;
		if (FString(File) == TEXT("coop.json")) { return BSFlatJsonLoader::LoadFile(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/coop.json")), Out, Errors); }
		if (FString(File) == TEXT("mutators.json")) // le banc d'épreuve est un réglage propre à Unreal
		{
			const BSDataTuning::FScopedOn Tuned;
			return BSFlatJsonLoader::LoadDataFile(File, Out, Errors);
		}
		return BSFlatJsonLoader::LoadDataFile(File, Out, Errors);
#endif
	}

	inline FBSNetConfig LoadConfig(bool& bOk)
	{
		FBSNetConfig C;
		FBSFlatJson Json;
		FBSFlatJson Coop;
		TArray<FString> Errors;
		bOk = LoadJson(TEXT("net.json"), Json) && C.Load(Json, Errors) && LoadJson(TEXT("coop.json"), Coop) && C.LoadCoop(Coop, Errors);
		return C;
	}
	inline const FBSNetConfig& Config()
	{
		static bool bOk = false;
		static const FBSNetConfig C = LoadConfig(bOk);
		return C;
	}
	inline FBSNetCatalog LoadCatalog(bool& bOk)
	{
		FBSNetCatalog C;
		FBSFlatJson MapsJson;
		FBSFlatJson Waves;
		FBSFlatJson Hud;
		TArray<FString> Errors;
		bOk = LoadJson(TEXT("arena_maps.json"), MapsJson) && LoadJson(TEXT("arena_waves.json"), Waves) && LoadJson(TEXT("hud.json"), Hud)
			&& C.Load(MapsJson, Waves, Hud, Errors);
		FBSFlatJson Mutators;
		if (LoadJson(TEXT("mutators.json"), Mutators)) { C.LoadTrials(Mutators); }
		return C;
	}
	inline const FBSNetCatalog& Catalog()
	{
		static bool bOk = false;
		static const FBSNetCatalog C = LoadCatalog(bOk);
		return C;
	}
	inline FBSNetBuild Build()
	{
		FBSNetBuild B;
		B.DataVersion = 3;
		B.ContentHash = FString(TEXT("abc"));
		B.GenVersion = 2;
		B.VersionId = FString(TEXT("test"));
		return B;
	}

	/** Aléa reproductible (xorshift). */
	struct FRandom : IBSNetRandom
	{
		uint32 State;
		explicit FRandom(uint32 Seed) : State(Seed) {}
		virtual uint32 Next() override
		{
			State ^= State << 13;
			State ^= State >> 17;
			State ^= State << 5;
			return State;
		}
	};

	/** Réseau commun : chaque poste a une adresse ; tout datagramme peut être perdu, doublé, retardé et doublé en route. */
	struct FNet
	{
		struct FFlight
		{
			int64 AtMs = 0;
			FString From;
			FString To;
			TArray<uint8> Bytes;
		};
		TArray<FFlight> Air;
		FRandom Dice = FRandom(97531);
		int64 Now = 1000;
		int32 LossPct = 0;
		int32 DelayMs = 0;
		int32 JitterMs = 0;
		int32 DupPct = 0;
		/** Adresse débranchée : rien n'en part ni n'y arrive. */
		FString Unplugged;
		int64 Datagrams = 0;
		int32 Largest = 0;

		void Send(const FString& From, const FString& To, const TArray<uint8>& Bytes)
		{
			++Datagrams;
			Largest = FMath::Max(Largest, Bytes.Num());
			if (!Unplugged.IsEmpty() && (From == Unplugged || To == Unplugged))
			{
				return;
			}
			const int32 Copies = static_cast<int32>(Dice.Next() % 100u) < DupPct ? 2 : 1;
			for (int32 C = 0; C < Copies; ++C)
			{
				if (static_cast<int32>(Dice.Next() % 100u) < LossPct)
				{
					continue;
				}
				FFlight F;
				F.AtMs = Now + DelayMs + (JitterMs > 0 ? static_cast<int32>(Dice.Next() % static_cast<uint32>(JitterMs)) : 0);
				F.From = From;
				F.To = To;
				F.Bytes = Bytes;
				Air.Add(F);
			}
		}
	};

	struct FPort : IBSNetDatagrams
	{
		FNet& Net;
		FString Address;
		FPort(FNet& InNet, const TCHAR* InAddress) : Net(InNet), Address(InAddress) {}
		virtual void SendTo(const FString& To, const TArray<uint8>& Bytes) override { Net.Send(Address, To, Bytes); }
	};

	/** Partie de l'hôte : des héros qui avancent selon leurs trames, des ennemis qui tournent, une offre par joueur. */
	struct FHostGame : IBSNetHostGame
	{
		struct FHeroNow
		{
			int32 Slot = 0;
			FString Hero;
			FVector Pos = FVector::ZeroVector;
			int32 Frames = 0;
			int32 Holds = 0;
			bool bAbsent = false;
			bool bScreen = false;
			bool bForge = false;
			int32 Interacts = 0;
			int32 Jumps = 0;
			FBSNetOffer Offer;
			bool bOffer = false;
			int32 Gold = 0;
		};
		TArray<FHeroNow> Heroes;
		FBSNetSetup Setup;
		int32 Loads = 0;
		int32 Lobbies = 0;
		int32 Left = 0;
		TArray<int32> Enemies;
		TArray<FBSNetSignal> Signals;
		FString LastSend;
		double Turn = 0.0;

		FHeroNow* Hero(int32 Slot)
		{
			for (FHeroNow& H : Heroes)
			{
				if (H.Slot == Slot)
				{
					return &H;
				}
			}
			return nullptr;
		}
		static FBSNetOffer MakeOffer(int32 Id, const TCHAR* First)
		{
			FBSNetOffer O;
			O.Id = Id;
			O.Level = 2;
			for (const TCHAR* Item : { First, TEXT("beta"), TEXT("gamma") })
			{
				FBSNetCard C;
				C.Id = FString(Item);
				O.Cards.Add(C);
			}
			return O;
		}
		virtual void LoadArena(const FBSNetSetup& InSetup) override
		{
			++Loads;
			Setup = InSetup;
			Heroes.Reset();
			for (const FBSNetPlayer& P : Setup.Players)
			{
				FHeroNow H;
				H.Slot = P.Slot;
				H.Hero = P.HeroId;
				H.Pos = FVector(static_cast<double>(P.Slot), 0.0, 0.0);
				Heroes.Add(H);
			}
		}
		virtual void ShowLobby() override { ++Lobbies; }
		virtual TArray<int32> HeroSlots() const override
		{
			TArray<int32> Out;
			for (const FHeroNow& H : Heroes)
			{
				Out.Add(H.Slot);
			}
			return Out;
		}
		virtual FString HeroOf(int32 Slot) const override
		{
			for (const FHeroNow& H : Heroes)
			{
				if (H.Slot == Slot)
				{
					return H.Hero;
				}
			}
			return FString();
		}
		virtual TArray<FString> Mutators() const override { return TArray<FString>(); }
		virtual void SubmitInput(int32 Slot, const FBSNetHostInputs& Inputs) override
		{
			FHeroNow* H = Hero(Slot);
			if (H == nullptr)
			{
				return;
			}
			H->Holds += Inputs.bHold ? 1 : 0;
			for (const FBSNetInputFrame& F : Inputs.Frames)
			{
				++H->Frames;
				H->Pos += FVector(F.Move.X * 0.1, 0.0, F.Move.Y * 0.1);
				H->Jumps += (F.Buttons & FBSNetInputFrame::Jump) != 0 ? 1 : 0;
			}
		}
		virtual void SetAbsent(int32 Slot, bool bAbsent) override { if (FHeroNow* H = Hero(Slot)) { H->bAbsent = bAbsent; } }
		virtual void LeaveMatch(int32 Slot) override
		{
			++Left;
			Heroes.RemoveAll([Slot](const FHeroNow& H) { return H.Slot == Slot; });
		}
		virtual void ReadWorld(TArray<FBSNetHeroState>& OutHeroes, TArray<FBSNetEntityState>& OutEntities) override
		{
			for (const FHeroNow& H : Heroes)
			{
				FBSNetHeroState S;
				S.Slot = H.Slot;
				S.Pos = H.Pos;
				S.Hp = 100.f;
				S.HpMax = 100.f;
				S.Flags = H.bAbsent ? static_cast<int32>(FBSNetHeroState::Absent) : 0;
				OutHeroes.Add(S);
			}
			for (const int32 Id : Enemies)
			{
				FBSNetEntityState E;
				E.Id = Id;
				E.Pos = FVector(FMath::Cos(static_cast<float>(Turn) + static_cast<float>(Id)) * 8.0, 0.0, FMath::Sin(static_cast<float>(Turn) + static_cast<float>(Id)) * 8.0);
				E.HpRatio = 0.75f;
				E.State = 1;
				OutEntities.Add(E);
			}
		}
		virtual bool ReadAck(int32 Slot, FBSNetAck& Out) override
		{
			const FHeroNow* H = Hero(Slot);
			if (H == nullptr)
			{
				return false;
			}
			Out.Pos = H->Pos;
			Out.Flags = FBSNetAck::Floor;
			return true;
		}
		virtual FBSNetSlotState ReadSlot(int32 Slot) override
		{
			FBSNetSlotState S;
			const FHeroNow* H = Hero(Slot);
			S.HeroLevel = 3;
			S.XpNeeded = 50;
			S.bEconomy = true;
			FBSNetAmount A;
			A.Id = FString(TEXT("gold"));
			A.Count = H != nullptr ? H->Gold : 0;
			S.Purse.Add(A);
			S.RunStats.Wave = 4;
			S.RerollsLeft = Rerolls;
			S.bForgeOpen = true;
			S.Forged = Forged;
			return S;
		}
		virtual TArray<FBSNetMark> ReadMarks(int32 Slot) override { return TArray<FBSNetMark>(); }
		virtual FBSNetRun ReadRun(int32 Slot) override
		{
			FBSNetRun R;
			R.Wave = 5;
			R.Kills = 10 * Slot;
			return R;
		}
		virtual FBSNetHeroSave SaveHero(int32 Slot) override
		{
			FBSNetHeroSave S;
			S.Health = 64.f;
			S.PlayedS = 721.f;
			for (const FString& Id : Taken)
			{
				FBSNetCard Card;
				Card.Id = Id;
				S.Items.Add(Card);
			}
			return S;
		}
		virtual TArray<FBSNetOffer> OpenOffers(int32 Slot) override
		{
			TArray<FBSNetOffer> Out;
			const FHeroNow* H = Hero(Slot);
			if (H != nullptr && H->bOffer)
			{
				Out.Add(H->Offer);
			}
			return Out;
		}
		virtual FString ChooseOffer(int32 Slot, int32 OfferId, int32 Index) override
		{
			FHeroNow* H = Hero(Slot);
			if (H->Offer.Cards[Index].Id == FString(TEXT("gamma")))
			{
				return FString(TEXT("maxed"));
			}
			H->bOffer = false;
			return FString();
		}
		virtual FString Reroll(int32 Slot, int32 OfferId) override
		{
			FHeroNow* H = Hero(Slot);
			if (H == nullptr || !H->bOffer || H->Offer.Id != OfferId)
			{
				return FString(TEXT("unknown_offer"));
			}
			H->Offer = MakeOffer(OfferId, TEXT("delta"));
			--Rerolls;
			return FString();
		}
		virtual void RefreshOffer(int32 Slot, int32 OfferId) override { Hero(Slot)->Offer.Cards[2].Id = FString(TEXT("epsilon")); }
		/** Objets de chaque invité, et ce qu'ils ont à portée. */
		TArray<FString> Taken;
		FBSNetShop Shop;
		FString LastForge;
		int32 Rerolls = 3;
		FBSForgeSnapshot Forged;
		virtual FBSNetShop ReadShop(int32 Slot) override { return Shop; }
		virtual FString BuyAtMerchant(int32 Slot, int32 Index) override { return FString(); }
		virtual FString BuyAtForge(int32 Slot, const FString& Request) override { Hero(Slot)->Gold -= 10; LastForge = Request; return FString(); }
		virtual void SetScreenOpen(int32 Slot, bool bForge, bool bOpen) override { if (FHeroNow* H = Hero(Slot)) { (bForge ? H->bForge : H->bScreen) = bOpen; } }
		virtual FString PressInteract(int32 Slot) override { ++Hero(Slot)->Interacts; return FString(); }
		virtual FString SendPvp(int32 Slot, const FString& Kind, const FString& Affix) override { LastSend = Kind; return FString(); }
		virtual void ShowSignal(const FBSNetSignal& Signal) override { Signals.Add(Signal); }
	};

	/** Écrans et répliques d'un invité : on ne garde que ce que les tests lisent. */
	struct FGuestGame : IBSNetGuestGame, IBSNetReplicaView
	{
		int32 Loads = 0;
		int32 Lobbies = 0;
		int32 Menus = 0;
		int32 Begins = 0;
		int32 Acks = 0;
		int32 Restarts = 0;
		int32 Offers = 0;
		int32 LiveSpawns = 0;
		int32 QuietSpawns = 0;
		int32 Kills = 0;
		int32 Settled = 0;
		int32 PuppetFrames = 0;
		FBSNetGo LastGo;
		int32 OverflowXp = 0;
		FBSNetOffer Offer;
		/** Refus restants connus quand les dernières cartes sont arrivées. */
		int32 RerollsAtOffer = -1;
		TArray<FBSNetAnswer> Answers;
		TArray<FBSNetSignal> Signals;
		FBSNetSlotState Slot;
		FBSNetAck Ack;
		FBSNetEnded Ended;
		int32 Ends = 0;
		FBSNetTicket Ticket;
		bool bTicket = false;
		TArray<int32> Alive;
		/** Dernière position montrée par emplacement (0 à 8) et plus grand saut entre deux ticks. */
		FVector HeroPos[9];
		bool bHeroSeen[9] = {};
		double WorstStep = 0.0;

		virtual void LoadArena(const FBSNetSetup& Setup) override { ++Loads; }
		virtual void ShowLobby() override { ++Lobbies; Alive.Reset(); }
		virtual void ShowMenu() override { ++Menus; Alive.Reset(); }
		virtual void BeginMatch(const FBSNetGo& Go) override { ++Begins; LastGo = Go; }
		virtual void OnAck(const FBSNetAck& InAck) override { ++Acks; Ack = InAck; }
		virtual void RestartPrediction() override { ++Restarts; }
		virtual void OnSlotState(const FBSNetSlotState& State, int32 Groups) override { Slot = State; }
		virtual void OnOffer(const FBSNetOffer& InOffer) override { ++Offers; Offer = InOffer; RerollsAtOffer = Slot.RerollsLeft; }
		TArray<FBSNetCard> Items;
		int32 ItemLists = 0;
		int32 FreshLists = 0;
		FBSNetShop Shop;
		int32 Shops = 0;
		int32 Forgotten = 0;
		virtual void OnItems(const TArray<FBSNetCard>& InItems, bool bFresh) override
		{
			++ItemLists;
			FreshLists += bFresh ? 1 : 0;
			Items = InItems;
		}
		virtual void OnShop(const FBSNetShop& InShop) override { ++Shops; Shop = InShop; }
		virtual void ForgetReplica(int32 Id) override
		{
			++Forgotten;
			Alive.RemoveAll([Id](int32 X) { return X == Id; });
		}
		virtual void OnAnswer(const FBSNetAnswer& Answer) override { Answers.Add(Answer); }
		virtual void OnMarks(const TArray<FBSNetMark>& Marks) override {}
		virtual void OnSignal(const FBSNetSignal& Signal) override { Signals.Add(Signal); }
		virtual void OnEnded(const FBSNetEnded& InEnded) override { ++Ends; Ended = InEnded; }
		virtual void StoreTicket(const FBSNetTicket* InTicket) override
		{
			bTicket = InTicket != nullptr;
			if (InTicket != nullptr)
			{
				Ticket = *InTicket;
			}
		}
		virtual void SettleLost(const FBSNetRun& Run) override { ++Settled; }

		virtual void SpawnReplica(int32 Id, const FBSNetEvent& Create, bool bLive) override
		{
			Alive.Add(Id);
			LookSeen = Create.IntAt(8); // le champ que lit FBSNetGuestWorld::MakeFoe
			LiveSpawns += bLive ? 1 : 0;
			QuietSpawns += bLive ? 0 : 1;
		}
		virtual void RemoveReplica(int32 Id, bool bDying) override { Alive.RemoveAll([Id](int32 X) { return X == Id; }); }
		virtual void KillReplica(int32 Id, int32 Killer, EBSNetKill How) override { ++Kills; HowSeen = How; KillerSeen = Killer; }
		EBSNetKill HowSeen = EBSNetKill::Hit;
		int32 KillerSeen = -1;
		virtual void PlaceReplica(int32 Id, const FVector& Pos, double Yaw, const FVector& Vel) override {}
		virtual void UpdateReplica(int32 Id, float HpRatio, int32 State) override {}
		virtual void MoveProp(const FBSNetPropState& State) override {}
		virtual void PlaceHero(int32 HeroSlot, const FVector& Pos, double Yaw, const FVector& Vel) override
		{
			if (bHeroSeen[HeroSlot])
			{
				WorstStep = FMath::Max(WorstStep, (Pos - HeroPos[HeroSlot]).Size());
			}
			bHeroSeen[HeroSlot] = true;
			HeroPos[HeroSlot] = Pos;
		}
		virtual void UpdateHero(const FBSNetHeroState& State) override {}
		virtual void PuppetFrame(int32 HeroSlot, const FBSNetInputFrame& Frame) override { ++PuppetFrames; }
		virtual void HeroAct(int32 HeroSlot, EBSNetHeroAct Act, const FBSNetValue& Arg) override { if (Act == EBSNetHeroAct::Overflow) { OverflowXp += Arg.I; } }
		virtual void HeroLeft(int32 HeroSlot) override {}
		virtual void ShowHit(const FBSNetHit& Hit) override {}
		int32 LookSeen = 0;
		FBSNetStatus Status;
		/** Attaque de boss annoncée, et sa durée. */
		FString BossAttack;
		float BossWindup = 0.f;
		/** Zones et ondes reçues avec une image du monde. */
		int32 QuietFx = 0;
		/** Pièges d'arène reçus avec une image du monde. */
		FString QuietTraps;
		/** Évènements du Débordement entendus, en direct ou dans une image. */
		TArray<FBSNetEvent> Duel;
		int32 Images = 0;
		virtual void ImageStarts() override { ++Images; }
		virtual void MatchEvent(const FBSNetEvent& Event, bool bLive) override
		{
			if (Event.Type == EBSNetEvent::Status) { FBSNetStatus::FromEvent(Event, Status); }
			if (Event.Type == EBSNetEvent::Fx && !bLive) { ++QuietFx; }
			if (Event.Type == EBSNetEvent::Match && !bLive && Event.TextAt(0) == FString(TEXT("mue"))) { QuietTraps = Event.TextAt(1); }
			if (Event.Type == EBSNetEvent::PvpEvent) { Duel.Add(Event); }
			if (Event.Type == EBSNetEvent::Boss)
			{
				BossAttack = Event.TextAt(2);
				BossWindup = Event.NumAt(3);
			}
		}
	};

	struct FHostPost
	{
		FPort Port;
		FRandom Dice;
		FBSNetUdpLink Link;
		FHostGame Game;
		FBSNetHostSession Session;
		explicit FHostPost(FNet& Net, const TCHAR* Address = TEXT("10.0.0.1:24680"))
			: Port(Net, Address), Dice(4242), Link(Port, Dice, Config()), Session(Link, Game, Dice, Config(), Catalog(), Build())
		{
			Link.Events = &Session;
			Link.Listen();
		}
	};

	struct FGuestPost
	{
		FPort Port;
		FRandom Dice;
		FBSNetUdpLink Link;
		FGuestGame Game;
		FBSNetGuestSession Session;
		FBSNetReplica World;
		uint32 Frame = 0;
		FBSNetInputFrame Hands;
		/** Faux : la machine de l'invité est figée ou éteinte. */
		bool bOn = true;
		/** Faux : l'arène ne finit jamais de charger. */
		bool bLoads = true;
		int32 LoadTicks = 0;
		/** Images passées derrière le voile après l'ouverture de l'arène ; bVeiledStart : la partie est partie sans attendre. */
		int32 VeilTicks = 0;
		bool bSaidReady = false;
		bool bVeiledStart = false;
		FGuestPost(FNet& Net, const TCHAR* Address, uint32 Seed, const FBSNetBuild& InBuild = Build())
			: Port(Net, Address), Dice(Seed), Link(Port, Dice, Config()), Session(Link, Game, Config(), Catalog(), InBuild), World(Config(), Game, false)
		{
			Link.Events = &Session;
		}
		void Step(int64 Now)
		{
			Link.Tick(Now);
			Session.Tick(Now, 1700000000 + Now / 1000);
			if (Session.GetState() == EBSNetState::Loading && bLoads && ++LoadTicks >= 20 && !bSaidReady && !Session.HoldsReady(LoadTicks < 20 + VeilTicks))
			{
				bSaidReady = true;
				bVeiledStart = LoadTicks < 20 + VeilTicks;
				World.Reset();
				Session.ArenaReady(&World);
			}
			if (Session.GetState() != EBSNetState::Loading)
			{
				LoadTicks = 0;
				bSaidReady = false;
			}
			if (Session.GetState() == EBSNetState::Running)
			{
				Hands.Tick = ++Frame;
				Session.SubmitFrame(Hands);
				Hands.Buttons = 0;
				World.Advance(1.f / 60.f, Now);
			}
		}
	};

	/** Une table : l'hôte et jusqu'à trois invités, avancés ensemble à 60 images par seconde. */
	struct FTable
	{
		FNet Net;
		FHostPost Host;
		FGuestPost A;
		FGuestPost B;
		FGuestPost C;
		int64 Tick = 0;
		int64 Images = 0;
		bool bHostLoads = true;

		FTable() : Host(Net), A(Net, TEXT("10.0.0.2:5001"), 11), B(Net, TEXT("10.0.0.3:5002"), 22), C(Net, TEXT("10.0.0.4:5003"), 33) {}

		void Deliver()
		{
			TArray<FNet::FFlight> Due;
			for (int32 I = 0; I < Net.Air.Num();)
			{
				if (Net.Air[I].AtMs <= Net.Now)
				{
					Due.Add(Net.Air[I]);
					Net.Air.RemoveAt(I);
				}
				else
				{
					++I;
				}
			}
			for (const FNet::FFlight& F : Due)
			{
				if (F.To == Host.Port.Address)
				{
					Host.Link.Receive(F.From, F.Bytes, Net.Now);
				}
				for (FGuestPost* G : { &A, &B, &C })
				{
					if (G->bOn && F.To == G->Port.Address)
					{
						G->Link.Receive(F.From, F.Bytes, Net.Now);
					}
				}
			}
		}
		void Step()
		{
			++Images;
			Net.Now = 1000 + Images * 50 / 3;
			Deliver();
			Host.Link.Tick(Net.Now);
			Host.Session.Tick(Net.Now);
			if (bHostLoads && Host.Session.GetState() == EBSNetState::Loading && Host.Game.Loads > 0)
			{
				Host.Session.ArenaReady(Tick);
			}
			if (Host.Session.GetState() == EBSNetState::Running)
			{
				++Tick;
				Host.Session.BeginTick(Tick);
				Host.Game.Turn += 0.02;
				Host.Session.EndTick(Tick);
			}
			for (FGuestPost* G : { &A, &B, &C })
			{
				if (G->bOn)
				{
					G->Step(Net.Now);
				}
			}
		}
		void Run(double Seconds)
		{
			for (int32 I = 0; I < static_cast<int32>(Seconds * 60.0); ++I)
			{
				Step();
			}
		}
		/** Avance jusqu'à la condition ; faux après Seconds. */
		bool Until(TFunctionRef<bool()> Done, double Seconds)
		{
			for (int32 I = 0; I < static_cast<int32>(Seconds * 60.0); ++I)
			{
				if (Done())
				{
					return true;
				}
				Step();
			}
			return Done();
		}
		/** Salon ouvert, Count invités entrés. */
		bool Gather(int32 Count)
		{
			Host.Session.Open(FString(TEXT("fantassin")), Net.Now);
			FGuestPost* All[3] = { &A, &B, &C };
			for (int32 I = 0; I < Count; ++I)
			{
				FGuestPost* G = All[I];
				G->Session.Join(FString(TEXT("10.0.0.1")), Catalog().Heroes[I], nullptr, Net.Now, 1700000000);
				if (!Until([G]() { return G->Session.GetState() == EBSNetState::Lobby; }, 8.0))
				{
					return false;
				}
			}
			Run(0.5);
			return true;
		}
		bool Play(int32 Count)
		{
			if (!Gather(Count) || !Host.Session.Start(77))
			{
				return false;
			}
			FGuestPost* All[3] = { &A, &B, &C };
			return Until([&All, Count]()
			{
				for (int32 I = 0; I < Count; ++I)
				{
					if (All[I]->Session.GetState() != EBSNetState::Running)
					{
						return false;
					}
				}
				return true;
			}, 20.0);
		}
		/** Teinte et carrure tirées par l'hôte pour le prochain ennemi (ABSEnemyBase::LookId). */
		static constexpr int32 LookSent = -170411;
		int32 Spawn()
		{
			FBSNetEvent E(EBSNetEvent::Enemy);
			E.Int(0).Int(1).Vec(FVector(2.0, 0.0, 2.0)).Num(100.0).Flag(false).Text(FString()).Text(FString()).Num(1.0).Int(LookSent);
			const int32 Id = Host.Session.World()->Announce(E);
			Host.Game.Enemies.Add(Id);
			return Id;
		}
	};

	inline bool HasNotice(const TArray<FBSNetNotice>& List, FBSNetNotice::EKind Kind, const TCHAR* Code)
	{
		for (const FBSNetNotice& N : List)
		{
			if (N.Kind == Kind && N.Code == FString(Code))
			{
				return true;
			}
		}
		return false;
	}
}
