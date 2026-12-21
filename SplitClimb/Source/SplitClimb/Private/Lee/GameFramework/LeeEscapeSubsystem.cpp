// 2026.12.21 李奕勋 start
#include "Lee/GameFramework/LeeEscapeSubsystem.h"

#include "Engine/Console.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/KismetSystemLibrary.h"

/** @brief UI 専用の画面でも短押しを検出し、長押し用の入力はそのままゲームに渡す。 */
class FLeeEscapeInput final : public IInputProcessor
{
public:
	explicit FLeeEscapeInput(UWorld& InWorld) : World(&InWorld) {}

	void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}

	/** @brief キーリピートで押下開始時刻を更新しない。 */
	bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
	{
		if (Event.GetKey() == EKeys::Escape && !Event.IsRepeat())
		{
			PressedAt.Reset();
			const UGameViewportClient* Viewport = World.IsValid() ? World->GetGameViewport() : nullptr;
			if (Viewport && (!Viewport->ViewportConsole || !Viewport->ViewportConsole->ConsoleActive()))
			{
				PressedAt = FPlatformTime::Seconds();
			}
		}
		return false;
	}

	/** @brief 同じワールドで押して離した場合だけ終了し、長押しの途中解除は取り消しとする。 */
	bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
	{
		if (Event.GetKey() == EKeys::Escape)
		{
			const bool bQuit = IsTapPending();
			PressedAt.Reset();
			if (bQuit && World.IsValid())
			{
				UKismetSystemLibrary::QuitGame(World.Get(), nullptr, EQuitPreference::Quit, false);
				// 2026.12.21 李奕勋 start
				return true;
				// 2026.12.21 李奕勋 end
			}
		}
		return false;
	}

	/** @brief アプリ切替前の押下を復帰後のキー解放と組み合わせない。 */
	void OnActivationChanged(bool)
	{
		PressedAt.Reset();
	}

	/** @return 短押しとして終了できる時間内なら true。 */
	bool IsTapPending() const
	{
		constexpr double TapSeconds = 0.3;
		return PressedAt.IsSet() && FPlatformTime::Seconds() - PressedAt.GetValue() <= TapSeconds;
	}

private:
	TWeakObjectPtr<UWorld> World;
	TOptional<double> PressedAt;
};

bool ULeeEscapeSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game;
}

void ULeeEscapeSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const FName Map = InWorld.GetPackage()->GetFName();
	if ((Map == TEXT("/Game/Maps/LV_Title_3D") || Map == TEXT("/Game/Maps/LV_ReleaseMechanicsTest")
		|| Map == TEXT("/Game/Maps/LV_Result")) && FSlateApplication::IsInitialized())
	{
		Input = MakeShared<FLeeEscapeInput>(InWorld);
		FSlateApplication& Slate = FSlateApplication::Get();
		Slate.RegisterInputPreProcessor(Input);
		Slate.OnApplicationActivationStateChanged().AddSP(Input.ToSharedRef(), &FLeeEscapeInput::OnActivationChanged);
	}
}

void ULeeEscapeSubsystem::Deinitialize()
{
	if (Input && FSlateApplication::IsInitialized())
	{
		FSlateApplication& Slate = FSlateApplication::Get();
		Slate.OnApplicationActivationStateChanged().RemoveAll(Input.Get());
		Slate.UnregisterInputPreProcessor(Input);
	}
	Input.Reset();
	Super::Deinitialize();
}

bool ULeeEscapeSubsystem::IsTapPending() const
{
	return Input && Input->IsTapPending();
}
// 2026.12.21 李奕勋 end
