#pragma once
#include <map>
#include <memory>
#include <string>
#include "Model.h"

// 前方宣言
class DirectXCommon;
class ModelCommon;

// 3Dモデルマネージャー
class ModelManager {
public:
	// シングルトンインスタンスの取得
	static ModelManager* GetInstance();
	// 終了
	void Finalize();

	// 初期化
	void Initialize(DirectXCommon* dxCommon);

	// モデルファイルの読み込み
	void LoadModel(const std::string& filePath);

	// モデルの検索
	Model* FindModel(const std::string& filePath);

private:
	// ===== シングルトン =====
	static ModelManager* instance;

	ModelManager() = default;
	~ModelManager() = default;
	ModelManager(ModelManager&) = delete;
	ModelManager& operator=(ModelManager&) = delete;

	// ===== メンバ変数 =====
	// モデルデータ
	std::map<std::string, std::unique_ptr<Model>> models;

	// モデル共通部
	ModelCommon* modelCommon = nullptr;
};
