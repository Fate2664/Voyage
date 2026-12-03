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

protected:
	virtual void BeginPlay() override;

};
