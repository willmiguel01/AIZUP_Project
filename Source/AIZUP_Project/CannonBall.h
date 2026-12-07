// Projeto AIZUP

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CannonBall.generated.h"

class UStaticMeshComponent;
class AImpactWarning;

/**
 *  Bola de canhão do AIZUP.
 *
 *  É um Actor simples: uma esfera que SIMULA FÍSICA (cai, rola, bate nas coisas).
 *  O robô empurra a bola encostando nela (veja NotifyHit no personagem).
 *
 *  A massa é configurável e já fica pronta para o próximo passo do jogo:
 *  a arena vai somar a massa das bolas em cima dela para decidir se afunda.
 *
 *  Equivalente em Blueprint: criar um Blueprint Class do tipo "Actor",
 *  adicionar um componente Static Mesh (Sphere) e marcar "Simulate Physics".
 */
UCLASS()
class ACannonBall : public AActor
{
	GENERATED_BODY()

	/** A esfera visível. Ela é também o corpo de colisão e de física da bola. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* BallMesh;

protected:

	// ---------------------------------------------------------------------
	//  Variáveis da bola. Aparecem no painel Details (seção "Cannon Ball"),
	//  tanto na bola colocada no mapa quanto num Blueprint filho desta classe.
	// ---------------------------------------------------------------------

	/** Massa da bola em kg. Mais pesada = mais difícil de empurrar (e, no futuro, pesa mais na arena) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon Ball", meta = (ClampMin = "1.0", UIMax = "1000.0"))
	float MassKg = 50.0f;

	/** Raio da bola em cm (100 cm = 1 metro). A esfera básica do Unreal tem raio 50 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon Ball", meta = (ClampMin = "5.0", UIMax = "300.0"))
	float Radius = 50.0f;

	/** "Freio" do movimento em linha reta. 0 = rola para sempre; maior = para mais rápido */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon Ball|Physics", meta = (ClampMin = "0.0"))
	float LinearDamping = 0.3f;

	/** "Freio" do giro da bola */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon Ball|Physics", meta = (ClampMin = "0.0"))
	float AngularDamping = 0.5f;

	// ---------------------------------------------------------------------
	//  DANO no robô (seção "Cannon Ball|Damage").
	//  Duas formas de machucar:
	//   1) QUEDA: a bola atirada pelo canhão cai e o robô está DENTRO do círculo vermelho.
	//   2) PANCADA: em qualquer momento, a bola bate no robô MUITO rápida
	//      (ex.: caiu direto nele, ou veio rolando ladeira abaixo).
	//  Bola só rolando devagar (empurrada pelo robô) NÃO machuca.
	// ---------------------------------------------------------------------

	/** Dano da QUEDA em cima do robô (dentro do círculo vermelho), para uma bola de ReferenceMassKg */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon Ball|Damage", meta = (ClampMin = "0.0"))
	float LandingDamage = 25.0f;

	/** Dano da PANCADA (bola rápida batendo no robô), para uma bola de ReferenceMassKg */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon Ball|Damage", meta = (ClampMin = "0.0"))
	float HitDamage = 15.0f;

	/** Velocidade mínima (cm/s) para a pancada machucar. Abaixo disso a bola só empurra */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon Ball|Damage", meta = (ClampMin = "0.0"))
	float MinHitSpeed = 900.0f;

	/** Se verdadeiro, bola mais pesada machuca mais (dano x massa / ReferenceMassKg) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon Ball|Damage")
	bool bScaleDamageWithMass = true;

	/** Massa (kg) em que o dano é exatamente LandingDamage / HitDamage */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cannon Ball|Damage", meta = (ClampMin = "1.0", EditCondition = "bScaleDamageWithMass"))
	float ReferenceMassKg = 60.0f;

	// ---------------------------------------------------------------------
	//  Estado do voo (só leitura, aparece no Details durante o Play)
	// ---------------------------------------------------------------------

	/** Verdadeiro enquanto a bola está voando depois de sair do canhão (até a primeira batida) */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Cannon Ball|State")
	bool bInFlight = false;

	/** Raio (cm) da área de dano da queda = raio do círculo vermelho */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Cannon Ball|State")
	float LandingRadius = 0.0f;

	/** O círculo vermelho desta bola. Some quando ela cai */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Cannon Ball|State")
	AImpactWarning* WarningMarker = nullptr;

public:

	/** Construtor: monta os componentes da bola */
	ACannonBall();

	/**
	 *  Roda no EDITOR sempre que você coloca a bola no mapa ou muda um valor no Details,
	 *  e também quando a bola é criada durante o jogo.
	 *  (É o "Construction Script" do Blueprint.)
	 */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Aplica massa, tamanho e amortecimento no componente de física */
	UFUNCTION(BlueprintCallable, Category="Cannon Ball")
	void ApplyBallSettings();

	/**
	 *  Empurra a bola numa direção. Usa FORÇA, então a massa importa:
	 *  a mesma força move uma bola leve rápido e uma pesada devagar.
	 *  Chamada pelo robô a cada frame enquanto ele está encostado empurrando.
	 */
	UFUNCTION(BlueprintCallable, Category="Cannon Ball")
	void Push(const FVector& Direction, float Force);

	/** Muda a massa (por exemplo, para o spawner sortear bolas de pesos diferentes) */
	UFUNCTION(BlueprintCallable, Category="Cannon Ball")
	void SetMassKg(float NewMassKg);

	/** Devolve a massa em kg. Será usada pela arena para somar o peso */
	UFUNCTION(BlueprintPure, Category="Cannon Ball")
	float GetMassKg() const { return MassKg; }

	/** Muda o raio (tamanho) da bola */
	UFUNCTION(BlueprintCallable, Category="Cannon Ball")
	void SetRadius(float NewRadius);

	/** Raio da bola em cm */
	UFUNCTION(BlueprintPure, Category="Cannon Ball")
	float GetRadius() const { return Radius; }

	/**
	 *  Chamada pelo CANHÃO logo depois de criar a bola: joga a bola com uma velocidade inicial.
	 *  Durante o voo o "freio do ar" (damping) fica desligado, para a bola cair EXATAMENTE
	 *  onde o canhão calculou (no meio do círculo vermelho).
	 *   Velocity     = velocidade inicial (cm/s), calculada pelo canhão
	 *   InLandingRadius = raio do círculo vermelho (área de dano da queda)
	 *   InWarning    = o círculo vermelho, para a bola apagar quando cair
	 */
	UFUNCTION(BlueprintCallable, Category="Cannon Ball")
	void LaunchFromCannon(const FVector& Velocity, float InLandingRadius, AImpactWarning* InWarning);

	/** Verdadeiro enquanto a bola está no ar, saindo do canhão */
	UFUNCTION(BlueprintPure, Category="Cannon Ball")
	bool IsInFlight() const { return bInFlight; }

	/** Devolve a esfera (componente de física) */
	FORCEINLINE UStaticMeshComponent* GetBallMesh() const { return BallMesh; }

protected:

	virtual void BeginPlay() override;

	/** Também apaga o círculo vermelho se a bola sumir antes de cair */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 *  Chamada quando a FÍSICA da bola bate em algo (é o "Event Hit" / "On Component Hit" do Blueprint).
	 *  Precisa ser UFUNCTION para poder ser ligada com AddDynamic (o "Bind Event" do Blueprint).
	 */
	UFUNCTION()
	void OnBallHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	/** Primeira batida depois do tiro: apaga o aviso, religa o freio e machuca quem estiver no círculo */
	void HandleLanding();

	/** Dano ajustado pela massa (se bScaleDamageWithMass estiver ligado) */
	float GetScaledDamage(float BaseDamage) const;
};
