// Projeto AIZUP

#include "Cannon.h"
#include "CannonBall.h"
#include "ImpactWarning.h"
#include "Arena.h"
#include "EngineUtils.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

// As formas básicas do Unreal (cilindro e esfera) medem 100 cm e têm o pivô no centro.
static constexpr float BasicShapeSize = 100.0f;

ACannon::ACannon()
{
	// O Tick aqui só serve para GIRAR o cano suavemente até a mira.
	// A lógica dos tiros usa Timers.
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// --- Torre ---
	Tower = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Tower"));
	Tower->SetupAttachment(Root);
	if (CylinderMesh.Succeeded())
	{
		Tower->SetStaticMesh(CylinderMesh.Object);
	}
	// A torre é sólida: robô e bolas batem nela.
	Tower->SetCollisionProfileName(TEXT("BlockAll"));

	// --- Ponto de giro (a "cabeça" que mira) ---
	Turret = CreateDefaultSubobject<USceneComponent>(TEXT("Turret"));
	Turret->SetupAttachment(Root);

	// --- Corpo e cano: SEM colisão, para a bola que nasce na boca do cano não bater no próprio canhão ---
	TurretBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretBody"));
	TurretBody->SetupAttachment(Turret);
	if (SphereMesh.Succeeded())
	{
		TurretBody->SetStaticMesh(SphereMesh.Object);
	}
	TurretBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Barrel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Barrel"));
	Barrel->SetupAttachment(Turret);
	if (CylinderMesh.Succeeded())
	{
		Barrel->SetStaticMesh(CylinderMesh.Object);
	}
	Barrel->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
	Muzzle->SetupAttachment(Turret);

	if (BasicMaterial.Succeeded())
	{
		Tower->SetMaterial(0, BasicMaterial.Object);
		TurretBody->SetMaterial(0, BasicMaterial.Object);
		Barrel->SetMaterial(0, BasicMaterial.Object);
	}

	// Valores padrão das classes (o "molde" de cada coisa que o canhão cria).
	BallClass = ACannonBall::StaticClass();
	WarningClass = AImpactWarning::StaticClass();

	BuildCannon();
}

void ACannon::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	BuildCannon();
	ApplyColors();
}

void ACannon::BuildCannon()
{
	if (Tower == nullptr || Turret == nullptr || Barrel == nullptr || TurretBody == nullptr || Muzzle == nullptr)
	{
		return;
	}

	// TORRE: cilindro em pé, com a base no chão (pivô no centro -> sobe meia altura).
	// Se a altura for 0, escondemos a torre (canhão direto no chão).
	const bool bHasTower = TowerHeight > 1.0f;
	Tower->SetVisibility(bHasTower);
	Tower->SetCollisionEnabled(bHasTower ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	const float TowerDiameter = TowerRadius * 2.0f;
	Tower->SetRelativeScale3D(FVector(TowerDiameter / BasicShapeSize, TowerDiameter / BasicShapeSize, FMath::Max(TowerHeight, 1.0f) / BasicShapeSize));
	Tower->SetRelativeLocation(FVector(0.0f, 0.0f, TowerHeight * 0.5f));

	// PONTO DE GIRO: em cima da torre, um pouco "afundado" no corpo redondo.
	Turret->SetRelativeLocation(FVector(0.0f, 0.0f, TowerHeight + BodyRadius * 0.6f));

	// CORPO: esfera no centro do ponto de giro.
	TurretBody->SetRelativeScale3D(FVector(BodyRadius * 2.0f / BasicShapeSize));

	// CANO: o cilindro nasce "em pé" (comprido no eixo Z). Girando Pitch -90 ele deita
	// e fica comprido no eixo X (a "frente" do canhão). Então empurramos meio cano para a frente.
	const float BarrelDiameter = BarrelRadius * 2.0f;
	Barrel->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
	Barrel->SetRelativeScale3D(FVector(BarrelDiameter / BasicShapeSize, BarrelDiameter / BasicShapeSize, BarrelLength / BasicShapeSize));
	Barrel->SetRelativeLocation(FVector(BarrelLength * 0.5f, 0.0f, 0.0f));

	// BOCA: na ponta do cano.
	Muzzle->SetRelativeLocation(FVector(BarrelLength, 0.0f, 0.0f));

	// Mira inicial: um pouco para cima, para frente (só para ficar bonito no editor).
	Turret->SetRelativeRotation(FRotator(25.0f, 0.0f, 0.0f));
}

void ACannon::ApplyColors()
{
	// CORES (Dynamic Material Instance, igual à lava da arena). Só no canhão "de verdade", não no molde.
	// Chamada no OnConstruction (editor) e no BeginPlay, e NÃO no construtor: criar materiais
	// novos dentro do construtor pode dar problema, então deixamos para depois.
	if (IsTemplate())
	{
		return;
	}

	if (TowerMaterial == nullptr)
	{
		TowerMaterial = Tower->CreateDynamicMaterialInstance(0);
	}
	if (CannonMaterial == nullptr)
	{
		CannonMaterial = Barrel->CreateDynamicMaterialInstance(0);
		// O corpo usa O MESMO material do cano (as duas peças ficam da mesma cor).
		TurretBody->SetMaterial(0, CannonMaterial);
	}
	if (TowerMaterial != nullptr)
	{
		TowerMaterial->SetVectorParameterValue(TEXT("Color"), TowerColor);
	}
	if (CannonMaterial != nullptr)
	{
		CannonMaterial->SetVectorParameterValue(TEXT("Color"), CannonColor);
	}
}

void ACannon::BeginPlay()
{
	Super::BeginPlay();

	ApplyColors();
	DesiredAimRotation = Turret->GetComponentRotation();

	// Acha a arena sozinho, igual ao spawner antigo ("Get All Actors Of Class" pegando o primeiro).
	if (TargetArena == nullptr && bFindArenaAutomatically)
	{
		for (TActorIterator<AArena> It(GetWorld()); It; ++It)
		{
			TargetArena = *It;
			break;
		}
	}

	if (TargetArena == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("Canhão %s: nenhuma Arena no mapa, vou atirar ao meu redor"), *GetName());
	}

	// Primeiro tiro: espera fixa + um sorteio (cada canhão começa num momento diferente).
	ScheduleNextShot(FirstShotDelay + FMath::FRandRange(0.0f, FirstShotRandomExtra));
}

void ACannon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Gira o cano aos poucos até a mira desejada.
	// "RInterp To" do Blueprint: igual ao FInterpTo da arena, mas para rotações.
	const FRotator Current = Turret->GetComponentRotation();
	Turret->SetWorldRotation(FMath::RInterpTo(Current, DesiredAimRotation, DeltaSeconds, AimSpeed));
}

void ACannon::ScheduleNextShot(float Delay)
{
	// "Set Timer by Event" SEM Looping: chama PrepareShot uma vez, daqui a Delay segundos.
	// Como o intervalo é sorteado a cada tiro, agendamos um timer novo toda vez.
	GetWorldTimerManager().SetTimer(ShotTimerHandle, this, &ACannon::PrepareShot, FMath::Max(0.05f, Delay), false);
}

// =====================================================================
//  PASSO 1: PREPARAR O TIRO (alvo + mira + círculo vermelho)
// =====================================================================

void ACannon::PrepareShot()
{
	// Arena afundou = game over: o canhão para de vez.
	if (TargetArena != nullptr && TargetArena->IsArenaSunk())
	{
		return;
	}

	// Canhão desligado: confere de novo daqui a 1 segundo.
	if (!bCanFire || BallClass == nullptr)
	{
		ScheduleNextShot(1.0f);
		return;
	}

	// 1) SORTEIOS: massa, tamanho e tempo de voo (FRandRange = nó "Random Float in Range").
	PendingMassKg = FMath::FRandRange(MinMassKg, FMath::Max(MinMassKg, MaxMassKg));
	PendingRadius = bScaleSizeWithMass ? 50.0f * FMath::Pow(PendingMassKg / 50.0f, 1.0f / 3.0f) : 50.0f;
	PendingFlightTime = FMath::FRandRange(MinFlightTime, FMath::Max(MinFlightTime, MaxFlightTime));

	// 2) ALVO no chão. A bola "chega" com o CENTRO dela um raio acima do chão.
	const FVector GroundPoint = ChooseTargetPoint();
	PendingTarget = GroundPoint + FVector(0.0f, 0.0f, PendingRadius);

	// 3) MIRA: fazemos a conta do tiro saindo do ponto de giro, só para saber para onde apontar.
	//    .Rotation() transforma uma direção em rotação (nó "Rotation From X Vector").
	const FVector RoughVelocity = CalculateLaunchVelocity(Turret->GetComponentLocation(), PendingTarget, PendingFlightTime, GetWorld()->GetGravityZ());
	DesiredAimRotation = RoughVelocity.Rotation();

	// 4) CÍRCULO VERMELHO no chão. "Spawn Actor from Class".
	UClass* ClassToSpawn = WarningClass != nullptr ? WarningClass.Get() : AImpactWarning::StaticClass();
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	PendingWarning = GetWorld()->SpawnActor<AImpactWarning>(ClassToSpawn, GroundPoint, FRotator::ZeroRotator, Params);
	if (PendingWarning != nullptr)
	{
		// Fica aceso durante o aviso E durante o voo.
		PendingWarning->StartWarning(PendingRadius * WarningRadiusMultiplier, WarningTime + PendingFlightTime);

		// Prende o círculo no chão da arena ("Attach Actor To Component"):
		// se a arena afundar, o círculo desce junto em vez de ficar flutuando.
		if (TargetArena != nullptr && TargetArena->GetPlatformRoot() != nullptr)
		{
			PendingWarning->AttachToComponent(TargetArena->GetPlatformRoot(), FAttachmentTransformRules::KeepWorldTransform);
		}
	}

	if (bLogShots)
	{
		UE_LOG(LogTemp, Log, TEXT("Canhão %s: mirando em %s | %.0f kg | voo %.1f s"),
			*GetName(), *GroundPoint.ToCompactString(), PendingMassKg, PendingFlightTime);
	}

	// 5) Daqui a WarningTime segundos, atira de verdade.
	GetWorldTimerManager().SetTimer(ShotTimerHandle, this, &ACannon::Fire, FMath::Max(0.01f, WarningTime), false);
}

// =====================================================================
//  PASSO 2: ATIRAR
// =====================================================================

void ACannon::Fire()
{
	UWorld* World = GetWorld();
	if (World == nullptr || BallClass == nullptr)
	{
		return;
	}

	// A bola nasce um pouco à frente da boca do cano (para não nascer "dentro" dele).
	const FVector AimDirection = DesiredAimRotation.Vector();
	const FVector SpawnLocation = Muzzle->GetComponentLocation() + AimDirection * (PendingRadius + 10.0f);
	const FTransform SpawnTransform(FRotator::ZeroRotator, SpawnLocation);

	// Spawn deferido (igual ao spawner antigo): muda massa/tamanho ANTES de terminar de criar.
	ACannonBall* Ball = World->SpawnActorDeferred<ACannonBall>(BallClass, SpawnTransform, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

	if (Ball != nullptr)
	{
		Ball->SetMassKg(PendingMassKg);
		Ball->SetRadius(PendingRadius);
		Ball->FinishSpawning(SpawnTransform);

		// Agora a conta EXATA, saindo de onde a bola realmente está.
		const FVector Velocity = CalculateLaunchVelocity(Ball->GetActorLocation(), PendingTarget, PendingFlightTime, World->GetGravityZ());
		Ball->LaunchFromCannon(Velocity, PendingRadius * WarningRadiusMultiplier, PendingWarning);
	}
	else if (IsValid(PendingWarning))
	{
		// Não conseguiu criar a bola: apaga o aviso para não enganar o jogador.
		PendingWarning->Destroy();
	}

	// O aviso agora é responsabilidade da bola.
	PendingWarning = nullptr;

	// Próximo tiro: intervalo sorteado.
	ScheduleNextShot(FMath::FRandRange(MinFireInterval, FMath::Max(MinFireInterval, MaxFireInterval)));
}

// =====================================================================
//  A CONTA DO ARCO
// =====================================================================

FVector ACannon::CalculateLaunchVelocity(const FVector& Start, const FVector& Target, float FlightTime, float GravityZ)
{
	// Física do ensino médio: posição = início + velocidade x t + (gravidade x t²) / 2
	//
	//     Target = Start + V * T + 0.5 * G * T²
	//
	// Isolando a velocidade V:
	//
	//     V = (Target - Start) / T  -  0.5 * G * T
	//
	// No X e Y a gravidade é zero, então a bola anda reto e constante.
	// No Z a gravidade (GravityZ, normalmente -980 cm/s²) puxa para baixo,
	// e o "- 0.5 * G * T" (que fica POSITIVO, porque G é negativo) joga a bola para cima
	// o suficiente para ela subir, fazer o arco e descer bem no alvo.
	//
	// Quanto MAIOR o tempo de voo, mais alto o arco. (O Unreal tem um nó pronto parecido,
	// "Suggest Projectile Velocity", mas assim você vê a conta por dentro.)
	const float T = FMath::Max(0.05f, FlightTime);
	const FVector Gravity(0.0f, 0.0f, GravityZ);
	return (Target - Start) / T - 0.5f * Gravity * T;
}

// =====================================================================
//  ESCOLHA DO ALVO
// =====================================================================

float ACannon::GetArenaFloorZ() const
{
	// O topo do chão da arena é a altura do PlatformRoot (ele desce quando a arena afunda).
	if (TargetArena != nullptr && TargetArena->GetPlatformRoot() != nullptr)
	{
		return TargetArena->GetPlatformRoot()->GetComponentLocation().Z;
	}
	return GetActorLocation().Z;
}

FVector ACannon::ChooseTargetPoint() const
{
	const FVector MyLocation = GetActorLocation();
	const float SafeMaxRange = FMath::Max(MinRange + 1.0f, MaxRange);

	// A) Às vezes mira PERTO DO ROBÔ (FRand = número aleatório de 0 a 1).
	if (FMath::FRand() < AimAtPlayerChance)
	{
		// "Get Player Pawn" (índice 0 = o primeiro jogador).
		if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const FVector2D Spread = FMath::RandPointInCircle(PlayerAimSpread);
			FVector Point = Player->GetActorLocation() + FVector(Spread.X, Spread.Y, 0.0f);
			Point.Z = GetArenaFloorZ();

			const float Distance = FVector::Dist2D(MyLocation, Point);
			if (Distance >= MinRange && Distance <= SafeMaxRange)
			{
				return Point;
			}
			// Robô fora do alcance: cai para o sorteio normal abaixo.
		}
	}

	// B) Sem arena: um ponto num "anel" ao redor do canhão, entre MinRange e MaxRange.
	if (TargetArena == nullptr)
	{
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		const float Distance = FMath::FRandRange(MinRange, SafeMaxRange);
		return MyLocation + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0f);
	}

	// C) Com arena: sorteia pontos no chão até achar um dentro do alcance.
	//    Guardamos o "menos ruim" caso nenhum sirva (arena toda longe demais, por exemplo).
	FVector BestPoint = TargetArena->GetRandomPointOnFloor(ArenaEdgeMargin);
	float BestError = TNumericLimits<float>::Max();

	for (int32 Attempt = 0; Attempt < 30; ++Attempt)
	{
		const FVector Candidate = TargetArena->GetRandomPointOnFloor(ArenaEdgeMargin);
		const float Distance = FVector::Dist2D(MyLocation, Candidate);

		if (Distance >= MinRange && Distance <= SafeMaxRange)
		{
			return Candidate; // achou um bom: usa ele
		}

		// Quanto falta para entrar no alcance?
		const float Error = Distance < MinRange ? MinRange - Distance : Distance - SafeMaxRange;
		if (Error < BestError)
		{
			BestError = Error;
			BestPoint = Candidate;
		}
	}

	return BestPoint;
}
