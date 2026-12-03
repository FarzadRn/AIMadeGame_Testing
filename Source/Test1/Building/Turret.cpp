#include "Building/Turret.h"

#include "Test1.h"
#include "Building/PowerVisuals.h"
#include "Combat/ChainTargeting.h"
#include "Combat/LightningBolt.h"
#include "Combat/Tracer.h"
#include "Common/FeedbackSubsystem.h"
#include "Common/DebugDraw.h"
#include "Common/Test1GameplayTags.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Enemies/EnemyBase.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Stats/StatsComponent.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"

namespace
{
	const TCHAR* TurretArcMaterialPath = TEXT("/Game/Art/Materials/MI_FX_Lightning.MI_FX_Lightning");
	constexpr float TurretUpdateIntervalSeconds = 0.1f;
	constexpr float TurretRetargetIntervalSeconds = 0.25f;
	/** Without a Head part, attacks start this far up the mesh. */
	constexpr float MuzzleHeightFraction = 0.8f;
	/** How long a Test1.DrawAttacks shot line or cone stays visible. */
	constexpr float DebugShotSeconds = 0.15f;
}

ATurret::ATurret()
{
	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	HeadMesh->SetupAttachment(RootComponent);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadMesh->SetCanEverAffectNavigation(false);

	AttackFlash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AttackFlash"));
	AttackFlash->SetupAttachment(HeadMesh);
	AttackFlash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AttackFlash->SetCanEverAffectNavigation(false);
	AttackFlash->SetCastShadow(false);
	AttackFlash->SetHiddenInGame(true);
}

void ATurret::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATurret, HeadYaw);
}

void ATurret::BeginPlay()
{
	Super::BeginPlay();

	// Without a head mesh the turret has no turning part; attacks then start from the base mesh.
	Head = HeadMesh->GetStaticMesh() ? HeadMesh.Get() : nullptr;
	if (!HasAuthority())
	{
		SetHeadYaw(HeadYaw);
		return;   // the server aims and fires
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
	GetWorldTimerManager().ClearTimer(AttackFlashTimerHandle);
	Super::EndPlay(EndPlayReason);
}


FVector ATurret::GetMuzzleLocation() const
{
	if (Head)
	{
		// The flash part sits at the muzzle.
		return AttackFlash->GetStaticMesh() ? AttackFlash->GetComponentLocation() : Head->GetComponentLocation();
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
		HeadYaw = ToTarget.Rotation().Yaw;
		SetHeadYaw(HeadYaw);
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
		ArcLightning(Target, Damage, AttackData);
		MulticastAttackFlash((Target.GetActorLocation() - GetMuzzleLocation()).GetSafeNormal(), 0.f, 0.f);
		if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
		{
			Feedback->PlaySound(ETest1Sound::TurretShot, GetMuzzleLocation(), true);
		}
		ATracer::Fire(*GetWorld(), GetMuzzleLocation(), Target.GetActorLocation());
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

		MulticastAttackFlash(AimDirection.GetSafeNormal(), Range, AttackData.ConeAngleDegrees * 0.5f);
		if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
		{
			Feedback->PlaySound(ETest1Sound::FlameWhoosh, Muzzle, true);
		}

		if (Test1Debug::IsDrawAttacksEnabled())
		{
			const float HalfAngle = FMath::DegreesToRadians(AttackData.ConeAngleDegrees * 0.5f);
			DrawDebugCone(GetWorld(), Muzzle, AimDirection, Range, HalfAngle, HalfAngle, 16, FColor::Orange, false, DebugShotSeconds, 0, 2.f);
		}
	}

	OnAttack(&Target);
}

void ATurret::ArcLightning(AEnemyBase& FirstTarget, float ShotDamage, const FTurretAttackRow& AttackData)
{
	const int32 Jumps = FMath::RoundToInt(GetModifiedStat(Test1Tags::Stat_ChainJumps, 0.f));
	if (Jumps <= 0)
	{
		return;
	}
	TArray<AActor*> Hit = { &FirstTarget };
	TArray<FVector> BoltPoints = { FirstTarget.GetActorLocation() };
	const auto CanHit = [](AActor* Candidate)
	{
		const AEnemyBase* Enemy = Cast<AEnemyBase>(Candidate);
		return Enemy && !Enemy->IsDead();
	};
	for (int32 Jump = 0; Jump < Jumps; ++Jump)
	{
		AEnemyBase* Next = Cast<AEnemyBase>(Test1Chain::FindNextTarget(*GetWorld(), BoltPoints.Last(), AttackData.ArcRangeCm, Hit, this, CanHit));
		if (!Next)
		{
			break;
		}
		DamageEnemy(*Next, ShotDamage * AttackData.ArcDamageFraction, AttackData);
		Hit.Add(Next);
		BoltPoints.Add(Next->GetActorLocation());
	}
	UE_LOG(LogTest1, Verbose, TEXT("%s arc: %d extra enemies hit."), *GetName(), BoltPoints.Num() - 1);
	if (BoltPoints.Num() > 1)
	{
		ALightningBolt::Spawn(*GetWorld(), BoltPoints, LoadObject<UMaterialInterface>(nullptr, TurretArcMaterialPath), Test1Power::PowerColor);
	}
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

void ATurret::SetHeadYaw(float Yaw)
{
	if (Head)
	{
		Head->SetWorldRotation(FRotator(0.f, Yaw, 0.f));
	}
}

void ATurret::MulticastAttackFlash_Implementation(FVector_NetQuantizeNormal Direction, float ConeLength, float ConeHalfAngleDegrees)
{
	if (!AttackFlash->GetStaticMesh())
	{
		return;
	}

	AttackFlash->SetWorldRotation(Direction.Rotation());
	if (ConeLength > 0.f)
	{
		// The mesh is 100 cm long with a 50 cm end radius.
		const float EndRadius = ConeLength * FMath::Tan(FMath::DegreesToRadians(ConeHalfAngleDegrees));
		AttackFlash->SetWorldScale3D(FVector(ConeLength / 100.f, EndRadius / 50.f, EndRadius / 50.f));
	}
	AttackFlash->SetHiddenInGame(false);
	GetWorldTimerManager().SetTimer(AttackFlashTimerHandle, this, &ATurret::HideAttackFlash, AttackFlashSeconds, false);
}

void ATurret::HideAttackFlash()
{
	AttackFlash->SetHiddenInGame(true);
}
