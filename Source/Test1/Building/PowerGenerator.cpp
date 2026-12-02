#include "Building/PowerGenerator.h"

#include "Building/PowerSubsystem.h"
#include "Building/PowerVisuals.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	constexpr float GeneratorGlowCandelas = 3.f;
	constexpr float GeneratorGlowRadiusCm = 500.f;
}

APowerGenerator::APowerGenerator()
{
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Mesh);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 160.f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(GeneratorGlowCandelas);
	Glow->SetAttenuationRadius(GeneratorGlowRadiusCm);
	Glow->SetLightColor(Test1Power::PowerColor);
	Glow->SetCastShadows(false);
}

void APowerGenerator::BeginPlay()
{
	Super::BeginPlay();

	RangeRing = Test1Power::MakeRangeRing(*this, PowerRadiusCm);
	if (UPowerSubsystem* Power = UPowerSubsystem::Get(this))
	{
		Power->RegisterGenerator(*this);
	}
}

void APowerGenerator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UPowerSubsystem* Power = UPowerSubsystem::Get(this))
	{
		Power->UnregisterGenerator(*this);
	}
	Super::EndPlay(EndPlayReason);
}

void APowerGenerator::SetRingVisible(bool bVisible)
{
	if (RangeRing)
	{
		RangeRing->SetVisibility(bVisible);
	}
}
