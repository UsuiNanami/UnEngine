#pragma once
#include "base/DirectXCommon.h"

class Object3dCommon
{
public:
	// 初期化
	void Initialize(DirectXCommon* dxCommon);
	// DirectXCommonの取得
	DirectXCommon* GetDxCommon() { return dxCommon_; }
	// 共通描画設定
	void PreDraw();

private:
	// ルートシグネチャ
	void CreateRootSignature();
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature_;
	// グラフィックスパイプライン
	void CreateGraphicsPipeline();
	Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState_;
	DirectXCommon* dxCommon_ = nullptr;

};

