#pragma once
#include "base/DirectXCommon.h"
#include "math/MyMath.h"
#include <vector>
#include <string>

class ModelCommon;   // 前方宣言

// 3Dモデル
class Model
{
public:
	// 初期化
	void Initialize(ModelCommon* modelCommon, const std::string& directorypath, const std::string& filename);
	// 描画
	void Draw();

	// マテリアル
	struct Material {
		Vector4 color;
		int32_t lightingType;
		float padding[3];
		Matrix4x4 uvTransform;
		float shininess;
	};

	// マテリアルデータ
	struct MaterialData {
		std::string textureFilePath;
		uint32_t textureIndex = 0;
	};

	// メッシュ1つ分のデータ
	struct MeshData {
		std::vector<VertexData> vertices;   // 頂点のリスト
		MaterialData material;              // このメッシュのマテリアル

		// DirectX12描画用リソース
		Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource;
		D3D12_VERTEX_BUFFER_VIEW vertexBufferView{};
	};

	// モデル全体のデータ
	struct ModelData {
		std::vector<MeshData> meshes;
	};

	// .mtlファイルの読み取り                          
	static MaterialData LoadMaterialTemplateFile(const std::string& directoryPath, const std::string& filename);
	// .objファイルの読み取り                          
	static ModelData LoadObjFile(const std::string& directoryPath, const std::string& filename);


private:
	// ModelCommonのポインタ
	ModelCommon* modelCommon_ = nullptr;

	// objファイルのデータ
	ModelData modelData;

	// マテリアルリソース
	Microsoft::WRL::ComPtr<ID3D12Resource> materialResource;
	// マテリアルリソースにデータを書き込むためのポインタ
	Material* materialData = nullptr;
};