// Projeto AIZUP

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "Cannon.generated.h"

class ACannonBall;
class AArena;
class AImpactWarning;
class USceneComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 *  O CANHÃO do AIZUP: uma torre (cilindro) com um canhão em cima que atira bolas
 *  em ARCO para dentro da arena.
 *
 *  Ciclo de cada tiro (tudo com Timers, sem precisar de Tick para a lógica):
 *
 *    [espera FireInterval] -> PrepareShot: escolhe o alvo, mira e coloca o CÍRCULO VERMELHO
 *          -> [espera WarningTime] -> Fire: cria a bola e joga ela em arco
 *          -> a bola voa FlightTime segundos e cai no meio do círculo (que some)
 *          -> volta para o começo.
 *
 *  Montagem (painel Components), tudo com formas básicas do Unreal:
 *
 *    Root (no chão, é a posição do Actor)
 *     ├─ Tower        (cilindro alto: a elevação/torre)
 *     └─ Turret       (ponto de giro em cima da torre: é ELE que mira)
 *         ├─ TurretBody (esfera: o "corpo" do canhão)
 *         ├─ Barrel     (cilindro deitado: o cano)
 *         └─ Muzzle     (ponto na boca do cano: a bola nasce aqui)
 *
 *  Como usar: arraste "Cannon" (C++ Classes) para o mapa, FORA da arena (ou na borda),
 *  e aperte Play. Ele acha a Arena sozinho. Coloque quantos quiser.
 *
 *  Equivalente em Blueprint: um Actor com Static Meshes, "Set Timer by Event",
 *  "Spawn Actor from Class" e "Set Physics Linear Velocity".
 */
UCLASS()
class ACannon : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	USceneComponent* Root;

	/** A torre/elevação onde o canhão fica */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* Tower;

	/** Ponto de giro do canhão (mira para cima/baixo e para os lados) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USceneComponent* Turret;

	/** "Corpo" redondo do canhão */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* TurretBody;

	/** O cano */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* Barrel;

	/** Boca do cano: onde a bola aparece */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USceneComponent* Muzzle;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* TowerMaterial;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* CannonMaterial;

protected:

	// ---------------------------------------------------------------------
	//  APARÊNCIA (seção "Cannon|Look"). Muda na hora no editor.
	// ---------------------------------------------------------------------

	/** Altura da torre (cm). 500 = 5 metros */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Look", meta = (ClampMin = "0.0"))
	float TowerHeight = 500.0f;

	/** Raio da torre (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Look", meta = (ClampMin = "20.0"))
	float TowerRadius = 150.0f;

	/** Raio do corpo redondo do canhão (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Look", meta = (ClampMin = "10.0"))
	float BodyRadius = 90.0f;

	/** Comprimento do cano (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Look", meta = (ClampMin = "20.0"))
	float BarrelLength = 260.0f;

	/** Raio do cano (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Look", meta = (ClampMin = "5.0"))
	float BarrelRadius = 55.0f;

	/** Cor da torre */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Look")
	FLinearColor TowerColor = FLinearColor(0.25f, 0.22f, 0.2f);

	/** Cor do canhão */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Look")
	FLinearColor CannonColor = FLinearColor(0.03f, 0.03f, 0.035f);

	/** Velocidade com que o cano gira até a mira nova (maior = mais rápido) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Look", meta = (ClampMin = "0.1"))
	float AimSpeed = 4.0f;

	// ---------------------------------------------------------------------
	//  TIRO (seção "Cannon|Firing")
	// ---------------------------------------------------------------------

	/** Liga/desliga o canhão */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Firing")
	bool bCanFire = true;

	/** Classe da bola (a C++ CannonBall ou um Blueprint filho dela) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Firing")
	TSubclassOf<ACannonBall> BallClass;

	/** Espera (s) antes do PRIMEIRO tiro, depois que o jogo começa */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Firing", meta = (ClampMin = "0.0"))
	float FirstShotDelay = 2.0f;

	/** Sorteio extra (s) somado ao primeiro tiro, para vários canhões não atirarem juntos */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Firing", meta = (ClampMin = "0.0"))
	float FirstShotRandomExtra = 3.0f;

	/** Menor intervalo (s) entre um tiro e o próximo aviso */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Firing", meta = (ClampMin = "0.1"))
	float MinFireInterval = 4.0f;

	/** Maior intervalo (s) entre um tiro e o próximo aviso. Igual ao mínimo = ritmo fixo */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Firing", meta = (ClampMin = "0.1"))
	float MaxFireInterval = 7.0f;

	/** Quanto tempo (s) o círculo vermelho aparece ANTES do tiro sair */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Firing", meta = (ClampMin = "0.0"))
	float WarningTime = 1.5f;

	/** Menor tempo de voo da bola (s). Pouco tempo = tiro mais reto e rápido */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Firing", meta = (ClampMin = "0.2"))
	float MinFlightTime = 1.6f;

	/** Maior tempo de voo (s). Muito tempo = arco bem alto ("morteiro") */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Firing", meta = (ClampMin = "0.2"))
	float MaxFlightTime = 2.6f;

	// ---------------------------------------------------------------------
	//  ALVO / ALCANCE (seção "Cannon|Aim")
	// ---------------------------------------------------------------------

	/** Arena onde mirar. Vazio + "Find Arena Automatically" = acha a primeira Arena do mapa */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Aim")
	AArena* TargetArena = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Aim")
	bool bFindArenaAutomatically = true;

	/** Alcance mínimo (cm, medido no chão a partir da torre) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Aim", meta = (ClampMin = "0.0"))
	float MinRange = 500.0f;

	/** Alcance máximo (cm). Pontos da arena mais longe que isso não são escolhidos */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Aim", meta = (ClampMin = "100.0"))
	float MaxRange = 3500.0f;

	/** Distância mínima (cm) das bordas da arena para o alvo */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Aim", meta = (ClampMin = "0.0"))
	float ArenaEdgeMargin = 150.0f;

	/** Chance (0 a 1) de mirar PERTO DO ROBÔ em vez de um ponto qualquer. 0.3 = 30% dos tiros */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Aim", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AimAtPlayerChance = 0.3f;

	/** Quando mira no robô, erra de propósito até esta distância (cm), para dar para fugir */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Aim", meta = (ClampMin = "0.0"))
	float PlayerAimSpread = 250.0f;

	// ---------------------------------------------------------------------
	//  BOLA (seção "Cannon|Ball"): massa e tamanho sorteados a cada tiro
	// ---------------------------------------------------------------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Ball", meta = (ClampMin = "1.0"))
	float MinMassKg = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Ball", meta = (ClampMin = "1.0"))
	float MaxMassKg = 120.0f;

	/** Bolas mais pesadas ficam maiores (raio = 50 cm para 50 kg, cresce com a raiz cúbica) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Ball")
	bool bScaleSizeWithMass = true;

	/** Raio do círculo vermelho = raio da bola x este valor. Também é a área de dano da queda */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Ball", meta = (ClampMin = "1.0"))
	float WarningRadiusMultiplier = 2.5f;

	/** Classe do círculo vermelho (a C++ ImpactWarning ou um Blueprint filho) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Ball")
	TSubclassOf<AImpactWarning> WarningClass;

	/** Escreve no Output Log cada tiro (alvo, massa, tempo de voo) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon|Debug")
	bool bLogShots = true;

public:

	ACannon();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Posiciona torre, corpo e cano conforme as variáveis de "Cannon|Look" */
	UFUNCTION(BlueprintCallable, Category="Cannon")
	void BuildCannon();

	/**
	 *  A CONTA DO TIRO EM ARCO: que velocidade jogar a bola de Start para ela chegar
	 *  em Target depois de FlightTime segundos, só com a gravidade puxando?
	 *  Fica "static" e pública para você poder usar em outros lugares (inimigos, testes...).
	 */
	UFUNCTION(BlueprintPure, Category="Cannon")
	static FVector CalculateLaunchVelocity(const FVector& Start, const FVector& Target, float FlightTime, float GravityZ);

protected:

	virtual void BeginPlay() override;

	/** Pinta torre e canhão (cria os Dynamic Material Instances). Fora do construtor, de propósito */
	void ApplyColors();

	/** Agenda o próximo PrepareShot daqui a Delay segundos ("Set Timer by Event", sem Looping) */
	void ScheduleNextShot(float Delay);

	/** Passo 1: escolhe alvo/massa/tempo, mira e mostra o círculo vermelho */
	void PrepareShot();

	/** Passo 2 (WarningTime depois): cria a bola na boca do cano e atira */
	void Fire();

	/** Sorteia um ponto na arena dentro do alcance (ou perto do robô) */
	FVector ChooseTargetPoint() const;

	/** Altura do chão da arena agora (ela pode ter afundado) */
	float GetArenaFloorZ() const;

private:

	FTimerHandle ShotTimerHandle;

	/** Rotação que o cano está tentando alcançar (o Tick gira aos poucos até ela) */
	FRotator DesiredAimRotation = FRotator(20.0f, 0.0f, 0.0f);

	// --- Dados do tiro que está sendo preparado (entre PrepareShot e Fire) ---
	FVector PendingTarget = FVector::ZeroVector;
	float PendingMassKg = 50.0f;
	float PendingRadius = 50.0f;
	float PendingFlightTime = 2.0f;

	UPROPERTY(Transient)
	AImpactWarning* PendingWarning = nullptr;
};
