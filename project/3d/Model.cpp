#include "Model.h"
#include "ModelCommon.h"
#include "base/TextureManager.h"
#include <fstream>
#include <sstream>
#include <cassert>
#include <cstring>

// ====================================================
// 初期化
// ====================================================
void Model::Initialize(ModelCommon* modelCommon, const std::string& directorypath, const std::string& filename) {
	// ModelCommonのポインタを記録する
	modelCommon_ = modelCommon;

	// モデル読み込み
	modelData = LoadObjFile(directorypath, filename);

	// 頂点バッファの作成(メッシュごと)
	for (auto& mesh : modelData.meshes) {
		mesh.vertexResource = modelCommon_->GetDxCommon()->CreateBufferResource(
			sizeof(VertexData) * mesh.vertices.size());

		mesh.vertexBufferView.BufferLocation = mesh.vertexResource->GetGPUVirtualAddress();
		mesh.vertexBufferView.SizeInBytes = UINT(sizeof(VertexData) * mesh.vertices.size());
		mesh.vertexBufferView.StrideInBytes = sizeof(VertexData);

		VertexData* mappedData = nullptr;
		mesh.vertexResource->Map(0, nullptr, reinterpret_cast<void**>(&mappedData));
		std::memcpy(mappedData, mesh.vertices.data(), sizeof(VertexData) * mesh.vertices.size());
		mesh.vertexResource->Unmap(0, nullptr);
	}

	// マテリアルリソースの生成
	materialResource = modelCommon_->GetDxCommon()->CreateBufferResource(sizeof(Material));
	// 書き込むためのアドレスを取得して materialData に割り当てる
	materialResource->Map(0, nullptr, reinterpret_cast<void**>(&materialData));
	// マテリアルデータの初期値を書き込む
	materialData->color = { 1.0f, 1.0f, 1.0f, 1.0f };
	materialData->lightingType = 0;                 // 0 = ライティングなし
	materialData->uvTransform = MyMath::Identity();
	materialData->shininess = 50.0f;

	// テクスチャの読み込み
	for (auto& mesh : modelData.meshes) {
		// objが参照しているテクスチャファイルを読み込む
		TextureManager::GetInstance()->LoadTexture(mesh.material.textureFilePath);
	}
}

// ====================================================
// 描画
// ====================================================
void Model::Draw() {
	ID3D12GraphicsCommandList* commandList = modelCommon_->GetDxCommon()->GetCommandList();

	// マテリアルCBufferの場所を設定
	commandList->SetGraphicsRootConstantBufferView(1, materialResource->GetGPUVirtualAddress());

	// メッシュごとに描画
	for (const auto& mesh : modelData.meshes) {
		// 頂点バッファビュー(VBV)を設定
		commandList->IASetVertexBuffers(0, 1, &mesh.vertexBufferView);
		// SRVのDescriptorTableの先頭を設定(2番)
		commandList->SetGraphicsRootDescriptorTable(
			2, TextureManager::GetInstance()->GetSrvHandleGPU(mesh.material.textureFilePath));
		// 描画
		commandList->DrawInstanced(static_cast<UINT>(mesh.vertices.size()), 1, 0, 0);
	}
}

// ====================================================
// mtlファイルを読み込む
// ====================================================
Model::MaterialData Model::LoadMaterialTemplateFile(const std::string& directoryPath, const std::string& filename) {
	// 1. 必要な変数を宣言
	MaterialData materialData; // 構築するMaterialData
	std::string line;          // ファイルから読み込む1行分

	// 2. ファイルを開く
	std::ifstream file(directoryPath + "/" + filename);
	assert(file.is_open());

	// 3. ファイルを読み込み、MaterialDataを構築
	while (std::getline(file, line)) {
		std::string identifier;
		std::istringstream s(line);
		s >> identifier;

		if (identifier == "map_Kd") {
			std::string textureFilename;
			s >> textureFilename;
			// 連結してファイルパスにする
			materialData.textureFilePath = directoryPath + "/" + textureFilename;
		}
	}

	// 4. MaterialDataを返す
	return materialData;
}

// ====================================================
// objファイルを読み込む
// ====================================================
Model::ModelData Model::LoadObjFile(const std::string& directoryPath, const std::string& filename) {
	// 1. 必要な変数を宣言
	ModelData modelData;              // 読み込んだ結果を格納する構造体
	std::vector<Vector4> positions;   // v(位置)データ
	std::vector<Vector3> normals;     // vn(法線)データ
	std::vector<Vector2> texcoords;   // vt(テクスチャ座標)データ
	std::string line;                 // ファイルから読み込む1行分

	// 2. ファイルを開く
	std::ifstream file(directoryPath + "/" + filename);
	assert(file.is_open());

	MeshData currentMesh; // 現在読み込み中のメッシュ

	// 3. ファイルを読み込み、ModelDataを構築
	while (std::getline(file, line)) {
		std::string identifier;
		std::istringstream s(line);
		s >> identifier;

		if (identifier == "v") { // 位置情報
			Vector4 position;
			s >> position.x >> position.y >> position.z;
			position.w = 1.0f;
			positions.push_back(position);
		}
		else if (identifier == "vt") { // テクスチャ座標
			Vector2 texcoord;
			s >> texcoord.x >> texcoord.y;
			texcoord.y = 1.0f - texcoord.y;
			texcoords.push_back(texcoord);
		}
		else if (identifier == "vn") { // 法線情報
			Vector3 normal;
			s >> normal.x >> normal.y >> normal.z;
			normals.push_back(normal);
		}
		else if (identifier == "mtllib") { // mtlファイルの指定
			std::string materialFilename;
			s >> materialFilename;
			currentMesh.material = LoadMaterialTemplateFile(directoryPath, materialFilename);
		}
		else if (identifier == "usemtl") { // マテリアルの切り替え
			if (!currentMesh.vertices.empty()) {
				modelData.meshes.push_back(currentMesh);
				currentMesh = MeshData();
			}
			std::string materialName;
			s >> materialName;
		}
		else if (identifier == "f") { // 面情報
			VertexData triangle[3];

			for (int32_t faceVertex = 0; faceVertex < 3; ++faceVertex) {
				std::string vertexDefinition;
				s >> vertexDefinition;

				std::istringstream v(vertexDefinition);
				uint32_t elementIndices[3];
				for (int32_t element = 0; element < 3; ++element) {
					std::string index;
					std::getline(v, index, '/');
					elementIndices[element] = std::stoi(index);
				}

				Vector4 position = positions[elementIndices[0] - 1];
				Vector2 texcoord = texcoords[elementIndices[1] - 1];
				Vector3 normal = normals[elementIndices[2] - 1];

				// 右手座標系から左手座標系に変換するために、X軸の符号を反転
				position.x *= -1.0f;
				normal.x *= -1.0f;

				triangle[faceVertex] = { position, texcoord, normal };
			}

			// 回り順を逆にして追加
			currentMesh.vertices.push_back(triangle[2]);
			currentMesh.vertices.push_back(triangle[1]);
			currentMesh.vertices.push_back(triangle[0]);
		}
	}

	// 最後のメッシュを追加
	if (!currentMesh.vertices.empty()) {
		modelData.meshes.push_back(currentMesh);
	}

	return modelData;
}
