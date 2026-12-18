// 2026.12.18 李奕勋 start
#include "Lee/LeeTowerHolds.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Lee/LeeClimbSurfaceBake.h"
#include "Lee/LeeMapEditorTool.h"
#include "Lee/LeeSplitClimbMapEditorModule.h"
#include "Lee/SLeeTowerPanel.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
// 2026.12.17 Lee start
#include "UObject/SavePackage.h"
// 2026.12.17 Lee end

// 2026.12.17 Lee start
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeeTowerHoldTest, "SplitClimb.Editor.TowerHolds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/// @param Parameters 自動テスト実行時に渡される引数。
/// @return 検証を通過した場合または実行対象外の場合は true。
/** @brief 専用の無人プロセスで一時マップだけを使用する。 */
bool FLeeTowerHoldTest::RunTest(const FString& Parameters)
{
	using namespace LeeTowerHolds;
	if (!FApp::IsUnattended() || !FParse::Param(FCommandLine::Get(), TEXT("LeeTowerHoldTest"))
		|| !GEditor || GEditor->PlayWorld)
	{
		AddInfo(TEXT("Requires a dedicated unattended editor with -LeeTowerHoldTest."));
		return true;
	}
	// 2026.12.17 Lee start
	/** @brief 専用プロセスで実マップの選択と編集を検査し、検証用の複製だけを Saved に書き出す。 */
	if (FParse::Param(FCommandLine::Get(), TEXT("LeeTowerRouteTest")))
	{
		UWorld* Route = GEditor->GetEditorWorldContext().World();
		if (!TestTrue(TEXT("Clean route map"), Route && !Route->GetPackage()->IsDirty()
			&& Route->GetPackage()->GetName() == TEXT("/Game/Maps/LV_ReleaseMechanicsTest"))) return false;
		const TSharedRef<FLeeMapEditorTool> RouteTool = GetLeeSplitClimbMapEditorTool();
		const TSharedRef<SLeeTowerPanel> RoutePanel = SNew(SLeeTowerPanel, RouteTool);
		TArray<AActor*> Targets;
		for (AActor* Actor : Route->GetCurrentLevel()->Actors)
		{
			if (Matches(Actor, EKind::Fixed) || Matches(Actor, EKind::Timed) || Matches(Actor, EKind::Wheel))
			{
				Targets.Add(Actor);
			}
		}
		if (!TestEqual(TEXT("Route actor count"), Targets.Num(), 71)) return false;
		for (AActor* Actor : Targets)
		{
			const EKind Kind = Matches(Actor, EKind::Fixed) ? EKind::Fixed :
				Matches(Actor, EKind::Timed) ? EKind::Timed : EKind::Wheel;
			GEditor->SelectNone(false, true, false);
			GEditor->SelectActor(Actor, true, true);
			RoutePanel->Show(&Presets(Kind)[0]);
			RoutePanel->Load(Actor);
			const FString Label = Actor->GetActorLabel();
			const bool bFixed = Kind == EKind::Fixed;
			UBoxComponent* Box = bFixed ? LeeClimbSurfaceBake::GetHoldBox(Actor) : nullptr;
			FSettings Initial{Kind};
			FSettings Edited{Kind};
			if (bFixed)
			{
				if (!TestTrue(Label, Box && !RoutePanel->Active &&
					RouteTool->GetSize().Equals(Box->GetScaledBoxExtent() * 2., .01))) return false;
				const FVector Size = RouteTool->GetSize();
				Initial.Size = FVector2D(Size.X, Size.Z);
				Edited.Size = Initial.Size - FVector2D(2, 2);
				RouteTool->SetSize(FVector(Edited.Size.X, Size.Y, Edited.Size.Y));
				RouteTool->ApplyHold();
				RouteTool->CancelPreview();
			}
			else
			{
				if (!TestTrue(Label, Read(Actor, Initial) && RoutePanel->bEditing &&
					RoutePanel->Draft == Initial)) return false;
				Edited = Initial;
				if (Kind == EKind::Timed)
				{
					Edited.Size += FVector2D(2, 2);
					Edited.Lifetime += 1;
					Edited.DualMultiplier += .25f;
					Edited.RespawnDelay += 1;
				}
				else
				{
					Edited.Radius += 5;
					++Edited.Count;
					Edited.Speed += 3;
				}
				RoutePanel->Draft = Edited;
				RoutePanel->Commit();
			}
			auto Verify = [&](const FSettings& Expected)
			{
				FSettings Actual{Kind};
				if (!bFixed) return Read(Actor, Actual) && Actual == Expected;
				const FVector Extent = Box->GetScaledBoxExtent();
				TArray<FVector> Triangles;
				return FVector2D(Extent.X * 2., Extent.Z * 2.).Equals(Expected.Size, .01)
					&& LeeClimbSurfaceBake::ReadPlaneWorldTriangles(Actor, Triangles) && !Triangles.IsEmpty();
			};
			/** @brief 変更直後、取り消し後、再実行後の三段階で同じ読み取り手順を使って値を照合する。 */
			if (!TestTrue(Label + TEXT(" apply"), Verify(Edited))
				|| !TestTrue(Label + TEXT(" undo"), GEditor->UndoTransaction() && Verify(Initial))
				|| !TestTrue(Label + TEXT(" redo"), GEditor->RedoTransaction() && Verify(Edited))) return false;
		}
		const FString Copy = FPaths::ProjectSavedDir() / TEXT("Backups") /
			(FString(TEXT("TowerRoundTrip_")) + FGuid::NewGuid().ToString() + TEXT(".umap"));
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.SaveFlags = SAVE_KeepDirty;
		if (!TestTrue(TEXT("Save test copy"), UPackage::SavePackage(Route->GetPackage(), Route, *Copy, Args))) return false;
		AddInfo(FString::Printf(TEXT("Checked %d route edits in %s"), Targets.Num(), *Copy));
		return !HasAnyErrors();
	}
	// 2026.12.17 Lee end
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	if (!TestNotNull(TEXT("Temporary editor world"), World)) return false;
	ULevel* Level = World->GetCurrentLevel();
	if (!TestTrue(TEXT("Unsaved level"), Level && !Level->GetPackage()->HasAnyPackageFlags(PKG_Cooked)
		&& Level->GetPackage()->GetName().StartsWith(TEXT("/Temp/")))) return false;
	const TSharedRef<FLeeMapEditorTool> Tool = GetLeeSplitClimbMapEditorTool();
	UClass* FixedClass = Tool->ResolveHoldClass();
	TSharedRef<SLeeTowerPanel> Panel = SNew(SLeeTowerPanel, Tool);
	auto ActorCount = [Level]
	{
		int32 Total = 0;
		for (AActor* Actor : Level->Actors)
		{
			if (IsValid(Actor) && !Actor->IsActorBeingDestroyed()) ++Total;
		}
		return Total;
	};
	int32 Index = 0;
	for (EKind Kind : {EKind::Fixed, EKind::Timed, EKind::Wheel})
	{
		for (const FPreset& Preset : Presets(Kind))
		{
			FString Error;
			Panel->Show(&Preset);
			Panel->SlatePrepass(1.f);
			const FSettings S = Panel->Draft;
			const FVector Point(Preset.PlaneX, 500 * Index++, 300);
			const int32 Before = ActorCount();
			AActor* Hold = Place(*Level, Preset, S, Point, FixedClass, Error);
			if (!TestNotNull(FString::Printf(TEXT("Placement %d %s"), Index, *Error), Hold)) return false;
			if (Kind == EKind::Fixed)
			{
				AActor* Parent = Hold->GetAttachParentActor();
				TestTrue(TEXT("Initial rock scale"), Parent && Parent->GetActorScale3D().Equals(
					FVector(1, S.Size.X / 53., S.Size.Y / 43.), .001));
			}
			const int32 AfterPlacement = ActorCount();
			/** @brief 固定岩と付属部品を含む配置全体が一回の取り消しで戻ることを確認する。 */
			if (!TestTrue(TEXT("Undo placement"), GEditor->UndoTransaction())) return false;
			TestEqual(TEXT("No leftover parts"), ActorCount(), Before);
			if (!TestTrue(TEXT("Redo placement"), GEditor->RedoTransaction())) return false;
			TestEqual(TEXT("All parts restored"), ActorCount(), AfterPlacement);
			if (!TestTrue(TEXT("Restored actor"), IsValid(Hold))) return false;
			TestTrue(TEXT("Correct kind"), Matches(Hold, Kind));
			TestFalse(TEXT("Static bake classification"), Kind != EKind::Fixed && LeeClimbSurfaceBake::IsHoldActor(Hold));
			if (Kind == EKind::Fixed)
			{
				TArray<FVector> Vertices;
				TestTrue(TEXT("Baked face"), LeeClimbSurfaceBake::ReadPlaneWorldTriangles(Hold, Vertices) && Vertices.Num() >= 3);
				for (FVector V : Vertices)
				{
					if (!TestTrue(TEXT("Plane depth"), FMath::IsNearlyEqual(V.X, Point.X, .01))) break;
				}
				AActor* Rock = Hold->GetAttachParentActor();
				if (!TestNotNull(TEXT("Parent rock"), Rock)) return false;
				TestEqual(TEXT("Bridge rock"), Rock->ActorHasTag(TEXT("ReleaseBridge")), Preset.bBridge);
				TestEqual(TEXT("Bridge hold"), Hold->ActorHasTag(TEXT("ReleaseBridge")), Preset.bBridge);
				TestTrue(TEXT("No pawn block"), CastChecked<UPrimitiveComponent>(Rock->GetRootComponent())
					->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore);
				TestTrue(TEXT("Rock scale"), Rock->GetActorScale3D().Equals(FVector(1, S.Size.X / 53., S.Size.Y / 43.), .001));
				Panel->Load(Hold);
				TestTrue(TEXT("Fixed tool loaded"), !Panel->Active && Tool->GetSize().Equals(FVector(S.Size.X, 20, S.Size.Y), .01));
				Tool->CancelPreview();
				continue;
			}

			GEditor->SelectNone(false, true, false);
			GEditor->SelectActor(Hold, true, true);
			Panel->Load(Hold);
			Panel->SlatePrepass(1.f);
			if (!TestTrue(TEXT("Read back"), Panel->bEditing && Panel->Draft == S)) return false;
			const bool bWheel = Kind == EKind::Wheel;
			if (bWheel)
			{
				Panel->Draft.bClockwise = !S.bClockwise;
				Panel->Draft.Speed = 47.f;
				Panel->Draft.Count = 7;
				Panel->Draft.Radius = 160;
				Panel->Draft.Angle = 90;
				Panel->Draft.bUpright = false;
			}
			else
			{
				Panel->Draft.Size = FVector2D(84, 52);
				Panel->Draft.Lifetime = 6;
				Panel->Draft.DualMultiplier = 2;
				Panel->Draft.RespawnDelay = 8;
			}
			const FSettings After = Panel->Draft;
			auto Check = [this, Hold, Kind, bWheel](const FSettings& Expected)
			{
				FSettings Actual{Kind};
				TestTrue(TEXT("Round trip"), Read(Hold, Actual) && Actual == Expected);
				TInlineComponentArray<UBoxComponent*> Grips(Hold);
				TestEqual(TEXT("Grip count"), Grips.Num(), bWheel ? Expected.Count : 1);
				if (!Grips.IsEmpty() && !bWheel)
				{
					TestTrue(TEXT("Grip dimensions"), Grips[0]->GetUnscaledBoxExtent().Equals(
						FVector(1, Expected.Size.X / 2, Expected.Size.Y / 2), .01));
				}
				for (UBoxComponent* Grip : Grips)
				{
					TestTrue(TEXT("Climbable"), Grip->GetCollisionResponseToChannel(ECC_GameTraceChannel1) == ECR_Block);
					if (bWheel) TestTrue(TEXT("Radius"), FMath::IsNearlyEqual(
						FVector::Distance(Grip->GetComponentLocation(), Hold->GetActorLocation()), double(Expected.Radius), .01));
				}
				TInlineComponentArray<UStaticMeshComponent*> Meshes(Hold);
				TestEqual(TEXT("Mesh count"), Meshes.Num(), bWheel ? Expected.Count + 2 : 1);
				for (UStaticMeshComponent* Mesh : Meshes) TestTrue(TEXT("Visual mesh"), Mesh->GetStaticMesh() != nullptr);
			};
			Check(S);
			GEditor->SelectNone(true, true, false);
			Panel->Commit();
			Check(S);
			GEditor->SelectActor(Hold, true, true);
			Panel->Commit();
			Check(After);
			if (!TestTrue(TEXT("Undo edit"), GEditor->UndoTransaction())) return false;
			Check(S);
			if (!TestTrue(TEXT("Redo edit"), GEditor->RedoTransaction())) return false;
			Check(After);
			if (bWheel)
			{
				Panel->Draft.Speed = 0;
				Panel->Commit();
				FSettings Stopped{Kind};
				TestTrue(TEXT("Zero speed"), Read(Hold, Stopped) && Stopped.Speed == 0);
			}
		}
	}
	AddInfo(FString::Printf(TEXT("Checked %d tower presets in an unsaved world."), Index));
	return !HasAnyErrors();
}
// 2026.12.17 Lee end
#endif
// 2026.12.18 李奕勋 end
