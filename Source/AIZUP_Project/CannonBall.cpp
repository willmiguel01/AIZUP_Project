// Projeto AIZUP

#include "CannonBall.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "ImpactWarning.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"

// A esfera básica do Unreal ("/Engine/BasicShapes/Sphere") tem 100 cm de diâmetro, ou seja, raio 50.
// Guardamos isso numa constante para calcular a escala a partir do raio que você escolher.
static constexpr float BasicSphereRadius = 50.0f;

ACannonBall::ACannonBall()
{
	// A bola não precisa de Tick (código rodando todo frame): a física cuida de tudo.
	PrimaryActorTick.bCanEverTick = false;

	// Cria o componente da esfera e faz dele a "raiz" do Actor.
	// Com física, o componente raiz é quem se move, e o Actor vai junto.
	BallMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BallMesh"));
	RootComponent = BallMesh;

	// ConstructorHelpers procura um asset pelo caminho. Usamos formas que já vêm
	// no próprio Unreal (pasta Engine), então não precisa de nenhum asset externo.
	// "static" faz a busca acontecer só uma vez, mesmo criando várias bolas.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		BallMesh->SetStaticMesh(SphereMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BasicMaterial.Succeeded())
	{
		BallMesh->SetMaterial(0, BasicMaterial.Object);
	}

	// --- Física ---
	// "PhysicsActor" é um perfil de colisão pronto: bate no chão, nas paredes,
	// no personagem e em outras bolas.
	BallMesh->SetCollisionProfileName(TEXT("PhysicsActor"));

	// Liga a simulação de física (a caixinha "Simulate Physics" no Details).
	BallMesh->SetSimulatePhysics(true);

	// Gera eventos de "Hit" quando a física bate em algo (útil depois: som, dano...).
	BallMesh->SetNotifyRigidBodyCollision(true);

	// Gera eventos de "Overlap" (encostar em áreas invisíveis). A arena usa isso
	// para saber quais bolas estão em cima dela e quando uma cai para fora.
	BallMesh->SetGenerateOverlapEvents(true);

	// Impede o personagem de "subir" na bola como se fosse um degrau.
	// Sem isso, ao andar contra uma bola pequena, o robô poderia pisar em cima dela.
	BallMesh->CanCharacterStepUpOn = ECB_No;
}

void ACannonBall::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Toda vez que algo muda no editor, reaplicamos massa/tamanho.
	ApplyBallSettings();
}

void ACannonBall::ApplyBallSettings()
{
	if (BallMesh == nullptr)
	{
		return;
	}

	// Tamanho: escala = raio desejado / raio da esfera básica.
	// Ex.: Radius 100 -> escala 2 (bola com o dobro do tamanho).
	const float Scale = Radius / BasicSphereRadius;
	BallMesh->SetWorldScale3D(FVector(Scale));

	// Massa: por padrão o Unreal calcula a massa pelo tamanho do objeto.
	// Aqui dizemos "ignore o cálculo, use exatamente MassKg".
	// (NAME_None = vale para o corpo inteiro; true = ligar o "override" de massa)
	BallMesh->SetMassOverrideInKg(NAME_None, MassKg, true);

	// Amortecimento ("damping"): é como um atrito do ar que vai freando a bola.
	BallMesh->SetLinearDamping(LinearDamping);
	BallMesh->SetAngularDamping(AngularDamping);
}

void ACannonBall::Push(const FVector& Direction, float Force)
{
	if (BallMesh == nullptr || !BallMesh->IsSimulatingPhysics())
	{
		return;
	}

	// Ficamos só com a parte horizontal da direção (Z = 0) para o robô
	// não "afundar" nem "levantar" a bola, só empurrar pelo chão.
	FVector FlatDirection = Direction;
	FlatDirection.Z = 0.0f;

	// GetSafeNormal deixa o vetor com tamanho 1 (só a direção).
	// Se o vetor for zero, devolve zero (por isso é "Safe": não quebra).
	FlatDirection = FlatDirection.GetSafeNormal();
	if (FlatDirection.IsNearlyZero())
	{
		return;
	}

	// AddForce: aplica uma força no centro da bola neste frame.
	// Força / massa = aceleração. Por isso a bola pesada acelera menos.
	BallMesh->AddForce(FlatDirection * Force);
}

void ACannonBall::SetMassKg(float NewMassKg)
{
	MassKg = FMath::Max(1.0f, NewMassKg); // Max garante que nunca fique menor que 1 kg
	ApplyBallSettings();
}

void ACannonBall::SetRadius(float NewRadius)
{
	Radius = FMath::Max(5.0f, NewRadius);
	ApplyBallSettings();
}

// =====================================================================
//  VOO E DANO
// =====================================================================

void ACannonBall::BeginPlay()
{
	Super::BeginPlay();

	// "Bind Event to On Component Hit": quando a esfera bater em algo, o Unreal chama OnBallHit.
	// AddDynamic(quem ouve, &função) é exatamente o fio vermelho ligando o evento a uma função.
	if (BallMesh != nullptr)
	{
		BallMesh->OnComponentHit.AddDynamic(this, &ACannonBall::OnBallHit);
	}
}

void ACannonBall::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Se a bola for destruída ainda no ar, não deixamos o círculo vermelho "órfão" no chão.
	if (IsValid(WarningMarker))
	{
		WarningMarker->Destroy();
	}
	WarningMarker = nullptr;

	Super::EndPlay(EndPlayReason);
}

void ACannonBall::LaunchFromCannon(const FVector& Velocity, float InLandingRadius, AImpactWarning* InWarning)
{
	if (BallMesh == nullptr)
	{
		return;
	}

	bInFlight = true;
	LandingRadius = InLandingRadius;
	WarningMarker = InWarning;

	// Sem freio de ar durante o voo: a conta do canhão considera só a gravidade.
	BallMesh->SetLinearDamping(0.0f);
	BallMesh->SetAngularDamping(0.0f);

	// "Set Physics Linear Velocity": a bola sai do canhão já com esta velocidade.
	// (Diferente de AddForce/AddImpulse, aqui dizemos a velocidade exata, sem depender da massa.)
	BallMesh->SetPhysicsLinearVelocity(Velocity);
}

void ACannonBall::OnBallHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	FVector NormalImpulse, const FHitResult& Hit)
{
	// Batidas no próprio canhão que atirou (o Owner) não contam.
	if (OtherActor == nullptr || OtherActor == GetOwner())
	{
		return;
	}

	// 1) PANCADA: bateu num Pawn (o robô, ou inimigos no futuro) com velocidade alta?
	//    Cast<APawn> = "isto é um Pawn?" (nó "Cast To Pawn").
	if (APawn* HitPawn = Cast<APawn>(OtherActor))
	{
		const float Speed = BallMesh->GetPhysicsLinearVelocity().Size();
		if (Speed >= MinHitSpeed)
		{
			// "Apply Damage": manda dano para o Actor. Quem recebe decide o que fazer
			// (no robô isso cai na função TakeDamage, que é o "Event AnyDamage").
			UGameplayStatics::ApplyDamage(HitPawn, GetScaledDamage(HitDamage), nullptr, this, UDamageType::StaticClass());
		}
	}

	// 2) QUEDA: se é a primeira batida depois de sair do canhão, a bola "pousou".
	if (bInFlight)
	{
		HandleLanding();
	}
}

void ACannonBall::HandleLanding()
{
	// "DoOnce": só a primeira batida conta como pouso.
	bInFlight = false;

	// Religa o freio de ar normal da bola (os valores do Details).
	ApplyBallSettings();

	// Apaga o círculo vermelho.
	if (IsValid(WarningMarker))
	{
		WarningMarker->Destroy();
	}
	WarningMarker = nullptr;

	// Procura Pawns DENTRO do círculo vermelho e machuca.
	// Medimos a distância só no chão (2D), somando um pouquinho pelo corpo do robô.
	const FVector Impact = GetActorLocation();
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		APawn* Pawn = *It;
		const FVector PawnLocation = Pawn->GetActorLocation();

		// FVector::Dist2D = distância ignorando a altura.
		const float Distance2D = FVector::Dist2D(Impact, PawnLocation);
		const bool bInsideCircle = Distance2D <= LandingRadius + 40.0f;

		// E a altura tem que ser parecida (não machuca quem está muito acima ou abaixo).
		const bool bSameHeight = FMath::Abs(Impact.Z - PawnLocation.Z) <= 300.0f;

		if (bInsideCircle && bSameHeight)
		{
			UGameplayStatics::ApplyDamage(Pawn, GetScaledDamage(LandingDamage), nullptr, this, UDamageType::StaticClass());
		}
	}
}

float ACannonBall::GetScaledDamage(float BaseDamage) const
{
	if (!bScaleDamageWithMass)
	{
		return BaseDamage;
	}

	// Regra de três: bola de 120 kg com referência 60 kg = dobro do dano.
	return BaseDamage * (MassKg / FMath::Max(1.0f, ReferenceMassKg));
}
