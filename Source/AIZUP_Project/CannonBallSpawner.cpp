// Projeto AIZUP

#include "CannonBallSpawner.h"
#include "CannonBall.h"
#include "Arena.h"
#include "EngineUtils.h"
#include "Components/SceneComponent.h"
#include "Components/BillboardComponent.h"
#include "Engine/World.h"

ACannonBallSpawner::ACannonBallSpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

#if WITH_EDITORONLY_DATA
	// O billboard é um "adesivo" que sempre olha para a câmera do editor.
	// Ele não aparece no jogo, só serve para enxergar e clicar no spawner.
	EditorIcon = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("EditorIcon"));
	if (EditorIcon)
	{
		EditorIcon->SetupAttachment(Root);
	}
#endif

	// Valor padrão: a própria classe C++ da bola.
	// StaticClass() devolve "a classe" (o molde), não uma bola criada.
	BallClass = ACannonBall::StaticClass();
}

void ACannonBallSpawner::BeginPlay()
{
	Super::BeginPlay();

	// Desligado? Não faz nada (as bolas agora vêm dos canhões).
	if (!bSpawnOnBeginPlay)
	{
		UE_LOG(LogTemp, Warning, TEXT("Spawner %s está desligado (as bolas agora vêm dos canhões). Pode apagar ele do mapa."), *GetName());
		return;
	}

	// Se ninguém escolheu a arena no Details, procuramos uma no mapa.
	// TActorIterator passa por todos os Actors de um tipo no mundo
	// (é o nó "Get All Actors Of Class" pegando o primeiro resultado).
	if (TargetArena == nullptr && bFindArenaAutomatically)
	{
		for (TActorIterator<AArena> It(GetWorld()); It; ++It)
		{
			TargetArena = *It;
			break; // achou a primeira, para de procurar
		}
	}

	// Mensagem no Output Log para conferir se o spawner achou a arena.
	if (TargetArena != nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("Spawner: bolas vão nascer em cima da arena %s"), *TargetArena->GetName());
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Spawner: nenhuma Arena encontrada, bolas nascem ao redor do spawner"));
	}

	// Um laço "for": repete o bloco BallsToSpawn vezes (é o nó "For Loop" do Blueprint).
	for (int32 Index = 0; Index < BallsToSpawn; ++Index)
	{
		SpawnBall();
	}
}

ACannonBall* ACannonBallSpawner::SpawnBall()
{
	UWorld* World = GetWorld();
	if (World == nullptr || BallClass == nullptr)
	{
		return nullptr;
	}

	// 1) Escolhe onde a bola nasce.
	FVector SpawnLocation;
	if (TargetArena != nullptr)
	{
		// Com arena: um ponto aleatório em cima do chão dela, um pouco acima.
		SpawnLocation = TargetArena->GetRandomPointOnFloor(ArenaEdgeMargin) + FVector(0.0f, 0.0f, SpawnHeightAboveArena);
	}
	else
	{
		// Sem arena: sorteia um ponto dentro de um círculo ao redor do spawner.
		// RandPointInCircle devolve um ponto 2D (X, Y) dentro do raio.
		const FVector2D Offset2D = FMath::RandPointInCircle(SpawnRadius);
		SpawnLocation = GetActorLocation() + FVector(Offset2D.X, Offset2D.Y, 0.0f);
	}

	// 2) Sorteia a massa entre o mínimo e o máximo.
	const float Mass = FMath::FRandRange(MinMassKg, FMath::Max(MinMassKg, MaxMassKg));

	// 3) "Spawn deferido": cria a bola, mas ESPERA antes de terminar.
	//    Assim conseguimos mudar a massa/tamanho ANTES do Construction Script rodar.
	//    (No Blueprint, é como marcar a variável com "Expose on Spawn".)
	const FTransform SpawnTransform(FRotator::ZeroRotator, SpawnLocation);
	ACannonBall* Ball = World->SpawnActorDeferred<ACannonBall>(
		BallClass,
		SpawnTransform,
		this,     // Owner: quem "é dono" da bola
		nullptr,  // Instigator: quem causou (nenhum pawn aqui)
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn); // se nascer encostada em algo, tenta empurrar para o lado

	if (Ball == nullptr)
	{
		return nullptr;
	}

	Ball->SetMassKg(Mass);

	if (bScaleSizeWithMass)
	{
		// Massa proporcional ao volume -> raio proporcional à raiz cúbica da massa.
		// Uma bola de 50 kg fica com raio 50 cm; uma de 400 kg, com o dobro (100 cm).
		const float RadiusForMass = 50.0f * FMath::Pow(Mass / 50.0f, 1.0f / 3.0f);
		Ball->SetRadius(RadiusForMass);
	}

	// 4) Agora sim terminamos de criar a bola (roda o OnConstruction e o BeginPlay dela).
	Ball->FinishSpawning(SpawnTransform);

	return Ball;
}
