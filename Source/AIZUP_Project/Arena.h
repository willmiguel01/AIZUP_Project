// Projeto AIZUP

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "Arena.generated.h"

class AArena;
class ACannonBall;
class UBoxComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

/**
 *  "Evento" que a arena dispara quando uma bola cai para fora.
 *  Em Blueprint ele aparece como um Event Dispatcher: no Level Blueprint (ou em outro BP)
 *  você pode usar "Bind Event to On Ball Fell Out" para, por exemplo, somar pontos.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBallFellOut, AArena*, Arena, ACannonBall*, Ball);

/**
 *  "Evento" disparado UMA vez quando a arena chega na profundidade máxima (game over).
 *  No futuro, uma tela de Game Over pode se ligar nele ("Bind Event to On Arena Sunk").
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnArenaSunk, AArena*, Arena);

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
 *     └─ PlatformRoot   <- TUDO que afunda fica pendurado aqui (é ele que desce)
 *         ├─ Floor       (o chão)
 *         ├─ Wall_0..7   (os 8 pedaços de borda)
 *         └─ ArenaZone   (caixa que MOSTRA no editor a área onde a bola conta como "dentro")
 *     ├─ Lava        (plano laranja lá embaixo: NÃO afunda, é o "fundo" que a arena vai encostar)
 *     └─ LavaLight   (luz laranja que pulsa em cima da lava)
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

	/** "Pai" de tudo que afunda. O afundamento move só ESTE componente para baixo */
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

	/**
	 *  A lava: um plano grande lá embaixo, preso no Root (então ele NÃO desce junto).
	 *  Conforme a arena afunda, o chão vai chegando perto dela: é assim que você percebe a descida.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* Lava;

	/** Luz laranja logo acima da lava, que "respira" (pulsa) para parecer quente */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UPointLightComponent* LavaLight;

	/** Material da lava criado por código, para podermos trocar a cor (nó "Create Dynamic Material Instance") */
	UPROPERTY(Transient)
	UMaterialInstanceDynamic* LavaMaterial;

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

	// ---------------------------------------------------------------------
	//  AFUNDAMENTO (seção "Arena|Sinking" no Details).
	//  Todos os números podem ser mudados no editor, sem recompilar.
	//
	//  Ideia geral:
	//   - Peso acima do LIMITE  -> a arena desce. Quanto mais excesso, mais rápido.
	//   - Peso abaixo do limite -> a arena para e (se ligado) sobe devagar de volta.
	//   - A VELOCIDADE nunca muda de repente: ela "escorrega" até o valor novo
	//     (é o "pré slow" que você pediu), por isso não começa nem para do nada.
	// ---------------------------------------------------------------------

	/** Peso (kg) que a arena aguenta sem afundar. Só ACIMA disso ela começa a descer */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Sinking", meta = (ClampMin = "0.0"))
	float WeightLimitKg = 250.0f;

	/**
	 *  Quantos cm/s a arena desce para cada kg ACIMA do limite.
	 *  Ex.: 0.2 -> com 100 kg de excesso ela desce 20 cm/s.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Sinking", meta = (ClampMin = "0.0"))
	float SinkSpeedPerKg = 0.2f;

	/** Velocidade máxima de descida (cm/s), não importa quanto peso tenha */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Sinking", meta = (ClampMin = "0.0"))
	float MaxSinkSpeed = 60.0f;

	/**
	 *  Suavidade da mudança de velocidade (o "pré slow").
	 *  MENOR = mais lento para acelerar e para frear (mais "pesado").
	 *  MAIOR = reage mais rápido. Bons valores: entre 0.5 e 3.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Sinking", meta = (ClampMin = "0.05", UIMax = "10.0"))
	float SpeedSmoothing = 1.0f;

	/** Se verdadeiro, quando o peso volta para baixo do limite a arena sobe de volta devagar */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Sinking")
	bool bRiseWhenUnderLimit = true;

	/** Velocidade máxima de subida (cm/s) quando o peso está abaixo do limite */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Sinking", meta = (ClampMin = "0.0", EditCondition = "bRiseWhenUnderLimit"))
	float RiseSpeed = 15.0f;

	/**
	 *  Nos últimos X cm antes de chegar na altura original, a subida vai freando,
	 *  para a arena "encaixar" de volta suave em vez de bater no lugar.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Sinking", meta = (ClampMin = "1.0", EditCondition = "bRiseWhenUnderLimit"))
	float RiseSlowdownDistance = 30.0f;

	/** Profundidade (cm) em que a arena é considerada afundada: GAME OVER */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Sinking", meta = (ClampMin = "10.0"))
	float MaxSinkDepth = 600.0f;

	/** Mostra na tela o peso atual / limite, a profundidade e a velocidade */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Sinking")
	bool bShowSinkDebug = true;

	// ---------------------------------------------------------------------
	//  LAVA (seção "Arena|Lava"). Aparece direto no editor, sem dar Play.
	// ---------------------------------------------------------------------

	/** Liga/desliga a lava e a luz dela */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Lava")
	bool bShowLava = true;

	/** Tamanho da lava comparado com a arena. 3 = três vezes maior (aparece em volta dela na câmera) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Lava", meta = (ClampMin = "1.0", EditCondition = "bShowLava"))
	float LavaSizeMultiplier = 3.0f;

	/**
	 *  Distância extra (cm) entre o fundo do chão no game over e a lava.
	 *  0 = no game over o chão encosta exatamente na lava.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Lava", meta = (EditCondition = "bShowLava"))
	float LavaExtraDepth = 0.0f;

	/** Cor da lava */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Lava", meta = (EditCondition = "bShowLava"))
	FLinearColor LavaColor = FLinearColor(1.0f, 0.25f, 0.0f);

	/** Cor da luz que sai da lava */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Lava", meta = (EditCondition = "bShowLava"))
	FLinearColor LavaLightColor = FLinearColor(1.0f, 0.35f, 0.05f);

	/** Força média da luz da lava (em candelas). Aumente se ficar fraca, diminua se estourar */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Lava", meta = (ClampMin = "0.0", EditCondition = "bShowLava"))
	float LavaLightIntensity = 2000.0f;

	/** Quanto a luz pulsa: 0 = fixa, 0.5 = varia 50% para mais e para menos */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Lava", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bShowLava"))
	float LavaPulseAmount = 0.35f;

	/** Velocidade da pulsação (ciclos por segundo) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|Lava", meta = (ClampMin = "0.0", EditCondition = "bShowLava"))
	float LavaPulseSpeed = 0.6f;

	/** Quantos cm a arena já desceu (0 = altura original) */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Arena|State")
	float CurrentSinkDepth = 0.0f;

	/** Velocidade vertical atual em cm/s (positivo = descendo, negativo = subindo) */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Arena|State")
	float CurrentSinkSpeed = 0.0f;

	/** Vira verdadeiro quando a arena chega na profundidade máxima */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Arena|State")
	bool bArenaSunk = false;

public:

	/** Disparado sempre que uma bola cai para fora da arena */
	UPROPERTY(BlueprintAssignable, Category="Arena")
	FOnBallFellOut OnBallFellOut;

	/** Disparado uma vez quando a arena afunda de vez (game over) */
	UPROPERTY(BlueprintAssignable, Category="Arena")
	FOnArenaSunk OnArenaSunk;

	AArena();

	/** Roda a cada frame (é o "Event Tick"). Aqui mora o afundamento */
	virtual void Tick(float DeltaSeconds) override;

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

	/** Quantos cm a arena já afundou */
	UFUNCTION(BlueprintPure, Category="Arena")
	float GetSinkDepth() const { return CurrentSinkDepth; }

	/** De 0 (altura original) a 1 (afundou de vez). Bom para uma barra na tela no futuro */
	UFUNCTION(BlueprintPure, Category="Arena")
	float GetSinkPercent() const { return MaxSinkDepth > 0.0f ? CurrentSinkDepth / MaxSinkDepth : 0.0f; }

	/** Verdadeiro depois do game over */
	UFUNCTION(BlueprintPure, Category="Arena")
	bool IsArenaSunk() const { return bArenaSunk; }

	/** O componente que desce quando a arena afunda */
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

	/** Calcula a velocidade, move a plataforma e confere o game over. Chamada pelo Tick */
	void UpdateSinking(float DeltaSeconds);

	/** A arena chegou no fundo: avisa na tela, no log e para quem estiver ouvindo */
	void HandleArenaSunk();

	/** Escreve peso / limite / profundidade na tela */
	void ShowSinkDebug(float WeightKg) const;

private:

	/** "Alça" do timer que chama CheckBalls (o valor que o nó "Set Timer by Function Name" devolve) */
	FTimerHandle CheckTimerHandle;

	/** Ajuda a posicionar um pedaço de parede: centro (relativo à plataforma) e tamanho em cm */
	void PlaceBox(UStaticMeshComponent* Box, const FVector& Center, const FVector& Size);

	/** Posiciona, pinta e liga/desliga a lava e a luz dela. Chamada pelo BuildArena */
	void BuildLava();

	/** Faz a luz da lava "respirar". Chamada pelo Tick */
	void UpdateLavaPulse();

	/** Monta os 2 pedaços de parede de um lado da arena */
	void BuildSide(int32 FirstWallIndex, float SideLength, const FVector& SideCenter, bool bAlongX);
};
