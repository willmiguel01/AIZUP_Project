// Projeto AIZUP

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ImpactWarning.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

/**
 *  O CÍRCULO VERMELHO de aviso no chão: "uma bola de canhão vai cair AQUI!".
 *
 *  O canhão cria um destes (Spawn Actor) no ponto onde a bola vai cair, ANTES de atirar.
 *  Ele é montado com dois discos (o cilindro básico do Unreal, bem achatado):
 *
 *     - OuterDisc: o círculo inteiro, vermelho escuro. Mostra a ÁREA de perigo desde o começo.
 *     - InnerDisc: vermelho forte, começa pequeno no centro e CRESCE até encher o círculo.
 *                  Quando ele encosta na borda, a bola está chegando. (É o "relógio" do aviso.)
 *     - GlowLight: uma luz vermelha em cima, que PULSA cada vez mais rápido. Como não usamos
 *                  nenhum material extra (sem assets), a luz é o que faz o círculo "brilhar".
 *
 *  A bola de canhão destrói este aviso quando bate no chão (veja ACannonBall::HandleLanding).
 *  Por segurança ele também se destrói sozinho alguns segundos depois do tempo previsto.
 *
 *  Equivalente em Blueprint: um Actor com 2 Static Mesh (Cylinder) e 1 Point Light,
 *  com o Event Tick mudando a escala do disco de dentro e a intensidade da luz.
 */
UCLASS()
class AImpactWarning : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	USceneComponent* Root;

	/** Círculo de fora (tamanho total, vermelho escuro) */
	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* OuterDisc;

	/** Círculo de dentro (cresce com o tempo, vermelho forte) */
	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* InnerDisc;

	/** Luz vermelha que pulsa em cima do círculo */
	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	UPointLightComponent* GlowLight;

	/** Materiais criados por código para trocar a cor ("Create Dynamic Material Instance") */
	UPROPERTY(Transient)
	UMaterialInstanceDynamic* OuterMaterial;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* InnerMaterial;

protected:

	/** Cor do círculo de fora (a área de perigo) */
	UPROPERTY(EditAnywhere, Category="Warning")
	FLinearColor OuterColor = FLinearColor(0.35f, 0.0f, 0.0f);

	/** Cor do círculo de dentro (o que cresce) */
	UPROPERTY(EditAnywhere, Category="Warning")
	FLinearColor InnerColor = FLinearColor(1.0f, 0.0f, 0.0f);

	/** Tamanho inicial do círculo de dentro, de 0 a 1 (0.1 = começa com 10% do tamanho) */
	UPROPERTY(EditAnywhere, Category="Warning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float InnerStartScale = 0.1f;

	/** Espessura dos discos (cm). Bem fininho, só para não "brigar" com o chão */
	UPROPERTY(EditAnywhere, Category="Warning", meta = (ClampMin = "0.5"))
	float DiscThickness = 2.0f;

	/** Força da luz vermelha (candelas). 0 = sem luz */
	UPROPERTY(EditAnywhere, Category="Warning|Glow", meta = (ClampMin = "0.0"))
	float GlowIntensity = 600.0f;

	/** Altura da luz acima do chão (cm) */
	UPROPERTY(EditAnywhere, Category="Warning|Glow", meta = (ClampMin = "10.0"))
	float GlowHeight = 120.0f;

	/** Pulsos por segundo no COMEÇO do aviso */
	UPROPERTY(EditAnywhere, Category="Warning|Glow", meta = (ClampMin = "0.0"))
	float PulseSpeedStart = 1.5f;

	/** Pulsos por segundo no FIM do aviso (bem rápido = "vai cair agora!") */
	UPROPERTY(EditAnywhere, Category="Warning|Glow", meta = (ClampMin = "0.0"))
	float PulseSpeedEnd = 6.0f;

	/** Segundos extras de segurança: se a bola nunca bater, o aviso some sozinho depois disso */
	UPROPERTY(EditAnywhere, Category="Warning", meta = (ClampMin = "0.0"))
	float ExtraLifeSeconds = 3.0f;

public:

	AImpactWarning();

	/**
	 *  Liga o aviso. O canhão chama isto logo depois de criar o Actor.
	 *  Radius   = raio do círculo em cm (é também a área onde o robô se machuca).
	 *  Duration = quantos segundos até a bola chegar (tempo de aviso + tempo de voo).
	 */
	UFUNCTION(BlueprintCallable, Category="Warning")
	void StartWarning(float Radius, float Duration);

	/** Raio atual do círculo (cm) */
	UFUNCTION(BlueprintPure, Category="Warning")
	float GetRadius() const { return WarningRadius; }

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

private:

	float WarningRadius = 100.0f;
	float WarningDuration = 1.0f;

	/** Quanto tempo já passou desde o StartWarning */
	float Elapsed = 0.0f;

	/** "Fase" da onda da luz. Somamos aos poucos para a velocidade poder mudar sem dar pulos */
	float PulsePhase = 0.0f;

	/** Aplica o raio nos dois discos e na luz */
	void ApplySize(float InnerAlpha);
};
