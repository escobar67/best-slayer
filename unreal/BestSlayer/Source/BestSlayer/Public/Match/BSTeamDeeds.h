#pragma once

#include "CoreMinimal.h"

/** Ce qu'un joueur a fait dans la partie d'équipe. */
struct FBSTeamMate
{
	int32 Slot = 0;
	FString HeroId;
	int32 Kills = 0;
	int32 Damage = 0;
	/** Alliés relevés, et ses propres chutes. */
	int32 Revives = 0;
	int32 Falls = 0;
	bool operator==(const FBSTeamMate& O) const
	{
		return Slot == O.Slot && HeroId == O.HeroId && Kills == O.Kills && Damage == O.Damage && Revives == O.Revives && Falls == O.Falls;
	}
};

/**
 * Bilan d'équipe d'une partie en ligne, vide en solo. Chez l'hôte, il s'arrête au premier qui le demande (son écran de fin,
 * ou l'envoi aux invités) : tous lisent les mêmes nombres. L'invité pose ce qu'il a reçu.
 */
struct FBSTeamTally
{
	/** Chez l'hôte : compte l'équipe à l'instant demandé. */
	TFunction<TArray<FBSTeamMate>()> Count;

	void Set(const TArray<FBSTeamMate>& Received) { Count = nullptr; Mates = Received; }
	const TArray<FBSTeamMate>& Close()
	{
		if (Count) { Mates = Count(); }
		Count = nullptr;
		return Mates;
	}

private:
	TArray<FBSTeamMate> Mates;
};

/**
 * Bilan d'équipe : aucun classement. Chacun reçoit UN haut fait, celui où il a le plus compté par rapport aux autres, et
 * deux joueurs n'ont jamais le même. Pur, testé dans le cloud.
 */
namespace BSTeamDeeds
{
	enum class EDeed : uint8 { None, Rescue, Standing, Damage, Kills };

	/** Ce qu'il pèse dans ce haut fait : 1 = la part normale d'un équipier ; 0 : rien à dire. */
	inline double Weight(const TArray<FBSTeamMate>& Team, int32 At, EDeed Deed)
	{
		double All = 0.0;
		double Mine = 0.0;
		int32 Upright = 0;
		for (int32 I = 0; I < Team.Num(); ++I)
		{
			const FBSTeamMate& M = Team[I];
			const double V = Deed == EDeed::Rescue ? M.Revives : Deed == EDeed::Damage ? M.Damage : Deed == EDeed::Kills ? M.Kills : M.Falls;
			All += V;
			if (I == At) { Mine = V; }
			Upright += M.Falls == 0 ? 1 : 0;
		}
		const double Size = static_cast<double>(Team.Num());
		if (All <= 0.0) { return 0.0; }
		// Seul debout quand les autres sont tombés : d'autant plus rare que l'équipe est grande
		if (Deed == EDeed::Standing) { return Mine <= 0.0 && Upright == 1 ? 0.5 + 0.5 * Size : 0.0; }
		// Relever compte double : c'est du temps donné à un autre
		return Mine / All * Size * (Deed == EDeed::Rescue ? 2.0 : 1.0);
	}

	/** Un haut fait par joueur, dans l'ordre de Team. */
	inline TArray<EDeed> Share(const TArray<FBSTeamMate>& Team)
	{
		TArray<EDeed> Out;
		for (int32 I = 0; I < Team.Num(); ++I) { Out.Add(EDeed::None); }
		const EDeed Order[] = {EDeed::Rescue, EDeed::Standing, EDeed::Damage, EDeed::Kills};
		bool bUsed[4] = {false, false, false, false};
		for (int32 Round = 0; Round < Team.Num(); ++Round)
		{
			int32 Who = -1;
			int32 What = 0;
			double Best = 0.0;
			for (int32 I = 0; I < Team.Num(); ++I)
			{
				for (int32 D = 0; D < 4; ++D)
				{
					const double W = Out[I] == EDeed::None && !bUsed[D] ? Weight(Team, I, Order[D]) : 0.0;
					if (W > Best + 1e-9)
					{
						Best = W;
						Who = I;
						What = D;
					}
				}
			}
			if (Who < 0) { break; }
			Out[Who] = Order[What];
			bUsed[What] = true;
		}
		return Out;
	}

	/** Le haut fait en toutes lettres ; Number : le nombre déjà mis en forme (« 41 200 »). */
	inline FString Text(EDeed Deed, const FBSTeamMate& M, const FString& Number)
	{
		switch (Deed)
		{
		case EDeed::Rescue: return M.Revives == 1 ? FString(TEXT("A relevé un allié")) : FString(TEXT("A relevé ses alliés ")) + FString::FromInt(M.Revives) + FString(TEXT(" fois"));
		case EDeed::Standing: return TEXT("Jamais au sol");
		case EDeed::Damage: return Number + FString(TEXT(" dégâts"));
		case EDeed::Kills: return Number + FString(M.Kills == 1 ? TEXT(" ennemi abattu") : TEXT(" ennemis abattus"));
		case EDeed::None: break;
		}
		return TEXT("A tenu sa place");
	}
}
