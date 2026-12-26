#include "Animation/BSGestureTrack.h"

#include "Hero/Common/BSFlatJson.h"

#include <cmath>

namespace
{
	/** Ce qui est rangé sous Prefix, clés raccourcies d'autant : les recherches restent courtes, le fichier porte tout le monde. */
	FBSFlatJson GestureUnder(const FBSFlatJson& Json, const FString& Prefix)
	{
		FBSFlatJson Out;
		const FString Head = Prefix + TEXT(".");
		for (const FBSFlatJson::FEntry& Entry : Json.Entries)
		{
			if (!Entry.Key.StartsWith(Head)) { continue; }
			FBSFlatJson::FEntry& Kept = Out.Entries.AddDefaulted_GetRef();
			Kept = Entry;
			Kept.Key = Entry.Key.Mid(Head.Len(), Entry.Key.Len() - Head.Len());
		}
		return Out;
	}

	/** Premiers morceaux des clés, dans l'ordre du fichier. */
	TArray<FString> GestureNames(const FBSFlatJson& Json)
	{
		TArray<FString> Out;
		for (const FBSFlatJson::FEntry& Entry : Json.Entries)
		{
			// Une entrée d'un même nom suit la précédente : seule la dernière est à comparer
			if (Out.Num() > 0 && Entry.Key.StartsWith(Out.Last() + TEXT("."))) { continue; }
			for (int32 I = 1; I <= Entry.Key.Len(); ++I)
			{
				if (I == Entry.Key.Len() || Entry.Key.Mid(I, 1) == TEXT("."))
				{
					Out.Add(Entry.Key.Mid(0, I));
					break;
				}
			}
		}
		return Out;
	}

	FBSGestureHand GestureHand(const FBSFlatJson& Json, const TCHAR* Side)
	{
		const FBSFlatJson Mine = GestureUnder(Json, FString(Side));
		FBSGestureHand Out;
		Out.At = FBSGestureCurve::Load(Mine, TEXT("at"), 3);
		Out.Elbow = FBSGestureCurve::Load(Mine, TEXT("elbow"), 2);
		Out.Blade = FBSGestureCurve::Load(Mine, TEXT("blade"), 2);
		return Out;
	}

	/** Une ligne par courbe refusée et par clé inconnue d'un geste : sans elle, la partie du geste manque sans un mot. */
	void GestureProblems(const FBSFlatJson& One, const FString& Where, int32 Legs, TArray<FString>& Problems)
	{
		const auto Check = [&One, &Where, &Problems](const FString& Path, int32 MinWidth)
		{
			if (!FBSGestureCurve::Load(One, Path, MinWidth).IsValid()) { Problems.Add(Where + TEXT(" > ") + Path + TEXT(" : clés mal écrites, courbe ignorée")); }
		};
		for (const FString& Part : GestureNames(One))
		{
			const FBSFlatJson Under = GestureUnder(One, Part);
			if (Part == TEXT("_doc")) { continue; }
			if (Part == TEXT("shift_m")) { Check(Part, 3); }
			else if (Part == TEXT("turn"))
			{
				for (const FString& Bone : GestureNames(Under)) { Check(FBSFlatJson::Key(Part, Bone), 3); }
			}
			else if (Part == TEXT("pieds"))
			{
				for (int32 I = 0; I < Legs; ++I) { Check(FBSFlatJson::Key(Part, I), 4); }
			}
			else if (Part == TEXT("main_g") || Part == TEXT("main_d"))
			{
				for (const FString& Curve : GestureNames(Under))
				{
					if (Curve == TEXT("at") || Curve == TEXT("elbow") || Curve == TEXT("blade")) { Check(FBSFlatJson::Key(Part, Curve), Curve == TEXT("at") ? 3 : 2); }
					else { Problems.Add(Where + TEXT(" > ") + Part + TEXT(" > ") + Curve + TEXT(" : clé inconnue")); }
				}
			}
			else { Problems.Add(Where + TEXT(" > ") + Part + TEXT(" : clé inconnue")); }
		}
	}
}

FBSGestureCurve FBSGestureCurve::Load(const FBSFlatJson& Json, const FString& Prefix, int32 MinWidth)
{
	FBSGestureCurve Out;
	for (int32 I = 0; I < Json.ArrayNum(Prefix); ++I)
	{
		const TArray<float> Row = Json.Numbers(FBSFlatJson::Key(Prefix, I));
		if (Out.Width == 0) { Out.Width = Row.Num() - 1; }
		if (Row.Num() != Out.Width + 1 || Out.Width < MinWidth || (Out.Times.Num() > 0 && Row[0] <= Out.Times.Last()))
		{
			return FBSGestureCurve(); // clé mal écrite : pas de courbe plutôt qu'une courbe fausse
		}
		Out.Times.Add(Row[0]);
		for (int32 C = 1; C < Row.Num(); ++C) { Out.Values.Add(Row[C]); }
	}
	return Out;
}

double FBSGestureCurve::At(double Time, int32 Channel) const
{
	if (!IsValid() || Channel < 0 || Channel >= Width) { return 0.0; }
	const auto Value = [this, Channel](int32 Key) { return static_cast<double>(Values[Key * Width + Channel]); };
	const int32 Last = Times.Num() - 1;
	if (Time <= Times[0]) { return Value(0); }
	if (Time >= Times[Last]) { return Value(Last); }
	int32 K = 0;
	while (Time >= Times[K + 1]) { ++K; }
	const auto Slope = [this, &Value](int32 Key) { return (Value(Key + 1) - Value(Key)) / (Times[Key + 1] - Times[Key]); };
	// Vitesse à une clé : nulle à un extrême, moyenne harmonique des deux pentes ailleurs. La courbe ne dépasse jamais ses clés
	const auto Speed = [this, &Slope, Last](int32 Key)
	{
		if (Key == 0 || Key == Last) { return 0.0; }
		const double Before = Slope(Key - 1);
		const double After = Slope(Key);
		return Before * After <= 0.0 ? 0.0 : 2.0 * Before * After / (Before + After);
	};
	const double Long = Times[K + 1] - Times[K];
	const double U = (Time - Times[K]) / Long;
	const double U2 = U * U;
	const double U3 = U2 * U;
	return Value(K) * (2.0 * U3 - 3.0 * U2 + 1.0) + Speed(K) * Long * (U3 - 2.0 * U2 + U) + Value(K + 1) * (3.0 * U2 - 2.0 * U3) + Speed(K + 1) * Long * (U3 - U2);
}

TArray<FBSGestureTrack> FBSGestureTrack::LoadAll(const FBSFlatJson& Json, const FString& Id, int32 Legs, TArray<FString>* Problems)
{
	TArray<FBSGestureTrack> Out;
	const FBSFlatJson Mine = GestureUnder(GestureUnder(Json, FBSFlatJson::Key(FString(TEXT("personnages")), Id)), TEXT("clips"));
	for (const FString& Name : GestureNames(Mine))
	{
		const FBSFlatJson One = GestureUnder(Mine, Name);
		FBSGestureTrack Track;
		Track.Clip = Name;
		if (Problems) { GestureProblems(One, Id + TEXT(" > ") + Name, Legs, *Problems); }
		const FBSFlatJson Turned = GestureUnder(One, TEXT("turn"));
		for (const FString& Bone : GestureNames(Turned))
		{
			FTurn Turn;
			Turn.Bone = Bone;
			Turn.Deg = FBSGestureCurve::Load(Turned, Bone, 3);
			if (Turn.Deg.IsValid()) { Track.Turns.Add(Turn); }
		}
		Track.ShiftM = FBSGestureCurve::Load(One, TEXT("shift_m"), 3);
		Track.Hands[0] = GestureHand(One, TEXT("main_g"));
		Track.Hands[1] = GestureHand(One, TEXT("main_d"));
		for (int32 I = 0; I < Legs; ++I) { Track.Feet.Add(FBSGestureCurve::Load(One, FBSFlatJson::Key(FString(TEXT("pieds")), I), 4)); }
		Out.Add(Track);
	}
	return Out;
}

FVector FBSGestureTrack::LoadBlade(const FBSFlatJson& Json, const FString& Id)
{
	const TArray<float> Axis = Json.Numbers(FBSFlatJson::Key(FBSFlatJson::Key(FString(TEXT("personnages")), Id), FString(TEXT("lame"))));
	return Axis.Num() == 3 ? FVector(Axis[0], Axis[1], Axis[2]).GetSafeNormal() : FVector::ZeroVector;
}

float FBSGestureTrack::LoadNeckMax(const FBSFlatJson& Json, const FString& Id)
{
	return Json.NumberOr(FBSFlatJson::Key(FBSFlatJson::Key(FString(TEXT("personnages")), Id), FString(TEXT("cou_max_deg"))), 0.f);
}

float FBSGestureTrack::LoadArmMax(const FBSFlatJson& Json, const FString& Id)
{
	return Json.NumberOr(FBSFlatJson::Key(FBSFlatJson::Key(FString(TEXT("personnages")), Id), FString(TEXT("bras_max_deg_s"))), 0.f);
}

TArray<FString> FBSGestureTrack::LostBones(const TArray<FBSGestureTrack>& All, const FBSPoseSkeleton& Skeleton)
{
	TArray<FString> Out;
	for (const FBSGestureTrack& Track : All)
	{
		for (const FTurn& Turned : Track.Turns)
		{
			if (Skeleton.Find(Turned.Bone) < 0) { Out.Add(Track.Clip + TEXT(" > ") + Turned.Bone); }
		}
	}
	return Out;
}

int32 FBSGestureTrack::Find(const TArray<FBSGestureTrack>& All, const FString& Name)
{
	for (int32 I = 0; I < All.Num(); ++I)
	{
		if (All[I].Clip == Name) { return I; }
	}
	return -1;
}
