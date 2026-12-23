#include "Hero/Control/BSHeroKeyGate.h"

int32 FBSHeroKeyGate::Find(const FString& Key) const
{
	for (int32 I = 0; I < Pressed.Num(); ++I)
	{
		if (Pressed[I].Key == Key) { return I; }
	}
	return -1;
}

void FBSHeroKeyGate::Down(const FString& Key, uint32 Button, bool bRepeat)
{
	const int32 At = Find(Key);
	if (At >= 0)
	{
		if (!bRepeat) { Pressed[At].bLocked = false; }
		return;
	}
	FHeroKeyState State;
	State.Key = Key;
	State.Button = Button;
	Pressed.Add(State);
}

void FBSHeroKeyGate::Up(const FString& Key)
{
	const int32 At = Find(Key);
	if (At >= 0) { Pressed.RemoveAt(At); }
}

void FBSHeroKeyGate::Resume()
{
	for (FHeroKeyState& State : Pressed) { State.bLocked = true; }
}

bool FBSHeroKeyGate::Allows(uint32 Button) const
{
	bool bHeldBack = false;
	for (const FHeroKeyState& State : Pressed)
	{
		if ((State.Button & Button) == 0) { continue; }
		if (!State.bLocked) { return true; }
		bHeldBack = true;
	}
	return !bHeldBack;
}
