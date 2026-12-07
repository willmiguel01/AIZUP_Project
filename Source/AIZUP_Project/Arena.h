// Projeto AIZUP

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "Arena.generated.h"

class AArena;
class ACannonBall;
class UBoxComponent;
class USceneComponent;
class UStaticMeshComponent;

/**
 *  "Evento" que a arena dispara quando uma bola cai para fora.
 *  Em Blueprint ele aparece como um Event Dispatcher: no Level Blueprint (ou em outro BP)
 *  você pode usar "Bind Event to On Ball Fell Out" para, por exemplo, somar pontos.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBallFellOut, AArena*, Arena, ACannonBall*, Ball);

/**
 *  A arena do AIZUP: um chão quadrado/retangular com bordas baixas que têm ABERTURAS,
 *  por onde o robô empurra as bolas de canhão para fora.
 *
 *  Tudo é montado com o cubo básico do próprio Unreal (/Engine/BasicShapes/Cube),
 *  então não precisa de nenhum modelo 3D externo.
 *
 *  Visto de cima (cada lado tem 2 pedaços de parede, um buraco no meio e buracos nos cantos):
 *
 *          canto   parede    MEIO    parede   canto
 *            .   ========    ....   ========    .
 *            =                                  =
 *            =                                  =
 *            .            (chão da arena)       .
 *            =                                  =
 *            =                                  =
 *            .   ========    ....   ========    .
 *
 *  Organização dos componentes (é o que você vê no painel Components):
 *
 *    Root (fica parado)
 *     └─ PlatformRoot   <- TUDO que vai afundar fica pendurado aqui (próximo passo do jogo)
 *         ├─ Floor       (o chão)
 *         ├─ Wall_0..7   (os 8 pedaços de borda)
 *         └─ ArenaZone   (caixa que MOSTRA no editor a área onde a bola conta como "dentro")
 *
 *  Equivalente em Blueprint: um Blueprint Actor com vários Static Mesh (Cube) e um Box Collision,
 *  posicionados pelo Construction Script.
 */
UCLASS()
class AArena : public AActor
{
	GENERATED_BODY()

	/** Ponto fixo do Actor. Fica parado mesmo quando a plataforma afundar */
	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	USceneComponent* Root;

	/** "Pai" de tudo que afunda. No próximo passo vamos mover só ESTE componente para baixo */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USceneComponent* PlatformRoot;

	/** O chão da arena (um cubo achatado) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* Floor;

	/** Os pedaços de borda. São 8: 2 por lado (deixando o buraco do meio entre eles) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TArray<UStaticMeshComponent*> Walls;

	/**
	 *  Caixa do tamanho da área "dentro da arena". Ela é só um GUIA VISUAL no editor
	 *  (linhas azuis): não tem colisão e não aparece no jogo. Quem decide se a bola
	 *  está dentro é a função IsBallInside, que confere a posição da bola por conta.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UBoxComponent* ArenaZone;

protected:

	// ---------------------------------------------------------------------
	//  Tamanho e formato. Aparecem no Details (seção "Arena") e a arena
	//  se redesenha na hora quando você muda um valor no editor.
	// ---------------------------------------------------------------------

	/** Tamanho do chão em cm (X = comprimento, Y = largura). 2000 = 20 metros */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena", meta = (ClampMin = "300.0"))
	FVector2D ArenaSize = FVector2D(2000.0f, 2000.0f);

	/** Espessura do chão em cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena", meta = (ClampMin = "5.0"))
	float FloorThickness = 50.0f;

	/** Altura da borda em cm. Baixa o suficiente para ver por cima, alta o bastante para segurar a bola */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Walls", meta = (ClampMin = "0.0"))
	float WallHeight = 60.0f;

	/** Grossura da borda em cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Walls", meta = (ClampMin = "5.0"))
	float WallThickness = 40.0f;

	/** Largura do buraco no MEIO de cada lado (cm). 0 = sem buraco no meio */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Walls", meta = (ClampMin = "0.0"))
	float MiddleGapWidth = 400.0f;

	/** Tamanho do buraco em cada CANTO (cm, medido a partir da quina). 0 = cantos fechados */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Walls", meta = (ClampMin = "0.0"))
	float CornerGapWidth = 300.0f;

	/** Altura da área de "dentro" (cm acima do chão). Bola acima disso conta como fora */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Detection", meta = (ClampMin = "50.0"))
	float ZoneHeight = 500.0f;

	/** De quanto em quanto tempo (segundos) a arena confere onde estão as bolas */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Detection", meta = (ClampMin = "0.02"))
	float CheckInterval = 0.1f;

	/** Mostrar um aviso amarelo na tela quando uma bola cai (além do Output Log) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Detection")
	bool bShowOnScreenMessages = true;

	/** Se verdadeiro, a bola que cair para fora some depois de alguns segundos */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Detection")
	bool bDestroyBallsThatFallOut = true;

	/** Quantos segundos esperar antes de sumir com a bola que caiu */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Detection", meta = (ClampMin = "0.1", EditCondition = "bDestroyBallsThatFallOut"))
	float DestroyDelay = 3.0f;

	// ---------------------------------------------------------------------
	//  Estado do jogo (só leitura: você vê os valores no Details durante o Play)
	// ---------------------------------------------------------------------

	/** Bolas que estão em cima da arena agora. O PESO delas vai fazer a arena afundar */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Arena|State")
	TArray<ACannonBall*> BallsOnArena;

	/** Quantas bolas o jogador já jogou para fora */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Arena|State")
	int32 BallsKnockedOut = 0;

public:

	/** Disparado sempre que uma bola cai para fora da arena */
	UPROPERTY(BlueprintAssignable, Category="Arena")
	FOnBallFellOut OnBallFellOut;

	AArena();

	/** Roda no editor a cada mudança (Construction Script): monta chão e bordas */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Posiciona e escala o chão, as bordas e a caixa de detecção conforme as variáveis */
	UFUNCTION(BlueprintCallable, Category="Arena")
	void BuildArena();

	/**
	 *  Devolve um ponto aleatório em cima do chão (no mundo), longe das bordas.
	 *  EdgeMargin = distância mínima (cm) até a borda. O spawner usa isso.
	 */
	UFUNCTION(BlueprintPure, Category="Arena")
	FVector GetRandomPointOnFloor(float EdgeMargin = 150.0f) const;

	/** Verdadeiro se o centro da bola está em cima do chão da arena (dentro da área azul) */
	UFUNCTION(BlueprintPure, Category="Arena")
	bool IsBallInside(const ACannonBall* Ball) const;

	/** Soma a massa (kg) de todas as bolas em cima da arena. Base para o afundamento */
	UFUNCTION(BlueprintPure, Category="Arena")
	float GetTotalWeightOnArenaKg() const;

	/** Quantas bolas estão em cima da arena agora */
	UFUNCTION(BlueprintPure, Category="Arena")
	int32 GetBallCountOnArena() const { return BallsOnArena.Num(); }

	/** Quantas bolas já foram jogadas para fora */
	UFUNCTION(BlueprintPure, Category="Arena")
	int32 GetBallsKnockedOut() const { return BallsKnockedOut; }

	/** O componente que vai descer quando a arena afundar */
	FORCEINLINE USceneComponent* GetPlatformRoot() const { return PlatformRoot; }

protected:

	virtual void BeginPlay() override;

	/**
	 *  Roda a cada CheckInterval segundos (por um Timer): olha todas as bolas do mapa,
	 *  atualiza a lista BallsOnArena e descobre quais acabaram de sair.
	 */
	void CheckBalls();

	/** O que fazer quando uma bola cai: contar, avisar quem estiver ouvindo e (opcional) destruir */
	void HandleBallFellOut(ACannonBall* Ball);

private:

	/** "Alça" do timer que chama CheckBalls (o valor que o nó "Set Timer by Function Name" devolve) */
	FTimerHandle CheckTimerHandle;

	/** Ajuda a posicionar um pedaço de parede: centro (relativo à plataforma) e tamanho em cm */
	void PlaceBox(UStaticMeshComponent* Box, const FVector& Center, const FVector& Size);

	/** Monta os 2 pedaços de parede de um lado da arena */
	void BuildSide(int32 FirstWallIndex, float SideLength, const FVector& SideCenter, bool bAlongX);
};
