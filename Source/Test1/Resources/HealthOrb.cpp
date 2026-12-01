#include "Resources/HealthOrb.h"

#include "Test1.h"

#include "Common/FeedbackSubsystem.h"
#include "Common/Test1GameplayTags.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Player/MatchPlayerController.h"
#include "Stats/StatsComponent.h"
#include "TimerManager.h"
#include "UI/MatchHUDWidget.h"

namespace
{
	const TCHAR* OrbMaterialPath = TEXT("/Game/Art/Materials/MI_FX_HealthOrb.MI_FX_HealthOrb");
	constexpr float RestingSize = 34.f;          // cm, the glowing orb on the ground
	constexpr float FlyingScale = 0.35f;         // the tiny ball in flight
	constexpr float RestHeight = 35.f;           // above the ground
	constexpr float BobHeight = 6.f;
	constexpr float BlinkSeconds = 5.f;
	constexpr float CheckIntervalSeconds = 0.1f;
	constexpr int32 TailLength = 10;
	constexpr float Acceleration = 500.f;        // cm/s^2
	constexpr float TurnRate = 3.5f;             // how quickly it steers toward the player (per second)
	constexpr float ArriveDistance = 60.f;
	constexpr float MaxFlightSeconds = 6.f;
	constexpr float ScatterRadius = 80.f;
}

AHealthOrb::AHealthOrb()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AHealthOrb::SpawnOrbs(UWorld& World, const FVector& Location, int32 Count)
{
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2D Offset = Count > 1 ? FVector2D(FMath::RandPointInCircle(ScatterRadius)) : FVector2D::ZeroVector;
		FVector Point = Location + FVector(Offset.X, Offset.Y, 0.f);

		// Rest on the ground below the enemy.
		FHitResult Hit;
		const FCollisionObjectQueryParams GroundQuery(ECC_WorldStatic);
		if (World.LineTraceSingleByObjectType(Hit, Point + FVector(0.f, 0.f, 100.f), Point - FVector(0.f, 0.f, 600.f), GroundQuery))
		{
			Point = Hit.ImpactPoint;
		}
		Point.Z += RestHeight;

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		World.SpawnActor<AHealthOrb>(AHealthOrb::StaticClass(), Point, FRotator::ZeroRotator, SpawnParams);
	}
}

UMaterialBillboardComponent* AHealthOrb::MakeSprite(UMaterialInterface* Material, float Size)
{
	UMaterialBillboardComponent* Sprite = NewObject<UMaterialBillboardComponent>(this);
	Sprite->SetupAttachment(GetRootComponent());
	Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sprite->SetCastShadow(false);
	Sprite->AddElement(Material, nullptr, false, Size * 0.5f, Size * 0.5f, nullptr);   // half sizes
	Sprite->RegisterComponent();
	return Sprite;
}

void AHealthOrb::BeginPlay()
{
	Super::BeginPlay();

	RestLocation = GetActorLocation();
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, OrbMaterialPath);
	if (!Material)
	{
		Destroy();
		return;
	}
	Ball = MakeSprite(Material, RestingSize);
	GetWorldTimerManager().SetTimer(CheckTimerHandle, this, &AHealthOrb::CheckPlayer, CheckIntervalSeconds, true,
		FMath::FRandRange(0.f, CheckIntervalSeconds));
}

void AHealthOrb::CheckPlayer()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const UStatsComponent* Stats = Player ? Player->FindComponentByClass<UStatsComponent>() : nullptr;
	if (!Stats || Stats->IsDead() || Stats->GetCurrentHealth() >= Stats->GetMaxHealth())
	{
		return;   // at full health the orb waits for later
	}
	if (FVector::Dist(Player->GetActorLocation(), GetActorLocation()) <= PickupRadius)
	{
		StartFlight();
	}
}

void AHealthOrb::StartFlight()
{
	bFlying = true;
	GetWorldTimerManager().ClearTimer(CheckTimerHandle);
	Ball->SetVisibility(true);
	Ball->SetRelativeScale3D(FVector(FlyingScale));

	// The tail: the same glow, smaller and smaller toward the end.
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, OrbMaterialPath);
	for (int32 Index = 0; Index < TailLength; ++Index)
	{
		UMaterialBillboardComponent* Piece = MakeSprite(Material, RestingSize);
		Piece->SetUsingAbsoluteLocation(true);
		Piece->SetRelativeScale3D(FVector(FlyingScale * (1.f - (Index + 1.f) / (TailLength + 1.f))));
		Piece->SetWorldLocation(GetActorLocation());
		Tail.Add(Piece);
	}

	// A small hop first, then it curves toward the player.
	Speed = StartSpeed;
	Velocity = (FVector::UpVector + FMath::VRand() * 0.4f).GetSafeNormal() * Speed;
	Age = 0.f;
}

void AHealthOrb::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	if (!bFlying)
	{
		SetActorLocation(RestLocation + FVector(0.f, 0.f, FMath::Sin(Age * 3.f) * BobHeight));
		UpdateBlink();
		if (Age >= LifetimeSeconds)
		{
			Destroy();
		}
		return;
	}

	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		Destroy();
		return;
	}

	const FVector Target = Player->GetActorLocation() + FVector(0.f, 0.f, 20.f);
	const FVector ToTarget = Target - GetActorLocation();
	if (ToTarget.Size() <= ArriveDistance || Age >= MaxFlightSeconds)
	{
		Arrive();
		return;
	}

	Speed = FMath::Min(MaxSpeed, Speed + Acceleration * DeltaSeconds);
	const FVector Desired = ToTarget.GetSafeNormal() * Speed;
	Velocity += (Desired - Velocity) * FMath::Min(1.f, TurnRate * DeltaSeconds);
	Velocity = Velocity.GetSafeNormal() * Speed;
	SetActorLocation(GetActorLocation() + Velocity * DeltaSeconds);

	PathHistory.Insert(GetActorLocation(), 0);
	if (PathHistory.Num() > TailLength * 2)
	{
		PathHistory.SetNum(TailLength * 2);
	}
	for (int32 Index = 0; Index < Tail.Num(); ++Index)
	{
		Tail[Index]->SetWorldLocation(PathHistory[FMath::Min((Index + 1) * 2 - 1, PathHistory.Num() - 1)]);
	}
}

void AHealthOrb::UpdateBlink()
{
	const float Remaining = LifetimeSeconds - Age;
	if (Ball)
	{
		Ball->SetVisibility(Remaining > BlinkSeconds || FMath::Fmod(Remaining, 0.3f) > 0.12f);
	}
}

void AHealthOrb::Arrive()
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	UStatsComponent* Stats = Player ? Player->FindComponentByClass<UStatsComponent>() : nullptr;
	if (Stats)
	{
		const float Multiplier = Stats->ApplyModifiers(Test1Tags::Stat_DropAmount, 1.f, FGameplayTagContainer(Test1Tags::Pickup_Health));
		const float Healed = Stats->Heal(Stats->GetMaxHealth() * HealFraction * Multiplier);
		UE_LOG(LogTest1, Log, TEXT("Health orb: healed %.1f (health %.0f / %.0f)."), Healed, Stats->GetCurrentHealth(), Stats->GetMaxHealth());
		if (const AMatchPlayerController* Controller = Cast<AMatchPlayerController>(Player->GetController()))
		{
			if (Controller->GetHUDWidget() && Healed >= 1.f)
			{
				Controller->GetHUDWidget()->ShowHealPopup(Healed);
			}
		}
		if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
		{
			Feedback->PlaySound(ETest1Sound::Heal);
			Feedback->SpawnEffect(ETest1Effect::HealSparkle, Player->GetActorLocation());
		}
	}
	Destroy();
}
