#pragma once

// Monde de papier des objets de duel : ce que les objets demandent est retenu, quatre héros avancent pas à pas.

#include "BSPvpSettingsKit.h"
#include "Progression/BSPvpCards.h"
#include "PvP/BSPvpItems.h"
#include "PvP/BSPvpMatch.h"

namespace BSPvpItemsKit
{
	/** Monde de papier : retient ce que les objets demandent. */
	class FHost : public IBSPvpItemsHost
	{
	public:
		struct FBonus { int32 Slot = 0; FString Item; FString Stat; float Value = 1.f; };
		TArray<FBonus> Bonuses;
		TArray<FString> Told;
		float Healed[5] = {};
		struct FBroken { int32 Slot = 0; FVector2D From = FVector2D::ZeroVector; float Damage = 0.f; };
		TArray<FBroken> Broken;
		int32 Gold = 0, Purses = 0, Reaped = 0, ReapedHero = 0, Bounces = 0;
		float LastBounce = 0.f;
		float Tenacity = 1.f;
		/** Ce héros esquive l'onde. */
		int32 Dodges = 0;
		/** Les mêmes moments, tels que l'hôte les dit à tous (FBSPvpItemsRig::Tell). */
		TArray<FBSPvpEvent> Events;

		virtual void HealBy(int32 Slot, float Amount) override { Healed[Slot] += Amount; }
		virtual void SetBonus(int32 Slot, const FString& Item, const FString& Stat, EBSStatLayer Layer, float Value) override
		{
			ClearBonus(Slot, Item);
			FBonus& B = Bonuses.AddDefaulted_GetRef();
			B.Slot = Slot;
			B.Item = Item;
			B.Stat = Stat;
			B.Value = Value;
		}
		virtual void ClearBonus(int32 Slot, const FString& Item) override { Bonuses.RemoveAll([Slot, &Item](const FBonus& B) { return B.Slot == Slot && B.Item == Item; }); }
		virtual bool Reap(int32 Slot, uint64 Target) override { ++Reaped; return true; }
		virtual bool ReapHero(int32 Slot, int32 Victim) override { ReapedHero = Victim; return true; }
		virtual void BounceFrom(int32 Slot, uint64 Target, float RangeM, float Damage) override { ++Bounces; LastBounce = Damage; }
		virtual void PushMonsters(int32 Slot, float RadiusM, float SpeedMS) override {}
		virtual bool BreakHero(int32 Slot, int32 By, const FVector2D& From, float SpeedMS, float Damage) override
		{
			if (Dodges == Slot) { return false; }
			FBroken& B = Broken.AddDefaulted_GetRef();
			B.Slot = Slot;
			B.From = From;
			B.Damage = Damage;
			return true;
		}
		virtual void DropPurse(int32 Slot, int32 InGold, const FVector2D& At) override { Gold += InGold; ++Purses; }
		virtual float SlowScale(int32 Slot) const override { return Tenacity; }
		virtual void Tell(int32 Slot, const FString& Item, const FString& Moment, int32 Other, float Seconds) override 
		{
			Told.Add(Item + FString(TEXT(":")) + Moment);
			FBSPvpEvent& E = Events.AddDefaulted_GetRef();
			E.Type = EBSPvpEventType::ItemMoment;
			E.Slot = Slot;
			E.Team = BSPvpTeams::ForSlot(Slot);
			E.Kind = Item;
			E.Text = Moment;
			E.Id = Other;
			E.Amount = Seconds;
		}

		float Of(int32 Slot, const TCHAR* Stat) const
		{
			float V = 1.f;
			for (const FBonus& B : Bonuses) { if (B.Slot == Slot && B.Stat == Stat) { V *= B.Value; } }
			return V;
		}
		int32 Said(const TCHAR* Line) const
		{
			int32 N = 0;
			for (const FString& T : Told) { N += T == Line ? 1 : 0; }
			return N;
		}
	};

	/** Quatre héros, avancés pas à pas. */
	struct FStage
	{
		FHost Host;
		FBSPvpItems Items{FBSPvpItemsConfig::Load(BSPvpTestData::TunedItems()), Host};
		TArray<FBSPvpItemBody> Bodies;
		int32 Tick = 0;
		/** Étiquette d'une vraie compétence, et rebond attendu (duel avec distance). */
		FString Skill = TEXT("braise");
		int32 BounceNext = -1;

		FStage()
		{
			for (int32 Slot = 1; Slot <= 4; ++Slot)
			{
				FBSPvpItemBody& B = Bodies.AddDefaulted_GetRef();
				B.Slot = Slot;
				B.Team = BSPvpTeams::ForSlot(Slot);
				B.At = FVector2D(Slot * 10.0, 0.0);
				B.BaseSpeedMS = 7.f;
			}
			Run(1);
		}
		FBSPvpItemBody& Of(int32 Slot) { return Bodies[Slot - 1]; }
		void Run(int32 Steps) { for (int32 I = 0; I < Steps; ++I) { Items.Step(++Tick, Bodies); } }
		void RunS(float Seconds) { Run(FMath::RoundToInt(Seconds * 60.f)); }
		void Hurt(int32 Slot, float Damage)
		{
			const float Left = Items.Absorb(Slot, Damage);
			Of(Slot).Health = FMath::Max(Of(Slot).Health - Left, 0.f);
			Items.OnHurt(Slot, Damage, Of(Slot).Health, false);
		}
	};

	inline FBSPvpCards Cards()
	{
		FBSPvpCards C;
		TArray<FString> Errors;
		C.Load(BSPvpTestData::TunedItems(), Errors);
		return C;
	}

	/**
	 * Duel au contact avec un objet chez Mine : temps mis par le porteur pour tuer, et par l'autre pour le tuer. Chacun joue
	 * la rotation de son héros, six coups sur dix au but ; aucun déplacement, donc les objets de vitesse n'y pèsent rien.
	 * bBouts : par reprises de 5 s, séparées de 4 s sans coup, comme quand les deux se croisent ; sinon d'une traite.
	 */
	inline float Lead(const char* Mine, const char* Theirs, const TCHAR* Item, bool bBouts, const FBSPvpCombatConfig& C, const FBSPvpMatchConfig& M)
	{
		using namespace BSPvpSettingsKit;
		const char* Ids[2] = {Mine, Theirs};
		float Fell[2] = {99.f, 99.f};
		for (int32 Dying = 0; Dying < 2; ++Dying)
		{
			// Dying perd des PV ; l'autre frappe et ne meurt jamais, pour mesurer les deux temps à part
			FStage S;
			if (Item) { S.Items.Take(1, Item); }
			const FBuild B;
			const TArray<FBlow> Blows[2] = {Rotation(Ids[0], B), Rotation(Ids[1], B)};
			int32 At[2] = {0, 0};
			float Max[2] = {}, Left[2] = {};
			FBSPvpDuelVictim Victims[2];
			for (int32 I = 0; I < 2; ++I)
			{
				Max[I] = Left[I] = Num(BSPvpTestData::Hero(Ids[I]), TEXT("stats.max_health"));
				S.Of(I + 1).MaxHealth = S.Of(I + 1).Health = Max[I];
				S.Of(I + 1).At = FVector2D(I * 1.5, 0.0);
			}
			int32 Fight = 0; // horloge des coups : arrêtée entre deux reprises
			for (int32 T = 0; T < 5400 && Fell[Dying] > 90.f; ++T)
			{
				const bool bOn = !bBouts || T % 540 >= 240;
				S.Of(1).bActing = S.Of(2).bActing = bOn;
				Fight += bOn ? 1 : 0;
				for (int32 From = 0; From < 2; ++From)
				{
					const int32 To = 1 - From;
					for (; At[From] < Blows[From].Num() && Blows[From][At[From]].Tick <= Fight; ++At[From])
					{
						const FBlow& Blow = Blows[From][At[From]];
						if (At[From] % 5 == 1 || At[From] % 5 == 3) { continue; } // quatre coups sur dix à côté
						FBSPvpDuelHit Hit;
						Hit.AttackerSlot = From + 1;
						Hit.AttackerHero = FString(Ids[From]);
						Hit.VictimHero = FString(Ids[To]);
						Hit.Tag = Blow.Tag;
						const float Armor = Num(BSPvpTestData::Hero(Ids[To]), TEXT("stats.armor")) * S.Host.Of(To + 1, TEXT("armor"));
						Hit.PveDamage = BSPvpDuel::Incoming(Blow.Base * S.Host.Of(To + 1, TEXT("damage_taken_mult")), Armor, Blow.bPhysical, Max[To], 0.f, C);
						Hit.PveDamage *= S.Items.DuelFactor(From + 1, To + 1);
						const float Damage = Victims[To].Take(Hit, Max[To], T, 60, C, M).Damage;
						if (Damage <= 0.f) { continue; }
						S.Items.OnDuel(From + 1, To + 1);
						const float Passed = S.Items.Absorb(To + 1, Damage);
						Left[To] -= Passed;
						if (To != Dying) { Left[To] = FMath::Max(Left[To], Max[To] * 0.5f); }
						S.Of(To + 1).Health = FMath::Max(Left[To], 0.f);
						S.Items.OnHurt(To + 1, Damage, FMath::Max(Left[To], 0.f), false);
						S.Items.OnHit(From + 1, static_cast<uint64>(To + 1), EBSPvpPrey::Hero, Blow.Tag, FString(Blow.Tag).Contains(TEXT("ult")), Damage, Left[To] / Max[To]);
					}
				}
				const float HealedWas[2] = {S.Host.Healed[1], S.Host.Healed[2]};
				S.Run(1);
				for (int32 I = 0; I < 2; ++I)
				{
					Left[I] = FMath::Min(Left[I] + S.Host.Healed[I + 1] - HealedWas[I], Max[I]);
					S.Of(I + 1).Health = FMath::Max(Left[I], 0.f);
				}
				for (const FHost::FBroken& X : S.Host.Broken) { Left[X.Slot - 1] -= X.Damage; }
				S.Host.Broken.Reset();
				if (S.Host.ReapedHero == Dying + 1) { Left[Dying] = 0.f; }
				S.Host.ReapedHero = 0;
				if (Left[Dying] <= 0.f) { Fell[Dying] = static_cast<float>(T) / 60.f; }
			}
		}
		return Fell[0] / Fell[1];
	}
}
