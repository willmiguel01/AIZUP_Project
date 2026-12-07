// Projeto AIZUP

#include "ImpactWarning.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

// O cilindro básico do Unreal (/Engine/BasicShapes/Cylinder) tem 100 cm de diâmetro,
// 100 cm de altura e o pivô no CENTRO. Usamos isso para calcular a escala.
static constexpr float BasicCylinderSize = 100.0f;

AImpactWarning::AImpactWarning()
{
	// Precisa de Tick: o disco de dentro cresce e a luz pulsa a cada frame.
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// Função "lambda": uma mini-função criada aqui dentro para não repetir o mesmo código
	// para os dois discos. Pense nela como uma "Macro" do Blueprint.
	auto SetupDisc = [&](UStaticMeshComponent* Disc)
	{
		Disc->SetupAttachment(Root);
		if (CylinderMesh.Succeeded())
		{
			Disc->SetStaticMesh(CylinderMesh.Object);
		}
		if (BasicMaterial.Succeeded())
		{
			Disc->SetMaterial(0, BasicMaterial.Object);
		}
		// O aviso é só visual: NADA bate nele (nem a bola, nem o robô).
		Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Disc->SetGenerateOverlapEvents(false);
		// Sem sombra (ele é um "adesivo" no chão).
		Disc->SetCastShadow(false);
	};

	OuterDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OuterDisc"));
	SetupDisc(OuterDisc);

	InnerDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("InnerDisc"));
	SetupDisc(InnerDisc);

	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(Root);
	GlowLight->SetCastShadows(false);
	GlowLight->SetIntensityUnits(ELightUnits::Candelas);
	GlowLight->SetLightColor(FLinearColor(1.0f, 0.05f, 0.02f));
}

void AImpactWarning::BeginPlay()
{
	Super::BeginPlay();

	// Cria uma cópia "editável" do material em cada disco para pintar de vermelho.
	// Em Blueprint: "Create Dynamic Material Instance" + "Set Vector Parameter Value" (parâmetro "Color").
	OuterMaterial = OuterDisc->CreateDynamicMaterialInstance(0);
	InnerMaterial = InnerDisc->CreateDynamicMaterialInstance(0);
	if (OuterMaterial != nullptr)
	{
		OuterMaterial->SetVectorParameterValue(TEXT("Color"), OuterColor);
	}
	if (InnerMaterial != nullptr)
	{
		InnerMaterial->SetVectorParameterValue(TEXT("Color"), InnerColor);
	}

	ApplySize(InnerStartScale);
}

void AImpactWarning::StartWarning(float Radius, float Duration)
{
	WarningRadius = FMath::Max(10.0f, Radius);
	WarningDuration = FMath::Max(0.1f, Duration);
	Elapsed = 0.0f;

	ApplySize(InnerStartScale);

	// Rede de segurança: "Set Life Span". Se a bola se perder e nunca bater no chão,
	// o aviso some sozinho depois do tempo previsto + alguns segundos.
	SetLifeSpan(WarningDuration + ExtraLifeSeconds);
}

void AImpactWarning::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Elapsed += DeltaSeconds;

	// Alpha vai de 0 (aviso acabou de aparecer) até 1 (a bola está chegando).
	// É como o "Alpha" de uma Timeline indo de 0 a 1.
	const float Alpha = FMath::Clamp(Elapsed / WarningDuration, 0.0f, 1.0f);

	// O disco de dentro cresce do tamanho inicial até o círculo inteiro (nó "Lerp").
	ApplySize(FMath::Lerp(InnerStartScale, 1.0f, Alpha));

	// A luz pulsa, e cada vez MAIS RÁPIDO conforme a bola chega.
	// Somamos a "fase" frame a frame (velocidade x tempo) para a onda não dar saltos.
	const float PulseSpeed = FMath::Lerp(PulseSpeedStart, PulseSpeedEnd, Alpha);
	PulsePhase += PulseSpeed * DeltaSeconds * 2.0f * PI;

	// Seno vai de -1 a 1; transformamos em 0 a 1 com (x + 1) / 2.
	const float Wave = (FMath::Sin(PulsePhase) + 1.0f) * 0.5f;
	if (GlowLight != nullptr)
	{
		// Começa fraca e vai ficando mais forte perto do impacto.
		GlowLight->SetIntensity(GlowIntensity * (0.3f + 0.7f * Alpha) * (0.4f + 0.6f * Wave));
	}

	// O disco de dentro também "pisca" um pouco (fica mais escuro e mais claro).
	if (InnerMaterial != nullptr)
	{
		InnerMaterial->SetVectorParameterValue(TEXT("Color"), InnerColor * (0.6f + 0.4f * Wave));
	}
}

void AImpactWarning::ApplySize(float InnerAlpha)
{
	const float Diameter = WarningRadius * 2.0f;

	// Escala = tamanho desejado / tamanho do cilindro básico.
	// Z bem pequeno = o cilindro vira um "disco".
	const float ThicknessScale = DiscThickness / BasicCylinderSize;

	// O pivô do cilindro é no centro, então subimos meia espessura para ele ficar
	// "deitado" em cima do chão. O disco de dentro fica 1 cm mais alto para aparecer por cima.
	if (OuterDisc != nullptr)
	{
		OuterDisc->SetRelativeScale3D(FVector(Diameter / BasicCylinderSize, Diameter / BasicCylinderSize, ThicknessScale));
		OuterDisc->SetRelativeLocation(FVector(0.0f, 0.0f, DiscThickness * 0.5f));
	}

	if (InnerDisc != nullptr)
	{
		const float InnerDiameter = Diameter * FMath::Clamp(InnerAlpha, 0.01f, 1.0f);
		InnerDisc->SetRelativeScale3D(FVector(InnerDiameter / BasicCylinderSize, InnerDiameter / BasicCylinderSize, ThicknessScale));
		InnerDisc->SetRelativeLocation(FVector(0.0f, 0.0f, DiscThickness * 0.5f + 1.0f));
	}

	if (GlowLight != nullptr)
	{
		GlowLight->SetRelativeLocation(FVector(0.0f, 0.0f, GlowHeight));
		// O alcance da luz acompanha o tamanho do círculo.
		GlowLight->SetAttenuationRadius(WarningRadius * 2.5f + GlowHeight);
	}
}
