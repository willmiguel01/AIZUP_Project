// Projeto AIZUP

#include "CannonBall.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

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
