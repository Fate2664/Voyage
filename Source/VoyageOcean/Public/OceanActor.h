#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OceanConfig.h"
#include "OceanActor.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS()
class VOYAGEOCEAN_API AOceanActor : public AActor
{
	GENERATED_BODY()

public:
	AOceanActor();
	virtual void Tick(float DeltaTime) override;
	virtual void PostRegisterAllComponents() override;
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }
#if WITH_EDITOR
	virtual void PreEditChange(FEditPropertyChain& PropertyAboutToChange) override;
	virtual void PreEditChange(FProperty* PropertyThatWillChange) override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif
	
	UPROPERTY(EditAnywhere, Category = Ocean)
	TObjectPtr<UMaterialInterface> OceanMaterial;
	UPROPERTY(EditAnywhere, Category = "Ocean|Simulation")
	FOceanConfig Config;
	//Vertex spacing for the inner most circle
	UPROPERTY(EditAnywhere, Category = "Ocean|Mesh", meta = (ClampMin = "10", Units = "Centimeters"))
	float InnerSpacing = 50.f;
	UPROPERTY(EditAnywhere, Category = "Ocean|Mesh", meta = (ClampMin = "16", ClampMax = "512"))
	int32 GridResolution = 128;
	//Number of LOD levels
	UPROPERTY(EditAnywhere, Category = "Ocean|Mesh", meta = (ClampMin = "1", ClampMax = "12"))
	int32 NumLevels = 7;
	//Flat strip from the outermost ring out to the horizon
	UPROPERTY(EditAnywhere, Category = "Ocean|Mesh")
	bool bHorizonSkirt = true;
	UPROPERTY(EditAnywhere, Category = "Ocean|Mesh", meta = (EditCondition = "bHorizonSkirt", Units = "Centimeters"))
	float SkirtDistance = 2000000.f;
	//Waves shorter than this many vertex spacings are faded out
	UPROPERTY(EditAnywhere, Category = "Ocean|Mesh", meta = (ClampMin = "1"))
	float MinSamplesPerWave = 2.f;
	UPROPERTY(EditAnywhere, Category = "Ocean|Mesh", meta = (Units = "Centimeters"))
	float MaxWaveHeight = 1000.f;

protected:
	virtual void BeginPlay() override;
private:
	void PushConfig();
	void BuildMesh();
	void UpdateFollow();
	FVector GetViewLocation() const;
	void EnsureSetup();
	
	UPROPERTY(VisibleAnywhere, Category = "Ocean")
	TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Ocean")
	TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MID;
	double SnapStep = 0.0;
	double InnerHalfSize = 0.0;
	bool bMeshDirty = true;
	bool bTextureBound = false;
	bool bEditingConfig = false;
};
