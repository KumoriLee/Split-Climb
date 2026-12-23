#include "Tanimura/Actor/ClimbCharacter.h"
#include "Tanimura/Component/HandComponent.h"
#include "Tanimura/Data/ClimbSettings.h"
#include "Components/SkeletalMeshComponent.h"
// 2026.12.21 李奕勋 start
#include "Engine/SkeletalMesh.h"
// 2026.12.21 李奕勋 end
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
// 2026.12.18 李奕勋 start
#include "Engine/GameInstance.h"
#include "Engine/World.h"
// 2026.12.18 李奕勋 end
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "GameFramework/CharacterMovementComponent.h"

AClimbCharacter::AClimbCharacter()
{
	// 掌のデバッグ表示を毎フレーム更新する
	PrimaryActorTick.bCanEverTick = true;

	// 左手の目標位置を作る
	LeftHand = CreateDefaultSubobject<UHandComponent>(TEXT("LeftHand"));
	LeftHand->SetupAttachment(GetRootComponent());
	LeftHand->HandSide = EHandSide::Left;
	LeftHand->SetRelativeLocation(FVector(0.f, -30.f, 50.f));

	// 右手の目標位置を作る
	RightHand = CreateDefaultSubobject<UHandComponent>(TEXT("RightHand"));
	RightHand->SetupAttachment(GetRootComponent());
	RightHand->HandSide = EHandSide::Right;
	RightHand->SetRelativeLocation(FVector(0.f, 30.f, 50.f));
}

UHandComponent* AClimbCharacter::GetLeftHand() const
{
	return LeftHand.Get();
}

UHandComponent* AClimbCharacter::GetRightHand() const
{
	return RightHand.Get();
}

FVector AClimbCharacter::GetLeftShoulderWorldLocation() const
{
	return GetShoulderWorldLocation(true);
}

FVector AClimbCharacter::GetRightShoulderWorldLocation() const
{
	return GetShoulderWorldLocation(false);
}

FVector AClimbCharacter::GetLeftJointTargetWorldLocation() const
{
	const FVector Offset = GetActorRotation().RotateVector(LeftJointTargetOffset);
	return GetShoulderWorldLocation(true) + Offset;
}

FVector AClimbCharacter::GetRightJointTargetWorldLocation() const
{
	const FVector Offset = GetActorRotation().RotateVector(RightJointTargetOffset);
	return GetShoulderWorldLocation(false) + Offset;
}

void AClimbCharacter::BeginPlay()
{
	Super::BeginPlay();

	// 掌の初期位置を設定する
	if (LeftHand) {
		LeftHand->SetRelativeLocation(LeftHandInitialLocation);
	}
	if (RightHand) {
		RightHand->SetRelativeLocation(RightHandInitialLocation);
	}

	// 設定アセットが無い場合はクラス既定値を使う
	if (!ClimbSettings.Get()) {
		UE_LOG(LogTemp, Warning, TEXT("ClimbSettings is not assigned. Using class defaults."));
	}

	// 2人とも同じ画面を見るため画面分割を無効化する
	if (bUseSplitControl && GetWorld() && GetWorld()->GetGameViewport()) {
		GetWorld()->GetGameViewport()->SetForceDisableSplitscreen(true);
	}
}

void AClimbCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 2026.12.18 李奕勋 start
	/** @brief 開始前に破棄された場合も、予約した入力設定を解除する。 */
	if (UWorld* World = GetWorld(); World && SecondPlayerBeginPlayHandle.IsValid()) {
		World->OnWorldBeginPlay.Remove(SecondPlayerBeginPlayHandle);
	}
	SecondPlayerBeginPlayHandle.Reset();
	// 2026.12.18 李奕勋 end
	ClearSecondPlayerBindings();
	Super::EndPlay(EndPlayReason);
}

void AClimbCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 掴んでいる掌の入力で体を動かす
	UpdateBodyMovement(DeltaSeconds);

	// 掌の移動を更新する
	UpdateHandMovement(DeltaSeconds);

	// 掌の目標位置と入力を可視化する
	DrawHandDebug();
}

void AClimbCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// Enhanced Input 以外では掌の入力を受け取れない
	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput) {
		UE_LOG(LogTemp, Warning, TEXT("EnhancedInputComponent is not available"));
		return;
	}

	// 未設定のアクションがあると入力が欠ける
	if (!LeftHandMoveAction || !RightHandMoveAction || !LeftGrabAction || !RightGrabAction) {
		UE_LOG(LogTemp, Warning, TEXT("Input actions are not assigned"));
		return;
	}

	if (bUseSplitControl) {
		// 2026.12.18 李奕勋 start
		/** @brief 追加のポーンが生成されても、共用キャラクターの入力は 1P だけが設定する。 */
		UGameInstance* GameInstance = GetGameInstance();
		if (!GameInstance || !GetController() || GetController() != GameInstance->GetFirstLocalPlayerController()) {
			return;
		}
		// 2026.12.18 李奕勋 end
		// 1P には左腕用のマッピングコンテキストと左腕入力だけを割り当てる
		ApplyMappingContext(Cast<APlayerController>(GetController()), LeftPlayerMappingContext);

		EnhancedInput->BindAction(LeftHandMoveAction, ETriggerEvent::Triggered, this, &AClimbCharacter::OnLeftHandMove);
		EnhancedInput->BindAction(LeftHandMoveAction, ETriggerEvent::Completed, this, &AClimbCharacter::OnLeftHandMoveCompleted);
		EnhancedInput->BindAction(LeftHandMoveAction, ETriggerEvent::Canceled, this, &AClimbCharacter::OnLeftHandMoveCompleted);

		EnhancedInput->BindAction(LeftGrabAction, ETriggerEvent::Started, this, &AClimbCharacter::OnLeftGrabStarted);
		EnhancedInput->BindAction(LeftGrabAction, ETriggerEvent::Completed, this, &AClimbCharacter::OnLeftGrabCompleted);
		EnhancedInput->BindAction(LeftGrabAction, ETriggerEvent::Canceled, this, &AClimbCharacter::OnLeftGrabCompleted);

		// 2P には右腕入力を割り当てる
		// 2026.12.18 李奕勋 start
		// SetupSecondPlayerInput();
		/** @brief マップ読込中のローカルプレイヤー列挙が終わるまで 2P の生成を待つ。 */
		if (UWorld* World = GetWorld(); World && !World->HasBegunPlay()) {
			if (!SecondPlayerBeginPlayHandle.IsValid()) {
				SecondPlayerBeginPlayHandle = World->OnWorldBeginPlay.AddUObject(this, &AClimbCharacter::SetupSecondPlayerInput);
			}
		} else {
			SetupSecondPlayerInput();
		}
		// 2026.12.18 李奕勋 end
	} else {
		// デバッグ用の一人操作マッピングを有効にする
		AddKeyboardMappingContext();

		// 左手の移動
		EnhancedInput->BindAction(LeftHandMoveAction, ETriggerEvent::Triggered, this, &AClimbCharacter::OnLeftHandMove);
		EnhancedInput->BindAction(LeftHandMoveAction, ETriggerEvent::Completed, this, &AClimbCharacter::OnLeftHandMoveCompleted);
		EnhancedInput->BindAction(LeftHandMoveAction, ETriggerEvent::Canceled, this, &AClimbCharacter::OnLeftHandMoveCompleted);

		// 右手の移動
		EnhancedInput->BindAction(RightHandMoveAction, ETriggerEvent::Triggered, this, &AClimbCharacter::OnRightHandMove);
		EnhancedInput->BindAction(RightHandMoveAction, ETriggerEvent::Completed, this, &AClimbCharacter::OnRightHandMoveCompleted);
		EnhancedInput->BindAction(RightHandMoveAction, ETriggerEvent::Canceled, this, &AClimbCharacter::OnRightHandMoveCompleted);

		// 左手の掴み
		EnhancedInput->BindAction(LeftGrabAction, ETriggerEvent::Started, this, &AClimbCharacter::OnLeftGrabStarted);
		EnhancedInput->BindAction(LeftGrabAction, ETriggerEvent::Completed, this, &AClimbCharacter::OnLeftGrabCompleted);
		EnhancedInput->BindAction(LeftGrabAction, ETriggerEvent::Canceled, this, &AClimbCharacter::OnLeftGrabCompleted);

		// 右手の掴み
		EnhancedInput->BindAction(RightGrabAction, ETriggerEvent::Started, this, &AClimbCharacter::OnRightGrabStarted);
		EnhancedInput->BindAction(RightGrabAction, ETriggerEvent::Completed, this, &AClimbCharacter::OnRightGrabCompleted);
		EnhancedInput->BindAction(RightGrabAction, ETriggerEvent::Canceled, this, &AClimbCharacter::OnRightGrabCompleted);
	}
}

void AClimbCharacter::UpdateHandMovement(float DeltaTime)
{
	if (!LeftHand || !RightHand) {
		return;
	}

	// 壁登りの設定値を取得する
	const UClimbSettings* Settings = GetClimbSettings();

	// 肩ボーンのワールド位置を基準にする
	const FVector LeftShoulderLocation = GetShoulderWorldLocation(true);
	const FVector RightShoulderLocation = GetShoulderWorldLocation(false);

	LeftHand->MoveHand(LeftHand->GetMoveInput(), Settings->HandMoveSpeed, Settings->MaxHandMoveRadius, LeftShoulderLocation, DeltaTime);
	RightHand->MoveHand(RightHand->GetMoveInput(), Settings->HandMoveSpeed, Settings->MaxHandMoveRadius, RightShoulderLocation, DeltaTime);

	// 掌の向きを肩から掌への方向と壁の法線から決める
	// 掴んでいない掌は体の向きを基準にする
	FVector LeftPalmNormal = GetPalmNormalWorld();
	FVector RightPalmNormal = GetPalmNormalWorld();

	// 掴んでいる掌は掴んだ面へ掌を向ける
	if (LeftHand->IsGrabbing()) {
		LeftPalmNormal = -LeftHand->GetGrabNormal();
	}
	if (RightHand->IsGrabbing()) {
		RightPalmNormal = -RightHand->GetGrabNormal();
	}

	LeftHand->UpdateHandRotation(LeftShoulderLocation, LeftPalmNormal, LeftHandRotationOffset);
	RightHand->UpdateHandRotation(RightShoulderLocation, RightPalmNormal, RightHandRotationOffset);
}

FVector AClimbCharacter::GetShoulderWorldLocation(bool bLeft) const
{
	const UHandComponent* Hand = bLeft ? LeftHand.Get() : RightHand.Get();
	const FName BoneName = bLeft ? LeftShoulderBoneName : RightShoulderBoneName;

	// メッシュまたはボーンが無い場合は掌の位置を基準にする
	if (!Hand || !GetMesh() || GetMesh()->GetBoneIndex(BoneName) == INDEX_NONE) {
		return Hand ? Hand->GetComponentLocation() : GetActorLocation();
	}

	return GetMesh()->GetSocketLocation(BoneName);
}

// 2026.12.21 李奕勋 start
FVector AClimbCharacter::GetConstraintShoulderWorldLocation(bool bLeft) const
{
	const UHandComponent* Hand = bLeft ? LeftHand.Get() : RightHand.Get();
	const FName BoneName = bLeft ? LeftShoulderBoneName : RightShoulderBoneName;
	const USkeletalMeshComponent* MeshComp = GetMesh();
	const USkeletalMesh* SkeletalMesh = MeshComp ? MeshComp->GetSkeletalMeshAsset() : nullptr;

	if (!Hand || !MeshComp || !SkeletalMesh) {
		return Hand ? Hand->GetComponentLocation() : GetActorLocation();
	}

	const FReferenceSkeleton& RefSkeleton = SkeletalMesh->GetRefSkeleton();
	const int32 BoneIndex = RefSkeleton.FindBoneIndex(BoneName);
	if (BoneIndex == INDEX_NONE) {
		return GetShoulderWorldLocation(bLeft);
	}

	const FTransform ComponentSpaceTransform = RefSkeleton.GetBoneAbsoluteTransform(BoneIndex);
	return MeshComp->GetComponentTransform().TransformPosition(ComponentSpaceTransform.GetLocation());
}
// 2026.12.21 李奕勋 end

void AClimbCharacter::AddKeyboardMappingContext()
{
	ApplyMappingContext(Cast<APlayerController>(GetController()), KeyboardMappingContext);
}

void AClimbCharacter::ApplyMappingContext(APlayerController* PlayerController, UInputMappingContext* MappingContext)
{
	if (!MappingContext) {
		UE_LOG(LogTemp, Warning, TEXT("InputMappingContext is not assigned"));
		return;
	}

	if (!PlayerController) {
		return;
	}

	ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer();
	if (!LocalPlayer) {
		return;
	}

	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer);
	if (!InputSubsystem) {
		return;
	}

	// 既存の入力を外し、対象プレイヤーの操作だけを有効にする
	InputSubsystem->ClearAllMappings();
	InputSubsystem->AddMappingContext(MappingContext, 0);
}

void AClimbCharacter::SetupSecondPlayerInput()
{
	UWorld* World = GetWorld();
	if (!World) {
		return;
	}

	// 既存の 2P コントローラを探し、無ければローカルプレイヤーを作成する
	// 2026.12.18 李奕勋 start
	// APlayerController* SecondPC = UGameplayStatics::GetPlayerController(World, 1);
	// if (!SecondPC) {
	//     SecondPC = UGameplayStatics::CreatePlayer(World, 1, true);
	// }
	if (SecondPlayerBeginPlayHandle.IsValid()) {
		World->OnWorldBeginPlay.Remove(SecondPlayerBeginPlayHandle);
		SecondPlayerBeginPlayHandle.Reset();
	}

	/** @brief 待機中に操作対象が変わった場合、旧キャラクターには入力を割り当てない。 */
	UGameInstance* GameInstance = World->GetGameInstance();
	APlayerController* FirstPC = GameInstance ? GameInstance->GetFirstLocalPlayerController() : nullptr;
	if (!bUseSplitControl || !IsValid(FirstPC) || FirstPC->GetPawn() != this) {
		return;
	}

	/** @brief 再入場時は既存の 2P を再利用し、現在のワールドのコントローラに結び付ける。 */
	ULocalPlayer* SecondPlayer = GameInstance->GetLocalPlayerByIndex(1);
	APlayerController* SecondPC = SecondPlayer
		? SecondPlayer->GetPlayerController(World)
		: UGameplayStatics::CreatePlayer(World, 1, true);
	// 2026.12.18 李奕勋 end
	if (!SecondPC) {
		UE_LOG(LogTemp, Warning, TEXT("Failed to get or create 2P PlayerController"));
		return;
	}

	SecondPlayerController = SecondPC;
	SecondPC->SetViewTarget(this);

	// 2P に右腕用のマッピングコンテキストを登録する
	ApplyMappingContext(SecondPC, RightPlayerMappingContext);

	UEnhancedInputComponent* SecondInput = Cast<UEnhancedInputComponent>(SecondPC->InputComponent);
	if (!SecondInput) {
		UE_LOG(LogTemp, Warning, TEXT("2P EnhancedInputComponent is not available"));
		return;
	}

	// リスポーン時の重複登録を防ぐため既存のバインドを解除する
	SecondInput->ClearBindingsForObject(this);

	SecondInput->BindAction(RightHandMoveAction, ETriggerEvent::Triggered, this, &AClimbCharacter::OnRightHandMove);
	SecondInput->BindAction(RightHandMoveAction, ETriggerEvent::Completed, this, &AClimbCharacter::OnRightHandMoveCompleted);
	SecondInput->BindAction(RightHandMoveAction, ETriggerEvent::Canceled, this, &AClimbCharacter::OnRightHandMoveCompleted);

	SecondInput->BindAction(RightGrabAction, ETriggerEvent::Started, this, &AClimbCharacter::OnRightGrabStarted);
	SecondInput->BindAction(RightGrabAction, ETriggerEvent::Completed, this, &AClimbCharacter::OnRightGrabCompleted);
	SecondInput->BindAction(RightGrabAction, ETriggerEvent::Canceled, this, &AClimbCharacter::OnRightGrabCompleted);
	// 2026.12.18 李奕勋 start
	/** @brief マップ遷移とリスポーン後の右手入力の割り当て先を記録する。 */
	UE_LOG(LogTemp, Log, TEXT("2P right hand bound: controller=%s pawn=%s"), *GetNameSafe(SecondPC), *GetNameSafe(this));
	// 2026.12.18 李奕勋 end
}

void AClimbCharacter::ClearSecondPlayerBindings()
{
	if (APlayerController* SecondPC = SecondPlayerController.Get()) {
		if (UEnhancedInputComponent* SecondInput = Cast<UEnhancedInputComponent>(SecondPC->InputComponent)) {
			SecondInput->ClearBindingsForObject(this);
		}
	}
	SecondPlayerController.Reset();
}

void AClimbCharacter::OnLeftHandMove(const FInputActionValue& Value)
{
	// 2D軸の入力を取得する
	FVector2D MoveValue = Value.Get<FVector2D>();

	// 斜め入力の大きさを1に揃える
	if (MoveValue.SizeSquared() > 1.f) {
		MoveValue.Normalize();
	}

	// 左手の入力を更新する
	LeftHand->SetMoveInput(MoveValue);
}

void AClimbCharacter::OnRightHandMove(const FInputActionValue& Value)
{
	// キャラクターの入力が無効化されている間は 2P 入力も受け付けない
	if (!InputEnabled()) {
		return;
	}

	// 2D軸の入力を取得する
	FVector2D MoveValue = Value.Get<FVector2D>();

	// 斜め入力の大きさを1に揃える
	if (MoveValue.SizeSquared() > 1.f) {
		MoveValue.Normalize();
	}

	// 右手の入力を更新する
	RightHand->SetMoveInput(MoveValue);
}

void AClimbCharacter::OnLeftHandMoveCompleted(const FInputActionValue&)
{
	// 入力終了時に値を0へ戻す
	LeftHand->SetMoveInput(FVector2D::ZeroVector);
}

void AClimbCharacter::OnRightHandMoveCompleted(const FInputActionValue&)
{
	// 入力終了時に値を0へ戻す
	RightHand->SetMoveInput(FVector2D::ZeroVector);
}

void AClimbCharacter::OnLeftGrabStarted(const FInputActionValue&)
{
	// 左手で掴みを試みる
	HandleGrabStarted(LeftHand);
}

void AClimbCharacter::OnLeftGrabCompleted(const FInputActionValue&)
{
	// 左手の掴みを解除する
	HandleGrabCompleted(LeftHand);
}

void AClimbCharacter::OnRightGrabStarted(const FInputActionValue&)
{
	// キャラクターの入力が無効化されている間は 2P 入力も受け付けない
	if (!InputEnabled()) {
		return;
	}

	// 右手で掴みを試みる
	HandleGrabStarted(RightHand);
}

void AClimbCharacter::OnRightGrabCompleted(const FInputActionValue&)
{
	// 右手の掴みを解除する
	HandleGrabCompleted(RightHand);
}

void AClimbCharacter::HandleGrabStarted(UHandComponent* Hand)
{
	if (!Hand) {
		return;
	}

	// ボタンを押している間であることを記録する
	Hand->SetGrabHeld(true);

	const UClimbSettings* Settings = GetClimbSettings();

	// 掌の位置から掴める面を探す
	const bool bGrabbed = Hand->TryGrab(GetPalmNormalWorld(), Settings->GrabReach, Settings->GrabSurfaceOffset, Settings->GrabTraceChannel);

	// 掴めた場合だけ体の保持へ切り替える
	if (bGrabbed) {
		GrabVelocity = FVector::ZeroVector;
		UpdateMovementMode();
	}

	UE_LOG(LogTemp, Log, TEXT("%s hand grab: %s"), Hand == LeftHand.Get() ? TEXT("Left") : TEXT("Right"), bGrabbed ? TEXT("grabbed") : TEXT("missed"));
}

void AClimbCharacter::HandleGrabCompleted(UHandComponent* Hand)
{
	if (!Hand) {
		return;
	}

	Hand->SetGrabHeld(false);

	// 掴んでいた場合は掴みを解除する
	if (Hand->IsGrabbing()) {
		Hand->ReleaseGrab();
		UpdateMovementMode();
	}

	UE_LOG(LogTemp, Log, TEXT("%s hand grab: released"), Hand == LeftHand.Get() ? TEXT("Left") : TEXT("Right"));
}

bool AClimbCharacter::HasGrabbingHand() const
{
	return (LeftHand && LeftHand->IsGrabbing()) || (RightHand && RightHand->IsGrabbing());
}

void AClimbCharacter::UpdateBodyMovement(float DeltaTime)
{
	const UClimbSettings* Settings = GetClimbSettings();

	// 掴んでいない間は速度をリセットする
	if (!HasGrabbingHand()) {
		GrabVelocity = FVector::ZeroVector;
		return;
	}

	const FRotator BodyRotation = GetActorRotation();

	// 掴んでいる掌の入力から体に加わる力を合成する
	FVector PullDirection = FVector::ZeroVector;
	UHandComponent* Hands[] = { LeftHand.Get(), RightHand.Get() };
	for (UHandComponent* Hand : Hands) {
		if (!Hand || !Hand->IsGrabbing() || !Hand->IsGrabHeld()) {
			continue;
		}

		// スティック入力と逆向きのベクトルを加える
		const FVector2D Input = Hand->GetMoveInput();
		PullDirection += BodyRotation.RotateVector(FVector(0.f, -Input.X, -Input.Y));
	}

	// 合成した力の大きさを1に収める
	if (PullDirection.SizeSquared() > 1.f) {
		PullDirection.Normalize();
	}

	// スティック操作中は手が体を支え、入力が無ければ重力だけで振り子運動する
	const bool bPulling = !PullDirection.IsNearlyZero();

	FVector Delta = FVector::ZeroVector;
	if (bPulling) {
		// 操作中は運動量を持たず、スティック方向へ動かす
		GrabVelocity = FVector::ZeroVector;
		Delta = PullDirection * Settings->PullSpeed * DeltaTime;
	} else {
		// 重力を加える
		GrabVelocity.Z -= GetGravityAcceleration() * DeltaTime;

		// 速度の上限を超えた分を抑える
		const double Speed = GrabVelocity.Size();
		if (Speed > Settings->MaxFallSpeed) {
			GrabVelocity *= Settings->MaxFallSpeed / Speed;
		}

		// 減衰で揺れを収める
		GrabVelocity *= FMath::Exp(-Settings->SwingDamping * DeltaTime);

		Delta = GrabVelocity * DeltaTime;
	}

	FHitResult Hit;
	if (!Delta.IsNearlyZero()) {
		AddActorWorldOffset(Delta, true, &Hit, ETeleportType::None);

		// 床に阻まれた場合は下向きの速度を止める
		if (Hit.bBlockingHit && GrabVelocity.Z < 0.f) {
			GrabVelocity.Z = 0.f;
		}
	}

	// 掴んだ掌から体が離れすぎないように補正する
	SolveGrabConstraints(Settings->MaxHandBodyDistance);
}

bool AClimbCharacter::SolveGrabConstraints(float MaxDistance)
{
	bool bSupported = false;

	// 腕の長さの制約を複数回の反復で満たす
	for (int32 Iteration = 0; Iteration < 3; ++Iteration) {
		bool bCorrected = false;
		UHandComponent* Hands[] = { LeftHand.Get(), RightHand.Get() };

		for (UHandComponent* Hand : Hands) {
			if (!Hand || !Hand->IsGrabbing()) {
				continue;
			}

			// 2026.12.21 李奕勋 start
			// const FVector ShoulderLocation = GetShoulderWorldLocation(Hand == LeftHand.Get());
			/** @brief FootIK 等のアニメ補正と移動拘束が相互干渉して上下振動しないよう参照ポーズ基準の肩位置を使う。 */
			const FVector ShoulderLocation = GetConstraintShoulderWorldLocation(Hand == LeftHand.Get());
			// 2026.12.21 李奕勋 end
			const FVector ArmVector = ShoulderLocation - Hand->GetGrabLocation();
			const FVector GrabNormal = Hand->GetGrabNormal();

			// 面の法線方向は壁に阻まれるため、面に沿った距離だけで制約する
			const double NormalDistance = FVector::DotProduct(ArmVector, GrabNormal);
			const FVector PlanarOffset = ArmVector - GrabNormal * NormalDistance;
			const double PlanarDistance = PlanarOffset.Size();
			const double MaxDistanceSquared = static_cast<double>(MaxDistance) * MaxDistance;
			const double PlanarMax = FMath::Sqrt(FMath::Max(0.0, MaxDistanceSquared - NormalDistance * NormalDistance));

			// 腕の長さを超えた分だけ体を掌へ引き戻す
			if (PlanarDistance > PlanarMax && PlanarDistance > KINDA_SMALL_NUMBER) {
				const FVector OutwardDirection = PlanarOffset / PlanarDistance;
				const FVector Correction = OutwardDirection * (PlanarMax - PlanarDistance);

				// 床着地中は下向き成分が床に阻まれて横方向の補正も止まるため、水平と垂直に分けて適用する
				const FVector HorizontalCorrection(Correction.X, Correction.Y, 0.0);
				if (!HorizontalCorrection.IsNearlyZero()) {
					AddActorWorldOffset(HorizontalCorrection, true, nullptr, ETeleportType::None);
				}

				const FVector VerticalCorrection(0.0, 0.0, Correction.Z);
				if (!VerticalCorrection.IsNearlyZero()) {
					AddActorWorldOffset(VerticalCorrection, true, nullptr, ETeleportType::None);
				}

				// 外向きの速度成分を取り除き、掴んだ点を中心とする運動を残す
				const double OutwardSpeed = FVector::DotProduct(GrabVelocity, OutwardDirection);
				if (OutwardSpeed > 0.0) {
					GrabVelocity -= OutwardDirection * OutwardSpeed;
				}

				bCorrected = true;
				bSupported = true;
			}
		}

		// 補正が無ければ反復を打ち切る
		if (!bCorrected) {
			break;
		}
	}

	return bSupported;
}

void AClimbCharacter::UpdateMovementMode()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement) {
		return;
	}

	if (HasGrabbingHand()) {
		// 掴んでいる間は手動で動かす
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(MOVE_None);
	} else {
		// 全ての手を離したら速度を引き継いで落下させる
		Movement->SetMovementMode(MOVE_Falling);
		Movement->Velocity = GrabVelocity;
		GrabVelocity = FVector::ZeroVector;
	}
}

FVector AClimbCharacter::GetPalmNormalWorld() const
{
	return GetActorTransform().TransformVectorNoScale(PalmNormalDirection).GetSafeNormal();
}

const UClimbSettings* AClimbCharacter::GetClimbSettings() const
{
	const UClimbSettings* Settings = ClimbSettings.Get();
	if (!Settings) {
		Settings = GetDefault<UClimbSettings>();
	}
	return Settings;
}

float AClimbCharacter::GetGravityAcceleration() const
{
	const UCharacterMovementComponent* Movement = GetCharacterMovement();

	// 移動コンポーネントが無い場合は既定の重力を使う
	if (!Movement) {
		return 980.f;
	}

	return FMath::Abs(Movement->GetGravityZ());
}

void AClimbCharacter::DrawHandDebug() const
{
	// 掌が未生成なら描画しない
	if (!LeftHand || !RightHand) {
		return;
	}

	// 壁登りの設定値を取得する
	const UClimbSettings* Settings = GetClimbSettings();

	// 壁面内の可動範囲を表示する
	const float MaxRadius = Settings->MaxHandMoveRadius;
	const FVector LeftShoulderLocation = GetShoulderWorldLocation(true);
	const FVector RightShoulderLocation = GetShoulderWorldLocation(false);
	const FVector LeftCenter(LeftHand->GetComponentLocation().X, LeftShoulderLocation.Y, LeftShoulderLocation.Z);
	const FVector RightCenter(RightHand->GetComponentLocation().X, RightShoulderLocation.Y, RightShoulderLocation.Z);
	DrawDebugCircle(GetWorld(), LeftCenter, MaxRadius, 32, FColor::Cyan, false, -1.f, SDPG_World, 0.5f, FVector::RightVector, FVector::UpVector, false);
	DrawDebugCircle(GetWorld(), RightCenter, MaxRadius, 32, FColor::Orange, false, -1.f, SDPG_World, 0.5f, FVector::RightVector, FVector::UpVector, false);

	// 掌の目標位置を球で表示する
	DrawDebugSphere(GetWorld(), LeftHand->GetComponentLocation(), 6.f, 12, FColor::Cyan, false, -1.f, SDPG_Foreground, 1.f);
	DrawDebugSphere(GetWorld(), RightHand->GetComponentLocation(), 6.f, 12, FColor::Orange, false, -1.f, SDPG_Foreground, 1.f);

	// 入力値と掴み状態を画面に表示する
	if (GEngine) {
		// 掴み状態と肩から掌までの距離を表示する
		const float LeftArmDistance = LeftHand->IsGrabbing() ? (LeftShoulderLocation - LeftHand->GetGrabLocation()).Size() : 0.f;
		const float RightArmDistance = RightHand->IsGrabbing() ? (RightShoulderLocation - RightHand->GetGrabLocation()).Size() : 0.f;
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Cyan, FString::Printf(TEXT("L Move (%.2f, %.2f) Held %s Grab %s Arm %.0f"), LeftHand->GetMoveInput().X, LeftHand->GetMoveInput().Y, LeftHand->IsGrabHeld() ? TEXT("ON") : TEXT("OFF"), LeftHand->IsGrabbing() ? TEXT("ON") : TEXT("OFF"), LeftArmDistance));
		GEngine->AddOnScreenDebugMessage(2, 0.f, FColor::Orange, FString::Printf(TEXT("R Move (%.2f, %.2f) Held %s Grab %s Arm %.0f"), RightHand->GetMoveInput().X, RightHand->GetMoveInput().Y, RightHand->IsGrabHeld() ? TEXT("ON") : TEXT("OFF"), RightHand->IsGrabbing() ? TEXT("ON") : TEXT("OFF"), RightArmDistance));
		GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::White, FString::Printf(TEXT("BodySpeed %.0f"), GrabVelocity.Size()));
	}
}
