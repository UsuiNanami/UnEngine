#include "TextureManager.h"
#include "base/DirectXCommon.h"
#include "base/StringUtility.h"
#include <cassert>
#include "SrvManager.h"

// 静的メンバ変数の実体
TextureManager* TextureManager::instance = nullptr;

// ====================================================
// シングルトンインスタンスの取得
// ====================================================
TextureManager* TextureManager::GetInstance() {
	if (instance == nullptr) {
		instance = new TextureManager;
	}
	return instance;
}

// ====================================================
// 終了
// ====================================================
void TextureManager::Finalize() {
	delete instance;
	instance = nullptr;
}

// ====================================================
// 初期化
// ====================================================
void TextureManager::Initialize(DirectXCommon* dxCommon, SrvManager* srvManager) {
	// 引数を記録
	dxCommon_ = dxCommon;
	srvManager_ = srvManager;
}

// ====================================================
// テクスチャファイルの読み込み
// ====================================================
void TextureManager::LoadTexture(const std::string& filePath) {
	// 読み込み済みテクスチャを検索
	if (textureDatas.contains(filePath)) {
		// 読み込み済みなら早期return
		return;
	}

	// テクスチャ枚数上限チェック
	assert(srvManager_->CanAllocate());

	// テクスチャファイルを読んでプログラムで扱えるようにする
	DirectX::ScratchImage image{};
	std::wstring filePathW = StringUtility::ConvertString(filePath);
	HRESULT hr = DirectX::LoadFromWICFile(filePathW.c_str(), DirectX::WIC_FLAGS_FORCE_SRGB, nullptr, image);
	assert(SUCCEEDED(hr));

	// MipMapの作成
	DirectX::ScratchImage mipImages{};
	hr = DirectX::GenerateMipMaps(
		image.GetImages(), image.GetImageCount(), image.GetMetadata(),
		DirectX::TEX_FILTER_SRGB, 0, mipImages);
	assert(SUCCEEDED(hr));

	// テクスチャデータを追加して書き込む
	TextureData& textureData = textureDatas[filePath];
	textureData.metadata = mipImages.GetMetadata();
	textureData.resource = dxCommon_->CreateTextureResource(textureData.metadata);

	// テクスチャデータの転送
	textureData.intermediateResource.Attach(
		dxCommon_->UploadTextureData(textureData.resource.Get(), mipImages));

	// SRVの確保
	textureData.srvIndex = srvManager_->Allocate();
	textureData.srvHandleCPU = srvManager_->GetCPUDescriptorHandle(textureData.srvIndex);
	textureData.srvHandleGPU = srvManager_->GetGPUDescriptorHandle(textureData.srvIndex);

	// SRVの生成
	srvManager_->CreateSRVforTexture2D(textureData.srvIndex, textureData.resource.Get(),
		textureData.metadata.format, UINT(textureData.metadata.mipLevels));
}

// ====================================================
// 中間リソースの解放(転送が終わった後に呼ぶ)
// ====================================================
void TextureManager::ReleaseIntermediateResources() {
	for (auto& [filePath, textureData] : textureDatas) {
		textureData.intermediateResource.Reset();
	}
}

// ====================================================
// メタデータの取得
// ====================================================
const DirectX::TexMetadata& TextureManager::GetMetaData(const std::string& filePath) {
	// 読み込み済みかチェック
	assert(textureDatas.contains(filePath));
	return textureDatas.at(filePath).metadata;
}

// ====================================================
// SRVインデックスの取得
// ====================================================
uint32_t TextureManager::GetSrvIndex(const std::string& filePath) {
	// 読み込み済みかチェック
	assert(textureDatas.contains(filePath));
	return textureDatas.at(filePath).srvIndex;
}

// ====================================================
// GPUハンドルの取得
// ====================================================
D3D12_GPU_DESCRIPTOR_HANDLE TextureManager::GetSrvHandleGPU(const std::string& filePath) {
	// 読み込み済みかチェック
	assert(textureDatas.contains(filePath));
	return textureDatas.at(filePath).srvHandleGPU;
}
