#include "OceanMaterialBinderComponent.h"

#include "OceanStateSubsystem.h"
#include "Components/MeshComponent.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/TextureRenderTarget2D.h"



UOceanMaterialBinderComponent::UOceanMaterialBinderComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}


void UOceanMaterialBinderComponent::BeginPlay()
{
	Super::BeginPlay();
	const UOceanStateSubsystem* Ocean = UOceanStateSubsystem::Get(this);
	UTexture2D* WaveTexture = Ocean ? Ocean->GetWaveTexture() : nullptr;
	TArray<UMeshComponent*> WaveMeshes;
	GetOwner()->GetComponents<UMeshComponent>(WaveMeshes);
	UTexture* DebugTexture = nullptr;
	if (Ocean)
	{
		DebugTexture = bDebugDerivatives ? Ocean->GetFFTDerivatives(DebugCascade) : Ocean->GetFFTDisplacement(DebugCascade);
	}
	for (UMeshComponent* Mesh : WaveMeshes)
	{
		for (int32 i = 0; i < Mesh->GetNumMaterials(); i++)
		{
			if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(i))
			{
				MID->SetTextureParameterValue(UOceanStateSubsystem::GetWaveTextureParameterName(), WaveTexture);
				MID->SetTextureParameterValue(TEXT("OceanFFTDebug"), DebugTexture);
			}
		}
	}
}


