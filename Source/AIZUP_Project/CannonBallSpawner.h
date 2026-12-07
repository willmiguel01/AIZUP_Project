// Projeto AIZUP

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CannonBallSpawner.generated.h"

class ACannonBall;
class USceneComponent;
class UBillboardComponent;

/**
 *  Spawner de teste: quando o jogo começa, cria algumas bolas de canhão
 *  em posições aleatórias ao redor dele.
 *
 *  Como usar: arraste o "Cannon Ball Spawner" do Place Actors / Content Browser
 *  (pasta C++ Classes) para o mapa, um pouco acima do chão, e aperte Play.
 *
 *  Mais tarde este mesmo Actor pode virar o "canhão" de verdade, disparando bolas.
 */
UCLASS()
class ACannonBallSpawner : public AActor
{
	GENERATED_BODY()

	/** Ponto de origem do spawner (só uma posição no mundo) */
	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	USceneComponent* Root;

#if WITH_EDITORONLY_DATA
	/** Um ícone que só aparece no editor, para você achar o spawner no mapa */
	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	UBillboardComponent* EditorIcon;
#endif

protected:

	/** Qual classe de bola criar. Pode ser a C++ (CannonBall) ou um Blueprint filho dela */
	UPROPERTY(EditAnywhere, Category="Spawner")
	TSubclassOf<ACannonBall> BallClass;

	/** Quantas bolas criar quando o jogo começa */
	UPROPERTY(EditAnywhere, Category="Spawner", meta = (ClampMin = "0", UIMax = "50"))
	int32 BallsToSpawn = 5;

	/** Raio (em cm) do círculo ao redor do spawner onde as bolas aparecem */
	UPROPERTY(EditAnywhere, Category="Spawner", meta = (ClampMin = "0.0"))
	float SpawnRadius = 800.0f;

	/** Massa mínima sorteada para cada bola (kg) */
	UPROPERTY(EditAnywhere, Category="Spawner|Ball", meta = (ClampMin = "1.0"))
	float MinMassKg = 30.0f;

	/** Massa máxima sorteada para cada bola (kg). Igual à mínima = todas com o mesmo peso */
	UPROPERTY(EditAnywhere, Category="Spawner|Ball", meta = (ClampMin = "1.0"))
	float MaxMassKg = 120.0f;

	/** Se verdadeiro, bolas mais pesadas também ficam maiores (ajuda a "ver" o peso) */
	UPROPERTY(EditAnywhere, Category="Spawner|Ball")
	bool bScaleSizeWithMass = true;

public:

	ACannonBallSpawner();

	/** Cria UMA bola numa posição aleatória. Pode ser chamada também por Blueprint */
	UFUNCTION(BlueprintCallable, Category="Spawner")
	ACannonBall* SpawnBall();

protected:

	/** Roda quando o jogo começa: cria as bolas iniciais */
	virtual void BeginPlay() override;
};
