// Copyright Epic Games, Inc. All Rights Reserved.

#include "AIZUP_ProjectCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "AIZUP_Project.h"
#include "CannonBall.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

AAIZUP_ProjectCharacter::AAIZUP_ProjectCharacter()
{
	// Tamanho da cápsula de colisão (raio, meia-altura). É ela que bate nas coisas,
	// não o boneco visual.
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	// O personagem NÃO gira junto com o controle/mouse.
	// Quem decide para onde ele olha é o movimento (veja bOrientRotationToMovement abaixo).
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// --- Movimento ---
	// GetCharacterMovement() devolve o componente que cuida de andar, pular, cair...
	// bOrientRotationToMovement = o robô vira o "rosto" para a direção em que está andando.
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 720.0f, 0.0f); // quão rápido ele vira (graus por segundo)

	// Dica: esses valores também podem ser mudados no Blueprint, sem recompilar.
	GetCharacterMovement()->JumpZVelocity = 500.f;              // força do pulo
	GetCharacterMovement()->AirControl = 0.35f;                 // quanto dá para controlar no ar (0 a 1)
	GetCharacterMovement()->MaxWalkSpeed = 500.f;               // velocidade máxima andando (cm/s)
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;          // velocidade mínima com analógico
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f; // quão rápido ele freia ao soltar a tecla
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// O CharacterMovement já tem um "empurrão automático" de objetos com física.
	// Desligamos ele para que só o NOSSO código (NotifyHit, lá embaixo) empurre as bolas.
	// Assim fica fácil de entender e de ajustar pela variável PushForce.
	GetCharacterMovement()->bEnablePhysicsInteraction = false;

	// --- Câmera top-down ---
	// CreateDefaultSubobject cria um "componente" (uma peça) dentro do personagem.
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent); // prende o braço no personagem: ele vai junto quando o robô anda

	// Criamos a câmera e prendemos na ponta do braço.
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Aplica ângulo, distância etc. (a mesma função roda de novo no BeginPlay)
	ApplyTopDownCameraSettings();

	// Observação: a malha (o boneco) e a animação são definidas no Blueprint
	// BP_ThirdPersonCharacter, e não aqui no C++.
}

void AAIZUP_ProjectCharacter::BeginPlay()
{
	// "Super::" chama a versão da classe-mãe (ACharacter). Quase sempre
	// precisamos fazer isso primeiro, senão a parte do Unreal não roda.
	Super::BeginPlay();

	// Por que aplicar de novo aqui? O Blueprint do template salvou os valores
	// da câmera antiga (atrás do personagem). Reaplicando no início do jogo,
	// garantimos que vale o que está na seção "Camera|TopDown".
	ApplyTopDownCameraSettings();

	// Mesmo motivo: se o Blueprint tiver salvo o empurrão automático ligado, desligamos aqui.
	GetCharacterMovement()->bEnablePhysicsInteraction = false;

	// Começa com a vida cheia e mostra na tela.
	CurrentHealth = MaxHealth;
	bIsBroken = false;
	ShowHealthOnScreen();
}

// =====================================================================
//  VIDA
// =====================================================================

float AAIZUP_ProjectCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	// Já quebrado, sem dano, ou ainda "piscando" do último dano: ignora.
	const float Now = GetWorld()->GetTimeSeconds();
	if (bIsBroken || DamageAmount <= 0.0f || Now < NextDamageAllowedTime)
	{
		return 0.0f;
	}

	// Deixa a classe-mãe fazer a parte dela (ela dispara o "Event AnyDamage" do Blueprint).
	const float Damage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (Damage <= 0.0f)
	{
		return 0.0f;
	}

	NextDamageAllowedTime = Now + DamageCooldown;

	// Tira a vida, sem deixar ficar negativa (nó "Clamp").
	CurrentHealth = FMath::Clamp(CurrentHealth - Damage, 0.0f, MaxHealth);

	UE_LOG(LogTemp, Warning, TEXT("Robô levou %.0f de dano de %s. Vida: %.0f / %.0f"),
		Damage, *GetNameSafe(DamageCauser), CurrentHealth, MaxHealth);

	if (GEngine != nullptr)
	{
		GEngine->AddOnScreenDebugMessage(-1, 1.5f, FColor::Red, FString::Printf(TEXT("AI! -%.0f de vida"), Damage));
	}

	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
	ShowHealthOnScreen();

	if (CurrentHealth <= 0.0f)
	{
		HandleBroken();
	}

	return Damage;
}

float AAIZUP_ProjectCharacter::Heal(float Amount)
{
	if (bIsBroken || Amount <= 0.0f)
	{
		return 0.0f;
	}

	const float OldHealth = CurrentHealth;
	CurrentHealth = FMath::Min(CurrentHealth + Amount, MaxHealth); // nunca passa do máximo
	const float Healed = CurrentHealth - OldHealth;

	if (Healed > 0.0f)
	{
		OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
		ShowHealthOnScreen();
	}

	return Healed;
}

void AAIZUP_ProjectCharacter::HandleBroken()
{
	// "DoOnce"
	if (bIsBroken)
	{
		return;
	}
	bIsBroken = true;

	UE_LOG(LogTemp, Error, TEXT("GAME OVER! O robô quebrou."));
	if (GEngine != nullptr)
	{
		GEngine->AddOnScreenDebugMessage(-1, 10.0f, FColor::Red, TEXT("GAME OVER! O robô quebrou."), true, FVector2D(2.0f, 2.0f));
	}

	// O robô para: sem andar ("Disable Movement") e sem receber os comandos do teclado ("Disable Input").
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		DisableInput(PC);
	}

	OnRobotBroken.Broadcast();
}

void AAIZUP_ProjectCharacter::ShowHealthOnScreen() const
{
	if (!bShowHealthOnScreen || GEngine == nullptr)
	{
		return;
	}

	// Barrinha de texto com 10 "quadradinhos".
	const int32 Filled = FMath::Clamp(FMath::RoundToInt(GetHealthPercent() * 10.0f), 0, 10);
	FString Bar;
	for (int32 Index = 0; Index < 10; ++Index)
	{
		Bar += (Index < Filled) ? TEXT("#") : TEXT("-");
	}

	// Cor: verde com bastante vida, amarelo na metade, vermelho perto do fim.
	const float Percent = GetHealthPercent();
	const FColor Color = Percent > 0.6f ? FColor::Green : (Percent > 0.3f ? FColor::Yellow : FColor::Red);

	// Mesma "chave" sempre (2000 + ID): a mensagem é substituída, não empilha.
	// Tempo bem grande: ela fica na tela até a próxima mudança.
	const uint64 Key = 2000 + GetUniqueID();
	GEngine->AddOnScreenDebugMessage(Key, 100000.0f, Color,
		FString::Printf(TEXT("Vida do robô: [%s] %.0f / %.0f"), *Bar, CurrentHealth, MaxHealth));
}

void AAIZUP_ProjectCharacter::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
	bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	// Primeiro deixa a classe-mãe fazer a parte dela (isso também dispara o "Event Hit" do Blueprint).
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

	// Branch: se empurrar está desligado, para aqui.
	if (!bCanPushBalls)
	{
		return;
	}

	// Cast: "o Actor em que eu bati é uma bola de canhão?"
	// Se for, Ball aponta para ela. Se não for (parede, chão...), Ball fica nullptr e saímos.
	ACannonBall* Ball = Cast<ACannonBall>(Other);
	if (Ball == nullptr)
	{
		return;
	}

	// Só empurra se fomos NÓS que andamos contra a bola (e não a bola que rolou contra nós).
	if (!bSelfMoved)
	{
		return;
	}

	// HitNormal é uma seta que sai da bola e aponta para o robô.
	// Invertendo (-), temos a direção "do robô para a bola": é para lá que a bola deve ir.
	FVector PushDirection = -HitNormal;
	PushDirection.Z = 0.0f; // só no chão (sem empurrar para cima ou para baixo)

	// Se o robô estiver em cima da bola, a direção horizontal é quase zero: não empurra.
	if (PushDirection.IsNearlyZero())
	{
		return;
	}
	PushDirection.Normalize();

	// Quanto o robô está realmente indo NA DIREÇÃO da bola?
	// O "produto escalar" (Dot) dá 1 se for de frente, 0 se for de lado, negativo se for se afastando.
	// Assim, encostar de raspão empurra pouco, e ir de frente empurra com força total.
	const FVector MoveDirection = GetVelocity().GetSafeNormal2D();
	const float Alignment = FVector::DotProduct(MoveDirection, PushDirection);

	// Quando o robô para encostado na bola, a velocidade cai para quase zero.
	// Então também consideramos a direção que o jogador está APERTANDO (WASD).
	const FVector InputDirection = GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	const float InputAlignment = FVector::DotProduct(InputDirection, PushDirection);

	// FMath::Max pega o maior dos dois; Clamp prende o valor entre 0 e 1.
	const float PushAmount = FMath::Clamp(FMath::Max(Alignment, InputAlignment), 0.0f, 1.0f);
	if (PushAmount <= 0.0f)
	{
		return;
	}

	// Chama a função da bola. Ela usa FORÇA, então a massa da bola faz diferença.
	Ball->Push(PushDirection, PushForce * PushAmount);
}

void AAIZUP_ProjectCharacter::ApplyTopDownCameraSettings()
{
	// Proteção: se por algum motivo os componentes não existem, não faz nada.
	if (CameraBoom == nullptr || FollowCamera == nullptr)
	{
		return;
	}

	// Distância entre a câmera e o personagem.
	CameraBoom->TargetArmLength = TopDownArmLength;

	// Na câmera do template, o braço girava junto com o mouse (bUsePawnControlRotation).
	// Na top-down queremos um ângulo FIXO, então desligamos isso...
	CameraBoom->bUsePawnControlRotation = false;
	CameraBoom->bInheritPitch = false;
	CameraBoom->bInheritYaw = false;
	CameraBoom->bInheritRoll = false;

	// ...e dizemos que a rotação do braço é "absoluta" (em relação ao mundo).
	// Assim, quando o robô vira, a câmera NÃO vira junto.
	CameraBoom->SetUsingAbsoluteRotation(true);
	// Com rotação absoluta, a rotação "relativa" passa a valer como rotação no mundo.
	CameraBoom->SetRelativeRotation(FRotator(TopDownPitch, TopDownYaw, 0.0f)); // FRotator(Pitch, Yaw, Roll)

	// O Spring Arm normalmente encolhe quando algo fica entre a câmera e o personagem.
	// Vista de cima isso faria a câmera "pular" quando passar por baixo de algo, então desligamos.
	CameraBoom->bDoCollisionTest = false;

	// Atraso suave da câmera ao seguir o personagem.
	CameraBoom->bEnableCameraLag = bSmoothCameraFollow;
	CameraBoom->CameraLagSpeed = CameraFollowSpeed;

	// Campo de visão.
	FollowCamera->SetFieldOfView(TopDownFieldOfView);
}

void AAIZUP_ProjectCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Cast<> tenta "converter" o componente de input para o tipo Enhanced Input.
	// Se der certo, o if entra; se não, cai no else e mostra um erro no log.
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {

		// Pular: Started = apertou o botão, Completed = soltou.
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Andar: Triggered = roda a cada frame enquanto a tecla estiver apertada.
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AAIZUP_ProjectCharacter::Move);

		// Olhar (mouse / analógico direito). Continua ligado, mas DoLook ignora
		// na câmera top-down. Deixamos aqui para usar no futuro (ex.: mirar).
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AAIZUP_ProjectCharacter::Look);
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AAIZUP_ProjectCharacter::Look);
	}
	else
	{
		UE_LOG(LogAIZUP_Project, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AAIZUP_ProjectCharacter::Move(const FInputActionValue& Value)
{
	// O input de andar é um vetor 2D: X = esquerda(-1)/direita(+1), Y = trás(-1)/frente(+1).
	// Ex.: apertar W dá (0, 1); apertar W + D dá (1, 1).
	FVector2D MovementVector = Value.Get<FVector2D>();

	DoMove(MovementVector.X, MovementVector.Y);
}

void AAIZUP_ProjectCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AAIZUP_ProjectCharacter::DoMove(float Right, float Forward)
{
	// Movimento RELATIVO À CÂMERA:
	// Pegamos só o giro horizontal (Yaw) da câmera e ignoramos a inclinação (Pitch).
	// Se usássemos o Pitch, "frente" apontaria para dentro do chão!
	const float CameraYaw = (CameraBoom != nullptr) ? CameraBoom->GetComponentRotation().Yaw : TopDownYaw;
	const FRotator YawRotation(0.0f, CameraYaw, 0.0f);

	// A partir desse giro calculamos duas setas (vetores de tamanho 1) no chão:
	//  - ForwardDirection: "para cima da tela"
	//  - RightDirection:   "para a direita da tela"
	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	// AddMovementInput diz ao CharacterMovement: "ande nesta direção com esta força".
	// Ele cuida de aceleração, velocidade máxima, colisão com paredes, etc.
	AddMovementInput(ForwardDirection, Forward);
	AddMovementInput(RightDirection, Right);
}

void AAIZUP_ProjectCharacter::DoLook(float Yaw, float Pitch)
{
	// Câmera top-down tem ângulo fixo: de propósito, o mouse não gira nada.
	// (Mais tarde podemos usar o mouse para mirar ou girar o robô.)
}

void AAIZUP_ProjectCharacter::DoJumpStart()
{
	Jump();
}

void AAIZUP_ProjectCharacter::DoJumpEnd()
{
	StopJumping();
}
