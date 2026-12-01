#include "Combat/Rocket.h"

#include "Test1.h"

#include "Common/CombatMath.h"
#include "Common/FeedbackSubsystem.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Resources/ResourceNode.h"
#include "Stats/StatsComponent.h"
#include "Stats/StatTypes.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* RocketMeshPath = TEXT("/Game/Art/Meshes/SM_Rocket.SM_Rocket");
	const TCHAR* SmokeMaterialPath = TEXT("/Game/Art/Materials/MI_FX_Smoke.MI_FX_Smoke");
	const TCHAR* FlameMaterialPath = TEXT("/Game/Art/Materials/MI_FX_Burn.MI_FX_Burn");
	constexpr int32 SmokeLength = 10;
	constexpr float SmokeSize = 45.f;
	constexpr float FlashSeconds = 0.2f;
	constexpr float FlashCandelas = 600.f;
}

ARocket::ARocket()
{
	PrimaryActorTick.bCanEverTick = true;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(12.f);
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Collision->SetCanEverAffectNavigation(false);
	SetRootComponent(Collision);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Collision);
	Light->SetRelativeLocation(FVector(-40.f, 0.f, 0.f));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(30.f);
	Light->SetAttenuationRadius(600.f);
	Light->SetLightColor(FLinearColor(1.f, 0.55f, 0.2f));
	Light->SetCastShadows(false);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
}

ARocket* ARocket::Fire(UWorld& World, AActor& InShooter, const FVector& Start, const FVector& Direction, const FRocketSettings& InSettings)
{
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.Owner = &InShooter;
	ARocket* Rocket = World.SpawnActor<ARocket>(ARocket::StaticClass(), Start, Direction.Rotation(), SpawnParams);
	if (!Rocket)
	{
		return nullptr;
	}
	Rocket->Shooter = &InShooter;
	Rocket->Settings = InSettings;
	Rocket->Collision->IgnoreActorWhenMoving(&InShooter, true);
	Rocket->Collision->OnComponentHit.AddDynamic(Rocket, &ARocket::HandleHit);
	Rocket->Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, RocketMeshPath));
	Rocket->Movement->Velocity = Direction.GetSafeNormal() * InSettings.Speed;

	// Exhaust flame at the back and a smoky tail along the flight path.
	if (UMaterialInterface* FlameMaterial = LoadObject<UMaterialInterface>(nullptr, FlameMaterialPath))
	{
		Rocket->ExhaustFlame = NewObject<UMaterialBillboardComponent>(Rocket);
		Rocket->ExhaustFlame->SetupAttachment(Rocket->Collision);
		Rocket->ExhaustFlame->SetRelativeLocation(FVector(-45.f, 0.f, 0.f));
		Rocket->ExhaustFlame->AddElement(FlameMaterial, nullptr, false, 14.f, 18.f, nullptr);
		Rocket->ExhaustFlame->RegisterComponent();
	}
	if (UMaterialInterface* SmokeMaterial = LoadObject<UMaterialInterface>(nullptr, SmokeMaterialPath))
	{
		for (int32 Index = 0; Index < SmokeLength; ++Index)
		{
			UMaterialBillboardComponent* Puff = NewObject<UMaterialBillboardComponent>(Rocket);
			Puff->SetupAttachment(Rocket->Collision);
			Puff->SetUsingAbsoluteLocation(true);
			const float Size = SmokeSize * (0.5f + 0.5f * Index / SmokeLength);   // puffs widen as they trail off
			Puff->AddElement(SmokeMaterial, nullptr, false, Size * 0.5f, Size * 0.5f, nullptr);
			Puff->SetWorldLocation(Start);
			Puff->RegisterComponent();
			Rocket->Smoke.Add(Puff);
		}
	}

	World.GetTimerManager().SetTimer(Rocket->RangeTimerHandle, Rocket, &ARocket::Explode,
		FMath::Max(0.05f, InSettings.Range / FMath::Max(InSettings.Speed, 1.f)), false);
	return Rocket;
}

void ARocket::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bExploded)
	{
		ExplodedAge += DeltaSeconds;
		Light->SetIntensity(FlashCandelas * FMath::Max(0.f, 1.f - ExplodedAge / FlashSeconds));
		return;
	}

	PathHistory.Insert(GetActorLocation() - GetActorForwardVector() * 50.f, 0);
	if (PathHistory.Num() > SmokeLength * 2)
	{
		PathHistory.SetNum(SmokeLength * 2);
	}
	for (int32 Index = 0; Index < Smoke.Num(); ++Index)
	{
		Smoke[Index]->SetWorldLocation(PathHistory[FMath::Min(Index * 2, PathHistory.Num() - 1)]);
	}
}

void ARocket::HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	Explode();
}

void ARocket::Explode()
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;
	GetWorldTimerManager().ClearTimer(RangeTimerHandle);

	const FVector Center = GetActorLocation();
	const int32 TargetsHit = DamageInRadius(Center);
	UE_LOG(LogTest1, Log, TEXT("Rocket exploded: %d target(s) hit."), TargetsHit);

	if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
	{
		Feedback->PlaySound(ETest1Sound::Explosion, Center, true);
		Feedback->SpawnEffect(ETest1Effect::Explosion, Center);
		Feedback->SpawnEffect(ETest1Effect::DeathPuff, Center);
	}

	// Leave a short bright flash, hide the rocket.
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetVisibility(false);
	if (ExhaustFlame)
	{
		ExhaustFlame->SetVisibility(false);
	}
	for (UMaterialBillboardComponent* Puff : Smoke)
	{
		Puff->SetVisibility(false);
	}
	Light->SetRelativeLocation(FVector::ZeroVector);
	Light->SetAttenuationRadius(FMath::Max(800.f, Settings.Radius * 3.f));
	Light->SetIntensity(FlashCandelas);
	SetLifeSpan(FlashSeconds);
}

int32 ARocket::DamageInRadius(const FVector& Center)
{
	UWorld* World = GetWorld();
	AActor* ShooterActor = Shooter.Get();
	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Settings.Radius),
		FCollisionQueryParams(SCENE_QUERY_STAT(RocketBlast), false, this));

	TSet<UStatsComponent*> Damaged;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		UStatsComponent* Stats = Target ? Target->FindComponentByClass<UStatsComponent>() : nullptr;
		// Only what the player may damage: never resource nodes (only the pickaxe harvests).
		if (!Stats || Damaged.Contains(Stats) || Target->IsA<AResourceNode>() || !Stats->CanBeDamagedBy(ECombatTeam::Player))
		{
			continue;
		}

		// Walls shield targets behind them.
		const FVector TargetCenter = Target->GetActorLocation();
		FHitResult Block;
		FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(RocketBlastSight), false, this);
		TraceParams.AddIgnoredActor(Target);
		if (World->LineTraceSingleByObjectType(Block, Center + FVector(0.f, 0.f, 30.f), TargetCenter, FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams))
		{
			continue;
		}

		Damaged.Add(Stats);
		const float Distance = FVector::Dist(Center, TargetCenter);
		const float Falloff = FMath::Lerp(1.f, Settings.EdgeDamageFraction, FMath::Clamp(Distance / FMath::Max(Settings.Radius, 1.f), 0.f, 1.f));

		FDamageInfo DamageInfo;
		DamageInfo.DamageInstigator = ShooterActor;
		DamageInfo.SourceTag = Settings.SourceTag;
		DamageInfo.Amount = CombatMath::RollOutgoingDamage(Settings.Damage * Falloff, Settings.CritChance, Settings.CritMultiplier, DamageInfo.bIsCrit);
		Stats->ApplyDamage(DamageInfo);
		Stats->ApplyDamageEffectRows(Settings.HitEffects, ShooterActor);
	}
	return Damaged.Num();
}
