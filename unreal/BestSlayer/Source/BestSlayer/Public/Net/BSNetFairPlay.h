#pragma once

#include "CoreMinimal.h"

struct FBSNetConfig;

/**
 * Coups retenus un instant chez l'hôte pour un joueur distant : il esquive ce qu'il voit, et il le voit en retard. Un dash
 * parti à temps sur son écran arrive ici après l'impact ; le coup attend donc le temps du trajet et se joue contre le geste
 * qui arrive. Un joueur qui n'esquive pas prend le même coup, un court instant après l'impact vu.
 */
template <typename TPacket>
class TBSNetHeldHits
{
public:
	void Hold(const TPacket& Packet, int32 Ticks)
	{
		FHeld H;
		H.Packet = Packet;
		H.Left = FMath::Max(Ticks, 1);
		Held.Add(H);
	}

	/** Un tick de plus. bSafe : le héros esquive ou garde maintenant, tout ce qui attend se joue contre lui. */
	TArray<TPacket> Step(bool bSafe)
	{
		TArray<TPacket> Due;
		TArray<FHeld> Kept;
		for (FHeld& H : Held)
		{
			--H.Left;
			if (bSafe || H.Left <= 0) { Due.Add(H.Packet); }
			else { Kept.Add(H); }
		}
		Held = Kept;
		return Due;
	}

	/** Retire ce que le joueur a évité autrement qu'en esquivant (sauté, par exemple). */
	template <typename TAvoided>
	void Drop(TAvoided Avoided)
	{
		TArray<FHeld> Kept;
		for (const FHeld& H : Held)
		{
			if (!Avoided(H.Packet)) { Kept.Add(H); }
		}
		Held = Kept;
	}

	/** Tout ce qui attend, tout de suite : le joueur vient de se couper, se débrancher n'efface pas un coup. */
	TArray<TPacket> TakeAll()
	{
		TArray<TPacket> Due;
		for (const FHeld& H : Held) { Due.Add(H.Packet); }
		Held.Reset();
		return Due;
	}

	void Clear() { Held.Reset(); }
	int32 Num() const { return Held.Num(); }

private:
	struct FHeld
	{
		TPacket Packet;
		int32 Left = 1;
	};
	TArray<FHeld> Held;
};

/** Attente d'un coup porté à un invité. */
struct BESTSLAYER_API FBSNetHold
{
	int32 Ticks = 0;
	/** Retard (s) entre l'impact chez l'hôte et le geste qui y répond, borné à ce que le coup peut vraiment attendre. */
	float LagS = 0.f;
};

namespace BSNetFairPlay
{
	/**
	 * bTimedGuard : ce héros a une garde qui se juge au moment près (Brèche). Le coup attend alors tout le retard, sans la marge
	 * late_dodge_ms : une garde levée juste avant l'impact vu compte encore.
	 */
	BESTSLAYER_API FBSNetHold HoldFor(double RttMs, int32 SnapshotHz, const FBSNetConfig& Config, bool bTimedGuard);
	/** Temps à ajouter à l'âge de la garde pour un coup qui a déjà attendu WaitedTicks. */
	BESTSLAYER_API float GuardLead(const FBSNetHold& Hold, int32 WaitedTicks);
	/** Ticks pendant lesquels un coup attend l'esquive de ce joueur, au débit d'envoi du moment ; plafond : rewind_max_ms. */
	BESTSLAYER_API int32 HoldTicks(double RttMs, int32 SnapshotHz, const FBSNetConfig& Config);
	/** Tout le retard entre l'impact chez l'hôte et le geste qui y répond, sans plafond ni marge (s). */
	BESTSLAYER_API float LagSeconds(double RttMs, int32 SnapshotHz, const FBSNetConfig& Config);
	/** Ticks d'un abri de Seconds. */
	BESTSLAYER_API int32 ShelterTicks(float Seconds);
	/** Ce coup peut-il attendre ? Ni une brûlure continue, ni une prise qui change l'état du boss (harpon). */
	BESTSLAYER_API bool MayHold(const FString& Tag, bool bSoft, bool bDuel);
	/** Ce coup passe-t-il sous un héros qui saute (onde, scie, chaîne) ? */
	BESTSLAYER_API bool CanJumpOver(const FString& Tag);
}

/** Abri d'un joueur qui revient d'une coupure : un seul par période. */
class BESTSLAYER_API FBSNetShelterRule
{
public:
	/** Vrai si ce retour, à l'instant NowS, donne un abri ; il est alors compté. EveryS : durée d'une période. */
	bool Grant(double NowS, double EveryS);

private:
	double LastS = -1.0;
};

/** Héros d'un invité à cet instant, pour juger un coup retenu. */
struct BESTSLAYER_API FBSNetHeroNow
{
	/** Il esquive ou garde (FBSHeroDuelState::bDodging, bGuarding) ; la protection d'après-coup ne compte pas. */
	bool bEvading = false;
	/** Hauteur des pieds (cm). */
	double FeetZ = 0.0;
};

/**
 * Tout ce que l'hôte pardonne à un invité : coups retenus le temps du trajet, ondes sautées, abri de retour. L'hôte n'y
 * ajoute que la lecture de son héros et le coup réellement porté : la chaîne entière se teste sans moteur.
 */
template <typename TPacket>
class TBSNetForgiveness
{
public:
	/**
	 * Un coup arrive : vrai s'il attend, faux s'il se joue tout de suite. FloorZ : sol du coup (cm) ; JumpOverCm : hauteur qui
	 * le laisse passer dessous, 0 s'il ne se saute pas. Inside : le héros est-il encore dans la zone fixe qui frappe ? Vide pour
	 * tout autre coup ; lu quand le coup se joue, il tombe s'il en est sorti.
	 */
	bool Take(const TPacket& Packet, const FBSNetHeroNow& Now, double FloorZ, double JumpOverCm, int32 Ticks, double NowS,
		const TFunction<bool()>& Inside = TFunction<bool()>())
	{
		// Pendant un abri, retenir le coup le ferait tomber après l'abri
		if (bLanding || Now.bEvading || Ticks <= 0 || NowS < SafeUntilS) { return false; }
		FBlow Blow;
		Blow.Packet = Packet;
		Blow.bJumpable = JumpOverCm > 0.0;
		Blow.ClearZ = FMath::Min(Now.FeetZ, FloorZ) + JumpOverCm;
		Blow.Inside = Inside;
		Blow.BornStep = Steps;
		Held.Hold(Blow, Ticks);
		return true;
	}

	/** Un tick de plus : Land(Packet) pour chaque coup qui se joue. bAll : tous, le joueur se coupe. */
	template <typename TLand>
	void Step(const FBSNetHeroNow& Now, bool bAll, TLand Land)
	{
		++Steps;
		Held.Drop([&Now](const FBlow& Blow) { return Blow.bJumpable && Now.FeetZ >= Blow.ClearZ; });
		const TArray<FBlow> Due = bAll ? Held.TakeAll() : Held.Step(Now.bEvading);
		for (const FBlow& Blow : Due)
		{
			// Celui qui se débranche ne sort pas d'une zone pour autant
			if (!bAll && Blow.Inside && !Blow.Inside()) { continue; }
			bLanding = true;
			Waited = Steps - Blow.BornStep;
			Land(Blow.Packet);
			bLanding = false;
			Waited = 0;
		}
	}

	/** Le héros est intouchable jusque-là (relève). */
	void Protect(double UntilS) { SafeUntilS = FMath::Max(SafeUntilS, UntilS); }
	/** Retour d'une coupure : vrai si un abri de ForS lui est donné ; un seul toutes les EveryS. */
	bool Return(double NowS, double EveryS, double ForS)
	{
		if (!Shelter.Grant(NowS, EveryS)) { return false; }
		Protect(NowS + ForS);
		return true;
	}

	void Clear() { Held.Clear(); }
	/** Ticks déjà attendus par le coup qui se joue en ce moment ; 0 pour un coup qui n'a pas attendu. */
	int32 GetWaited() const { return Waited; }
	bool IsWaiting() const { return Held.Num() > 0; }

private:
	struct FBlow
	{
		TPacket Packet;
		double ClearZ = 0.0;
		bool bJumpable = false;
		TFunction<bool()> Inside;
		int32 BornStep = 0;
	};
	TBSNetHeldHits<FBlow> Held;
	FBSNetShelterRule Shelter;
	double SafeUntilS = -1.0;
	/** Le coup se joue maintenant : il n'attend pas une seconde fois. */
	bool bLanding = false;
	int32 Steps = 0;
	int32 Waited = 0;
};
