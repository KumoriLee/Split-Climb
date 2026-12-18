// 2026.12.18 李奕勋 start
#include "Lee/LeeMeshKind.h"

#include "Lee/LeeClimbSurfaceBake.h"
#include "Lee/LeeMapEditorTool.h"
#include "Lee/LeeMapEditorTypes.h"
#include "Lee/LeeSplitClimbMapEditorModule.h"

#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Selection.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "ScopedTransaction.h"

namespace LeeMeshKind
{
	/** @brief アクタの分類名を格納するタグの接頭辞。 */
	const FString KindTagPrefix(TEXT("SplitClimbKind="));

	namespace
	{
		/** @brief 共有設定のメッシュ分類セクション名。 */
		const TCHAR* const ConfigSectionName = TEXT("SplitClimbMeshKinds");
		/** @brief 未登録メッシュに適用する既定分類の設定キー。 */
		const TCHAR* const DefaultKindKey = TEXT("DefaultKind");

		/** @brief メモリ上にキャッシュされたメッシュ分類マッピング状態。 */
		struct FMappingCache
		{
			/** @brief 設定ファイルの初回読込が完了したか。 */
			bool bLoaded = false;
			/** @brief 個別指定がないメッシュに使う分類。 */
			EKind DefaultKind = EKind::Wall;
			/** @brief 登録順を保持するアセットパスと分類の対応。 */
			TArray<TPair<FString, EKind>> OrderedEntries;
			/** @brief 分類の保存後に配置一覧などへ更新を通知するデリゲート。 */
			FSimpleMulticastDelegate ChangedDelegate;
		};

		/**
		 * @brief 分類と変更通知を共有する静的なキャッシュを取得する。
		 * @return モジュール内で共有する分類キャッシュ。
		 */
		FMappingCache& GetCache()
		{
			static FMappingCache Cache;
			return Cache;
		}

		/// @param Cache 分類設定とメッシュ登録順を保持するキャッシュ。
		/** @brief 初期シード（既定 4 メッシュ）をキャッシュへ投入する。 */
		void PopulateDefaultSeed(FMappingCache& Cache)
		{
			Cache.DefaultKind = EKind::Wall;
			Cache.OrderedEntries.Reset();
			Cache.OrderedEntries.Emplace(TEXT("/Game/LP_RocksandCliffs/Meshes/sm_rock_flat_01.sm_rock_flat_01"), EKind::Platform);
			Cache.OrderedEntries.Emplace(TEXT("/Game/LP_RocksandCliffs/Meshes/sm_cliff_11.sm_cliff_11"), EKind::Wall);
			Cache.OrderedEntries.Emplace(TEXT("/Game/LP_RocksandCliffs/Meshes/sm_rock_slab.sm_rock_slab"), EKind::Wall);
			Cache.OrderedEntries.Emplace(TEXT("/Game/LP_RocksandCliffs/Meshes/sm_rock_small_02.sm_rock_small_02"), EKind::Hold);
		}

		/// @param Cache 分類設定とメッシュ登録順を保持するキャッシュ。
		/// @return 共有設定を書き込めた場合は true。
		/** @brief 現在のキャッシュ内容を Config/DefaultSplitClimbMapEditor.ini へ書き出す。 */
		bool SaveCacheToDisk(const FMappingCache& Cache)
		{
			const FString Path = GetConfigFilePath();
			IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), /*Tree*/ true);

			FConfigFile Config;
			Config.SetString(ConfigSectionName, DefaultKindKey, KindToToken(Cache.DefaultKind));

			const EKind AllKinds[] = { EKind::Platform, EKind::Wall, EKind::Hold, EKind::Decoration };
			for (const EKind Kind : AllKinds)
			{
				TArray<FString> KindPaths;
				for (const TPair<FString, EKind>& Pair : Cache.OrderedEntries)
				{
					if (Pair.Value == Kind)
					{
						KindPaths.Add(Pair.Key);
					}
				}
				Config.SetArray(ConfigSectionName, KindToToken(Kind), KindPaths);
			}

			if (!Config.Write(Path, /*bDoRemoteWrite*/ false))
			{
				UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("LeeMeshKind: failed to write config: %s"), *Path);
				return false;
			}
			return true;
		}

		/** @brief 初回アクセス時に INI からマッピングを読み込む（未作成なら初期シードで生成する）。 */
		void EnsureCacheLoaded()
		{
			FMappingCache& Cache = GetCache();
			if (Cache.bLoaded)
			{
				return;
			}
			Cache.bLoaded = true;

			const FString Path = GetConfigFilePath();
			if (!IFileManager::Get().FileExists(*Path))
			{
				PopulateDefaultSeed(Cache);
				SaveCacheToDisk(Cache);
				return;
			}

			FConfigFile Config;
			Config.Read(Path);
			if (!Config.DoesSectionExist(ConfigSectionName))
			{
				PopulateDefaultSeed(Cache);
				SaveCacheToDisk(Cache);
				return;
			}

			FString DefaultToken;
			EKind ParsedDefault = EKind::Wall;
			if (Config.GetString(ConfigSectionName, DefaultKindKey, DefaultToken) && TryParseKindToken(DefaultToken, ParsedDefault))
			{
				Cache.DefaultKind = ParsedDefault;
			}
			else
			{
				Cache.DefaultKind = EKind::Wall;
			}

			Cache.OrderedEntries.Reset();
			const EKind AllKinds[] = { EKind::Platform, EKind::Wall, EKind::Hold, EKind::Decoration };
			for (const EKind Kind : AllKinds)
			{
				TArray<FString> RawPaths;
				Config.GetArray(ConfigSectionName, KindToToken(Kind), RawPaths);
				for (const FString& Raw : RawPaths)
				{
					const FString Normalized = NormalizeMeshPath(FSoftObjectPath(Raw)).ToString();
					if (Normalized.IsEmpty())
					{
						continue;
					}
					const int32 ExistingIdx = Cache.OrderedEntries.IndexOfByPredicate(
						[&Normalized](const TPair<FString, EKind>& Item)
						{
							return Item.Key.Equals(Normalized, ESearchCase::IgnoreCase);
						});
					if (ExistingIdx != INDEX_NONE)
					{
						Cache.OrderedEntries[ExistingIdx].Value = Kind;
					}
					else
					{
						Cache.OrderedEntries.Emplace(Normalized, Kind);
					}
				}
			}
		}

		/// @param Tags 検索するアクタのタグ一覧。
		/// @param OutKind 見つかった分類の格納先。
		/// @return 有効な分類タグがあれば true。
		/** @brief タグ配列から SplitClimbKind=... を探して解析する。 */
		bool TryReadKindFromTags(const TArray<FName>& Tags, EKind& OutKind)
		{
			for (const FName& Tag : Tags)
			{
				const FString TagStr = Tag.ToString();
				if (TagStr.StartsWith(KindTagPrefix))
				{
					const FString Token = TagStr.Mid(KindTagPrefix.Len());
					if (TryParseKindToken(Token, OutKind))
					{
						return true;
					}
				}
			}
			return false;
		}

		/// @param OutActors 処理対象の静的メッシュアクタを受け取る配列。
		/// @param OutSkippedCount 管理対象外として除いた選択数。
		/** @brief 現在エディタで選択中の管理対象 AStaticMeshActor 配列を収集する。 */
		void CollectSelectedManagedActors(TArray<AStaticMeshActor*>& OutActors, int32& OutSkippedCount)
		{
			OutActors.Reset();
			OutSkippedCount = 0;
			if (!GEditor || !GEditor->GetSelectedActors())
			{
				return;
			}

			for (FSelectionIterator It(*GEditor->GetSelectedActors()); It; ++It)
			{
				AActor* Actor = Cast<AActor>(*It);
				if (!Actor)
				{
					continue;
				}
				if (IsManagedActor(Actor))
				{
					OutActors.Add(CastChecked<AStaticMeshActor>(Actor));
				}
				else
				{
					++OutSkippedCount;
				}
			}
		}

		/// @param Actor メッシュごとの設定を照合するアクタ。
		/// @return メッシュ固有の指定または既定の分類。
		/** @brief 静的メッシュアクタから設定上の推奨分類（マッピングまたは既定分類）を解決する。 */
		EKind ResolveFallbackKindForActor(const AStaticMeshActor& Actor)
		{
			if (LeeClimbSurfaceBake::IsDecorationActor(&Actor))
			{
				return EKind::Decoration;
			}
			const UStaticMeshComponent* Comp = Actor.GetStaticMeshComponent();
			if (LeeClimbSurfaceBake::IsDecorationComponent(Comp))
			{
				return EKind::Decoration;
			}
			const UStaticMesh* Mesh = Comp ? Comp->GetStaticMesh() : nullptr;
			if (Mesh)
			{
				return GetMeshKind(FSoftObjectPath(Mesh));
			}
			return GetDefaultKind();
		}
	}

	/** @brief 列挙値をタグと設定ファイルに共通の識別文字列へ変換する。 */
	const TCHAR* KindToToken(const EKind Kind)
	{
		switch (Kind)
		{
		case EKind::Platform:   return TEXT("Platform");
		case EKind::Wall:       return TEXT("Wall");
		case EKind::Hold:       return TEXT("Hold");
		case EKind::Decoration: return TEXT("Decoration");
		case EKind::None:
		default:                return TEXT("None");
		}
	}

	/** @brief 保存済みの分類文字列を列挙値に戻す。 */
	bool TryParseKindToken(const FString& Token, EKind& OutKind)
	{
		const FString Trimmed = Token.TrimStartAndEnd();
		if (Trimmed.Equals(TEXT("Platform"), ESearchCase::IgnoreCase))
		{
			OutKind = EKind::Platform;
			return true;
		}
		if (Trimmed.Equals(TEXT("Wall"), ESearchCase::IgnoreCase))
		{
			OutKind = EKind::Wall;
			return true;
		}
		if (Trimmed.Equals(TEXT("Hold"), ESearchCase::IgnoreCase))
		{
			OutKind = EKind::Hold;
			return true;
		}
		if (Trimmed.Equals(TEXT("Decoration"), ESearchCase::IgnoreCase))
		{
			OutKind = EKind::Decoration;
			return true;
		}
		return false;
	}

	/** @brief 分類に対応するパネルの表示名を選ぶ。 */
	FText GetKindDisplayName(const EKind Kind)
	{
		switch (Kind)
		{
		case EKind::Platform:   return NSLOCTEXT("SplitClimbMapEditor", "MeshKindPlatform", "平台");
		case EKind::Wall:       return NSLOCTEXT("SplitClimbMapEditor", "MeshKindWall", "岩壁");
		case EKind::Hold:       return NSLOCTEXT("SplitClimbMapEditor", "MeshKindHold", "抓点");
		case EKind::Decoration: return NSLOCTEXT("SplitClimbMapEditor", "MeshKindDecoration", "装饰");
		case EKind::None:
		default:                return NSLOCTEXT("SplitClimbMapEditor", "MeshKindNone", "未分类");
		}
	}

	/** @brief プレイヤーに対する衝突応答を表示名に変換する。 */
	FText GetPawnCollisionDisplayName(const EPawnCollision Mode)
	{
		switch (Mode)
		{
		case EPawnCollision::Block:       return NSLOCTEXT("SplitClimbMapEditor", "PawnColBlock", "阻挡");
		case EPawnCollision::Ignore:      return NSLOCTEXT("SplitClimbMapEditor", "PawnColIgnore", "穿透");
		case EPawnCollision::NoCollision: return NSLOCTEXT("SplitClimbMapEditor", "PawnColNone", "无碰撞");
		case EPawnCollision::Other:
		default:                          return NSLOCTEXT("SplitClimbMapEditor", "PawnColOther", "其他");
		}
	}

	/** @brief 静的メッシュの分類を適用できるアクタか調べる。 */
	bool IsManagedActor(const AActor* Actor)
	{
		if (!IsValid(Actor)
			|| Actor->IsPendingKillPending()
			|| Actor->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject | RF_Transient)
			|| Actor->bIsEditorPreviewActor
			|| Actor->bIsEditorOnlyActor)
		{
			return false;
		}

		if (Actor->ActorHasTag(LeeClimbSurfaceBake::BlockMarkerTag)
			|| LeeClimbSurfaceBake::IsHoldActor(const_cast<AActor*>(Actor)))
		{
			return false;
		}

		const AStaticMeshActor* MeshActor = Cast<AStaticMeshActor>(Actor);
		return MeshActor != nullptr && MeshActor->GetStaticMeshComponent() != nullptr;
	}

	/** @brief 分類がアクタ自身に明示されているか調べる。 */
	bool HasExplicitKindTag(const AActor* Actor)
	{
		if (!IsValid(Actor))
		{
			return false;
		}
		EKind Dummy = EKind::None;
		if (TryReadKindFromTags(Actor->Tags, Dummy))
		{
			return true;
		}
		if (const AStaticMeshActor* MeshActor = Cast<AStaticMeshActor>(Actor))
		{
			if (const UStaticMeshComponent* Comp = MeshActor->GetStaticMeshComponent())
			{
				return TryReadKindFromTags(Comp->ComponentTags, Dummy);
			}
		}
		return false;
	}

	/** @brief アクタに記録された分類をタグから読み出す。 */
	EKind GetKind(const AActor* Actor)
	{
		if (!IsValid(Actor))
		{
			return EKind::None;
		}

		EKind Parsed = EKind::None;
		if (TryReadKindFromTags(Actor->Tags, Parsed))
		{
			return Parsed;
		}

		const AStaticMeshActor* MeshActor = Cast<AStaticMeshActor>(Actor);
		const UStaticMeshComponent* Comp = MeshActor ? MeshActor->GetStaticMeshComponent() : nullptr;
		if (Comp && TryReadKindFromTags(Comp->ComponentTags, Parsed))
		{
			return Parsed;
		}

		// 旧装飾ツールで配置済みの SplitClimbDecoration アクタは装飾として扱う
		if (LeeClimbSurfaceBake::IsDecorationActor(Actor) || LeeClimbSurfaceBake::IsDecorationComponent(Comp))
		{
			return EKind::Decoration;
		}

		return EKind::None;
	}

	/** @brief 衝突の有効状態とポーン用チャンネルの応答を照合する。 */
	EPawnCollision GetPawnCollision(const AStaticMeshActor* Actor)
	{
		if (!IsValid(Actor))
		{
			return EPawnCollision::Other;
		}

		const UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
		if (!Comp)
		{
			return EPawnCollision::Other;
		}

		if (!Actor->GetActorEnableCollision()
			|| !Comp->IsCollisionEnabled()
			|| Comp->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
		{
			return EPawnCollision::NoCollision;
		}

		const ECollisionResponse PawnResp = Comp->GetCollisionResponseToChannel(ECC_Pawn);
		if (PawnResp == ECR_Block)
		{
			return EPawnCollision::Block;
		}
		if (PawnResp == ECR_Ignore)
		{
			return EPawnCollision::Ignore;
		}
		return EPawnCollision::Other;
	}

	/** @brief 分類に応じた標準の衝突応答を選ぶ。 */
	EPawnCollision GetDefaultCollision(const EKind Kind)
	{
		return (Kind == EKind::Decoration) ? EPawnCollision::NoCollision : EPawnCollision::Block;
	}

	/** @brief 変更を記録しながらプレイヤーに対する衝突応答を変更する。 */
	void ApplyPawnCollision(AStaticMeshActor& Actor, const EPawnCollision Mode)
	{
		UStaticMeshComponent* Comp = Actor.GetStaticMeshComponent();
		if (!Comp)
		{
			return;
		}

		Actor.Modify();
		Comp->Modify();

		// StaticMesh アセット既定プロファイルへの自動巻き戻りを防ぐため、インスタンス固有設定へ切り替える
		Comp->bUseDefaultCollision = false;

		if (Mode == EPawnCollision::NoCollision)
		{
			Comp->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetCollisionResponseToAllChannels(ECR_Ignore);
			Comp->SetGenerateOverlapEvents(false);
			Comp->CanCharacterStepUpOn = ECB_No;
			Comp->SetCanEverAffectNavigation(false);
			Actor.SetActorEnableCollision(false);
			Actor.MarkPackageDirty();
			return;
		}

		// 無衝突状態からの復帰時は先に標準の BlockAll と有効フラグを復元する
		const bool bWasDisabled = !Actor.GetActorEnableCollision()
			|| !Comp->IsCollisionEnabled()
			|| Comp->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			|| Comp->GetCollisionProfileName() == UCollisionProfile::NoCollision_ProfileName;
		if (bWasDisabled)
		{
			Actor.SetActorEnableCollision(true);
			Comp->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Comp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Comp->SetCanEverAffectNavigation(true);
		}
		else
		{
			Actor.SetActorEnableCollision(true);
		}

		if (Mode == EPawnCollision::Block)
		{
			Comp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
			Comp->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
		}
		else if (Mode == EPawnCollision::Ignore)
		{
			Comp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			Comp->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
			Comp->CanCharacterStepUpOn = ECB_No;
		}

		Actor.MarkPackageDirty();
	}

	/** @brief 分類に対応する衝突応答と乗り上がり可否を適用する。 */
	void ApplyDefaultCollisionForKind(AStaticMeshActor& Actor, const EKind Kind)
	{
		UStaticMeshComponent* Comp = Actor.GetStaticMeshComponent();
		if (!Comp)
		{
			return;
		}

		ApplyPawnCollision(Actor, GetDefaultCollision(Kind));

		if (Kind == EKind::Platform || Kind == EKind::Wall)
		{
			Comp->CanCharacterStepUpOn = ECB_Yes;
		}
		else if (Kind == EKind::Hold || Kind == EKind::Decoration)
		{
			Comp->CanCharacterStepUpOn = ECB_No;
		}
	}

	/** @brief 分類タグを更新し、指定された場合だけ衝突も既定値に合わせる。 */
	void SetKind(AStaticMeshActor& Actor, const EKind Kind, const bool bApplyDefaultCollision)
	{
		UStaticMeshComponent* Comp = Actor.GetStaticMeshComponent();

		Actor.Modify();
		if (Comp)
		{
			Comp->Modify();
		}

		const FString Prefix = KindTagPrefix;
		Actor.Tags.RemoveAll([&Prefix](const FName& Tag)
		{
			return Tag.ToString().StartsWith(Prefix);
		});
		if (Comp)
		{
			Comp->ComponentTags.RemoveAll([&Prefix](const FName& Tag)
			{
				return Tag.ToString().StartsWith(Prefix);
			});
		}

		if (Kind != EKind::None)
		{
			const FName NewKindTag(*(Prefix + KindToToken(Kind)));
			Actor.Tags.AddUnique(NewKindTag);
		}

		// 装飾分類と既存の SplitClimbDecoration インターセプトタグを同期する
		if (Kind == EKind::Decoration)
		{
			Actor.Tags.AddUnique(LeeMapEditor::DecorationTag);
			if (Comp)
			{
				Comp->ComponentTags.AddUnique(LeeMapEditor::DecorationTag);
			}
		}
		else
		{
			Actor.Tags.Remove(LeeMapEditor::DecorationTag);
			if (Comp)
			{
				Comp->ComponentTags.Remove(LeeMapEditor::DecorationTag);
			}
		}

		if (bApplyDefaultCollision && Kind != EKind::None)
		{
			ApplyDefaultCollisionForKind(Actor, Kind);
		}

		Actor.MarkPackageDirty();
	}

	/** @brief プロジェクト共通の分類設定ファイルの場所を組み立てる。 */
	FString GetConfigFilePath()
	{
		return FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("DefaultSplitClimbMapEditor.ini"));
	}

	/** @brief パッケージ名とオブジェクトパスを同じ形式にそろえる。 */
	FSoftObjectPath NormalizeMeshPath(const FSoftObjectPath& MeshPath)
	{
		FString Raw = MeshPath.ToString().TrimStartAndEnd();
		if (Raw.IsEmpty())
		{
			return FSoftObjectPath();
		}

		// パッケージパスのみ（例: /Game/Meshes/SM_Rock）の場合は .SM_Rock を補う
		int32 DotIndex = INDEX_NONE;
		if (!Raw.FindChar(TEXT('.'), DotIndex))
		{
			const FString AssetName = FPackageName::GetLongPackageAssetName(Raw);
			if (!AssetName.IsEmpty())
			{
				Raw = FString::Printf(TEXT("%s.%s"), *Raw, *AssetName);
			}
		}
		return FSoftObjectPath(Raw);
	}

	/** @brief 正規化したパスに個別の分類が登録されているか検索する。 */
	bool HasExplicitMeshKind(const FSoftObjectPath& MeshPath, EKind* OutKind)
	{
		EnsureCacheLoaded();
		const FString Normalized = NormalizeMeshPath(MeshPath).ToString();
		if (Normalized.IsEmpty())
		{
			return false;
		}

		const FMappingCache& Cache = GetCache();
		for (const TPair<FString, EKind>& Item : Cache.OrderedEntries)
		{
			if (Item.Key.Equals(Normalized, ESearchCase::IgnoreCase))
			{
				if (OutKind)
				{
					*OutKind = Item.Value;
				}
				return true;
			}
		}
		return false;
	}

	/** @brief 個別登録がなければ未登録メッシュ用の分類を選ぶ。 */
	EKind GetMeshKind(const FSoftObjectPath& MeshPath)
	{
		EKind Found = EKind::Wall;
		if (HasExplicitMeshKind(MeshPath, &Found))
		{
			return Found;
		}
		return GetDefaultKind();
	}

	/** @brief 素材ごとの分類を更新して保存し、変更を購読先へ伝える。 */
	bool SetMeshKind(const FSoftObjectPath& MeshPath, const EKind Kind)
	{
		if (Kind == EKind::None)
		{
			return false;
		}

		EnsureCacheLoaded();
		const FString Normalized = NormalizeMeshPath(MeshPath).ToString();
		if (Normalized.IsEmpty())
		{
			return false;
		}

		FMappingCache& Cache = GetCache();
		const int32 ExistingIdx = Cache.OrderedEntries.IndexOfByPredicate(
			[&Normalized](const TPair<FString, EKind>& Item)
			{
				return Item.Key.Equals(Normalized, ESearchCase::IgnoreCase);
			});

		if (ExistingIdx != INDEX_NONE)
		{
			if (Cache.OrderedEntries[ExistingIdx].Value == Kind)
			{
				return true;
			}
			Cache.OrderedEntries[ExistingIdx].Value = Kind;
		}
		else
		{
			Cache.OrderedEntries.Emplace(Normalized, Kind);
		}

		if (!SaveCacheToDisk(Cache))
		{
			return false;
		}

		Cache.ChangedDelegate.Broadcast();
		return true;
	}

	/** @brief 個別に登録されていないメッシュに使う分類を読み出す。 */
	EKind GetDefaultKind()
	{
		EnsureCacheLoaded();
		return GetCache().DefaultKind;
	}

	/** @brief 未登録メッシュの扱いを変更して保存結果を反映する。 */
	bool SetDefaultKind(const EKind Kind)
	{
		if (Kind == EKind::None)
		{
			return false;
		}

		EnsureCacheLoaded();
		FMappingCache& Cache = GetCache();
		if (Cache.DefaultKind == Kind)
		{
			return true;
		}

		Cache.DefaultKind = Kind;
		if (!SaveCacheToDisk(Cache))
		{
			return false;
		}

		Cache.ChangedDelegate.Broadcast();
		return true;
	}

	/** @brief 指定された分類のパスだけを登録順に抽出する。 */
	TArray<FSoftObjectPath> GetMeshesOfKind(const EKind Kind)
	{
		EnsureCacheLoaded();
		TArray<FSoftObjectPath> Result;
		for (const TPair<FString, EKind>& Item : GetCache().OrderedEntries)
		{
			if (Item.Value == Kind)
			{
				Result.Emplace(Item.Key);
			}
		}
		return Result;
	}

	/** @brief 分類の変更を監視するための共有デリゲートを提供する。 */
	FSimpleMulticastDelegate& OnMappingChanged()
	{
		EnsureCacheLoaded();
		return GetCache().ChangedDelegate;
	}

	/** @brief ドロップで新しく配置したメッシュに分類と対応する衝突設定を与える。 */
	void ClassifyDroppedActors(const TArray<AActor*>& Actors)
	{
		TArray<AStaticMeshActor*> Targets;
		for (AActor* Actor : Actors)
		{
			if (IsManagedActor(Actor))
			{
				Targets.Add(CastChecked<AStaticMeshActor>(Actor));
			}
		}
		if (Targets.IsEmpty())
		{
			return;
		}

		// エンジンのドロップトランザクションが継続中（GUndo != nullptr）なら同一トランザクションへ合流し、
		// 無ければ独立トランザクションを開いて Undo/Redo の整合性を保証する
		TUniquePtr<FScopedTransaction> FallbackTransaction;
		if (GUndo == nullptr)
		{
			FallbackTransaction = MakeUnique<FScopedTransaction>(
				TEXT("SplitClimbMapEditor"),
				NSLOCTEXT("SplitClimbMapEditor", "AutoClassifyDroppedTransaction", "SplitClimb 自动设置摆放分类与碰撞"),
				nullptr);
		}

		for (AStaticMeshActor* MeshActor : Targets)
		{
			const EKind TargetKind = ResolveFallbackKindForActor(*MeshActor);
			SetKind(*MeshActor, TargetKind, /*bApplyDefaultCollision*/ true);
		}
	}

	/** @brief 選択中のアクタについて分類別と衝突応答別の件数を集計する。 */
	FSelectionSummary SummarizeSelection()
	{
		FSelectionSummary Summary;
		TArray<AStaticMeshActor*> SelectedActors;
		CollectSelectedManagedActors(SelectedActors, Summary.SkippedNonManaged);
		Summary.TotalManaged = SelectedActors.Num();

		for (const AStaticMeshActor* MeshActor : SelectedActors)
		{
			const EKind Kind = GetKind(MeshActor);
			const EPawnCollision Col = GetPawnCollision(MeshActor);

			const uint8 KindIdx = FMath::Min<uint8>(static_cast<uint8>(Kind), 4);
			const uint8 ColIdx = FMath::Min<uint8>(static_cast<uint8>(Col), 3);
			++Summary.KindCounts[KindIdx];
			++Summary.CollisionCounts[ColIdx];

			if (Kind != EKind::Decoration && Col == EPawnCollision::NoCollision)
			{
				Summary.bHasNonDecorNoCollision = true;
			}
		}
		return Summary;
	}

	/** @brief 管理対象に絞って選択中のメッシュの分類をまとめて変更する。 */
	FString SetKindOnSelection(const EKind Kind, const bool bApplyDefaultCollision)
	{
		if (Kind == EKind::None)
		{
			return TEXT("无效的目标分类");
		}

		TArray<AStaticMeshActor*> SelectedActors;
		int32 SkippedCount = 0;
		CollectSelectedManagedActors(SelectedActors, SkippedCount);
		if (SelectedActors.IsEmpty())
		{
			return (SkippedCount > 0)
				? FString::Printf(TEXT("未选中可管理的静态网格（已跳过 %d 个非静态网格对象）"), SkippedCount)
				: TEXT("请先在视口或大纲视图中选中一个或多个静态网格 Actor");
		}

		FScopedTransaction Transaction(
			TEXT("SplitClimbMapEditor"),
			NSLOCTEXT("SplitClimbMapEditor", "SetMeshKindTransaction", "SplitClimb 设置物体分类"),
			nullptr);

		for (AStaticMeshActor* MeshActor : SelectedActors)
		{
			SetKind(*MeshActor, Kind, bApplyDefaultCollision);
		}

		const FString KindName = GetKindDisplayName(Kind).ToString();
		const FString CollisionSuffix = bApplyDefaultCollision
			? FString::Printf(TEXT("，并套用默认玩家碰撞（%s）"), *GetPawnCollisionDisplayName(GetDefaultCollision(Kind)).ToString())
			: TEXT("（保持原有碰撞不变）");
		const FString SkipSuffix = (SkippedCount > 0)
			? FString::Printf(TEXT("（已跳过 %d 个非管理对象）"), SkippedCount)
			: TEXT("");
		return FString::Printf(TEXT("已将 %d 个静态网格设为「%s」%s%s"),
			SelectedActors.Num(), *KindName, *CollisionSuffix, *SkipSuffix);
	}

	/** @brief 選択された管理対象に同じ衝突応答を適用する。 */
	FString ApplyPawnCollisionOnSelection(const EPawnCollision Mode)
	{
		if (Mode == EPawnCollision::Other)
		{
			return TEXT("无效的玩家碰撞模式");
		}

		TArray<AStaticMeshActor*> SelectedActors;
		int32 SkippedCount = 0;
		CollectSelectedManagedActors(SelectedActors, SkippedCount);
		if (SelectedActors.IsEmpty())
		{
			return (SkippedCount > 0)
				? FString::Printf(TEXT("未选中可管理的静态网格（已跳过 %d 个非静态网格对象）"), SkippedCount)
				: TEXT("请先在视口或大纲视图中选中一个或多个静态网格 Actor");
		}

		FScopedTransaction Transaction(
			TEXT("SplitClimbMapEditor"),
			NSLOCTEXT("SplitClimbMapEditor", "ApplyPawnCollisionTransaction", "SplitClimb 修改玩家碰撞关系"),
			nullptr);

		for (AStaticMeshActor* MeshActor : SelectedActors)
		{
			ApplyPawnCollision(*MeshActor, Mode);
		}

		const FString ColName = GetPawnCollisionDisplayName(Mode).ToString();
		const FString SkipSuffix = (SkippedCount > 0)
			? FString::Printf(TEXT("（已跳过 %d 个非管理对象）"), SkippedCount)
			: TEXT("");
		return FString::Printf(TEXT("已将 %d 个静态网格的玩家碰撞设为「%s」%s"),
			SelectedActors.Num(), *ColName, *SkipSuffix);
	}

	/** @brief 各アクタの分類を解決して標準の衝突設定に戻す。 */
	FString RestoreDefaultCollisionOnSelection()
	{
		TArray<AStaticMeshActor*> SelectedActors;
		int32 SkippedCount = 0;
		CollectSelectedManagedActors(SelectedActors, SkippedCount);
		if (SelectedActors.IsEmpty())
		{
			return (SkippedCount > 0)
				? FString::Printf(TEXT("未选中可管理的静态网格（已跳过 %d 个非静态网格对象）"), SkippedCount)
				: TEXT("请先在视口或大纲视图中选中一个或多个静态网格 Actor");
		}

		FScopedTransaction Transaction(
			TEXT("SplitClimbMapEditor"),
			NSLOCTEXT("SplitClimbMapEditor", "RestoreDefaultCollisionTransaction", "SplitClimb 恢复分类默认碰撞"),
			nullptr);

		for (AStaticMeshActor* MeshActor : SelectedActors)
		{
			EKind Kind = GetKind(MeshActor);
			if (Kind == EKind::None)
			{
				Kind = ResolveFallbackKindForActor(*MeshActor);
			}
			ApplyDefaultCollisionForKind(*MeshActor, Kind);
		}

		const FString SkipSuffix = (SkippedCount > 0)
			? FString::Printf(TEXT("（已跳过 %d 个非管理对象）"), SkippedCount)
			: TEXT("");
		return FString::Printf(TEXT("已将 %d 个静态网格恢复为所属分类的默认玩家碰撞%s"),
			SelectedActors.Num(), *SkipSuffix);
	}

	/** @brief 衝突設定に触れず、分類が欠けている静的メッシュにタグを補う。 */
	int32 TagUnclassifiedInLevel(UWorld* World, FString* OutMessage)
	{
		if (!World || !World->GetCurrentLevel())
		{
			if (OutMessage)
			{
				*OutMessage = TEXT("没有可编辑的当前关卡");
			}
			return 0;
		}

		ULevel* CurrentLevel = World->GetCurrentLevel();
		TArray<AStaticMeshActor*> UnclassifiedActors;
		for (AActor* Actor : CurrentLevel->Actors)
		{
			if (IsManagedActor(Actor) && !HasExplicitKindTag(Actor))
			{
				UnclassifiedActors.Add(CastChecked<AStaticMeshActor>(Actor));
			}
		}

		if (UnclassifiedActors.IsEmpty())
		{
			if (OutMessage)
			{
				*OutMessage = TEXT("当前关卡所有静态网格均已有分类标签，无需补写");
			}
			return 0;
		}

		FScopedTransaction Transaction(
			TEXT("SplitClimbMapEditor"),
			NSLOCTEXT("SplitClimbMapEditor", "TagUnclassifiedTransaction", "SplitClimb 识别未分类静态网格"),
			nullptr);

		int32 Counts[4] = { 0, 0, 0, 0 };
		for (AStaticMeshActor* MeshActor : UnclassifiedActors)
		{
			const EKind ResolvedKind = ResolveFallbackKindForActor(*MeshActor);
			// 既存の衝突設定を一切書き換えないため bApplyDefaultCollision = false を厳守する
			SetKind(*MeshActor, ResolvedKind, /*bApplyDefaultCollision*/ false);
			const uint8 Idx = FMath::Min<uint8>(static_cast<uint8>(ResolvedKind), 3);
			++Counts[Idx];
		}

		if (OutMessage)
		{
			*OutMessage = FString::Printf(
				TEXT("已为 %d 个未分类静态网格补写标签（平台 %d · 岩壁 %d · 抓点 %d · 装饰 %d），原有碰撞保持不变"),
				UnclassifiedActors.Num(), Counts[0], Counts[1], Counts[2], Counts[3]);
		}
		return UnclassifiedActors.Num();
	}

	/** @brief 指定された分類に一致する管理対象をレベル内から選択する。 */
	int32 SelectAllOfKind(UWorld* World, const EKind Kind, FString* OutMessage)
	{
		if (!GEditor || !World || !World->GetCurrentLevel())
		{
			if (OutMessage)
			{
				*OutMessage = TEXT("没有可编辑的当前关卡");
			}
			return 0;
		}

		ULevel* CurrentLevel = World->GetCurrentLevel();
		TArray<AStaticMeshActor*> Matches;
		for (AActor* Actor : CurrentLevel->Actors)
		{
			if (IsManagedActor(Actor) && GetKind(Actor) == Kind)
			{
				Matches.Add(CastChecked<AStaticMeshActor>(Actor));
			}
		}

		FScopedTransaction Transaction(
			TEXT("SplitClimbMapEditor"),
			NSLOCTEXT("SplitClimbMapEditor", "SelectAllOfKindTransaction", "SplitClimb 按分类选择静态网格"),
			nullptr);

		GEditor->SelectNone(/*bNoteSelectionChange*/ false, /*bDeselectBSPSurfs*/ true, /*bWarnAboutManyActors*/ false);
		for (AStaticMeshActor* MeshActor : Matches)
		{
			GEditor->SelectActor(MeshActor, /*bInSelected*/ true, /*bNotify*/ false, /*bSelectEvenIfHidden*/ true);
		}
		GEditor->NoteSelectionChange();

		if (OutMessage)
		{
			const FString KindName = GetKindDisplayName(Kind).ToString();
			*OutMessage = FString::Printf(TEXT("已选中当前关卡内 %d 个「%s」静态网格"), Matches.Num(), *KindName);
		}
		return Matches.Num();
	}
}
// 2026.12.18 李奕勋 end
