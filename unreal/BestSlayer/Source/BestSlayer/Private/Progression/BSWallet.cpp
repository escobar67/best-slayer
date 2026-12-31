#include "Progression/BSWallet.h"
#include "Core/BSLangue.h"

#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSProgressionNum.h"

int32 BSResources::Get(const TArray<FBSResourceAmount>& List, const FString& Id)
{
	for (const FBSResourceAmount& E : List)
	{
		if (E.Id == Id) { return E.Amount; }
	}
	return 0;
}

void BSResources::Add(TArray<FBSResourceAmount>& List, const FString& Id, int32 Amount)
{
	for (FBSResourceAmount& E : List)
	{
		if (E.Id == Id)
		{
			E.Amount += Amount;
			return;
		}
	}
	FBSResourceAmount E;
	E.Id = Id;
	E.Amount = Amount;
	List.Add(E);
}

float FBSPickupTuning::DisplaySize(const FString& Resource, bool bRare, int32 Value) const
{
	if (Resource == TEXT("gold"))
	{
		return FMath::Min(GoldSize + GoldSizePer10 * static_cast<float>(Value) / 10.f, GoldSizeMax);
	}
	return bRare ? RareSize : MaterialSize;
}

const FBSResourceDef* FBSWalletConfig::Find(const FString& Id) const
{
	for (const FBSResourceDef& R : Resources)
	{
		if (R.Id == Id) { return &R; }
	}
	return nullptr;
}

bool FBSWalletConfig::Load(const FBSFlatJson& Currencies, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	Resources.Reset();
	Start.Reset();
	// Ordre d'affichage d'abord, puis les ressources déclarées ailleurs
	TArray<FString> Ids = Currencies.Texts(TEXT("order"));
	const FString Prefix = TEXT("resources.");
	const FString Suffix = TEXT(".cap");
	for (const FBSFlatJson::FEntry& E : Currencies.Entries)
	{
		if (E.Key.StartsWith(Prefix) && E.Key.EndsWith(Suffix) && E.Key.Len() > Prefix.Len() + Suffix.Len())
		{
			const FString Id = E.Key.Mid(Prefix.Len(), E.Key.Len() - Prefix.Len() - Suffix.Len());
			if (!Ids.Contains(Id)) { Ids.Add(Id); }
		}
	}
	for (const FString& Id : Ids)
	{
		const FString Root = Prefix + Id;
		if (!Currencies.HasObject(Root))
		{
			continue;
		}
		FBSResourceDef R;
		R.Id = Id;
		float Cap = 0.f;
		if (!Currencies.Number(Root + Suffix, Cap))
		{
			OutErrors.Add(FString(TEXT("currencies.json > ")) + Root + TEXT(".cap : nombre manquant"));
		}
		R.Cap = BSProgressionNum::Round(Cap);
		R.Label = Currencies.TextOr(Root + TEXT(".label"), Id);
		R.Short = Currencies.TextOr(Root + TEXT(".short"), Id);
		R.Color = Currencies.TextOr(Root + TEXT(".color"), TEXT("#ffffff"));
		R.Icon = Currencies.TextOr(Root + TEXT(".icon"), FString());
		R.Usage = Currencies.TextOr(Root + TEXT(".usage"), FString());
		R.bRare = Currencies.BoolOr(Root + TEXT(".rare"), false);
		R.OverflowXp = BSProgressionNum::Exact(Currencies.NumberOr(Root + TEXT(".overflow_xp"), 0.f));
		Resources.Add(R);
		const int32 First = Currencies.IntOr(FString(TEXT("start.")) + Id, 0);
		if (First > 0) { BSResources::Add(Start, Id, First); }
	}
	if (Resources.Num() == 0)
	{
		OutErrors.Add(TEXT("currencies.json > resources : aucune ressource"));
	}
	FBSPickupTuning& P = Pickup;
	P.MergeRadius = Currencies.NumberOr(TEXT("pickup.merge_radius"), P.MergeRadius);
	P.MaxOnGround = Currencies.IntOr(TEXT("pickup.max_on_ground"), P.MaxOnGround);
	P.Scatter = Currencies.NumberOr(TEXT("pickup.scatter"), P.Scatter);
	P.Height = Currencies.NumberOr(TEXT("pickup.height"), P.Height);
	P.MagnetAccel = Currencies.NumberOr(TEXT("pickup.magnet_accel"), P.MagnetAccel);
	P.MaxSpeed = Currencies.NumberOr(TEXT("pickup.max_speed"), P.MaxSpeed);
	P.CollectDistance = Currencies.NumberOr(TEXT("pickup.collect_distance"), P.CollectDistance);
	P.GoldSize = Currencies.NumberOr(TEXT("pickup.gold_size"), P.GoldSize);
	P.GoldSizePer10 = Currencies.NumberOr(TEXT("pickup.gold_size_per_10"), P.GoldSizePer10);
	P.GoldSizeMax = Currencies.NumberOr(TEXT("pickup.gold_size_max"), P.GoldSizeMax);
	P.MaterialSize = Currencies.NumberOr(TEXT("pickup.material_size"), P.MaterialSize);
	P.RareSize = Currencies.NumberOr(TEXT("pickup.rare_size"), P.RareSize);
	P.XpSize = Currencies.NumberOr(TEXT("pickup.xp_size"), P.XpSize);
	P.XpSizePerValue = Currencies.NumberOr(TEXT("pickup.xp_size_per_value"), P.XpSizePerValue);
	P.XpSizeMax = Currencies.NumberOr(TEXT("pickup.xp_size_max"), P.XpSizeMax);
	P.RevealDelay = Currencies.NumberOr(TEXT("pickup.reveal_delay_s"), P.RevealDelay);
	P.EarlyDelay = Currencies.NumberOr(TEXT("pickup.early_delay_s"), P.EarlyDelay);
	P.BossDelay = Currencies.NumberOr(TEXT("pickup.boss_delay_s"), P.BossDelay);
	P.RevealTime = Currencies.NumberOr(TEXT("pickup.reveal_s"), P.RevealTime);
	P.Hover = Currencies.NumberOr(TEXT("pickup.hover"), P.Hover);
	P.Bob = Currencies.NumberOr(TEXT("pickup.bob"), P.Bob);
	P.Lit = Currencies.NumberOr(TEXT("pickup.lit"), P.Lit);
	P.SoundGold = Currencies.TextOr(TEXT("feedback.sound_gold"), FString());
	P.SoundMaterial = Currencies.TextOr(TEXT("feedback.sound_material"), FString());
	P.SoundRare = Currencies.TextOr(TEXT("feedback.sound_rare"), FString());
	return OutErrors.Num() == ErrorsBefore;
}

int32 FBSWallet::Cap(const FString& Id) const
{
	const FBSResourceDef* R = Config.Find(Id);
	return R ? R->Cap : 0;
}

TArray<FBSResourceAmount> FBSWallet::Earn(const TArray<FBSResourceAmount>& Gains)
{
	TArray<FBSResourceAmount> Surplus;
	for (const FBSResourceAmount& G : Gains)
	{
		if (G.Amount <= 0 || !HasResource(G.Id))
		{
			continue;
		}
		const int32 Kept = FMath::Min(G.Amount, FMath::Max(Cap(G.Id) - Amount(G.Id), 0));
		BSResources::Add(Amounts, G.Id, Kept);
		BSResources::Add(EarnedTotals, G.Id, Kept);
		if (G.Amount > Kept)
		{
			BSResources::Add(Surplus, G.Id, G.Amount - Kept);
		}
	}
	return Surplus;
}

int32 FBSWallet::OverflowXp(const TArray<FBSResourceAmount>& Surplus) const
{
	double Total = 0.0;
	for (const FBSResourceAmount& S : Surplus)
	{
		if (const FBSResourceDef* R = Config.Find(S.Id)) { Total += static_cast<double>(S.Amount) * R->OverflowXp; }
	}
	return Total > 0.0 ? BSProgressionNum::Ceil(Total - 0.0001) : 0;
}

FString FBSWallet::Refusal(const TArray<FBSResourceAmount>& Costs) const
{
	FString Missing;
	for (const FBSResourceAmount& C : Costs)
	{
		const FBSResourceDef* R = Config.Find(C.Id);
		if (!R)
		{
			return BS_PACK("Ressource inconnue : %s", C.Id);
		}
		if (C.Amount < 0)
		{
			return BS_N("Coût invalide");
		}
	}
	for (int32 i = 0; i < Costs.Num(); ++i)
	{
		// Une ressource citée deux fois compte pour sa somme, annoncée une seule fois
		const FString& Id = Costs[i].Id;
		int32 Need = 0;
		bool bSeen = false;
		for (int32 j = 0; j < Costs.Num(); ++j)
		{
			if (Costs[j].Id == Id)
			{
				Need += Costs[j].Amount;
				bSeen = bSeen || j < i;
			}
		}
		if (!bSeen && Amount(Id) < Need)
		{
			const FString Part = BS_PACK("%d %s", Need - Amount(Id), Config.Find(Id)->Short);
			Missing = Missing.IsEmpty() ? Part : BS_PACK("%s et %s", Missing, Part);
		}
	}
	return Missing.IsEmpty() ? FString() : BS_PACK("Il manque %s", Missing);
}

bool FBSWallet::Spend(const TArray<FBSResourceAmount>& Costs, FString* OutReason)
{
	const FString Reason = Refusal(Costs);
	if (OutReason) { *OutReason = Reason; }
	if (!Reason.IsEmpty())
	{
		return false;
	}
	for (const FBSResourceAmount& C : Costs)
	{
		BSResources::Add(Amounts, C.Id, -C.Amount);
	}
	return true;
}

void FBSWallet::SetAmount(const FString& Id, int32 Value)
{
	if (HasResource(Id))
	{
		BSResources::Add(Amounts, Id, FMath::Clamp(Value, 0, Cap(Id)) - Amount(Id));
	}
}

void FBSWallet::Reset()
{
	Amounts.Reset();
	EarnedTotals.Reset();
	for (const FBSResourceDef& R : Config.Resources)
	{
		BSResources::Add(Amounts, R.Id, FMath::Clamp(BSResources::Get(Config.Start, R.Id), 0, R.Cap));
	}
}

void FBSWallet::Clear()
{
	for (FBSResourceAmount& A : Amounts) { A.Amount = 0; }
}

FBSWallet::FSnapshot FBSWallet::Snapshot() const
{
	FSnapshot S;
	S.Amounts = Amounts;
	S.Earned = EarnedTotals;
	return S;
}

void FBSWallet::Restore(const FSnapshot& Data)
{
	Amounts.Reset();
	EarnedTotals.Reset();
	for (const FBSResourceDef& R : Config.Resources)
	{
		BSResources::Add(Amounts, R.Id, FMath::Clamp(BSResources::Get(Data.Amounts, R.Id), 0, R.Cap));
		const int32 Total = BSResources::Get(Data.Earned, R.Id);
		if (Total > 0) { BSResources::Add(EarnedTotals, R.Id, Total); }
	}
}
