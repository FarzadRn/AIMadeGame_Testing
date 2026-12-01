#include "Building/Turret.h"

#include "Test1.h"
#include "Common/DebugDraw.h"
#include "Common/Test1GameplayTags.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Enemies/EnemyBase.h"
#include "Kismet/GameplayStatics.h"
#include "Stats/StatsComponent.h"
#include "TimerManager.h"

namespace
{
	constexpr float TurretUpdateIntervalSeconds = 0.1f;
	constexpr float TurretRetargetIntervalSeconds = 0.25f;
	/** Without a Head part, attacks start this far up the mesh. */
	constexpr float MuzzleHeightFraction = 0.8f;
	const FName HeadComponentName(TEXT("Head"));
	/** How long a Test1.DrawAttacks shot line or cone stays visible. */
	constexpr float DebugShotSeconds = 0.15f;
}

void ATurret::BeginPlay()
{
	Super::BeginPlay();

	TInlineComponentArray<USceneComponent*> SceneComponents(this);
	for (USceneComponent* Component : SceneComponents)
	{
		if (Component->GetFName() == HeadComponentName)
		{
			Head = Component;
			break;
		}
	}

	if (AttackRow.IsNull())
	{
		UE_LOG(LogTest1, Warning, TEXT("%s: no AttackRow set (DT_TurretAttacks)."), *GetName());
		return;
	}
	GetWorldTimerManager().SetTimer(UpdateTimerHandle, this, &ATurret::UpdateTurret, TurretUpdateIntervalSeconds, true,
		FMath::FRandRange(0.f, TurretUpdateIntervalSeconds));
}

void ATurret::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(UpdateTimerHandle);
	Super::EndPlay(EndPlayReason);
}

float ATurret::GetModifiedStat(const FGameplayTag& StatTag, float BaseValue) const
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const UStatsComponent* PlayerStats = Player ? Player->FindComponentByClass<UStatsComponent>() : nullptr;
	const FGameplayTag BuildingTag = GetBuildingTag();
	if (!PlayerStats || !BuildingTag.IsValid())
	{
		return BaseValue;
	}
	return PlayerStats->ApplyModifiers(StatTag, BaseValue, FGameplayTagContainer(BuildingTag));
}

FVector ATurret::GetMuzzleLocation() const
{
	if (Head)
	{
		return Head->GetComponentLocation();
	}
	const FVector FloorCenter = GetActorLocation() - GetActorRotation().RotateVector(GetPivotOffset());
	return FloorCenter + FVector(0.f, 0.f, GetMeshHeight() * MuzzleHeightFraction);
}

void ATurret::UpdateTurret()
{
	const FTurretAttackRow* Attack = AttackRow.GetRow<FTurretAttackRow>(TEXT("ATurret"));
	if (!Attack)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const float Range = GetModifiedStat(Test1Tags::Stat_AttackRange, Attack->RangeCm);

	// Keep the target between retargets unless it died or went out of sight.
	AEnemyBase* Target = CurrentTarget.Get();
	const bool bTargetLost = !Target || Target->IsDead()
		|| FVector::DistSquared(Target->GetActorLocation(), GetActorLocation()) > FMath::Square(Range)
		|| !HasLineOfSight(*Target);
	if (bTargetLost || Now >= NextRetargetTime)
	{
		Target = FindNearestVisibleEnemy(Range);
		CurrentTarget = Target;
		NextRetargetTime = Now + TurretRetargetIntervalSeconds;
	}
	if (!Target)
	{
		return;
	}

	if (Head)
	{
		const FVector ToTarget = Target->GetActorLocation() - Head->GetComponentLocation();
		Head->SetWorldRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
	}

	if (Now >= NextAttackTime)
	{
		const float AttacksPerSecond = FMath::Max(GetModifiedStat(Test1Tags::Stat_AttackSpeed, Attack->AttacksPerSecond), 0.1f);
		NextAttackTime = Now + 1.0 / AttacksPerSecond;
		this->Attack(*Attack, *Target);
	}
}

AEnemyBase* ATurret::FindNearestVisibleEnemy(float Range) const
{
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Range),
		FCollisionQueryParams(SCENE_QUERY_STAT(TurretTargets), false, this));

	// Nearest first, so the line-of-sight trace runs only until one is visible.
	TArray<AEnemyBase*, TInlineAllocator<32>> Candidates;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AEnemyBase* Enemy = Cast<AEnemyBase>(Overlap.GetActor());
		if (Enemy && !Enemy->IsDead())
		{
			Candidates.AddUnique(Enemy);
		}
	}
	const FVector Location = GetActorLocation();
	Candidates.Sort([&Location](const AEnemyBase& A, const AEnemyBase& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Location) < FVector::DistSquared(B.GetActorLocation(), Location);
	});

	for (AEnemyBase* Enemy : Candidates)
	{
		if (HasLineOfSight(*Enemy))
		{
			return Enemy;
		}
	}
	return nullptr;
}

bool ATurret::HasLineOfSight(const AActor& Target) const
{
	FHitResult Hit;
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(TurretSight), false, this);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, GetMuzzleLocation(), Target.GetActorLocation(), ECC_Visibility, QueryParams))
	{
		return true;
	}
	// Another enemy in the way still counts as seeing the target's direction.
	const AActor* HitActor = Hit.GetActor();
	return HitActor && (HitActor == &Target || HitActor->IsA<AEnemyBase>());
}

void ATurret::Attack(const FTurretAttackRow& AttackData, AEnemyBase& Target)
{
	const float Damage = GetModifiedStat(Test1Tags::Stat_Damage, AttackData.Damage);

	if (AttackData.AttackKind == ETurretAttackKind::Hitscan)
	{
		DamageEnemy(Target, Damage, AttackData);
		if (Test1Debug::IsDrawAttacksEnabled())
		{
			DrawDebugLine(GetWorld(), GetMuzzleLocation(), Target.GetActorLocation(), FColor::Yellow, false, DebugShotSeconds, 0, 3.f);
		}
	}
	else
	{
		const FVector Muzzle = GetMuzzleLocation();
		const FVector AimDirection = (Target.GetActorLocation() - Muzzle).GetSafeNormal();
		const float MinDot = FMath::Cos(FMath::DegreesToRadians(AttackData.ConeAngleDegrees * 0.5f));
		const float Range = GetModifiedStat(Test1Tags::Stat_AttackRange, AttackData.RangeCm);

		TArray<FOverlapResult> Overlaps;
		GetWorld()->OverlapMultiByObjectType(Overlaps, Muzzle, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
			FCollisionShape::MakeSphere(Range), FCollisionQueryParams(SCENE_QUERY_STAT(TurretCone), false, this));

		TSet<AEnemyBase*> HitEnemies;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AEnemyBase* Enemy = Cast<AEnemyBase>(Overlap.GetActor());
			if (!Enemy || Enemy->IsDead() || HitEnemies.Contains(Enemy))
			{
				continue;
			}
			const FVector ToEnemy = (Enemy->GetActorLocation() - Muzzle).GetSafeNormal();
			if (FVector::DotProduct(AimDirection, ToEnemy) >= MinDot && HasLineOfSight(*Enemy))
			{
				HitEnemies.Add(Enemy);
				DamageEnemy(*Enemy, Damage, AttackData);
			}
		}

		if (Test1Debug::IsDrawAttacksEnabled())
		{
			const float HalfAngle = FMath::DegreesToRadians(AttackData.ConeAngleDegrees * 0.5f);
			DrawDebugCone(GetWorld(), Muzzle, AimDirection, Range, HalfAngle, HalfAngle, 16, FColor::Orange, false, DebugShotSeconds, 0, 2.f);
		}
	}

	OnAttack(&Target);
}

void ATurret::DamageEnemy(AEnemyBase& Enemy, float Damage, const FTurretAttackRow& AttackData)
{
	UStatsComponent* EnemyStats = Enemy.GetStatsComponent();
	if (!EnemyStats || !EnemyStats->CanBeDamagedBy(ECombatTeam::Player))
	{
		return;
	}

	FDamageInfo DamageInfo;
	DamageInfo.Amount = Damage;
	DamageInfo.DamageInstigator = this;
	DamageInfo.SourceTag = GetBuildingTag();
	EnemyStats->ApplyDamage(DamageInfo);
	EnemyStats->ApplyDamageEffectRows(AttackData.OnHitEffects, this);
}
