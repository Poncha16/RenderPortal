// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Portal.generated.h"

class UBoxComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

UCLASS()
class RENDERPORTAL_API APortal : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	APortal();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	UStaticMeshComponent* PortalMesh;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	UStaticMeshComponent* ColourMesh;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	UBoxComponent* TeleportVolume;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	USceneCaptureComponent2D* SceneCapture;

	UPROPERTY(BlueprintReadWrite)
	APortal* LinkedPortal;

	// The single texture used for the window
	UPROPERTY()
	UTextureRenderTarget2D* RenderTarget;

	UPROPERTY()
	UMaterialInstanceDynamic* PortalMaterial;

	// Link the texture to the material
	UFUNCTION()
	void SetRenderTargetTexture(UTextureRenderTarget2D* TargetTexture);

	// Teleportation Trigger
	UFUNCTION()
	void OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, 
						UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, 
						bool bFromSweep, const FHitResult& SweepResult);

	// Wall Hiding Logic
	UPROPERTY()
	AActor* AttachedWall;
	
	// The variable to track the color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal")
	bool bIsBluePortal;

	// A custom event we can call from C++ to trigger visual changes in Blueprint
	UFUNCTION(BlueprintImplementableEvent, Category = "Portal")
	void BP_OnPortalColorSet();
	
	// Tracks when the portal was last used
	float LastTeleportTime;

	void UpdateAttachedWall(AActor* NewWall);
	
protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

};
