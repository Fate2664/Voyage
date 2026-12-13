#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OceanMaterialBinderComponent.generated.h"


UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class VOYAGEOCEAN_API UOceanMaterialBinderComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOceanMaterialBinderComponent();
	
	UPROPERTY(EditAnywhere, Category = "Ocean|Debug", meta = (ClampMin = "0", ClampMax = "2"))
	int32 DebugCascade = 0;
	UPROPERTY(EditAnywhere, Category = "Ocean|Debug")
	bool bDebugDerivatives = false;

protected:
	virtual void BeginPlay() override;

};
