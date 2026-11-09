#pragma once
#include "base/DirectXCommon.h"
#include "math/MyMath.h"
#include <vector>
#include <string>

// 前方宣言
class ModelCommon;

// 3Dモデル
class Model {
public:
	// 初期化
	void Initialize(ModelCommon* modelCommon, const std::string& directorypath, const std::string& filename);
	// 描画
	void Draw();

	// マテリアル
	struct Material {
		Vector4 color;
		int32_t lightingType;  // ライティング方式
		float padding[3];      // アライメント用の余白
		Matrix4x4 uvTransform; // UV変換行列
		float shininess;       // 光沢度
	};

	// マテリアルデータ
	struct MaterialData {
		std::string textureFilePath; // テクスチャのパス
		uint32_t textureIndex = 0;   // テクスチャ番号
	};

	// メッシュ1つ分のデータ
	struct MeshData {
		std::vector<VertexData> vertices;                      // 頂点データ
		MaterialData material;                                 // マテリアルデータ
		Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource; // 頂点バッファ
		D3D12_VERTEX_BUFFER_VIEW vertexBufferView{};           // 頂点バッファビュー
	};

	// モデル全体のデータ(複数のメッシュをまとめる)
	struct ModelData {
		std::vector<MeshData> meshes; // メッシュ
	};

	// mtlファイルを読み込む
	static MaterialData LoadMaterialTemplateFile(const std::string& directoryPath, const std::string& filename);
	// objファイルを読み込む
	static ModelData LoadObjFile(const std::string& directoryPath, const std::string& filename);

private:
	// ModelCommonのポインタ
	ModelCommon* modelCommon_ = nullptr;

	// objファイルのデータ
	ModelData modelData;

	// マテリアルリソース
	Microsoft::WRL::ComPtr<ID3D12Resource> materialResource;
	// マテリアルリソース内のデータを指すポインタ
	Material* materialData = nullptr;
};
