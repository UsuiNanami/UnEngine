#pragma once
#include "base/DirectXCommon.h"

// スプライト共通処理
class SpriteCommon
{
public:
	// 初期化
	void Initialize(DirectXCommon* dxCommon);
	DirectXCommon* GetDxCommon() const { return dxCommon_; }

	// 共通描画設定
	void PreDraw();

private:
	// ルートシグネチャ
	void CreateRootSignature();
	Microsoft::WRL::ComPtr<ID3D12RootSignature>  rootSignature_;
	// グラフィックスパイプライン
	void CreateGraphicsPipeline();
	Microsoft::WRL::ComPtr<ID3D12PipelineState>  pipelineState_;
	// DirectXCommonのポインタ 
	DirectXCommon* dxCommon_ = nullptr;

};

