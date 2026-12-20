// 2026.12.20 李奕勋 start
#include "Lee/LeeResultBus3DBuilderCommandlet.h"

#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/LevelScriptActor.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/RectLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Lee/Result3D/LeeResultBus3DActor.h"
#include "Lee/Result3D/LeeResultBus3DGameMode.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionAppendVector.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionFrac.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialInstanceConstant.h"
#include "MeshDescription.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogLeeResultBus3DBuilder, Log, All);

namespace
{
	/** @brief 窓外の 2D 雪山背景と近景パララックスプロップ用のシンプルメッシュビルダー。 */
	class FParallaxMeshBuilder
	{
	public:
		FParallaxMeshBuilder()
		{
			Attributes = MakeUnique<FStaticMeshAttributes>(MeshDesc);
			Attributes->Register();
			VertexPositions = Attributes->GetVertexPositions();
			VertexInstanceNormals = Attributes->GetVertexInstanceNormals();
			VertexInstanceUVs = Attributes->GetVertexInstanceUVs();
			VertexInstanceUVs.SetNumChannels(1);
			PolygonGroupMaterialSlotNames = Attributes->GetPolygonGroupMaterialSlotNames();
		}

		int32 GetOrAddSlot(FName SlotName)
		{
			if (const int32* Found = SlotIndices.Find(SlotName))
			{
				return *Found;
			}
			const FPolygonGroupID GroupId = MeshDesc.CreatePolygonGroup();
			PolygonGroupMaterialSlotNames[GroupId] = SlotName;
			const int32 Index = PolygonGroups.Add(GroupId);
			SlotIndices.Add(SlotName, Index);
			OrderedSlotNames.Add(SlotName);
			return Index;
		}

		void AddTri(int32 SlotIdx, const FVector3f& A, const FVector3f& B, const FVector3f& C,
			const FVector3f& NA, const FVector3f& NB, const FVector3f& NC,
			const FVector2f& UVA, const FVector2f& UVB, const FVector2f& UVC)
		{
			const FVertexID VA = MeshDesc.CreateVertex();
			const FVertexID VB = MeshDesc.CreateVertex();
			const FVertexID VC = MeshDesc.CreateVertex();
			VertexPositions[VA] = A;
			VertexPositions[VB] = B;
			VertexPositions[VC] = C;

			const FVertexInstanceID IA = MeshDesc.CreateVertexInstance(VA);
			const FVertexInstanceID IB = MeshDesc.CreateVertexInstance(VB);
			const FVertexInstanceID IC = MeshDesc.CreateVertexInstance(VC);
			VertexInstanceNormals[IA] = NA.GetSafeNormal();
			VertexInstanceNormals[IB] = NB.GetSafeNormal();
			VertexInstanceNormals[IC] = NC.GetSafeNormal();
			VertexInstanceUVs.Set(IA, 0, UVA);
			VertexInstanceUVs.Set(IB, 0, UVB);
			VertexInstanceUVs.Set(IC, 0, UVC);

			MeshDesc.CreateTriangle(PolygonGroups[SlotIdx], { IA, IB, IC });
		}

		void AddQuad(int32 SlotIdx, const FVector3f& P0, const FVector3f& P1, const FVector3f& P2, const FVector3f& P3,
			const FVector2f& UV0 = FVector2f(0.f, 0.f), const FVector2f& UV1 = FVector2f(1.f, 0.f),
			const FVector2f& UV2 = FVector2f(1.f, 1.f), const FVector2f& UV3 = FVector2f(0.f, 1.f))
		{
			const FVector3f N = FVector3f::CrossProduct(P2 - P0, P1 - P0).GetSafeNormal();
			AddTri(SlotIdx, P0, P1, P2, N, N, N, UV0, UV1, UV2);
			AddTri(SlotIdx, P0, P2, P3, N, N, N, UV0, UV2, UV3);
		}

		void AddBox(int32 SlotIdx, const FVector3f& Center, const FVector3f& Size)
		{
			const FVector3f H = Size * 0.5f;
			auto P = [&](float X, float Y, float Z) { return Center + FVector3f(X, Y, Z); };
			AddQuad(SlotIdx, P( H.X, -H.Y, -H.Z), P( H.X,  H.Y, -H.Z), P( H.X,  H.Y,  H.Z), P( H.X, -H.Y,  H.Z));
			AddQuad(SlotIdx, P(-H.X,  H.Y, -H.Z), P(-H.X, -H.Y, -H.Z), P(-H.X, -H.Y,  H.Z), P(-H.X,  H.Y,  H.Z));
			AddQuad(SlotIdx, P( H.X,  H.Y, -H.Z), P(-H.X,  H.Y, -H.Z), P(-H.X,  H.Y,  H.Z), P( H.X,  H.Y,  H.Z));
			AddQuad(SlotIdx, P(-H.X, -H.Y, -H.Z), P( H.X, -H.Y, -H.Z), P( H.X, -H.Y,  H.Z), P(-H.X, -H.Y,  H.Z));
			AddQuad(SlotIdx, P(-H.X, -H.Y,  H.Z), P( H.X, -H.Y,  H.Z), P( H.X,  H.Y,  H.Z), P(-H.X,  H.Y,  H.Z));
			AddQuad(SlotIdx, P(-H.X,  H.Y, -H.Z), P( H.X,  H.Y, -H.Z), P( H.X, -H.Y, -H.Z), P(-H.X, -H.Y, -H.Z));
		}

		void AddCylinder(int32 SlotIdx, const FVector3f& Start, const FVector3f& End, float Radius, int32 Sides = 10)
		{
			const FVector3f Axis = End - Start;
			const float Len = Axis.Size();
			if (Len < KINDA_SMALL_NUMBER || Radius < KINDA_SMALL_NUMBER)
			{
				return;
			}
			const FVector3f Dir = Axis / Len;
			const FVector3f Ref = FMath::Abs(Dir.Z) < 0.9f ? FVector3f(0.f, 0.f, 1.f) : FVector3f(1.f, 0.f, 0.f);
			const FVector3f U = FVector3f::CrossProduct(Ref, Dir).GetSafeNormal();
			const FVector3f V = FVector3f::CrossProduct(Dir, U).GetSafeNormal();

			for (int32 i = 0; i < Sides; ++i)
			{
				const float A0 = (2.f * PI * i) / Sides;
				const float A1 = (2.f * PI * (i + 1)) / Sides;
				const FVector3f N0 = U * FMath::Cos(A0) + V * FMath::Sin(A0);
				const FVector3f N1 = U * FMath::Cos(A1) + V * FMath::Sin(A1);
				const FVector3f S0 = Start + N0 * Radius;
				const FVector3f S1 = Start + N1 * Radius;
				const FVector3f E0 = End + N0 * Radius;
				const FVector3f E1 = End + N1 * Radius;
				AddTri(SlotIdx, S0, E0, E1, N0, N0, N1, FVector2f(0.f, 0.f), FVector2f(0.f, 1.f), FVector2f(1.f, 1.f));
				AddTri(SlotIdx, S0, E1, S1, N0, N1, N1, FVector2f(0.f, 0.f), FVector2f(1.f, 1.f), FVector2f(1.f, 0.f));
			}
		}

		void AddCardTriFacingNegX(int32 SlotIdx, float X, const FVector2f& A, const FVector2f& B, const FVector2f& C)
		{
			const FVector3f PA(X, A.X, A.Y);
			const FVector3f PB(X, B.X, B.Y);
			const FVector3f PC(X, C.X, C.Y);
			const FVector3f N(-1.f, 0.f, 0.f);
			AddTri(SlotIdx, PA, PC, PB, N, N, N, FVector2f(0.5f, 0.f), FVector2f(1.f, 1.f), FVector2f(0.f, 1.f));
		}

		FMeshDescription MeshDesc;
		TUniquePtr<FStaticMeshAttributes> Attributes;
		TVertexAttributesRef<FVector3f> VertexPositions;
		TVertexInstanceAttributesRef<FVector3f> VertexInstanceNormals;
		TVertexInstanceAttributesRef<FVector2f> VertexInstanceUVs;
		TPolygonGroupAttributesRef<FName> PolygonGroupMaterialSlotNames;
		TArray<FPolygonGroupID> PolygonGroups;
		TMap<FName, int32> SlotIndices;
		TArray<FName> OrderedSlotNames;
	};

	bool SaveAssetPackage(UPackage* Package, UObject* Asset)
	{
		if (!Package || !Asset)
		{
			return false;
		}
		Asset->SetFlags(RF_Public | RF_Standalone);
		Package->MarkPackageDirty();
		FAssetRegistryModule::AssetCreated(Asset);

		const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.Error = GError;
		Args.SaveFlags = SAVE_NoError;
		return UPackage::SavePackage(Package, Asset, *Filename, Args);
	}

	UPackage* LoadOrCreatePackage(const FString& LongPackageName)
	{
		UPackage* Pkg = CreatePackage(*LongPackageName);
		Pkg->FullyLoad();
		return Pkg;
	}

	/** @brief 2D 近景プロップ用の簡易 PBR マスターを作成する。 */
	UMaterial* CreatePbrMasterMaterial(const FString& PackagePath)
	{
		UPackage* Pkg = LoadOrCreatePackage(PackagePath);
		const FName AssetName(*FPackageName::GetLongPackageAssetName(PackagePath));
		UMaterial* Mat = NewObject<UMaterial>(Pkg, AssetName, RF_Public | RF_Standalone);
		Mat->BlendMode = BLEND_Opaque;
		Mat->SetShadingModel(MSM_DefaultLit);

		UMaterialEditorOnlyData* EditorData = Mat->GetEditorOnlyData();

		auto* BaseColorParam = NewObject<UMaterialExpressionVectorParameter>(Mat);
		BaseColorParam->ParameterName = TEXT("BaseColor");
		BaseColorParam->DefaultValue = FLinearColor(0.85f, 0.83f, 0.78f, 1.0f);
		Mat->GetExpressionCollection().AddExpression(BaseColorParam);
		EditorData->BaseColor.Expression = BaseColorParam;

		auto* RoughParam = NewObject<UMaterialExpressionScalarParameter>(Mat);
		RoughParam->ParameterName = TEXT("Roughness");
		RoughParam->DefaultValue = 0.55f;
		Mat->GetExpressionCollection().AddExpression(RoughParam);
		EditorData->Roughness.Expression = RoughParam;

		auto* MetalParam = NewObject<UMaterialExpressionScalarParameter>(Mat);
		MetalParam->ParameterName = TEXT("Metallic");
		MetalParam->DefaultValue = 0.0f;
		Mat->GetExpressionCollection().AddExpression(MetalParam);
		EditorData->Metallic.Expression = MetalParam;

		auto* EmissiveParam = NewObject<UMaterialExpressionVectorParameter>(Mat);
		EmissiveParam->ParameterName = TEXT("EmissiveColor");
		EmissiveParam->DefaultValue = FLinearColor::Black;
		Mat->GetExpressionCollection().AddExpression(EmissiveParam);
		EditorData->EmissiveColor.Expression = EmissiveParam;

		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SaveAssetPackage(Pkg, Mat);
		return Mat;
	}

	/** @brief タイトル雪山画像を継ぎ目なく無限スクロールする Unlit 2D パララックスマテリアルを生成する。 */
	UMaterial* CreateParallax2DMaterial(const FString& PackagePath)
	{
		UPackage* Pkg = LoadOrCreatePackage(PackagePath);
		const FName AssetName(*FPackageName::GetLongPackageAssetName(PackagePath));
		UMaterial* Mat = NewObject<UMaterial>(Pkg, AssetName, RF_Public | RF_Standalone);
		Mat->BlendMode = BLEND_Opaque;
		Mat->SetShadingModel(MSM_Unlit);
		Mat->TwoSided = true;

		UMaterialEditorOnlyData* EditorData = Mat->GetEditorOnlyData();

		auto* TexCoord = NewObject<UMaterialExpressionTextureCoordinate>(Mat);
		Mat->GetExpressionCollection().AddExpression(TexCoord);

		auto* MaskU = NewObject<UMaterialExpressionComponentMask>(Mat);
		MaskU->R = 1; MaskU->G = 0; MaskU->B = 0; MaskU->A = 0;
		MaskU->Input.Expression = TexCoord;
		Mat->GetExpressionCollection().AddExpression(MaskU);

		auto* MaskV = NewObject<UMaterialExpressionComponentMask>(Mat);
		MaskV->R = 0; MaskV->G = 1; MaskV->B = 0; MaskV->A = 0;
		MaskV->Input.Expression = TexCoord;
		Mat->GetExpressionCollection().AddExpression(MaskV);

		auto* ScrollU = NewObject<UMaterialExpressionScalarParameter>(Mat);
		ScrollU->ParameterName = TEXT("ScrollU");
		ScrollU->DefaultValue = 0.0f;
		Mat->GetExpressionCollection().AddExpression(ScrollU);

		auto* ScrollV = NewObject<UMaterialExpressionScalarParameter>(Mat);
		ScrollV->ParameterName = TEXT("ScrollV");
		ScrollV->DefaultValue = 0.0f;
		Mat->GetExpressionCollection().AddExpression(ScrollV);

		// Mirrored triangle wave: abs(frac((u + ScrollU) * 0.5) * 2.0 - 1.0)
		auto* AddU = NewObject<UMaterialExpressionAdd>(Mat);
		AddU->A.Expression = MaskU;
		AddU->B.Expression = ScrollU;
		Mat->GetExpressionCollection().AddExpression(AddU);

		auto* HalfConst = NewObject<UMaterialExpressionConstant>(Mat);
		HalfConst->R = 0.5f;
		Mat->GetExpressionCollection().AddExpression(HalfConst);

		auto* MulHalf = NewObject<UMaterialExpressionMultiply>(Mat);
		MulHalf->A.Expression = AddU;
		MulHalf->B.Expression = HalfConst;
		Mat->GetExpressionCollection().AddExpression(MulHalf);

		auto* FracU = NewObject<UMaterialExpressionFrac>(Mat);
		FracU->Input.Expression = MulHalf;
		Mat->GetExpressionCollection().AddExpression(FracU);

		auto* TwoConst = NewObject<UMaterialExpressionConstant>(Mat);
		TwoConst->R = 2.0f;
		Mat->GetExpressionCollection().AddExpression(TwoConst);

		auto* MulTwo = NewObject<UMaterialExpressionMultiply>(Mat);
		MulTwo->A.Expression = FracU;
		MulTwo->B.Expression = TwoConst;
		Mat->GetExpressionCollection().AddExpression(MulTwo);

		auto* OneConst = NewObject<UMaterialExpressionConstant>(Mat);
		OneConst->R = 1.0f;
		Mat->GetExpressionCollection().AddExpression(OneConst);

		auto* SubOne = NewObject<UMaterialExpressionSubtract>(Mat);
		SubOne->A.Expression = MulTwo;
		SubOne->B.Expression = OneConst;
		Mat->GetExpressionCollection().AddExpression(SubOne);

		auto* MirroredU = NewObject<UMaterialExpressionAbs>(Mat);
		MirroredU->Input.Expression = SubOne;
		Mat->GetExpressionCollection().AddExpression(MirroredU);

		auto* AddV = NewObject<UMaterialExpressionAdd>(Mat);
		AddV->A.Expression = MaskV;
		AddV->B.Expression = ScrollV;
		Mat->GetExpressionCollection().AddExpression(AddV);

		auto* FinalUV = NewObject<UMaterialExpressionAppendVector>(Mat);
		FinalUV->A.Expression = MirroredU;
		FinalUV->B.Expression = AddV;
		Mat->GetExpressionCollection().AddExpression(FinalUV);

		auto* TexParam = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
		TexParam->ParameterName = TEXT("BackdropTexture");
		TexParam->Coordinates.Expression = FinalUV;
		if (UTexture2D* SnowTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Image/T_Title_StylizedSnowBg.T_Title_StylizedSnowBg")))
		{
			TexParam->Texture = SnowTex;
		}
		Mat->GetExpressionCollection().AddExpression(TexParam);

		auto* BrightnessParam = NewObject<UMaterialExpressionScalarParameter>(Mat);
		BrightnessParam->ParameterName = TEXT("Brightness");
		BrightnessParam->DefaultValue = 1.05f;
		Mat->GetExpressionCollection().AddExpression(BrightnessParam);

		auto* EmissiveMul = NewObject<UMaterialExpressionMultiply>(Mat);
		EmissiveMul->A.Expression = TexParam;
		EmissiveMul->B.Expression = BrightnessParam;
		Mat->GetExpressionCollection().AddExpression(EmissiveMul);

		EditorData->EmissiveColor.Expression = EmissiveMul;

		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SaveAssetPackage(Pkg, Mat);
		return Mat;
	}

	UMaterialInstanceConstant* CreatePbrMIC(
		const FString& PackagePath,
		UMaterialInterface* Parent,
		const FLinearColor& BaseColor,
		float Roughness,
		float Metallic = 0.0f,
		const FLinearColor& Emissive = FLinearColor::Black)
	{
		UPackage* Pkg = LoadOrCreatePackage(PackagePath);
		const FName AssetName(*FPackageName::GetLongPackageAssetName(PackagePath));
		UMaterialInstanceConstant* MIC = NewObject<UMaterialInstanceConstant>(Pkg, AssetName, RF_Public | RF_Standalone);
		MIC->SetParentEditorOnly(Parent);
		MIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BaseColor")), BaseColor);
		MIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Roughness")), Roughness);
		MIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Metallic")), Metallic);
		MIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("EmissiveColor")), Emissive);
		MIC->PreEditChange(nullptr);
		MIC->PostEditChange();
		SaveAssetPackage(Pkg, MIC);
		return MIC;
	}

	UStaticMesh* BuildAndSaveStaticMesh(
		const FString& PackagePath,
		FParallaxMeshBuilder& Builder,
		const TMap<FName, UMaterialInterface*>& SlotMaterials)
	{
		UPackage* Pkg = LoadOrCreatePackage(PackagePath);
		const FName AssetName(*FPackageName::GetLongPackageAssetName(PackagePath));
		UStaticMesh* Mesh = NewObject<UStaticMesh>(Pkg, AssetName, RF_Public | RF_Standalone);

		Mesh->GetStaticMaterials().Reset();
		for (const FName& SlotName : Builder.OrderedSlotNames)
		{
			UMaterialInterface* Mat = SlotMaterials.FindRef(SlotName);
			Mesh->GetStaticMaterials().Add(FStaticMaterial(Mat, SlotName, SlotName));
		}

		UStaticMesh::FBuildMeshDescriptionsParams BuildParams;
		BuildParams.bBuildSimpleCollision = false;
		BuildParams.bCommitMeshDescription = true;
		BuildParams.bFastBuild = true;
		Mesh->BuildFromMeshDescriptions({ &Builder.MeshDesc }, BuildParams);
		Mesh->PostEditChange();

		SaveAssetPackage(Pkg, Mesh);
		return Mesh;
	}

	/** @brief タイトル雪山画像を窓外全面に表示する 2D パララックス遠景メッシュを構築する。 */
	UStaticMesh* BuildParallaxMountainRibbon(UMaterialInterface* ParallaxMat)
	{
		FParallaxMeshBuilder B;
		const int32 Slot = B.GetOrAddSlot(TEXT("Backdrop"));

		// カメラ距離約 2037cm（X=1650 - (-387)）で 16:9 パノラマ窓全体を過不足なく覆う
		const float HalfW = 2600.f;
		const float HalfH = 720.f;
		B.AddQuad(Slot,
			FVector3f(0.f, -HalfW,  HalfH),
			FVector3f(0.f,  HalfW,  HalfH),
			FVector3f(0.f,  HalfW, -HalfH),
			FVector3f(0.f, -HalfW, -HalfH),
			FVector2f(0.0f, 0.0f),
			FVector2f(2.0f, 0.0f),
			FVector2f(2.0f, 1.0f),
			FVector2f(0.0f, 1.0f));

		TMap<FName, UMaterialInterface*> SlotMats;
		SlotMats.Add(TEXT("Backdrop"), ParallaxMat);
		return BuildAndSaveStaticMesh(TEXT("/Game/Art/Result3D/SM_ParallaxMountainRibbon"), B, SlotMats);
	}

	/** @brief 窓すぐ外を高速に流れる 2D スタイル近景（ガードレール・スノーポール・雪松シルエット）を構築する。 */
	UStaticMesh* BuildParallaxRoadsideProps(const TMap<FName, UMaterialInterface*>& Mats)
	{
		FParallaxMeshBuilder B;
		const int32 Guardrail = B.GetOrAddSlot(TEXT("GuardrailWhite"));
		const int32 MarkerOrange = B.GetOrAddSlot(TEXT("MarkerOrange"));
		const int32 PineBody = B.GetOrAddSlot(TEXT("PineSil"));
		const int32 PineSnow = B.GetOrAddSlot(TEXT("PineSnow"));

		B.AddBox(Guardrail, FVector3f(-12.f, 0.f, 74.f), FVector3f(3.f, 900.f, 10.f));
		for (int32 i = 0; i < 6; ++i)
		{
			const float Y = -375.f + i * 150.f;
			B.AddBox(Guardrail, FVector3f(-10.f, Y, 44.f), FVector3f(4.f, 5.f, 72.f));
		}

		for (float PoleY : { -280.f, 170.f })
		{
			B.AddCylinder(Guardrail, FVector3f(-16.f, PoleY, 20.f), FVector3f(-16.f, PoleY, 134.f), 2.2f, 10);
			B.AddCylinder(MarkerOrange, FVector3f(-16.f, PoleY, 118.f), FVector3f(-16.f, PoleY, 134.f), 2.5f, 10);
			B.AddCylinder(MarkerOrange, FVector3f(-16.f, PoleY, 96.f), FVector3f(-16.f, PoleY, 106.f), 2.4f, 10);
		}

		struct FPineDef { float Y; float BaseZ; float Height; float HalfW; float XOff; };
		const TArray<FPineDef> Pines = {
			{ -380.f, 68.f, 74.f, 34.f, 22.f },
			{ -145.f, 72.f, 68.f, 30.f, 36.f },
			{   45.f, 66.f, 80.f, 38.f, 18.f },
			{  305.f, 70.f, 72.f, 33.f, 28.f }
		};
		for (const FPineDef& P : Pines)
		{
			const float TopZ = P.BaseZ + P.Height;
			B.AddCardTriFacingNegX(PineBody, P.XOff,
				FVector2f(P.Y, P.BaseZ + P.Height * 0.72f),
				FVector2f(P.Y - P.HalfW, P.BaseZ),
				FVector2f(P.Y + P.HalfW, P.BaseZ));
			B.AddCardTriFacingNegX(PineBody, P.XOff - 0.8f,
				FVector2f(P.Y, TopZ),
				FVector2f(P.Y - P.HalfW * 0.74f, P.BaseZ + P.Height * 0.36f),
				FVector2f(P.Y + P.HalfW * 0.74f, P.BaseZ + P.Height * 0.36f));
			B.AddCardTriFacingNegX(PineSnow, P.XOff - 1.6f,
				FVector2f(P.Y, TopZ + 0.5f),
				FVector2f(P.Y - P.HalfW * 0.38f, TopZ - P.Height * 0.30f),
				FVector2f(P.Y + P.HalfW * 0.38f, TopZ - P.Height * 0.30f));
		}

		return BuildAndSaveStaticMesh(TEXT("/Game/Art/Result3D/SM_ParallaxRoadsideProps"), B, Mats);
	}
}

ULeeResultBus3DBuilderCommandlet::ULeeResultBus3DBuilderCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 ULeeResultBus3DBuilderCommandlet::Main(const FString& Params)
{
	UE_LOG(LogLeeResultBus3DBuilder, Display, TEXT("Importing ResultBusTransfer FBX assets and building LV_Result_3D_Scene..."));

	// 1. インポート済みの FBX 車厢分件と乗客アニメの存在を核対する（import_bus_meshes.py / import_pose.py で生成済み）
	const TArray<const TCHAR*> RequiredMeshes = {
		TEXT("/Game/Art/Result3D/SM_BusCabin_FBX.SM_BusCabin_FBX"),
		TEXT("/Game/Art/Result3D/SM_BusDock_FBX.SM_BusDock_FBX"),
		TEXT("/Game/Art/Result3D/SM_BusSeat_FBX.SM_BusSeat_FBX"),
		TEXT("/Game/Art/Result3D/SM_BusStrap_FBX.SM_BusStrap_FBX")
	};
	for (const TCHAR* MeshPath : RequiredMeshes)
	{
		if (!LoadObject<UStaticMesh>(nullptr, MeshPath))
		{
			UE_LOG(LogLeeResultBus3DBuilder, Error, TEXT("Required imported FBX mesh missing: %s"), MeshPath);
			return 1;
		}
	}
	if (UAnimSequence* Anim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Art/Result3D/AS_BusPassenger.AS_BusPassenger")))
	{
		UE_LOG(LogLeeResultBus3DBuilder, Display, TEXT("Verified passenger animation AS_BusPassenger (Length=%.3fs)"), Anim->GetPlayLength());
	}

	// 3. 2D タイトル雪山パララックス背景と近景プロップを生成する
	UMaterial* PbrMaster = CreatePbrMasterMaterial(TEXT("/Game/Art/Result3D/M_ResultBus_PBR"));
	UMaterial* ParallaxMat = CreateParallax2DMaterial(TEXT("/Game/Art/Result3D/M_ResultBus_Parallax2D"));

	TMap<FName, UMaterialInterface*> RoadsideMats;
	RoadsideMats.Add(TEXT("GuardrailWhite"), CreatePbrMIC(TEXT("/Game/Art/Result3D/MI_Roadside_Guardrail"), PbrMaster, FLinearColor(0.86f, 0.91f, 0.96f), 0.55f, 0.1f, FLinearColor(0.20f, 0.24f, 0.28f)));
	RoadsideMats.Add(TEXT("MarkerOrange"), CreatePbrMIC(TEXT("/Game/Art/Result3D/MI_Roadside_MarkerOrange"), PbrMaster, FLinearColor(0.98f, 0.34f, 0.04f), 0.42f, 0.0f, FLinearColor(0.35f, 0.10f, 0.01f)));
	RoadsideMats.Add(TEXT("PineSil"), CreatePbrMIC(TEXT("/Game/Art/Result3D/MI_Roadside_PineSil"), PbrMaster, FLinearColor(0.14f, 0.25f, 0.34f), 0.92f, 0.0f, FLinearColor(0.10f, 0.16f, 0.22f)));
	RoadsideMats.Add(TEXT("PineSnow"), CreatePbrMIC(TEXT("/Game/Art/Result3D/MI_Roadside_PineSnow"), PbrMaster, FLinearColor(0.90f, 0.95f, 0.99f), 0.85f, 0.0f, FLinearColor(0.30f, 0.35f, 0.40f)));

	BuildParallaxMountainRibbon(ParallaxMat);
	BuildParallaxRoadsideProps(RoadsideMats);

	// 4. 独立リザルトレベル /Game/Maps/LV_Result_3D_Scene を構築・保存する
	const FString MapPackageName = TEXT("/Game/Maps/LV_Result_3D_Scene");
	const FString MapFilename = FPackageName::LongPackageNameToFilename(MapPackageName, FPackageName::GetMapPackageExtension());
	UPackage* MapPkg = nullptr;
	UWorld* World = nullptr;
	if (FPackageName::DoesPackageExist(MapPackageName))
	{
		MapPkg = LoadPackage(nullptr, *MapPackageName, LOAD_None);
		if (MapPkg)
		{
			MapPkg->FullyLoad();
			World = FindObject<UWorld>(MapPkg, TEXT("LV_Result_3D_Scene"));
		}
	}
	if (World && World->PersistentLevel)
	{
		TArray<AActor*> ActorsToRemove;
		for (AActor* Actor : World->PersistentLevel->Actors)
		{
			if (Actor && !Actor->IsA<AWorldSettings>() && Actor != World->PersistentLevel->GetDefaultBrush()
				&& !Actor->IsA(ALevelScriptActor::StaticClass()))
			{
				ActorsToRemove.Add(Actor);
			}
		}
		for (AActor* Actor : ActorsToRemove)
		{
			World->EditorDestroyActor(Actor, false);
		}
	}
	else
	{
		MapPkg = CreatePackage(*MapPackageName);
		World = UWorld::CreateWorld(EWorldType::Editor, false, FName(TEXT("LV_Result_3D_Scene")), MapPkg);
	}
	if (!World)
	{
		UE_LOG(LogLeeResultBus3DBuilder, Error, TEXT("Failed to create UWorld for %s"), *MapPackageName);
		return 1;
	}

	if (AWorldSettings* WS = World->GetWorldSettings())
	{
		WS->DefaultGameMode = ALeeResultBus3DGameMode::StaticClass();
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ALeeResultBus3DActor* BusActor = World->SpawnActor<ALeeResultBus3DActor>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	if (BusActor)
	{
		BusActor->SetActorLabel(TEXT("ResultBus3DScene"));
		BusActor->RerunConstructionScripts();
	}

	// assembly.json 準拠の固定カメラ（位置 (-387, 70, 123.136)、注視点 (4, -2, 100.068)、水平 FOV 51.885 度）
	const FVector CamLoc(-387.0f, 70.0f, 123.13601f);
	const FVector CamTarget(4.0f, -2.0f, 100.06755f);
	const FRotator CamRot = (CamTarget - CamLoc).Rotation();
	ACameraActor* CamActor = World->SpawnActor<ACameraActor>(CamLoc, CamRot, SpawnParams);
	if (CamActor)
	{
		CamActor->SetActorLabel(TEXT("Camera_ResultBus"));
		CamActor->Tags.Add(TEXT("ResultBusCamera"));
		if (UCameraComponent* CamComp = CamActor->GetCameraComponent())
		{
			CamComp->FieldOfView = 51.88459f;
			CamComp->bConstrainAspectRatio = false;
		}
	}

	// assembly.json の 5 灯ベース＋雪山太陽光で温かな車内と爽やかな外光コントラストを再現する
	ADirectionalLight* SunLight = World->SpawnActor<ADirectionalLight>(
		FVector(400.f, 200.f, 300.f),
		FVector(-0.535f, -0.608f, -0.587f).Rotation(),
		SpawnParams);
	if (SunLight)
	{
		SunLight->SetActorLabel(TEXT("Light_AlpineSunKey"));
		if (UDirectionalLightComponent* DL = Cast<UDirectionalLightComponent>(SunLight->GetLightComponent()))
		{
			DL->SetMobility(EComponentMobility::Movable);
			DL->SetIntensity(3.6f);
			DL->SetLightColor(FLinearColor(1.0f, 0.90f, 0.74f));
			DL->SetAtmosphereSunLight(false);
			DL->SetCastShadows(true);
		}
	}

	auto SpawnRectLight = [&](const TCHAR* Label, const FVector& Loc, const FVector& Dir, float Intensity, const FLinearColor& Color, float W, float H, float Atten, bool bShadows)
	{
		ARectLight* Light = World->SpawnActor<ARectLight>(Loc, Dir.GetSafeNormal().Rotation(), SpawnParams);
		if (Light)
		{
			Light->SetActorLabel(Label);
			if (URectLightComponent* RC = Light->RectLightComponent)
			{
				RC->SetMobility(EComponentMobility::Movable);
				RC->SetIntensityUnits(ELightUnits::Candelas);
				RC->SetIntensity(Intensity);
				RC->SetLightColor(Color);
				RC->SetSourceWidth(W);
				RC->SetSourceHeight(H);
				RC->SetAttenuationRadius(Atten);
				RC->SetCastShadows(bShadows);
			}
		}
	};

	// 1) 右上窓からの暖色キー（assembly.json Light 0）
	SpawnRectLight(TEXT("Light_WarmWindowKey"), FVector(125.f, 60.f, 223.f), FVector(-0.53516f, -0.60794f, -0.58653f), 16.0f, FLinearColor(1.0f, 0.82f, 0.54f), 140.f, 86.f, 700.f, false);
	// 2) 左窓からの青白い雪山リム（assembly.json Light 1）
	SpawnRectLight(TEXT("Light_AlpineSkyRim"), FVector(112.f, -188.f, 153.f), FVector(-0.62461f, 0.75984f, -0.1803f), 14.0f, FLinearColor(0.56f, 0.78f, 1.0f), 130.f, 88.f, 680.f, false);
	// 3) 通路側前方からの暖色フィル（assembly.json Light 2）
	SpawnRectLight(TEXT("Light_AisleWarmFill"), FVector(-102.f, 50.f, 180.f), FVector(0.56073f, -0.74059f, -0.37029f), 15.0f, FLinearColor(1.0f, 0.84f, 0.66f), 120.f, 75.f, 620.f, false);
	// 4) ヒーロー脚元・車輪のクール補助光（assembly.json Light 3）
	SpawnRectLight(TEXT("Light_WheelCoolBounce"), FVector(-105.f, -145.f, 98.f), FVector(0.91695f, 0.39868f, 0.01595f), 11.0f, FLinearColor(0.62f, 0.82f, 1.0f), 92.f, 45.f, 520.f, false);
	// 5) 天井リニア照明の暖色ダウンライト（assembly.json Light 4）
	SpawnRectLight(TEXT("Light_CeilingWarmBar"), FVector(0.f, 15.f, 207.f), FVector(0.02745f, -0.02745f, -0.99925f), 16.0f, FLinearColor(1.0f, 0.76f, 0.45f), 244.f, 28.f, 650.f, false);

	ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0.f, 0.f, 260.f), FRotator::ZeroRotator, SpawnParams);
	if (Sky)
	{
		Sky->SetActorLabel(TEXT("Light_CabinSkyFill"));
		if (USkyLightComponent* SL = Sky->GetLightComponent())
		{
			SL->SetMobility(EComponentMobility::Movable);
			SL->SourceType = ESkyLightSourceType::SLS_CapturedScene;
			SL->bRealTimeCapture = false;
			SL->SetIntensity(0.85f);
			SL->SetLightColor(FLinearColor(0.76f, 0.88f, 1.0f));
		}
	}

	APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	if (PPV)
	{
		PPV->SetActorLabel(TEXT("PPV_ResultBusExposure"));
		PPV->bUnbound = true;
		PPV->Settings.bOverride_AutoExposureMethod = true;
		PPV->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
		PPV->Settings.bOverride_AutoExposureMinBrightness = true;
		PPV->Settings.AutoExposureMinBrightness = 1.0f;
		PPV->Settings.bOverride_AutoExposureMaxBrightness = true;
		PPV->Settings.AutoExposureMaxBrightness = 1.0f;
		PPV->Settings.bOverride_AutoExposureBias = true;
		PPV->Settings.AutoExposureBias = 0.2f;
		PPV->Settings.bOverride_BloomIntensity = true;
		PPV->Settings.BloomIntensity = 0.30f;
	}

	World->SetFlags(RF_Public | RF_Standalone);
	World->MarkPackageDirty();
	FAssetRegistryModule::AssetCreated(World);
	FSavePackageArgs MapSaveArgs;
	MapSaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	MapSaveArgs.Error = GError;
	MapSaveArgs.SaveFlags = SAVE_NoError;
	const bool bSavedMap = UPackage::SavePackage(MapPkg, World, *MapFilename, MapSaveArgs);
	if (!bSavedMap)
	{
		UE_LOG(LogLeeResultBus3DBuilder, Error, TEXT("Failed to save map %s to %s"), *MapPackageName, *MapFilename);
		return 1;
	}

	UE_LOG(LogLeeResultBus3DBuilder, Display, TEXT("Successfully imported FBX handover assets and saved %s."), *MapPackageName);
	return 0;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeeResultBus3DBuildAssetsTest, "SplitClimb.Result3D.BuildAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** @brief EditorNoCommandlet 環境から交接 FBX インポートと 3D バスリザルトレベル構築を実行する。 */
bool FLeeResultBus3DBuildAssetsTest::RunTest(const FString& Parameters)
{
	ULeeResultBus3DBuilderCommandlet* Builder = NewObject<ULeeResultBus3DBuilderCommandlet>();
	const int32 Code = Builder->Main(Parameters);
	return TestEqual(TEXT("Result3D builder exit code"), Code, 0);
}
#endif
// 2026.12.20 李奕勋 end
