#include "Combat/Tracer.h"

#include "Common/NetRelayComponent.h"
#include "Common/Test1Settings.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

ATracer::ATracer()
{
	PrimaryActorTick.bCanEverTick = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
}

void ATracer::Fire(UWorld& World, const FVector& Start, const FVector& End)
{
	UNetRelayComponent::ForEachRemoteClient(World, [&](UNetRelayComponent& Relay)
	{
		Relay.ClientShowTracer(Start, End);
	});

	const UTest1Settings& Settings = UTest1Settings::Get();
	UStaticMesh* TracerMesh = Settings.TracerMesh.LoadSynchronous();
	const FVector Path = End - Start;
	if (!TracerMesh || Path.IsNearlyZero())
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATracer* Tracer = World.SpawnActor<ATracer>(ATracer::StaticClass(), Start, Path.Rotation(), SpawnParams);
	if (!Tracer)
	{
		return;
	}
	Tracer->Mesh->SetStaticMesh(TracerMesh);
	Tracer->EndLocation = End;
	Tracer->RemainingDistance = Path.Size();
	Tracer->Speed = Settings.TracerSpeed;
}

void ATracer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Step = Speed * DeltaSeconds;
	RemainingDistance -= Step;
	if (RemainingDistance <= 0.f)
	{
		Destroy();
		return;
	}
	SetActorLocation(EndLocation - GetActorForwardVector() * RemainingDistance);
}
