#pragma once

#include "CoreMinimal.h"
#include "OceanConfig.h"
#include "Engine/DataAsset.h"
#include "OceanPreset.generated.h"


UCLASS(Blueprintable)
class VOYAGEOCEAN_API UOceanPreset : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ocean", meta = (ShowOnlyInnerProperties))
	FOceanConfig Config;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif
};
