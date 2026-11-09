#pragma once
#include "math/MyMath.h"
#include <d3d12.h>
#include <wrl.h>
#include <string>

// 前方宣言
class SpriteCommon;

// スプライト
class Sprite {
public:
	// 初期化
	void Initialize(SpriteCommon* spriteCommon, std::string textureFilePath);

	// 更新
	void Update();

	// 描画
	void Draw();

	// 頂点データ
	struct VertexData {
		Vector4 position; // 頂点座標
		Vector2 texcoord; // テクスチャ座標
		Vector3 normal;   // 法線
	};

	// マテリアルデータ
	struct Material {
		Vector4 color;
		int32_t enableLighting; // ライティングの有無
		float padding[3];       // アライメント用の余白
		Matrix4x4 uvTransform;  // UV変換行列
		float shininess;        // 光沢度
	};

	// 座標変換行列データ
	struct TransformationMatrix {
		Matrix4x4 WVP;
		Matrix4x4 World;
		Matrix4x4 WorldInverseTranspose;
	};

	// 位置
	const Vector2& GetPosition() const { return position; }
	void SetPosition(const Vector2& position) { this->position = position; }

	// 回転
	float GetRotation() const { return rotation; }
	void SetRotation(float rotation) { this->rotation = rotation; }

	// 色
	const Vector4& GetColor() const { return materialData->color; }
	void SetColor(const Vector4& color) { materialData->color = color; }

	// サイズ
	const Vector2& GetSize() const { return size; }
	void SetSize(const Vector2& size) { this->size = size; }

	// アンカーポイント
	const Vector2& GetAnchorPoint() const { return anchorPoint; }
	void SetAnchorPoint(const Vector2& anchorPoint) { this->anchorPoint = anchorPoint; }

	// 左右・上下反転
	bool GetIsFlipX() const { return isFlipX_; }
	void SetIsFlipX(bool isFlipX) { isFlipX_ = isFlipX; }
	bool GetIsFlipY() const { return isFlipY_; }
	void SetIsFlipY(bool isFlipY) { isFlipY_ = isFlipY; }

	// テクスチャの切り出し範囲
	const Vector2& GetTextureLeftTop() const { return textureLeftTop; }
	void SetTextureLeftTop(const Vector2& textureLeftTop) { this->textureLeftTop = textureLeftTop; }
	const Vector2& GetTextureSize() const { return textureSize; }
	void SetTextureSize(const Vector2& textureSize) { this->textureSize = textureSize; }

private:
	// マテリアルリソース内のデータを指すポインタ
	Material* materialData = nullptr;
	// スプライト共通部のポインタ
	SpriteCommon* spriteCommon_ = nullptr;

	// バッファリソース(頂点・インデックス・マテリアル)
	Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource_;
	Microsoft::WRL::ComPtr<ID3D12Resource> indexResource_;
	Microsoft::WRL::ComPtr<ID3D12Resource> materialResource_;

	// バッファリソース内のデータを指すポインタ
	VertexData* vertexData = nullptr;
	uint32_t* indexData = nullptr;

	// バッファリソースの使い道を補足するバッファビュー
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView;
	D3D12_INDEX_BUFFER_VIEW indexBufferView;

	// 座標変換行列リソース
	Microsoft::WRL::ComPtr<ID3D12Resource> transformationMatrixResource_;

	// 座標変換行列リソース内のデータを指すポインタ
	TransformationMatrix* transformationMatrixData = nullptr;

	// 位置
	Vector2 position = { 0.0f, 0.0f };
	// 回転
	float rotation = 0.0f;
	// サイズ
	Vector2 size = { 640.0f, 360.0f };

	// テクスチャのパス
	std::string textureFilePath;

	// アンカーポイント
	Vector2 anchorPoint = { 0.0f, 0.0f };
	// 左右反転
	bool isFlipX_ = false;
	// 上下反転
	bool isFlipY_ = false;
	// テクスチャの切り出し位置(左上)
	Vector2 textureLeftTop = { 0.0f, 0.0f };
	// テクスチャの切り出しサイズ
	Vector2 textureSize = { 100.0f, 100.0f };

	// テクスチャサイズをイメージに合わせる
	void AdjustTextureSize();
};
