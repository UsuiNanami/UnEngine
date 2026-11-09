#pragma once
#include "base/DirectXCommon.h"

// 前方宣言
class Camera;

// 3Dオブジェクト共通部
class Object3dCommon {
public:
	// 初期化
	void Initialize(DirectXCommon* dxCommon);
	// DirectXCommonの取得
	DirectXCommon* GetDxCommon() { return dxCommon_; }
	// 共通描画設定
	void PreDraw();

	// デフォルトカメラの設定・取得
	void SetDefaultCamera(Camera* camera) { this->defaultCamera_ = camera; }
	Camera* GetDefaultCamera() const { return defaultCamera_; }

private:
	// ルートシグネチャの作成
	void CreateRootSignature();
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature_;
	// グラフィックスパイプラインの作成
	void CreateGraphicsPipeline();
	Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState_;
	// DirectXCommonのポインタ
	DirectXCommon* dxCommon_ = nullptr;
	// デフォルトカメラ(3Dオブジェクトに初期設定するカメラ)
	Camera* defaultCamera_ = nullptr;
};
