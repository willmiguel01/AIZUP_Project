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
