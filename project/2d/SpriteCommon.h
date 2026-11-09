#pragma once
#include "base/DirectXCommon.h"

// スプライト共通部
class SpriteCommon {
public:
	// 初期化
	void Initialize(DirectXCommon* dxCommon);
	// DirectXCommonの取得
	DirectXCommon* GetDxCommon() const { return dxCommon_; }

	// 共通描画設定
	void PreDraw();

private:
	// ルートシグネチャの作成
	void CreateRootSignature();
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature_;
	// グラフィックスパイプラインの作成
	void CreateGraphicsPipeline();
	Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState_;
	// DirectXCommonのポインタ
	DirectXCommon* dxCommon_ = nullptr;
};
