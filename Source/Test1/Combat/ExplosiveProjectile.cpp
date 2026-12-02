#include "Combat/ExplosiveProjectile.h"

#include "Test1.h"

#include "Common/CombatMath.h"
#include "Common/FeedbackSubsystem.h"
#include "Common/NetRelayComponent.h"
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
	constexpr int32 TrailLength = 10;
	constexpr float TrailHiddenNearShooterCm = 200.f;
	constexpr float ExplosionFlashSeconds = 0.2f;
	constexpr float ExplosionFlashCandelas = 600.f;   // at LightBrightness 1
	constexpr float ProjectileFlightCandelas = 30.f;
	constexpr float CoreGlowFlightCandelas = 60.f;   // glowing-core projectiles (Fireball) light up more
}

AExplosiveProjectile::AExplosiveProjectile()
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
	Light->SetIntensity(ProjectileFlightCandelas);
	Light->SetAttenuationRadius(600.f);
	Light->SetLightColor(FLinearColor(1.f, 0.55f, 0.2f));
	Light->SetCastShadows(false);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
}

AExplosiveProjectile* AExplosiveProjectile::Fire(UWorld& World, AActor& InShooter, const FVector& Start, const FVector& Direction,
	const FExplosiveProjectileSettings& InSettings)
{
	UNetRelayComponent::ForEachRemoteClient(World, [&](UNetRelayComponent& Relay)
	{
		Relay.ClientShowProjectile(&InShooter, Start, Direction.GetSafeNormal(), InSettings.Speed, InSettings.Range, InSettings.Look);
	});
	return Spawn(World, &InShooter, Start, Direction, InSettings);
}

void AExplosiveProjectile::ShowLook(UWorld& World, AActor* InShooter, const FVector& Start, const FVector& Direction, float Speed, float Range,
	const FExplosiveProjectileLook& Look)
{
	FExplosiveProjectileSettings LookSettings;
	LookSettings.Speed = Speed;
	LookSettings.Range = Range;
	LookSettings.Look = Look;
	if (AExplosiveProjectile* Projectile = Spawn(World, InShooter, Start, Direction, LookSettings))
	{
		Projectile->bLookOnly = true;
	}
}

AExplosiveProjectile* AExplosiveProjectile::Spawn(UWorld& World, AActor* InShooter, const FVector& Start, const FVector& Direction,
	const FExplosiveProjectileSettings& InSettings)
{
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.Owner = InShooter;
	AExplosiveProjectile* Projectile = World.SpawnActor<AExplosiveProjectile>(AExplosiveProjectile::StaticClass(), Start, Direction.Rotation(), SpawnParams);
	if (!Projectile)
	{
		return nullptr;
	}
	const FExplosiveProjectileLook& Look = InSettings.Look;
	Projectile->Shooter = InShooter;
	Projectile->Settings = InSettings;
	if (InShooter)
	{
		Projectile->Collision->IgnoreActorWhenMoving(InShooter, true);
	}
	Projectile->Collision->OnComponentHit.AddDynamic(Projectile, &AExplosiveProjectile::HandleHit);
	Projectile->Mesh->SetStaticMesh(Look.Mesh.LoadSynchronous());
	Projectile->Movement->Velocity = Direction.GetSafeNormal() * InSettings.Speed;
	Projectile->Light->SetLightColor(Look.LightColor);
	Projectile->Light->SetIntensity(ProjectileFlightCandelas * Look.LightBrightness);

	if (UMaterialInterface* CoreMaterial = Look.CoreGlow.LoadSynchronous())
	{
		Projectile->BodySprites.Add(Projectile->AddSprite(CoreMaterial, Look.CoreGlowSize, FVector::ZeroVector));
		Projectile->Light->SetRelativeLocation(FVector::ZeroVector);
		Projectile->Light->SetIntensity(CoreGlowFlightCandelas * Look.LightBrightness);
	}
	if (UMaterialInterface* ExhaustMaterial = Look.Exhaust.LoadSynchronous())
	{
		UMaterialBillboardComponent* Exhaust = Projectile->AddSprite(ExhaustMaterial, 0.f, FVector(-45.f, 0.f, 0.f));
		Exhaust->AddElement(ExhaustMaterial, nullptr, false, 14.f, 18.f, nullptr);   // half sizes
		Projectile->BodySprites.Add(Exhaust);
	}
	if (UMaterialInterface* TrailMaterial = Look.Trail.LoadSynchronous())
	{
		for (int32 Index = 0; Index < TrailLength; ++Index)
		{
			const float Size = Look.TrailSize * (0.5f + 0.5f * Index / TrailLength);   // widens as it trails off
			UMaterialBillboardComponent* Piece = Projectile->AddSprite(TrailMaterial, Size, FVector::ZeroVector);
			Piece->SetUsingAbsoluteLocation(true);
			Piece->SetWorldLocation(Start);
			Projectile->TrailSprites.Add(Piece);
		}
	}

	World.GetTimerManager().SetTimer(Projectile->RangeTimerHandle, Projectile, &AExplosiveProjectile::Explode,
		FMath::Max(0.05f, InSettings.Range / FMath::Max(InSettings.Speed, 1.f)), false);
	return Projectile;
}

UMaterialBillboardComponent* AExplosiveProjectile::AddSprite(UMaterialInterface* Material, float Size, const FVector& RelativeLocation)
{
	UMaterialBillboardComponent* Sprite = NewObject<UMaterialBillboardComponent>(this);
	Sprite->SetupAttachment(Collision);
	Sprite->SetRelativeLocation(RelativeLocation);
	Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sprite->SetCastShadow(false);
	if (Size > 0.f)
	{
		Sprite->AddElement(Material, nullptr, false, Size * 0.5f, Size * 0.5f, nullptr);   // half sizes
	}
	Sprite->RegisterComponent();
	return Sprite;
}

void AExplosiveProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bExploded)
	{
		ExplodedAge += DeltaSeconds;
		Light->SetIntensity(ExplosionFlashCandelas * Settings.Look.LightBrightness * FMath::Max(0.f, 1.f - ExplodedAge / ExplosionFlashSeconds));
		return;
	}

	PathHistory.Insert(GetActorLocation() - GetActorForwardVector() * 50.f, 0);
	if (PathHistory.Num() > TrailLength * 2)
	{
		PathHistory.SetNum(TrailLength * 2);
	}
	// Pieces show only along the path flown so far, and not right in front of the shooter's eyes.
	const FVector ShooterLocation = Shooter.IsValid() ? Shooter->GetActorLocation() : FVector(TNumericLimits<float>::Max());
	for (int32 Index = 0; Index < TrailSprites.Num(); ++Index)
	{
		const int32 PathIndex = Index * 2;
		const bool bReached = PathIndex < PathHistory.Num();
		const FVector Location = PathHistory[FMath::Min(PathIndex, PathHistory.Num() - 1)];
		TrailSprites[Index]->SetWorldLocation(Location);
		TrailSprites[Index]->SetVisibility(bReached && FVector::DistSquared(Location, ShooterLocation) > FMath::Square(TrailHiddenNearShooterCm));
	}
}

void AExplosiveProjectile::HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	Explode();
}

void AExplosiveProjectile::Explode()
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;
	GetWorldTimerManager().ClearTimer(RangeTimerHandle);

	const FVector Center = GetActorLocation();
	if (bLookOnly)
	{
		HideAfterExplosion();
		return;
	}
	const int32 TargetsHit = DamageInRadius(Center);
	UE_LOG(LogTest1, Log, TEXT("%s exploded %.0f m from the shooter: %d target(s) hit."), *Settings.SourceTag.ToString(),
		Shooter.IsValid() ? FVector::Dist(Center, Shooter->GetActorLocation()) / 100.f : -1.f, TargetsHit);

	if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
	{
		Feedback->PlaySoundByName(Settings.Look.ImpactSound, Center, true, Settings.Look.ImpactVolume);
		Feedback->SpawnEffect(Settings.Look.ImpactEffect, Center);
		if (Settings.Look.bImpactDust)
		{
			Feedback->SpawnEffect(ETest1Effect::DeathPuff, Center);
		}
	}

	HideAfterExplosion();
}

void AExplosiveProjectile::HideAfterExplosion()
{
	// Leave a short bright flash, hide the projectile.
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetVisibility(false);
	for (UMaterialBillboardComponent* Sprite : BodySprites)
	{
		Sprite->SetVisibility(false);
	}
	for (UMaterialBillboardComponent* Sprite : TrailSprites)
	{
		Sprite->SetVisibility(false);
	}
	Light->SetRelativeLocation(FVector::ZeroVector);
	Light->SetAttenuationRadius(FMath::Max(800.f, Settings.Radius * 3.f));
	Light->SetIntensity(ExplosionFlashCandelas * Settings.Look.LightBrightness);
	SetLifeSpan(ExplosionFlashSeconds);
}

int32 AExplosiveProjectile::DamageInRadius(const FVector& Center)
{
	UWorld* World = GetWorld();
	AActor* ShooterActor = Shooter.Get();
	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Settings.Radius),
		FCollisionQueryParams(SCENE_QUERY_STAT(ExplosiveBlast), false, this));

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
		FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(ExplosiveBlastSight), false, this);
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
