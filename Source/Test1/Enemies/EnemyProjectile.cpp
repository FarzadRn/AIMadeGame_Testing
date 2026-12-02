#include "Enemies/EnemyProjectile.h"

#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Stats/StatsComponent.h"

AEnemyProjectile::AEnemyProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(10.f);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	CollisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	CollisionSphere->SetGenerateOverlapEvents(true);
	CollisionSphere->SetCanEverAffectNavigation(false);
	SetRootComponent(CollisionSphere);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->InitialSpeed = 2000.f;
	ProjectileMovement->MaxSpeed = 2000.f;
	ProjectileMovement->ProjectileGravityScale = 0.f;
	ProjectileMovement->bRotationFollowsVelocity = true;

	// Co-op: clients get their own copy that flies the same way; only the server's deals damage.
	bReplicates = true;
	SetReplicatingMovement(true);
}

void AEnemyProjectile::BeginPlay()
{
	Super::BeginPlay();

	SetLifeSpan(LifeSeconds);
	if (!HasAuthority())
	{
		return;
	}
	if (AActor* Shooter = GetOwner())
	{
		CollisionSphere->IgnoreActorWhenMoving(Shooter, true);
	}
	CollisionSphere->OnComponentHit.AddDynamic(this, &AEnemyProjectile::HandleHit);
	CollisionSphere->OnComponentBeginOverlap.AddDynamic(this, &AEnemyProjectile::HandleOverlap);
}

void AEnemyProjectile::Launch(const FDamageInfo& InDamageInfo, ECombatTeam InShooterTeam, const TArray<FDataTableRowHandle>& InOnHitEffects)
{
	DamageInfo = InDamageInfo;
	ShooterTeam = InShooterTeam;
	OnHitEffects = InOnHitEffects;
}

void AEnemyProjectile::HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	TryDamage(OtherActor);
	Destroy();
}

void AEnemyProjectile::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (TryDamage(OtherActor))
	{
		Destroy();
	}
}

bool AEnemyProjectile::TryDamage(AActor* Target)
{
	if (!Target || IsActorBeingDestroyed())
	{
		return false;
	}

	UStatsComponent* TargetStats = Target->FindComponentByClass<UStatsComponent>();
	if (!TargetStats || !TargetStats->CanBeDamagedBy(ShooterTeam))
	{
		return false;
	}

	TargetStats->ApplyDamage(DamageInfo);
	TargetStats->ApplyDamageEffectRows(OnHitEffects, DamageInfo.DamageInstigator);
	return true;
}
