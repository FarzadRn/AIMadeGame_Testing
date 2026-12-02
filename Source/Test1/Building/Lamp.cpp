#include "Building/Lamp.h"

#include "Components/PointLightComponent.h"

ALamp::ALamp()
{
	// Tuned for the dark ruins (a wall torch is 1.8 cd): a lamp lights a clearly bigger area.
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Mesh);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 190.f));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(6.f);
	Light->SetAttenuationRadius(800.f);
	Light->SetLightColor(FLinearColor(1.f, 0.9f, 0.75f));
	Light->SetCastShadows(false);
	Light->SetVisibility(false);   // lit once BeginPlay finds power
}

void ALamp::OnPoweredChanged(bool bNowPowered)
{
	Super::OnPoweredChanged(bNowPowered);
	Light->SetVisibility(bNowPowered);
}
