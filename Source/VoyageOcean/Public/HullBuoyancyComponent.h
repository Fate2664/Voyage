#pragma once
#include "CoreMinimal.h"
#include "OceanTypes.h"
#include "Components/SceneComponent.h"
#include "HullBuoyancyComponent.generated.h"


UCLASS(ClassGroup= Ocean, meta=(BlueprintSpawnableComponent))
class VOYAGEOCEAN_API UHullBuoyancyComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UHullBuoyancyComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hull")
	bool bAutoFitFromCollision = true;
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hull", meta = (EditCondition = "!bAutoFitFromCollision", Units = "Centimeters"))
	float HullLength = 34000.f;
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hull", meta = (EditCondition = "!bAutoFitFromCollision", Units = "Centimeters"))
	float HullBeam = 4500.f;
	//Hull bottom
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hull", meta = (EditCondition = "!bAutoFitFromCollision", Units = "Centimeters"))
	float KeelZ = 0.f;
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hull", meta = (EditCondition = "!bAutoFitFromCollision", Units = "Centimeters"))
	float HullCenterX = 5000.f;
	
	//Shrinks the fitted length so points stay inside the hull at bow/stern flare
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hull", meta = (ClampMin = "0.3", ClampMax = "1"))
	float FootprintScale = 0.9f;
	//Fraction of the length at each end over which the beam narrows (bow/stern shape)
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hull", meta = (ClampMin = "0", ClampMax = "0.9"))
	float EndTaper = 0.25f;
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hull", meta = (ClampMin = "2", ClampMax = "32"))
	int32 PointsAlong = 10;
	UPROPERTY(editAnywhere, Category = "Buoyancy|Hull", meta = (ClampMin = "2", ClampMax = "16"))
	int32 PointsAcross = 4;
	
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hull")
	TArray<FVector> CustomSamplePoints;
	
	//---- Hydrodynamics ----
	//Calm water draft the ship settles at.
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hydro", meta = (ClampMin = "10", Units = "Centimeters"))
	float DesignDraft = 1200.f;
	//Buoyancy per point stops growing beyond this depth
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hydro", meta = (ClampMin = "10", Units = "Centimeters"))
	float HullDepth = 2500.f;
	//Damping of buoyancy
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hydro", meta = (ClampMin = "0", ClampMax = "2"))
	float HeaveDampingRatio = 0.4f;
	//Entrained water mass as a fraction of ship mass
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hydro", meta = (ClampMin = "0", ClampMax = "3"))
	float AddedMassFactor = 0.8f;
	//Velocity decay rate along the hull's forward axis. 
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hydro", meta = (ClampMin = "0"))
	float LongitudinalDrag = 0.03f;
	//Velocity decay rate sideways; Also provides most of the yaw damping
	UPROPERTY(EditAnywhere, Category = "Buoyancy|Hydro", meta = (ClampMin = "0"))
	float LateralDrag = 0.4f;

	UFUNCTION(BlueprintPure, Category = "Buoyancy")
	float GetSubmergedFraction() const { return SubmergedFraction; }
	UFUNCTION(BlueprintPure, Category = "Buoyancy")
	float GetEstimatedGM() const { return float(EstimatedGM); }
	
protected:
	virtual void BeginPlay() override;
private:
	bool SetupHull();
	void BuildSamplePoints();
	void DrawDebug(const TArray<FVector>& WorldPoints, const TArray<FVector>& Forces, double MeanDraft) const;
	
	UPROPERTY(Transient)
	TObjectPtr<UPrimitiveComponent> Hull;
	TArray<FVector> LocalPoints;
	TArray<double> Weights;
	TArray<FVector2D> QueryXY;
	TArray<FOceanSurfaceSample> SamplesNow;
	TArray<FOceanSurfaceSample> SamplesPrev;
	
	double FitLength = 0.0;
	double FitBeam = 0.0;
	double FitKeel = 0.0;
	double FitCenterX = 0.0;
	double EstimatedGM = 0.0;
	float SubmergedFraction = 0.f;
};
