#include "Audio/BSVoiceModel.h"

#include <cmath>

FBSVoiceModel::FBSVoiceModel(int32 InMaxVoices, int32 InMaxPerSound)
	: MaxVoices(FMath::Max(InMaxVoices, 1))
	, MaxPerSound(FMath::Max(InMaxPerSound, 1))
{
}

FBSVoiceRequest FBSVoiceModel::Request(const FString& Event, int32 Priority, int64 NowMs)
{
	FBSVoiceRequest Out;
	// 1) Limite par son : la plus ancienne instance
	int32 SameCount = 0;
	int32 Oldest = -1;
	for (int32 I = 0; I < Voices.Num(); ++I)
	{
		if (Voices[I].Event == Event)
		{
			++SameCount;
			if (Oldest < 0 || Voices[I].Started < Voices[Oldest].Started)
			{
				Oldest = I;
			}
		}
	}
	if (SameCount >= MaxPerSound && Oldest >= 0)
	{
		if (Priority > Voices[Oldest].Priority)
		{
			return Out;
		}
		Out.Stop.Add(Voices[Oldest].Id);
	}
	// 2) Limite globale (sans compter la voix déjà libérée par la limite par son)
	if (Voices.Num() - Out.Stop.Num() >= MaxVoices)
	{
		const int32 Victim = StealCandidate(Out.Stop);
		if (Victim < 0 || Voices[Victim].Priority < Priority)
		{
			if (Priority > P1)
			{
				Out.Stop.Reset();
				return Out;
			}
		}
		else
		{
			Out.Stop.Add(Voices[Victim].Id);
		}
	}
	for (int32 StopId : Out.Stop)
	{
		Release(StopId);
	}
	FVoice& V = Voices.AddDefaulted_GetRef();
	V.Id = NextId++;
	V.Event = Event;
	V.Priority = Priority;
	V.Started = NowMs;
	Out.bOk = true;
	Out.Id = V.Id;
	return Out;
}

int32 FBSVoiceModel::StealCandidate(const TArray<int32>& Excluded) const
{
	int32 Best = -1;
	for (int32 I = 0; I < Voices.Num(); ++I)
	{
		const FVoice& V = Voices[I];
		if (V.Priority <= P1 || Excluded.Contains(V.Id))
		{
			continue;
		}
		if (Best < 0 || V.Priority > Voices[Best].Priority
			|| (V.Priority == Voices[Best].Priority && V.Started < Voices[Best].Started))
		{
			Best = I;
		}
	}
	return Best;
}

void FBSVoiceModel::Release(int32 Id)
{
	for (int32 I = 0; I < Voices.Num(); ++I)
	{
		if (Voices[I].Id == Id)
		{
			Voices.RemoveAt(I);
			return;
		}
	}
}

int32 FBSVoiceModel::CountOf(const FString& Event) const
{
	int32 N = 0;
	for (const FVoice& V : Voices)
	{
		N += V.Event == Event ? 1 : 0;
	}
	return N;
}

bool FBSVoiceModel::HasVoice(int32 Id) const
{
	for (const FVoice& V : Voices)
	{
		if (V.Id == Id)
		{
			return true;
		}
	}
	return false;
}

int32 FBSVoiceModel::PickVariant(int32 Variants, int32 Last, float U)
{
	if (Variants <= 1)
	{
		return 0;
	}
	int32 I = FMath::Clamp(static_cast<int32>(std::floor(U * static_cast<float>(Variants - 1))), 0, Variants - 2);
	if (Last >= 0 && I >= Last)
	{
		++I;
	}
	return I;
}

float FBSVoiceModel::VariationPitch(float UPitch, float PitchVar)
{
	return 1.f + FMath::Clamp(UPitch, -1.f, 1.f) * PitchVar;
}

float FBSVoiceModel::VariationVolumeDb(float UVolume, float VolumeVarDb)
{
	return FMath::Clamp(UVolume, -1.f, 1.f) * VolumeVarDb * 0.5f;
}

bool FBSVoiceModel::IsDuplicate(const FString& Event, bool bHasPos, const FVector& Pos, int64 NowMs, int32 WindowMs,
	float RadiusCm) const
{
	for (const FRecent& R : Recent)
	{
		if (R.Event != Event)
		{
			continue;
		}
		if (NowMs - R.T >= WindowMs)
		{
			return false;
		}
		if (!bHasPos || !R.bHasPos)
		{
			return !bHasPos && !R.bHasPos;
		}
		return (Pos - R.Pos).Size() <= RadiusCm;
	}
	return false;
}

void FBSVoiceModel::NoteStarted(const FString& Event, bool bHasPos, const FVector& Pos, int64 NowMs)
{
	for (FRecent& R : Recent)
	{
		if (R.Event == Event)
		{
			R.T = NowMs;
			R.bHasPos = bHasPos;
			R.Pos = Pos;
			return;
		}
	}
	FRecent& R = Recent.AddDefaulted_GetRef();
	R.Event = Event;
	R.T = NowMs;
	R.bHasPos = bHasPos;
	R.Pos = Pos;
}

void FBSVoiceModel::StartDuck(int64 NowMs, int64 DurationMs)
{
	DuckUntil = FMath::Max(DuckUntil, NowMs + FMath::Max(DurationMs, static_cast<int64>(0)));
}

float FBSVoiceModel::DuckDb(int64 NowMs, float DepthDb) const
{
	return NowMs < DuckUntil ? DepthDb : 0.f;
}

float FBSVoiceModel::AttenuationDb(float DistanceM, int32 Priority, float FullM, float SilentM, float P1FloorDb)
{
	float Db = 0.f;
	if (DistanceM >= SilentM)
	{
		Db = -80.f;
	}
	else if (DistanceM > FullM)
	{
		const float Amp = 1.f - (DistanceM - FullM) / FMath::Max(SilentM - FullM, 0.001f);
		Db = FMath::Max(BSAudioMath::LinearToDb(FMath::Max(Amp, 0.0001f)), -80.f);
	}
	if (Priority <= P1)
	{
		Db = FMath::Max(Db, P1FloorDb);
	}
	return Db;
}

float BSAudioMath::LinearToDb(float Linear)
{
	return Linear <= 0.f ? -200.f : 20.f * static_cast<float>(std::log10(Linear));
}

float BSAudioMath::DbToLinear(float Db)
{
	return static_cast<float>(std::pow(10.0, Db / 20.0));
}
