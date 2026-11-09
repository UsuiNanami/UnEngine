#include "Sprite.h"
#include "SpriteCommon.h"
#include "base/WinApp.h"
#include "base/TextureManager.h"

// ====================================================
// 初期化
// ====================================================
void Sprite::Initialize(SpriteCommon* spriteCommon, std::string textureFilePath) {
	// 引数を記録
	spriteCommon_ = spriteCommon;
	this->textureFilePath = textureFilePath;

	// 頂点リソースの生成
	vertexResource_ = spriteCommon_->GetDxCommon()->CreateBufferResource(sizeof(VertexData) * 4);

	// インデックスリソースの生成
	indexResource_ = spriteCommon_->GetDxCommon()->CreateBufferResource(sizeof(uint32_t) * 6);

	// 頂点バッファビュー(VBV)の作成
	vertexBufferView.BufferLocation = vertexResource_->GetGPUVirtualAddress();
	vertexBufferView.SizeInBytes = sizeof(VertexData) * 4;
	vertexBufferView.StrideInBytes = sizeof(VertexData);

	// インデックスバッファビュー(IBV)の作成
	indexBufferView.BufferLocation = indexResource_->GetGPUVirtualAddress();
	indexBufferView.SizeInBytes = sizeof(uint32_t) * 6;
	indexBufferView.Format = DXGI_FORMAT_R32_UINT;

	// vertexDataにアドレスを割り当てる
	vertexResource_->Map(0, nullptr, reinterpret_cast<void**>(&vertexData));

	// indexDataにアドレスを割り当てる
	indexResource_->Map(0, nullptr, reinterpret_cast<void**>(&indexData));

	// マテリアルリソースの生成
	materialResource_ = spriteCommon_->GetDxCommon()->CreateBufferResource(sizeof(Material));

	// materialDataにアドレスを割り当てる
	materialResource_->Map(0, nullptr, reinterpret_cast<void**>(&materialData));

	// マテリアルデータの初期値を書き込む
	materialData->color = Vector4(1.0f, 1.0f, 1.0f, 1.0f);
	materialData->enableLighting = false;
	materialData->uvTransform = MyMath::Identity();
	materialData->shininess = 0.0f;

	// 座標変換行列リソースの生成
	transformationMatrixResource_ = spriteCommon_->GetDxCommon()->CreateBufferResource(sizeof(TransformationMatrix));

	// transformationMatrixDataにアドレスを割り当てる
	transformationMatrixResource_->Map(0, nullptr, reinterpret_cast<void**>(&transformationMatrixData));

	// 単位行列を書き込んでおく
	transformationMatrixData->WVP = MyMath::Identity();
	transformationMatrixData->World = MyMath::Identity();
	transformationMatrixData->WorldInverseTranspose = MyMath::Identity();

	// テクスチャサイズをイメージに合わせる
	AdjustTextureSize();
}

// ====================================================
// 更新
// ====================================================
void Sprite::Update() {
	// --- アンカーポイント ---
	float left = 0.0f - anchorPoint.x;
	float right = 1.0f - anchorPoint.x;
	float top = 0.0f - anchorPoint.y;
	float bottom = 1.0f - anchorPoint.y;

	// --- フリップ ---
	// 左右反転
	if (isFlipX_) {
		left = -left;
		right = -right;
	}
	// 上下反転
	if (isFlipY_) {
		top = -top;
		bottom = -bottom;
	}

	// --- テクスチャ範囲指定(ピクセル座標 → UV) ---
	const DirectX::TexMetadata& metadata = TextureManager::GetInstance()->GetMetaData(textureFilePath);
	float tex_left = textureLeftTop.x / metadata.width;
	float tex_right = (textureLeftTop.x + textureSize.x) / metadata.width;
	float tex_top = textureLeftTop.y / metadata.height;
	float tex_bottom = (textureLeftTop.y + textureSize.y) / metadata.height;

	// --- 頂点データ ---
	// 左下
	vertexData[0].position = { left, bottom, 0.0f, 1.0f };
	vertexData[0].texcoord = { tex_left, tex_bottom };
	vertexData[0].normal = { 0.0f, 0.0f, -1.0f };
	// 左上
	vertexData[1].position = { left, top, 0.0f, 1.0f };
	vertexData[1].texcoord = { tex_left, tex_top };
	vertexData[1].normal = { 0.0f, 0.0f, -1.0f };
	// 右下
	vertexData[2].position = { right, bottom, 0.0f, 1.0f };
	vertexData[2].texcoord = { tex_right, tex_bottom };
	vertexData[2].normal = { 0.0f, 0.0f, -1.0f };
	// 右上
	vertexData[3].position = { right, top, 0.0f, 1.0f };
	vertexData[3].texcoord = { tex_right, tex_top };
	vertexData[3].normal = { 0.0f, 0.0f, -1.0f };

	// --- インデックスデータ(三角形2枚) ---
	indexData[0] = 0; indexData[1] = 1; indexData[2] = 2;
	indexData[3] = 1; indexData[4] = 3; indexData[5] = 2;

	// --- 座標変換行列 ---
	// Transform情報を作る
	Transform transform{ { 1.0f, 1.0f, 1.0f },{ 0.0f, 0.0f, 0.0f },{ 0.0f, 0.0f, 0.0f } };

	// 位置
	transform.translate = { position.x, position.y, 0.0f };

	// 回転
	transform.rotate = { 0.0f, 0.0f, rotation };

	// サイズ
	transform.scale = { size.x, size.y, 1.0f };

	// TransformからWorldMatrixを作る
	Matrix4x4 worldMatrix = MyMath::MakeAffineMatrix(transform.scale, transform.rotate, transform.translate);

	// ViewMatrixは単位行列
	Matrix4x4 viewMatrix = MyMath::Identity();

	// ProjectionMatrixは平行投影行列
	Matrix4x4 projectionMatrix = MyMath::MakeOrthographicMatrix(
		0.0f, 0.0f, float(WinApp::kClientWidth), float(WinApp::kClientHeight), 0.0f, 100.0f);

	// 書き込む
	transformationMatrixData->WVP = MyMath::Multiply(worldMatrix, MyMath::Multiply(viewMatrix, projectionMatrix));
	transformationMatrixData->World = worldMatrix;
	transformationMatrixData->WorldInverseTranspose = MyMath::Transpose(MyMath::Inverse(worldMatrix));
}

// ====================================================
// 描画
// ====================================================
void Sprite::Draw() {
	ID3D12GraphicsCommandList* commandList = spriteCommon_->GetDxCommon()->GetCommandList();

	// VertexBufferViewを設定
	commandList->IASetVertexBuffers(0, 1, &vertexBufferView);
	// IndexBufferViewを設定
	commandList->IASetIndexBuffer(&indexBufferView);

	// マテリアルCBufferの場所を設定
	commandList->SetGraphicsRootConstantBufferView(1, materialResource_->GetGPUVirtualAddress());
	// 座標変換行列CBufferの場所を設定
	commandList->SetGraphicsRootConstantBufferView(0, transformationMatrixResource_->GetGPUVirtualAddress());

	// SRVのDescriptorTableの先頭を設定
	commandList->SetGraphicsRootDescriptorTable(2, TextureManager::GetInstance()->GetSrvHandleGPU(textureFilePath));

	// 描画
	commandList->DrawIndexedInstanced(6, 1, 0, 0, 0);
}

// ====================================================
// テクスチャサイズをイメージに合わせる
// ====================================================
void Sprite::AdjustTextureSize() {
	// テクスチャメタデータを取得
	const DirectX::TexMetadata& metadata = TextureManager::GetInstance()->GetMetaData(textureFilePath);

	textureSize.x = static_cast<float>(metadata.width);
	textureSize.y = static_cast<float>(metadata.height);
	// 画像サイズをテクスチャサイズに合わせる
	size = textureSize;
}
