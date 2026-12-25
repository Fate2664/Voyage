#include "OceanPreset.h"

#include "OceanActor.h"

#if WITH_EDITOR
void UOceanPreset::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	//Update every ocean that uses this preset
	for (TObjectIterator<AOceanActor> It; It; ++It)
	{
		if (IsValid(*It) && !It->IsTemplate() && It->GetWorld())
		{
			It->RefreshFromPreset(this);
		}
	}
}
#endif
