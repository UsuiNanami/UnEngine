#include "ModelManager.h"
#include "ModelCommon.h"

// 静的メンバ変数の実体
ModelManager* ModelManager::instance = nullptr;

// ====================================================
// シングルトンインスタンスの取得
// ====================================================
ModelManager* ModelManager::GetInstance() {
	if (instance == nullptr) {
		instance = new ModelManager;
	}
	return instance;
}

// ====================================================
// 終了
// ====================================================
void ModelManager::Finalize() {
	// モデル共通部も解放する
	delete instance->modelCommon;
	instance->modelCommon = nullptr;

	delete instance;
	instance = nullptr;
}

// ====================================================
// 初期化
// ====================================================
void ModelManager::Initialize(DirectXCommon* dxCommon) {
	// モデル共通部の生成と初期化
	modelCommon = new ModelCommon;
	modelCommon->Initialize(dxCommon);
}

// ====================================================
// モデルファイルの読み込み
// ====================================================
void ModelManager::LoadModel(const std::string& filePath) {
	// 読み込み済みモデルを検索
	if (models.contains(filePath)) {
		// 読み込み済みなら早期return
		return;
	}

	// モデルの生成とファイル読み込み
	std::unique_ptr<Model> model = std::make_unique<Model>();
	model->Initialize(modelCommon, "Resources", filePath);

	// モデルをmapコンテナに格納する
	models.insert(std::make_pair(filePath, std::move(model)));
}

// ====================================================
// モデルの検索
// ====================================================
Model* ModelManager::FindModel(const std::string& filePath) {
	// 読み込み済みモデルを検索
	if (models.contains(filePath)) {
		// 読み込みモデルを戻り値として
		return models.at(filePath).get();
	}
	// ファイル名一致なし
	return nullptr;
}
