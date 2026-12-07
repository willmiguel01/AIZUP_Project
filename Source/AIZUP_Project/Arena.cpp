// Projeto AIZUP

#include "Arena.h"
#include "CannonBall.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

// O cubo básico do Unreal ("/Engine/BasicShapes/Cube") mede 100 x 100 x 100 cm
// e tem o "pivô" (ponto de origem) bem no centro. Usamos isso para calcular a escala.
static constexpr float BasicCubeSize = 100.0f;

// 4 lados x 2 pedaços de parede por lado.
static constexpr int32 NumWalls = 8;

AArena::AArena()
{
	// Agora a arena PRECISA de Tick: o afundamento é calculado a cada frame.
	// (É como ter o nó "Event Tick" ligado no Blueprint.)
	PrimaryActorTick.bCanEverTick = true;

	// --- Hierarquia de componentes ---
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	PlatformRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PlatformRoot"));
	PlatformRoot->SetupAttachment(Root);

	// "Mobility = Movable": sem isso o Unreal NÃO deixa a plataforma se mexer durante o jogo
	// (é a opção Mobility no Details: Static / Stationary / Movable).
	Root->SetMobility(EComponentMobility::Movable);
	PlatformRoot->SetMobility(EComponentMobility::Movable);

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
	Floor->SetMobility(EComponentMobility::Movable);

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
		Wall->SetMobility(EComponentMobility::Movable);

		// Impede o robô de "subir degrau" em cima da borda.
		Wall->CanCharacterStepUpOn = ECB_No;

		Walls.Add(Wall);
	}

	// --- Caixa-guia da área "dentro" ---
	ArenaZone = CreateDefaultSubobject<UBoxComponent>(TEXT("ArenaZone"));
	ArenaZone->SetupAttachment(PlatformRoot);
	ArenaZone->SetMobility(EComponentMobility::Movable);

	// Sem colisão nenhuma: ela só desenha as linhas no editor.
	ArenaZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ArenaZone->SetGenerateOverlapEvents(false);
	ArenaZone->SetHiddenInGame(true);

	// Uma cor diferente para a caixa no editor (ela fica invisível no jogo).
	ArenaZone->ShapeColor = FColor::Cyan;

	// --- Lava ---
	// O plano básico do Unreal (/Engine/BasicShapes/Plane) também mede 100 x 100 cm.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LavaBaseMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// Presa no ROOT, não no PlatformRoot: assim a lava fica parada enquanto a arena desce.
	Lava = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lava"));
	Lava->SetupAttachment(Root);
	Lava->SetMobility(EComponentMobility::Movable);
	if (PlaneMesh.Succeeded())
	{
		Lava->SetStaticMesh(PlaneMesh.Object);
	}
	if (LavaBaseMaterial.Succeeded())
	{
		Lava->SetMaterial(0, LavaBaseMaterial.Object);
	}
	// Sem colisão: bola que cai da arena atravessa a lava e some (a detecção já cuida disso).
	Lava->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// A lava não faz sombra (ela é o "fundo", não precisa).
	Lava->SetCastShadow(false);

	// Luz pontual (é o "Point Light" do painel Place Actors, só que dentro da arena).
	LavaLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("LavaLight"));
	LavaLight->SetupAttachment(Root);
	LavaLight->SetMobility(EComponentMobility::Movable);
	LavaLight->SetCastShadows(false);
	// Unidade da intensidade: Candelas (a mesma opção "Intensity Units" do Details da luz).
	LavaLight->SetIntensityUnits(ELightUnits::Candelas);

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

	// 4) LAVA lá embaixo.
	BuildLava();
}

void AArena::BuildLava()
{
	if (Lava == nullptr || LavaLight == nullptr)
	{
		return;
	}

	// "Set Visibility" nos dois (desligar no Details esconde a lava e apaga a luz).
	Lava->SetVisibility(bShowLava);
	LavaLight->SetVisibility(bShowLava);

	// ALTURA: o fundo do chão no game over fica em -(MaxSinkDepth + FloorThickness).
	// A lava fica ali (mais LavaExtraDepth para baixo). Então, quando a arena chega
	// na profundidade máxima, o chão encosta na lava: GAME OVER.
	const float LavaZ = -(MaxSinkDepth + FloorThickness + LavaExtraDepth);

	// TAMANHO: maior que a arena, para aparecer em volta dela pela câmera.
	const FVector2D LavaSize = ArenaSize * LavaSizeMultiplier;
	Lava->SetRelativeLocation(FVector(0.0f, 0.0f, LavaZ));
	Lava->SetRelativeScale3D(FVector(LavaSize.X / BasicCubeSize, LavaSize.Y / BasicCubeSize, 1.0f));

	// COR: criamos um "Dynamic Material Instance" uma vez só e mudamos o parâmetro "Color".
	// Em Blueprint: "Create Dynamic Material Instance" + "Set Vector Parameter Value".
	// (IsTemplate: não criamos no "molde" da classe, só na arena de verdade que está no mapa.)
	if (LavaMaterial == nullptr && !IsTemplate())
	{
		LavaMaterial = Lava->CreateDynamicMaterialInstance(0);
	}
	if (LavaMaterial != nullptr)
	{
		LavaMaterial->SetVectorParameterValue(TEXT("Color"), LavaColor);
	}

	// LUZ: um pouco acima da lava, com alcance grande para iluminar a arena por baixo e pelos lados.
	LavaLight->SetRelativeLocation(FVector(0.0f, 0.0f, LavaZ + 150.0f));
	LavaLight->SetLightColor(LavaLightColor);
	LavaLight->SetIntensity(LavaLightIntensity);
	LavaLight->SetAttenuationRadius(FMath::Max(ArenaSize.X, ArenaSize.Y) + MaxSinkDepth);
}

void AArena::UpdateLavaPulse()
{
	if (!bShowLava || LavaLight == nullptr)
	{
		return;
	}

	// Seno do tempo: vai de -1 a 1 e volta, suave, para sempre.
	// Em Blueprint: "Get Game Time in Seconds" -> multiplicar -> "Sin" -> multiplicar -> somar 1.
	const float Time = GetWorld()->GetTimeSeconds();
	const float Wave = FMath::Sin(Time * LavaPulseSpeed * 2.0f * PI);
	LavaLight->SetIntensity(LavaLightIntensity * (1.0f + LavaPulseAmount * Wave));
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

	return Total;
}

// =====================================================================
//  AFUNDAMENTO
// =====================================================================

void AArena::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// O Tick é o "Event Tick" do Blueprint: roda uma vez por frame.
	// DeltaSeconds é o "Delta Seconds" do nó: quanto tempo passou desde o frame anterior
	// (ex.: 0.016 s a 60 FPS). Multiplicar por ele deixa o movimento igual em qualquer FPS.
	UpdateSinking(DeltaSeconds);
}

void AArena::UpdateSinking(float DeltaSeconds)
{
	// Depois do game over a arena fica parada lá no fundo.
	if (bArenaSunk)
	{
		return;
	}

	// ---------------------------------------------------------------
	// 1) QUANTO PESO TEM AGORA, E QUANTO PASSA DO LIMITE?
	// ---------------------------------------------------------------
	const float WeightKg = GetTotalWeightOnArenaKg();
	const float ExcessKg = WeightKg - WeightLimitKg;   // positivo = passou do limite

	// ---------------------------------------------------------------
	// 2) QUAL VELOCIDADE A ARENA "QUER" TER? (o alvo)
	//    Isto é um "Branch" com dois caminhos:
	// ---------------------------------------------------------------
	float TargetSpeed = 0.0f;

	if (ExcessKg > 0.0f)
	{
		// Passou do limite: descer. Velocidade proporcional ao excesso,
		// mas nunca acima de MaxSinkSpeed. FMath::Min é o nó "Min".
		TargetSpeed = FMath::Min(ExcessKg * SinkSpeedPerKg, MaxSinkSpeed);
	}
	else if (bRiseWhenUnderLimit && CurrentSinkDepth > 0.0f)
	{
		// Abaixo do limite e a arena está afundada: subir (velocidade NEGATIVA = para cima).
		// Perto da altura original a subida vai freando:
		//   Alpha = 1 longe do topo, e vai até 0 conforme chega nos últimos RiseSlowdownDistance cm.
		// FMath::Clamp é o nó "Clamp (float)": prende o valor entre 0 e 1.
		const float Alpha = FMath::Clamp(CurrentSinkDepth / RiseSlowdownDistance, 0.0f, 1.0f);

		// Um mínimo de 10% para ela não ficar "quase chegando" para sempre.
		TargetSpeed = -RiseSpeed * FMath::Max(Alpha, 0.1f);
	}
	// else: abaixo do limite e sem subir -> TargetSpeed = 0 (a arena só para, suave).

	// ---------------------------------------------------------------
	// 3) O "PRÉ SLOW": a velocidade atual vai ATÉ o alvo aos poucos.
	//
	//    FMath::FInterpTo(Atual, Alvo, DeltaSeconds, Suavidade) é o nó "FInterp To".
	//    A cada frame ele anda um pedaço do caminho entre o valor atual e o alvo.
	//    Resultado: ao passar do limite a arena COMEÇA devagar e vai acelerando;
	//    ao voltar abaixo do limite ela vai FREANDO até parar, sem tranco.
	//    (Lembra uma Timeline/Lerp, só que o alvo pode mudar a qualquer momento.)
	// ---------------------------------------------------------------
	CurrentSinkSpeed = FMath::FInterpTo(CurrentSinkSpeed, TargetSpeed, DeltaSeconds, SpeedSmoothing);

	// ---------------------------------------------------------------
	// 4) ANDA COM A PLATAFORMA: posição nova = posição + velocidade x tempo.
	//    E prende entre 0 (altura original) e MaxSinkDepth (o fundo) com Clamp.
	// ---------------------------------------------------------------
	CurrentSinkDepth = FMath::Clamp(CurrentSinkDepth + CurrentSinkSpeed * DeltaSeconds, 0.0f, MaxSinkDepth);

	// Se já voltou para a altura original subindo, zera a velocidade para não "empurrar" o teto.
	if (CurrentSinkDepth <= 0.0f && CurrentSinkSpeed < 0.0f)
	{
		CurrentSinkSpeed = 0.0f;
	}

	// "Set Relative Location" no PlatformRoot: desce o chão, as paredes e a caixa azul juntos.
	// O Root (o Actor) continua parado, então a arena sempre sabe onde era a altura original.
	PlatformRoot->SetRelativeLocation(FVector(0.0f, 0.0f, -CurrentSinkDepth));

	// As bolas paradas em cima do chão podem estar "dormindo" (o Unreal desliga a física
	// de quem está parado para economizar). Se o chão se mexeu, acordamos elas para
	// que caiam junto e não fiquem flutuando no ar. Nó "Wake All Rigid Bodies".
	if (!FMath::IsNearlyZero(CurrentSinkSpeed))
	{
		for (ACannonBall* Ball : BallsOnArena)
		{
			if (IsValid(Ball) && Ball->GetBallMesh() != nullptr)
			{
				Ball->GetBallMesh()->WakeAllRigidBodies();
			}
		}
	}

	// ---------------------------------------------------------------
	// 5) CHEGOU NO FUNDO? GAME OVER. (outro "Branch")
	// ---------------------------------------------------------------
	if (CurrentSinkDepth >= MaxSinkDepth)
	{
		HandleArenaSunk();
	}

	if (bShowSinkDebug)
	{
		ShowSinkDebug(WeightKg);
	}
}

void AArena::HandleArenaSunk()
{
	// "DoOnce": a variável bArenaSunk garante que isto só acontece uma vez.
	if (bArenaSunk)
	{
		return;
	}
	bArenaSunk = true;
	CurrentSinkSpeed = 0.0f;

	UE_LOG(LogTemp, Error, TEXT("Arena: GAME OVER! A arena afundou %.0f cm. Bolas jogadas para fora: %d"),
		CurrentSinkDepth, BallsKnockedOut);

	if (GEngine != nullptr)
	{
		// Tempo 10 s e texto maior (escala 2) para chamar atenção.
		GEngine->AddOnScreenDebugMessage(-1, 10.0f, FColor::Red,
			FString::Printf(TEXT("GAME OVER! A arena afundou. Bolas pra fora: %d"), BallsKnockedOut),
			true, FVector2D(2.0f, 2.0f));
	}

	// Avisa quem estiver ouvindo (no futuro: tela de Game Over, reiniciar a fase...).
	OnArenaSunk.Broadcast(this);
}

void AArena::ShowSinkDebug(float WeightKg) const
{
	if (GEngine == nullptr)
	{
		return;
	}

	// Usando sempre a MESMA "chave" (Key) a mensagem é substituída a cada frame,
	// em vez de empilhar milhares de linhas na tela. Cada arena usa o próprio ID.
	const uint64 Key = 1000 + GetUniqueID();

	// Cor: verde = abaixo do limite, laranja = afundando, azul = subindo.
	FColor Color = FColor::Green;
	if (WeightKg > WeightLimitKg)
	{
		Color = FColor::Orange;
	}
	else if (CurrentSinkSpeed < -0.5f)
	{
		Color = FColor::Cyan;
	}

	GEngine->AddOnScreenDebugMessage(Key, 0.0f, Color,
		FString::Printf(TEXT("Peso: %.0f / %.0f kg  |  Profundidade: %.0f / %.0f cm  |  Velocidade: %.1f cm/s"),
			WeightKg, WeightLimitKg, CurrentSinkDepth, MaxSinkDepth, CurrentSinkSpeed));
}
