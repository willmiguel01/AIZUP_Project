// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "AIZUP_ProjectCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  O personagem do jogador no AIZUP (por enquanto o boneco do template faz o papel do robô).
 *
 *  O que mudamos em relação ao template original:
 *   - A câmera agora é TOP-DOWN: fica no alto, olhando para baixo num ângulo fixo,
 *     e NÃO gira com o mouse. Ela só segue o personagem.
 *   - O movimento (WASD / analógico) é relativo à câmera: "W" sempre anda
 *     para cima da tela, "D" sempre para a direita da tela.
 *
 *  Dica: um arquivo .h ("header") é como o "índice" da classe. Ele diz QUAIS
 *  variáveis e funções existem. O arquivo .cpp diz O QUE cada função faz.
 */
UCLASS(abstract)
class AAIZUP_ProjectCharacter : public ACharacter
{
	GENERATED_BODY()

	/** "Braço" da câmera (Spring Arm): um bastão invisível que segura a câmera longe do personagem */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** A câmera em si, presa na ponta do braço */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

protected:

	// ---------------------------------------------------------------------
	//  Ajustes da câmera top-down
	//
	//  UPROPERTY(EditAnywhere) faz a variável aparecer no painel "Details"
	//  do Blueprint (BP_ThirdPersonCharacter). Assim você pode testar valores
	//  diferentes no editor, sem precisar recompilar o C++.
	// ---------------------------------------------------------------------

	/** Distância da câmera até o personagem (em centímetros; 100 = 1 metro) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera|TopDown", meta = (ClampMin = "200.0", UIMin = "200.0", UIMax = "4000.0"))
	float TopDownArmLength = 1400.0f;

	/** Inclinação da câmera em graus. -90 = olhando reto para baixo. -55 = de cima, mas mostrando um pouco de perspectiva 3D */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera|TopDown", meta = (ClampMin = "-89.0", ClampMax = "-10.0"))
	float TopDownPitch = -55.0f;

	/** Para qual direção a câmera "aponta" no mundo (giro horizontal). 0 = olhando para o eixo X do mundo */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera|TopDown")
	float TopDownYaw = 0.0f;

	/** Campo de visão (FOV) da câmera, em graus. Menor = mais "zoom" */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera|TopDown", meta = (ClampMin = "30.0", ClampMax = "120.0"))
	float TopDownFieldOfView = 60.0f;

	/** Se verdadeiro, a câmera segue o personagem com um leve atraso (fica mais suave) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera|TopDown")
	bool bSmoothCameraFollow = true;

	/** Velocidade com que a câmera "alcança" o personagem. Maior = mais grudada */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera|TopDown", meta = (EditCondition = "bSmoothCameraFollow", ClampMin = "1.0"))
	float CameraFollowSpeed = 8.0f;

	// ---------------------------------------------------------------------
	//  Empurrar bolas de canhão
	// ---------------------------------------------------------------------

	/**
	 *  Força que o robô faz ao empurrar uma bola, aplicada a cada frame de contato.
	 *  A unidade é kg·cm/s²: com 150000, uma bola de 50 kg acelera 3000 cm/s²
	 *  e uma de 150 kg só 1000 cm/s². Quer bolas mais "pesadas"? Diminua aqui.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Push", meta = (ClampMin = "0.0", UIMax = "1000000.0"))
	float PushForce = 150000.0f;

	/** Desliga/liga o empurrão (útil para testar ou para power-ups no futuro) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Push")
	bool bCanPushBalls = true;

	// ---------------------------------------------------------------------
	//  Ações de input (Enhanced Input). Elas são arquivos (assets) na pasta
	//  Content/Input e já vêm configuradas no Blueprint do template.
	// ---------------------------------------------------------------------

	/** Ação de pular (barra de espaço) */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Ação de andar (WASD / analógico esquerdo) */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Ação de olhar com o analógico direito (desligada na câmera top-down) */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Ação de olhar com o mouse (desligada na câmera top-down) */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

public:

	/** Construtor: roda quando o Unreal cria o personagem. Aqui montamos os componentes */
	AAIZUP_ProjectCharacter();

protected:

	/** Roda uma vez quando o jogo começa (quando você aperta Play) */
	virtual void BeginPlay() override;

	/** Liga cada ação de input (andar, pular...) a uma função deste personagem */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	/** Aplica os valores da seção "Camera|TopDown" no braço e na câmera */
	void ApplyTopDownCameraSettings();

	/**
	 *  Chamada pelo Unreal sempre que o personagem BATE em algo bloqueante
	 *  (é o "Event Hit" do Blueprint). Usamos para empurrar as bolas de canhão.
	 */
	virtual void NotifyHit(class UPrimitiveComponent* MyComp, AActor* Other, class UPrimitiveComponent* OtherComp,
		bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

protected:

	/** Chamada quando o jogador aperta WASD / mexe o analógico */
	void Move(const FInputActionValue& Value);

	/** Chamada quando o jogador mexe o mouse / analógico direito */
	void Look(const FInputActionValue& Value);

public:

	/** Faz o personagem andar. Right = esquerda/direita da tela, Forward = cima/baixo da tela */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Girar a câmera. Na câmera top-down isso não faz nada (a câmera é fixa) */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Começa o pulo */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Termina o pulo (soltou o botão) */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	/** Devolve o braço da câmera **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Devolve a câmera **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};
