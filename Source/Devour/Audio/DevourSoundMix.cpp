#include "DevourSoundMix.h"

float UDevourSoundMix::GetTrim(FName Sound)
{
	const float* Trim = GetDefault<UDevourSoundMix>()->Volumes.Find(Sound);
	return Trim ? FMath::Clamp(*Trim, 0.0f, MaxTrim) : 1.0f;
}

void UDevourSoundMix::SetTrim(FName Sound, float Trim)
{
	TMap<FName, float>& Map = GetMutableDefault<UDevourSoundMix>()->Volumes;
	Trim = FMath::Clamp(Trim, 0.0f, MaxTrim);
	if (FMath::IsNearlyEqual(Trim, 1.0f, 0.001f))
	{
		Map.Remove(Sound);
	}
	else
	{
		Map.Add(Sound, Trim);
	}
}

bool UDevourSoundMix::Save()
{
	return GetMutableDefault<UDevourSoundMix>()->TryUpdateDefaultConfigFile();
}
