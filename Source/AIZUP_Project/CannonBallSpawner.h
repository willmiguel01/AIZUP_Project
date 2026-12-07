// Projeto AIZUP

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CannonBallSpawner.generated.h"

class ACannonBall;
class AArena;
class USceneComponent;
class UBillboardComponent;

/**
 *  [ANTIGO - DESLIGADO] Agora as bolas vêm dos CANHÕES (veja Cannon.h).
 *  Este spawner só cria bolas se você ligar "Spawn On Begin Play" no Details.
 *  Pode apagar ele do mapa; deixamos a classe para testes rápidos.
 *
 *  Spawner de teste: quando o jogo começa, cria algumas bolas de canhão
 *  em posições aleatórias ao redor dele.
 *
 *  Como usar: arraste o "Cannon Ball Spawner" do Place Actors / Content Browser
 *  (pasta C++ Classes) para o mapa e aperte Play.
 *
 *  Se existir uma Arena no mapa, as bolas nascem EM CIMA DELA automaticamente
 *  (não importa onde o spawner esteja). Sem arena, nascem ao redor do spawner.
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

	/**
	 *  DESLIGADO por padrão: as bolas agora vêm dos canhões.
	 *  Ligue só se quiser testar com bolas caindo do céu como antes.
	 */
	UPROPERTY(EditAnywhere, Category="Spawner")
	bool bSpawnOnBeginPlay = false;

	/** Qual classe de bola criar. Pode ser a C++ (CannonBall) ou um Blueprint filho dela */
	UPROPERTY(EditAnywhere, Category="Spawner")
	TSubclassOf<ACannonBall> BallClass;

	/** Quantas bolas criar quando o jogo começa */
	UPROPERTY(EditAnywhere, Category="Spawner", meta = (ClampMin = "0", UIMax = "50"))
	int32 BallsToSpawn = 5;

	/** Raio (em cm) do círculo ao redor do spawner onde as bolas aparecem */
	UPROPERTY(EditAnywhere, Category="Spawner", meta = (ClampMin = "0.0"))
	float SpawnRadius = 800.0f;

	/**
	 *  Arena onde as bolas devem nascer. Pode escolher no Details (conta-gotas)
	 *  ou deixar vazio: com "Find Arena Automatically" ligado, o spawner acha a primeira Arena do mapa.
	 */
	UPROPERTY(EditAnywhere, Category="Spawner|Arena")
	AArena* TargetArena = nullptr;

	/** Procurar uma Arena no mapa sozinho quando TargetArena estiver vazio */
	UPROPERTY(EditAnywhere, Category="Spawner|Arena")
	bool bFindArenaAutomatically = true;

	/** Altura (cm) acima do chão da arena onde a bola aparece (ela cai e quica um pouco) */
	UPROPERTY(EditAnywhere, Category="Spawner|Arena", meta = (ClampMin = "0.0"))
	float SpawnHeightAboveArena = 200.0f;

	/** Distância mínima (cm) das bordas da arena para a bola nascer */
	UPROPERTY(EditAnywhere, Category="Spawner|Arena", meta = (ClampMin = "0.0"))
	float ArenaEdgeMargin = 200.0f;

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
