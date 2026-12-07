// Projeto AIZUP

#include "Arena.h"
#include "CannonBall.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

// O cubo básico do Unreal ("/Engine/BasicShapes/Cube") mede 100 x 100 x 100 cm
// e tem o "pivô" (ponto de origem) bem no centro. Usamos isso para calcular a escala.
static constexpr float BasicCubeSize = 100.0f;

// 4 lados x 2 pedaços de parede por lado.
static constexpr int32 NumWalls = 8;

AArena::AArena()
{
	// A arena ainda não precisa de Tick. Quando fizermos o afundamento, vamos ligar.
	PrimaryActorTick.bCanEverTick = false;

	// --- Hierarquia de componentes ---
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	PlatformRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PlatformRoot"));
	PlatformRoot->SetupAttachment(Root);

	// Buscamos o cubo e os materiais que já vêm com o Unreal (pasta Engine).
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GridMaterial(TEXT("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WallMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// --- Chão ---
	Floor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Floor"));
	Floor->SetupAttachment(PlatformRoot);
	if (CubeMesh.Succeeded())
	{
		Floor->SetStaticMesh(CubeMesh.Object);
	}
	if (GridMaterial.Succeeded())
	{
		// Material quadriculado: ajuda a perceber o movimento e o tamanho da arena.
		Floor->SetMaterial(0, GridMaterial.Object);
	}
	// "BlockAll": tudo bate no chão (robô e bolas ficam em cima dele).
	Floor->SetCollisionProfileName(TEXT("BlockAll"));

	// --- Paredes ---
	// Um laço que cria os 8 pedaços. Cada componente precisa de um NOME diferente,
	// por isso montamos "Wall_0", "Wall_1"... com FString::Printf.
	for (int32 Index = 0; Index < NumWalls; ++Index)
	{
		const FName WallName(*FString::Printf(TEXT("Wall_%d"), Index));
		UStaticMeshComponent* Wall = CreateDefaultSubobject<UStaticMeshComponent>(WallName);
		Wall->SetupAttachment(PlatformRoot);
		if (CubeMesh.Succeeded())
		{
			Wall->SetStaticMesh(CubeMesh.Object);
		}
		if (WallMaterial.Succeeded())
		{
			Wall->SetMaterial(0, WallMaterial.Object);
		}
		Wall->SetCollisionProfileName(TEXT("BlockAll"));

		// Impede o robô de "subir degrau" em cima da borda.
		Wall->CanCharacterStepUpOn = ECB_No;

		Walls.Add(Wall);
	}

	// --- Caixa-guia da área "dentro" ---
	ArenaZone = CreateDefaultSubobject<UBoxComponent>(TEXT("ArenaZone"));
	ArenaZone->SetupAttachment(PlatformRoot);

	// Sem colisão nenhuma: ela só desenha as linhas no editor.
	ArenaZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ArenaZone->SetGenerateOverlapEvents(false);
	ArenaZone->SetHiddenInGame(true);

	// Uma cor diferente para a caixa no editor (ela fica invisível no jogo).
	ArenaZone->ShapeColor = FColor::Cyan;

	// Já monta tudo com os valores padrão.
	BuildArena();
}

void AArena::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Toda vez que você muda um valor no Details, a arena é remontada.
	BuildArena();
}

void AArena::BuildArena()
{
	if (Floor == nullptr || ArenaZone == nullptr)
	{
		return;
	}

	const float HalfX = ArenaSize.X * 0.5f;
	const float HalfY = ArenaSize.Y * 0.5f;

	// 1) CHÃO: o topo do chão fica exatamente na altura do Actor (Z = 0 local).
	//    Por isso o centro do cubo fica meia espessura para baixo.
	PlaceBox(Floor,
		FVector(0.0f, 0.0f, -FloorThickness * 0.5f),
		FVector(ArenaSize.X, ArenaSize.Y, FloorThickness));

	// 2) PAREDES: cada lado fica rente à beirada do chão, para dentro.
	//    Lados "Norte" e "Sul" correm ao longo do eixo X; "Leste" e "Oeste" ao longo do Y.
	const float WallOffsetY = HalfY - WallThickness * 0.5f;
	const float WallOffsetX = HalfX - WallThickness * 0.5f;

	BuildSide(0, ArenaSize.X, FVector(0.0f,  WallOffsetY, 0.0f), true);  // Norte  (Y +)
	BuildSide(2, ArenaSize.X, FVector(0.0f, -WallOffsetY, 0.0f), true);  // Sul    (Y -)
	BuildSide(4, ArenaSize.Y, FVector( WallOffsetX, 0.0f, 0.0f), false); // Leste  (X +)
	BuildSide(6, ArenaSize.Y, FVector(-WallOffsetX, 0.0f, 0.0f), false); // Oeste  (X -)

	// 3) CAIXA DE DETECÇÃO: cobre o chão inteiro e sobe ZoneHeight.
	//    Box Extent é a METADE do tamanho (do centro até a face).
	ArenaZone->SetBoxExtent(FVector(HalfX, HalfY, ZoneHeight * 0.5f));
	ArenaZone->SetRelativeLocation(FVector(0.0f, 0.0f, ZoneHeight * 0.5f));
}

void AArena::BuildSide(int32 FirstWallIndex, float SideLength, const FVector& SideCenter, bool bAlongX)
{
	if (!Walls.IsValidIndex(FirstWallIndex + 1))
	{
		return;
	}

	// Pensando só na "linha" do lado, indo de -SideLength/2 até +SideLength/2:
	//   [canto aberto] [ parede A ] [buraco do meio] [ parede B ] [canto aberto]
	// A parede A começa depois do buraco do canto e termina antes do buraco do meio.
	const float SegmentStart = -SideLength * 0.5f + CornerGapWidth;
	const float SegmentEnd = -MiddleGapWidth * 0.5f;
	const float SegmentLength = SegmentEnd - SegmentStart;
	const float SegmentCenter = (SegmentStart + SegmentEnd) * 0.5f;

	// A parede B é o "espelho" da A (mesmo tamanho, do outro lado do meio).
	const float Centers[2] = { SegmentCenter, -SegmentCenter };

	for (int32 Part = 0; Part < 2; ++Part)
	{
		UStaticMeshComponent* Wall = Walls[FirstWallIndex + Part];
		if (Wall == nullptr)
		{
			continue;
		}

		// Se os buracos forem tão grandes que não sobra parede, escondemos o pedaço
		// e desligamos a colisão dele (senão ele continuaria bloqueando invisível).
		const bool bHasWall = SegmentLength > 1.0f && WallHeight > 0.0f;
		Wall->SetVisibility(bHasWall);
		Wall->SetCollisionEnabled(bHasWall ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		if (!bHasWall)
		{
			continue;
		}

		// O "operador ternário" (condição ? A : B) é o nó "Select" do Blueprint.
		const FVector Offset = bAlongX ? FVector(Centers[Part], 0.0f, 0.0f) : FVector(0.0f, Centers[Part], 0.0f);
		const FVector Size = bAlongX ? FVector(SegmentLength, WallThickness, WallHeight) : FVector(WallThickness, SegmentLength, WallHeight);

		// A parede fica apoiada em cima do chão: centro a meia altura.
		PlaceBox(Wall, SideCenter + Offset + FVector(0.0f, 0.0f, WallHeight * 0.5f), Size);
	}
}

void AArena::PlaceBox(UStaticMeshComponent* Box, const FVector& Center, const FVector& Size)
{
	// Posição relativa à plataforma ("Set Relative Location") e
	// escala = tamanho desejado / tamanho do cubo básico ("Set Relative Scale 3D").
	Box->SetRelativeLocation(Center);
	Box->SetRelativeScale3D(Size / BasicCubeSize);
}

void AArena::BeginPlay()
{
	Super::BeginPlay();

	// Liga um Timer que chama CheckBalls a cada CheckInterval segundos, para sempre (true = repetir).
	// É o nó "Set Timer by Event" com "Looping" marcado.
	GetWorldTimerManager().SetTimer(CheckTimerHandle, this, &AArena::CheckBalls, CheckInterval, true);

	UE_LOG(LogTemp, Warning, TEXT("Arena: detecção de bolas ligada (%s)"), *GetName());
}

bool AArena::IsBallInside(const ACannonBall* Ball) const
{
	if (!IsValid(Ball))
	{
		return false;
	}

	// Convertemos a posição da bola do "mundo" para o "local" da plataforma.
	// Assim (0,0,0) é o centro do chão, e não importa onde/como a arena foi colocada.
	// É o nó "Inverse Transform Location" do Blueprint.
	const FVector Local = PlatformRoot->GetComponentTransform().InverseTransformPosition(Ball->GetActorLocation());

	// Dentro = o centro da bola está acima do chão (no X e no Y) e não caiu abaixo dele.
	const bool bInsideX = FMath::Abs(Local.X) <= ArenaSize.X * 0.5f;
	const bool bInsideY = FMath::Abs(Local.Y) <= ArenaSize.Y * 0.5f;
	const bool bInsideZ = Local.Z >= -FloorThickness && Local.Z <= ZoneHeight;

	return bInsideX && bInsideY && bInsideZ;
}

void AArena::CheckBalls()
{
	// 1) Guardamos quem estava dentro na checagem anterior...
	const TArray<ACannonBall*> PreviouslyInside = BallsOnArena;

	// 2) ...e montamos a lista de novo, olhando TODAS as bolas do mapa
	//    (TActorIterator = nó "Get All Actors Of Class" + "For Each Loop").
	BallsOnArena.Reset();
	for (TActorIterator<ACannonBall> It(GetWorld()); It; ++It)
	{
		ACannonBall* Ball = *It;
		if (!Ball->IsActorBeingDestroyed() && IsBallInside(Ball))
		{
			BallsOnArena.Add(Ball);
		}
	}

	// 3) Quem estava dentro antes e agora não está mais = acabou de cair para fora.
	for (ACannonBall* Ball : PreviouslyInside)
	{
		if (IsValid(Ball) && !Ball->IsActorBeingDestroyed() && !BallsOnArena.Contains(Ball))
		{
			HandleBallFellOut(Ball);
		}
	}
}

void AArena::HandleBallFellOut(ACannonBall* Ball)
{
	++BallsKnockedOut;

	// Mensagem no Output Log (Window > Output Log). É o "Print String" que só vai pro log.
	// Warning (amarelo) para ser fácil de achar no meio das outras mensagens.
	UE_LOG(LogTemp, Warning, TEXT("Arena: bola %s caiu para fora! Total: %d. Peso na arena agora: %.0f kg"),
		*Ball->GetName(), BallsKnockedOut, GetTotalWeightOnArenaKg());

	// Aviso na tela do jogo (é o "Print String" do Blueprint).
	if (bShowOnScreenMessages && GEngine != nullptr)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow,
			FString::Printf(TEXT("Bola pra fora! Total: %d"), BallsKnockedOut));
	}

	// Avisa quem estiver "ouvindo" (Blueprints ligados no On Ball Fell Out). É o "Call" do Event Dispatcher.
	OnBallFellOut.Broadcast(this, Ball);

	// SetLifeSpan: o Actor se destrói sozinho depois de X segundos (nó "Set Life Span").
	if (bDestroyBallsThatFallOut)
	{
		Ball->SetLifeSpan(DestroyDelay);
	}
}

FVector AArena::GetRandomPointOnFloor(float EdgeMargin) const
{
	// Área "segura": tamanho da arena menos a parede e a margem pedida.
	// FMath::Max(0, ...) evita número negativo se a margem for maior que a arena.
	const float SafeHalfX = FMath::Max(0.0f, ArenaSize.X * 0.5f - WallThickness - EdgeMargin);
	const float SafeHalfY = FMath::Max(0.0f, ArenaSize.Y * 0.5f - WallThickness - EdgeMargin);

	// Ponto sorteado em coordenadas LOCAIS da plataforma (Z = 0 é o topo do chão).
	const FVector LocalPoint(FMath::FRandRange(-SafeHalfX, SafeHalfX), FMath::FRandRange(-SafeHalfY, SafeHalfY), 0.0f);

	// Convertemos de "local" para "mundo" (funciona mesmo se a arena estiver girada ou afundada).
	// É o nó "Transform Location" do Blueprint.
	return PlatformRoot->GetComponentTransform().TransformPosition(LocalPoint);
}

float AArena::GetTotalWeightOnArenaKg() const
{
	float Total = 0.0f;

	// "for each": passa por cada bola da lista (nó "For Each Loop").
	for (const ACannonBall* Ball : BallsOnArena)
	{
		// IsValid confere se a bola ainda existe (não foi destruída).
		if (IsValid(Ball))
		{
			Total += Ball->GetMassKg();
		}
	}

	// PRÓXIMO PASSO (afundamento): ligar o Tick da arena e, a cada frame,
	// descer o PlatformRoot proporcionalmente a este Total. Por exemplo:
	//   PlatformRoot->SetRelativeLocation(FVector(0, 0, -Total * CmPorKg));
	return Total;
}
