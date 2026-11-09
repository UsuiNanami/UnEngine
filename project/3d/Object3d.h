#pragma once
#include "base/DirectXCommon.h"
#include "math/MyMath.h"
#include <vector>
#include <string>
#include "Model.h"

// 前方宣言
class Object3dCommon;
class Camera;

// 3Dオブジェクト
class Object3d {
public:
	// 初期化
	void Initialize(Object3dCommon* object3dCommon);
	// 更新
	void Update();
	// 描画
	void Draw();

	// 座標変換行列データ
	struct TransformationMatrix {
		Matrix4x4 WVP;
		Matrix4x4 World;
		Matrix4x4 WorldInverseTranspose;
	};

	// 平行光源
	struct DirectionalLight {
		Vector4 color;      // ライトの色
		Vector3 direction;  // ライトの向き(単位ベクトル)
		float intensity;    // 輝度(明るさ)
	};

	// モデルの設定(ポインタで指定)
	void SetModel(Model* model) { this->model = model; }
	// モデルの設定(ファイルパスで検索)
	void SetModel(const std::string& filePath);

	// setter
	void SetScale(const Vector3& scale) { transform.scale = scale; }
	void SetRotate(const Vector3& rotate) { transform.rotate = rotate; }
	void SetTranslate(const Vector3& translate) { transform.translate = translate; }

	// getter
	const Vector3& GetScale() const { return transform.scale; }
	const Vector3& GetRotate() const { return transform.rotate; }
	const Vector3& GetTranslate() const { return transform.translate; }

	// カメラの設定
	void SetCamera(Camera* camera) { this->camera = camera; }

private:
	// 3Dオブジェクト共通部のポインタ
	Object3dCommon* object3dCommon_ = nullptr;

	// 座標変換行列リソース
	Microsoft::WRL::ComPtr<ID3D12Resource> transformationMatrixResource;
	// 座標変換行列リソース内のデータを指すポインタ
	TransformationMatrix* transformationMatrixData = nullptr;
	// 平行光源リソース
	Microsoft::WRL::ComPtr<ID3D12Resource> directionalLightResource;
	// 平行光源リソース内のデータを指すポインタ
	DirectionalLight* directionalLightData = nullptr;

	// 3DオブジェクトのTransform
	Transform transform;

	// 自分を映すカメラ
	Camera* camera = nullptr;

	// モデルのポインタ
	Model* model = nullptr;
};
