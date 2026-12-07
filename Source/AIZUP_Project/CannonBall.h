// Projeto AIZUP

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CannonBall.generated.h"

class UStaticMeshComponent;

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

	/** Devolve a esfera (componente de física) */
	FORCEINLINE UStaticMeshComponent* GetBallMesh() const { return BallMesh; }
};
