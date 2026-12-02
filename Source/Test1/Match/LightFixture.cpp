#include "Match/LightFixture.h"

#include "Common/Test1GameplayTags.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Stats/StatsComponent.h"
#include "Stats/StatTypes.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* FixtureFlameMaterialPath = TEXT("/Game/Art/Materials/MI_FX_Burn.MI_FX_Burn");
	constexpr float FlickerIntervalSeconds = 0.06f;
	/** How quickly the brightness follows a new random target (0..1 per step): soft, not strobing. */
	constexpr float FlickerSmoothing = 0.35f;
	constexpr float FixtureBurnCheckSeconds = 0.25f;
}

ALightFixture::ALightFixture()
{
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCanEverAffectNavigation(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Mesh);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(20.f);
	Light->SetAttenuationRadius(900.f);
	Light->SetLightColor(FLinearColor(1.f, 0.62f, 0.32f));
	Light->SetCastShadows(false);
	Light->SetSourceRadius(8.f);
}

void ALightFixture::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Light->SetRelativeLocation(FlameOffset);
}

void ALightFixture::BeginPlay()
{
	Super::BeginPlay();

	if (FlameSize.X > 0.f && FlameSize.Y > 0.f)
	{
		if (UMaterialInterface* FlameMaterial = LoadObject<UMaterialInterface>(nullptr, FixtureFlameMaterialPath))
		{
			Flame = NewObject<UMaterialBillboardComponent>(this);
			Flame->SetupAttachment(Mesh);
			Flame->SetRelativeLocation(FlameOffset);
			Flame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Flame->SetCastShadow(false);
			// Billboard sizes are half sizes.
			Flame->AddElement(FlameMaterial, nullptr, false, FlameSize.X * 0.5f, FlameSize.Y * 0.5f, nullptr);
			Flame->RegisterComponent();
		}
	}

	BaseIntensity = Light->Intensity;
	if (FlickerAmount > 0.f)
	{
		GetWorldTimerManager().SetTimer(FlickerTimerHandle, this, &ALightFixture::Flicker, FlickerIntervalSeconds, true,
			FMath::FRandRange(0.f, FlickerIntervalSeconds));
	}
	if (BurnDamagePerSecond > 0.f)
	{
		GetWorldTimerManager().SetTimer(BurnTimerHandle, this, &ALightFixture::CheckStandingPlayer, FixtureBurnCheckSeconds, true);
	}
}

void ALightFixture::CheckStandingPlayer()
{
	const ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (!Player || Player->GetMovementBaseObject() != Mesh)
	{
		return;
	}
	UStatsComponent* Stats = Player->FindComponentByClass<UStatsComponent>();
	if (!Stats || Stats->IsDead())
	{
		return;
	}
	FDamageInfo Damage;
	Damage.Amount = BurnDamagePerSecond * FixtureBurnCheckSeconds;
	Damage.DamageInstigator = this;
	Damage.SourceTag = Test1Tags::Effect_Fire;
	Stats->ApplyDamage(Damage);
}

void ALightFixture::Flicker()
{
	if (FMath::FRand() < 0.3f)
	{
		FlickerTarget = 1.f + FMath::FRandRange(-FlickerAmount, FlickerAmount);
	}
	FlickerCurrent += (FlickerTarget - FlickerCurrent) * FlickerSmoothing;
	Light->SetIntensity(BaseIntensity * FlickerCurrent);
}
