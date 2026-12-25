#include "Net/BSNetSounds.h"

FBSNetEvent FBSNetSound::ToEvent() const
{
	return FBSNetEvent(EBSNetEvent::Match).Text(TEXT("sound")).Text(Name).Text(Who).Int(Flags).Vec(At).Num(Shake);
}

bool FBSNetSound::FromEvent(const FBSNetEvent& Sent, FBSNetSound& Out)
{
	if (Sent.Type != EBSNetEvent::Match || !(Sent.TextAt(0) == FString(TEXT("sound"))) || !BSNetEvents::Valid(Sent))
	{
		return false;
	}
	Out.Name = Sent.TextAt(1);
	Out.Who = Sent.TextAt(2);
	Out.Flags = Sent.IntAt(3);
	Out.At = Sent.VecAt(4);
	Out.Shake = Sent.NumAt(5);
	return true;
}

namespace BSNetSounds
{
	bool IsBossAlert(const FString& Name)
	{
		static const TArray<FString> Alerts = { TEXT("contremaitre.hook_planted"), TEXT("contremaitre.ram_start"), TEXT("contremaitre.leap_whistle"),
			TEXT("contremaitre.gutters"), TEXT("grand_recycleur.pincer"),
			TEXT("mere_crachat.mortar_lob"), TEXT("mere_crachat.mortar_land"), TEXT("mere_crachat.mortar_land_quiet"), TEXT("mere_crachat.jet_lock"),
			TEXT("mere_crachat.gulp_spit"), TEXT("boss.orb_impact"), TEXT("boss_impact_astrarique") };
		// L'Astrarique joue lui-même tous ses sons ; sa mort et sa réaction au coup, sa copie chez l'invité les joue déjà
		return Alerts.Contains(Name) || Name.StartsWith(FString(TEXT("exit."))) || (Name.StartsWith(FString(TEXT("bos_astrarique_"))) && !(Name == FString(TEXT("bos_astrarique_hit")))
			&& !(Name == FString(TEXT("bos_astrarique_death"))));
	}

	bool SafeName(const FString& Name, bool bMayBeEmpty)
	{
		if (Name.IsEmpty())
		{
			return bMayBeEmpty;
		}
		if (Name.Len() > BSNetEvents::TextMax)
		{
			return false;
		}
		const TCHAR* Chars = *Name;
		for (int32 I = 0; I < Name.Len(); ++I)
		{
			const TCHAR C = Chars[I];
			if (!((C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('0') && C <= TEXT('9')) || C == TEXT('_') || C == TEXT('.')))
			{
				return false;
			}
		}
		return true;
	}
}
