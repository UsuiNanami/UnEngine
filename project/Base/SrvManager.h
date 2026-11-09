#pragma once
#include <cstdint>
#include <d3d12.h>
#include <wrl.h>

// 前方宣言
class DirectXCommon;

// SRVマネージャー
class SrvManager {
public:
	// 初期化
	void Initialize(DirectXCommon* dxCommon);
	// SRVの確保(使う番号を返す)
	uint32_t Allocate();

	// デスクリプタハンドルの計算
	D3D12_CPU_DESCRIPTOR_HANDLE GetCPUDescriptorHandle(uint32_t index);
	D3D12_GPU_DESCRIPTOR_HANDLE GetGPUDescriptorHandle(uint32_t index);

	// SRVの生成(テクスチャ用)
	void CreateSRVforTexture2D(uint32_t srvIndex, ID3D12Resource* pResource, DXGI_FORMAT Format, UINT MipLevels);
	// SRVの生成(StructuredBuffer用)
	void CreateSRVforStructuredBuffer(uint32_t srvIndex, ID3D12Resource* pResource, UINT numElements, UINT structureByteStride);

	// 描画前処理
	void PreDraw();
	// SRVをセットするコマンド
	void SetGraphicsRootDescriptorTable(UINT RootParameterIndex, uint32_t srvIndex);

	// まだ確保できるか
	bool CanAllocate() const { return useIndex < kMaxSRVCount; }
	// デスクリプタヒープの取得
	ID3D12DescriptorHeap* GetDescriptorHeap() const { return descriptorHeap.Get(); }

private:
	// DirectXCommonのポインタ
	DirectXCommon* directXCommon = nullptr;
	// 最大SRV数(最大テクスチャ枚数)
	static const uint32_t kMaxSRVCount;
	// SRV用のデスクリプタサイズ
	uint32_t descriptorSize;
	// SRV用のデスクリプタヒープ
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> descriptorHeap;
	// 次に使用するSRVインデックス
	uint32_t useIndex = 0;
};
