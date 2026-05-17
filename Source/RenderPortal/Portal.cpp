// Fill out your copyright notice in the Description page of Project Settings.

#include "Portal.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"

// Sets default values
APortal::APortal()
{
   PrimaryActorTick.bCanEverTick = true;

   // 1. Create a generic, invisible Root Component
   USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
   RootComponent = SceneRoot;

   // 2. Attach the Mesh to the new Root (This unlocks its rotation!)
   PortalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalMesh"));
   PortalMesh->SetupAttachment(RootComponent); 
   PortalMesh->SetCollisionProfileName(TEXT("NoCollision"));
   
   ColourMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ColourMesh"));
   ColourMesh->SetupAttachment(RootComponent); 
   ColourMesh->SetCollisionProfileName(TEXT("NoCollision"));

   // 3. Attach the other components to the Root
   TeleportVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("TeleportVolume"));
   TeleportVolume->SetupAttachment(RootComponent);
   TeleportVolume->OnComponentBeginOverlap.AddDynamic(this, &APortal::OnOverlapBegin);

   SceneCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("SceneCapture"));
   SceneCapture->SetupAttachment(RootComponent);
   SceneCapture->bEnableClipPlane = true;
}

void APortal::BeginPlay()
{
    Super::BeginPlay();
    
   // Hide the portal itself so the camera doesn't see its own mesh
   if (SceneCapture)
   {
      SceneCapture->HiddenActors.Add(this);
   }

   // Initialize the Render Target
   RenderTarget = NewObject<UTextureRenderTarget2D>(this);
   RenderTarget->InitAutoFormat(1920, 1080);
   RenderTarget->UpdateResourceImmediate(true);

   if (SceneCapture)
   {
      SceneCapture->TextureTarget = RenderTarget;
   }

   // Create the Dynamic Material
   if (PortalMesh && PortalMesh->GetMaterial(0))
   {
      PortalMaterial = UMaterialInstanceDynamic::Create(PortalMesh->GetMaterial(0), this);
      PortalMesh->SetMaterial(0, PortalMaterial);
   }


}

void APortal::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
   
   if (LinkedPortal && GetWorld())
   {
      APlayerController* PC = GetWorld()->GetFirstPlayerController();
      if (PC && PC->PlayerCameraManager)
      {
         // 1. Get Player View
         FTransform PlayerCameraTransform = PC->PlayerCameraManager->GetTransformComponent()->GetComponentTransform();
         LinkedPortal->SceneCapture->FOVAngle = PC->PlayerCameraManager->GetFOVAngle();

         // 2. Mirror Math (Relative to THIS portal, applied to LINKED portal)
         FTransform RelativeTransform = PlayerCameraTransform.GetRelativeTransform(GetTransform());
         FVector RelativeLoc = RelativeTransform.GetLocation();
         FVector MirroredLoc = FVector(-RelativeLoc.X, -RelativeLoc.Y, RelativeLoc.Z);
          
         FRotator RelativeRot = RelativeTransform.Rotator();
         RelativeRot.Yaw += 180.0f; 

         FTransform MirroredRelativeTransform(RelativeRot, MirroredLoc, RelativeTransform.GetScale3D());
         FTransform TargetCameraTransform = MirroredRelativeTransform * LinkedPortal->GetTransform();

         // 3. Move the other portal's camera
         LinkedPortal->SceneCapture->SetWorldLocationAndRotation(
            TargetCameraTransform.GetLocation(), 
            TargetCameraTransform.GetRotation()
         );

         // 4. Set the Clip Plane (Slices the wall so the camera can see out)
         LinkedPortal->SceneCapture->ClipPlaneBase = LinkedPortal->GetActorLocation();
         LinkedPortal->SceneCapture->ClipPlaneNormal = LinkedPortal->GetActorForwardVector();
      }
   }
}

void APortal::OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, 
                             UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, 
                             bool bFromSweep, const FHitResult& SweepResult)
{
    if (!LinkedPortal) return;

    // If this portal, or the linked portal, was used in the last 0.2 seconds, ignore the collision!
    if (GetWorld()->GetTimeSeconds() - LastTeleportTime < 0.2f) return;
    if (GetWorld()->GetTimeSeconds() - LinkedPortal->LastTeleportTime < 0.2f) return;

    if (OtherActor && OtherActor != this && OtherActor->IsA(ACharacter::StaticClass()))
    {
        ACharacter* PlayerCharacter = Cast<ACharacter>(OtherActor);
        if (!PlayerCharacter) return;

        // Record the time so neither portal can be triggered again for 0.2 seconds
        LastTeleportTime = GetWorld()->GetTimeSeconds();
        LinkedPortal->LastTeleportTime = GetWorld()->GetTimeSeconds();

        // 1. Get Player's Local Position
        FTransform RelativeTransform = PlayerCharacter->GetTransform().GetRelativeTransform(GetTransform());
        
        // 2. Erase the depth (X) and flip the side (Y)
        FVector MirroredLoc = FVector(0.0f, -RelativeTransform.GetLocation().Y, RelativeTransform.GetLocation().Z);
        
        FRotator RelativeRot = RelativeTransform.Rotator();
        RelativeRot.Yaw += 180.0f; 

        // 3. Convert to World Space
        FTransform MirroredRelativeTransform(RelativeRot, MirroredLoc, RelativeTransform.GetScale3D());
        FTransform OutTransform = MirroredRelativeTransform * LinkedPortal->GetTransform();
        
        // 4. THE NUDGE
        FVector FinalLocation = OutTransform.GetLocation() + (LinkedPortal->GetActorForwardVector() * 120.0f);
        
        // 5. TELEPORT
        PlayerCharacter->SetActorLocationAndRotation(FinalLocation, OutTransform.Rotator(), false, nullptr, ETeleportType::TeleportPhysics);

        AController* PlayerController = PlayerCharacter->GetController();
        if (PlayerController)
        {
            PlayerController->SetControlRotation(OutTransform.Rotator());
        }

        // 6. MOMENTUM
        UCharacterMovementComponent* MovementComp = PlayerCharacter->GetCharacterMovement();
        if (MovementComp)
        {
            FVector CurrentVelocity = MovementComp->Velocity;
            FVector LocalVelocity = GetActorTransform().InverseTransformVectorNoScale(CurrentVelocity);
            LocalVelocity.X *= -1.0f; 
            LocalVelocity.Y *= -1.0f;
            MovementComp->Velocity = LinkedPortal->GetActorTransform().TransformVectorNoScale(LocalVelocity);
        }
    }
}

void APortal::UpdateAttachedWall(AActor* NewWall)
{
   if (SceneCapture)
   {
      if (AttachedWall) SceneCapture->HiddenActors.Remove(AttachedWall);
      if (NewWall)
      {
         SceneCapture->HiddenActors.AddUnique(NewWall);
         AttachedWall = NewWall;
      }
   }
}

void APortal::SetRenderTargetTexture(UTextureRenderTarget2D* TargetTexture)
{
   if (PortalMaterial && TargetTexture)
   {
      PortalMaterial->SetTextureParameterValue(FName("PortalView"), TargetTexture);
   }
}