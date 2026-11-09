#pragma once
#include <string>
#include <vector>
#include <d3d12.h>
#include <wrl.h>
#include <unordered_map>
#include "externals/DirectXTex/DirectXTex.h"

// 前方宣言
class DirectXCommon;
class SrvManager;

// テクスチャマネージャー 
class TextureManager {
public:
	// シングルトンインスタンスの取得
	static TextureManager* GetInstance();
	// 終了
	void Finalize();

	// 初期化
	void Initialize(DirectXCommon* dxCommon, SrvManager* srvManager);

	// テクスチャファイルの読み込み
	void LoadTexture(const std::string& filePath);

	// 転送が終わった後に、中間リソースをまとめて解放する
	void ReleaseIntermediateResources();
	
	// メタデータの取得
	const DirectX::TexMetadata& GetMetaData(const std::string& filePath);
	// SRVインデックスの取得
	uint32_t GetSrvIndex(const std::string& filePath);
	// GPUハンドルの取得
	D3D12_GPU_DESCRIPTOR_HANDLE GetSrvHandleGPU(const std::string& filePath);

private:
	static TextureManager* instance;

	TextureManager() = default;
	~TextureManager() = default;
	TextureManager(TextureManager&) = delete;
	TextureManager& operator=(TextureManager&) = delete;

	// テクスチャ1枚分のデータ
	struct TextureData {
		DirectX::TexMetadata metadata;
		Microsoft::WRL::ComPtr<ID3D12Resource> resource;
		Microsoft::WRL::ComPtr<ID3D12Resource> intermediateResource; // 転送用の中間リソース 
		uint32_t srvIndex;
		D3D12_CPU_DESCRIPTOR_HANDLE srvHandleCPU;
		D3D12_GPU_DESCRIPTOR_HANDLE srvHandleGPU;
	};

	// テクスチャデータ 
	std::unordered_map<std::string, TextureData> textureDatas;

	// DirectXCommon
	DirectXCommon* dxCommon_ = nullptr;

	SrvManager* srvManager_ = nullptr;

};